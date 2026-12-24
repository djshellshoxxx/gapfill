"""Release-source eligibility checks with recorded job shapes and an offline CLI."""

import copy
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock


REPO = Path(__file__).resolve().parents[1]
SHA = "ae87910a32ebe24c2c9f8e1758b4ce7d5e866642"
RUN_ID = 123
PREFIX = "Candidate native and sanitizer assurance / "
FIXTURE_READY = "gapfill offline release fixture ready"
# These are the eight required matrix rows, independently frozen from the
# workflow's API job names. An ordinary successful CI run does not contain them.
ASSURANCE_NAMES = (
    "Linux ASan-UBSan-full",
    "Linux TSan-threading",
    "Linux Release performance and continuous processor soak",
    "Full QA ubuntu-22.04 MIDI_OUT=OFF",
    "Full QA windows-2022 MIDI_OUT=OFF",
    "Full QA macos-15 MIDI_OUT=OFF",
    "Full QA macos-15-intel MIDI_OUT=OFF",
    "Full QA ubuntu-22.04 MIDI_OUT=ON",
)


def bash_environment(bash):
    env = dict(os.environ)
    # A native Windows PATH may contain Git/cmd but not Git's POSIX tools.
    # Supply Bash and its utilities together, including non-login invocations.
    bins = (bash.parent, bash.parent.parent / "usr" / "bin")
    env["PATH"] = os.pathsep.join(str(path) for path in bins if path.is_dir()) + os.pathsep + env.get("PATH", "")
    env.pop("BASH_ENV", None)
    return env


# Git for Windows' own bash reports OSTYPE "msys"; its bash 5.3 builds (MSYS2 runtime 3.6) report "cygwin",
# as windows-2022 runners showed on 2026-12-03. Both are the native runtime. The WSL launcher reports "linux-gnu".
NATIVE_WINDOWS_OSTYPES = ("msys", "cygwin")


def find_bash(windows=None):
    """Use native Git Bash on Windows; System32/bash.exe is a WSL launcher."""
    windows = os.name == "nt" if windows is None else windows
    candidates = []
    if windows:
        git = shutil.which("git")
        roots = list(Path(git).parents[:3]) if git else []
        roots += [Path(os.environ[name]) / "Git"
                  for name in ("ProgramW6432", "ProgramFiles", "ProgramFiles(x86)") if os.environ.get(name)]
        if os.environ.get("LOCALAPPDATA"):
            roots.append(Path(os.environ["LOCALAPPDATA"]) / "Programs" / "Git")
        for root in roots:
            candidates.extend((root / "bin" / "bash.exe", root / "usr" / "bin" / "bash.exe"))
    else:
        bash = shutil.which("bash")
        if bash:
            candidates.append(Path(bash))

    seen = set()
    failures = []
    for bash in candidates:
        key = os.path.normcase(str(bash))
        if key in seen or not bash.is_file():
            continue
        seen.add(key)
        try:
            probe = subprocess.run(
                [str(bash), "--noprofile", "--norc", "-c", 'printf "%s\\n%s\\n" "$BASH_VERSION" "$OSTYPE"'],
                env=bash_environment(bash), text=True, capture_output=True, timeout=10)
        except (OSError, subprocess.TimeoutExpired) as error:
            failures.append(f"{bash}: {error}")
            continue
        identity = probe.stdout.splitlines()
        if (probe.returncode == 0 and len(identity) == 2 and identity[0]
                and (not windows or identity[1].startswith(NATIVE_WINDOWS_OSTYPES))):
            return bash
        failures.append(f"{bash}: exit {probe.returncode}; {probe.stdout.strip()} {probe.stderr.strip()}")
    required = "native Git Bash" if windows else "Bash"
    raise RuntimeError(f"Release workflow tests require a working {required}. " + "; ".join(failures))


def jobs_fixture():
    names = [PREFIX + name for name in ASSURANCE_NAMES] + ["CI gate"]
    return [{"id": index + 1, "run_id": RUN_ID, "head_sha": SHA,
             "name": name, "status": "completed", "conclusion": "success"}
            for index, name in enumerate(names)]


def pages_fixture(jobs=None):
    jobs = jobs_fixture() if jobs is None else jobs
    return [{"total_count": len(jobs), "jobs": jobs}]


class ReleaseSourceTests(unittest.TestCase):
    def validate(self, pages):
        from tools.qa.release_source import validate_assurance
        validate_assurance(pages, RUN_ID, SHA)

    def test_all_matrix_rows_must_be_present(self):
        for missing in ASSURANCE_NAMES:
            with self.subTest(missing=missing):
                jobs = [job for job in jobs_fixture() if job["name"] != PREFIX + missing]
                with self.assertRaisesRegex(ValueError, "missing full assurance"):
                    self.validate(pages_fixture(jobs))

    def test_nonpassing_or_incomplete_job_never_qualifies(self):
        for status, conclusion in (("completed", "failure"), ("completed", "skipped"),
                                   ("completed", "cancelled"), ("completed", "timed_out"),
                                   ("completed", "neutral"), ("in_progress", None),
                                   ("queued", None), ("in_progress", "success")):
            with self.subTest(status=status, conclusion=conclusion):
                jobs = jobs_fixture()
                jobs[0].update(status=status, conclusion=conclusion)
                with self.assertRaisesRegex(ValueError, "did not pass"):
                    self.validate(pages_fixture(jobs))

    def test_job_results_cannot_be_borrowed_from_another_run_or_commit(self):
        for field, value in (("run_id", RUN_ID + 1), ("head_sha", "b" * 40)):
            with self.subTest(field=field):
                jobs = jobs_fixture()
                jobs[0][field] = value
                with self.assertRaisesRegex(ValueError, "different run or commit"):
                    self.validate(pages_fixture(jobs))

    def test_all_pages_are_combined(self):
        jobs = jobs_fixture()
        self.validate([{"total_count": len(jobs), "jobs": jobs[:3]},
                       {"total_count": len(jobs), "jobs": jobs[3:]}])

    def test_github_cli_consecutive_json_pages_are_read(self):
        from tools.qa.release_source import parse_job_pages
        jobs = jobs_fixture()
        pages = [{"total_count": len(jobs), "jobs": jobs[:3]},
                 {"total_count": len(jobs), "jobs": jobs[3:]}]
        parsed = parse_job_pages("\n ".join(json.dumps(page, indent=2) for page in pages) + "\n")
        self.validate(parsed)

    def test_truncated_trailing_page_cannot_be_ignored(self):
        from tools.qa.release_source import parse_job_pages
        with self.assertRaises(ValueError):
            parse_job_pages(json.dumps(pages_fixture()[0]) + "\n{\"jobs\":")

    def test_partial_or_changed_pagination_does_not_qualify(self):
        pages = pages_fixture()
        pages[0]["total_count"] += 1
        with self.assertRaisesRegex(ValueError, "pagination"):
            self.validate(pages)
        pages.append({"total_count": 500, "jobs": []})
        with self.assertRaisesRegex(ValueError, "pagination"):
            self.validate(pages)

    def test_duplicate_job_ids_and_matrix_names_are_rejected(self):
        for duplicate_id in (True, False):
            with self.subTest(duplicate_id=duplicate_id):
                jobs = jobs_fixture()
                duplicate = copy.deepcopy(jobs[0])
                if not duplicate_id:
                    duplicate["id"] = 100
                jobs.append(duplicate)
                with self.assertRaisesRegex(ValueError, "duplicate"):
                    self.validate(pages_fixture(jobs))

    def test_additional_assurance_rows_must_also_pass(self):
        jobs = jobs_fixture()
        jobs.append(dict(jobs[0], id=100, name=PREFIX + "Future platform", conclusion="skipped"))
        with self.assertRaisesRegex(ValueError, "Future platform"):
            self.validate(pages_fixture(jobs))

    def test_malformed_response_is_not_empty_success(self):
        for pages in (None, {}, [], [{"message": "API error"}], [{"total_count": 1, "jobs": [None]}],
                      [{"total_count": True, "jobs": []}]):
            with self.subTest(pages=pages), self.assertRaises(ValueError):
                self.validate(pages)


class ReleaseSourceShellTests(unittest.TestCase):
    def test_windows_uses_git_bash_instead_of_wsl_from_path(self):
        with tempfile.TemporaryDirectory(prefix="release tools ") as directory:
            root = Path(directory) / "Git install"
            git, bash = root / "cmd" / "git.exe", root / "bin" / "bash.exe"
            for path in (git, bash):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            wsl = Path(directory) / "Windows" / "System32" / "bash.exe"
            native = subprocess.CompletedProcess([], 0, "5.2\nmsys\n", "")
            with mock.patch.dict(os.environ, {}, clear=True), \
                    mock.patch.object(shutil, "which", side_effect=lambda name: str(git if name == "git" else wsl)) as which, \
                    mock.patch.object(subprocess, "run", return_value=native) as run:
                self.assertEqual(find_bash(windows=True), bash)
                which.assert_called_once_with("git")
                self.assertEqual(run.call_args.args[0][0], str(bash))

    def test_windows_finds_git_bash_in_program_files(self):
        with tempfile.TemporaryDirectory(prefix="release tools ") as directory:
            program_files = Path(directory) / "Program Files"
            bash = program_files / "Git" / "bin" / "bash.exe"
            bash.parent.mkdir(parents=True)
            bash.touch()
            native = subprocess.CompletedProcess([], 0, "5.2\nmsys\n", "")
            with mock.patch.dict(os.environ, {"ProgramFiles": str(program_files)}, clear=True), \
                    mock.patch.object(shutil, "which", return_value=None), \
                    mock.patch.object(subprocess, "run", return_value=native):
                self.assertEqual(find_bash(windows=True), bash)

    def test_windows_accepts_git_bash_5_3_reporting_cygwin(self):
        with tempfile.TemporaryDirectory(prefix="release tools ") as directory:
            program_files = Path(directory) / "Program Files"
            bash = program_files / "Git" / "bin" / "bash.exe"
            bash.parent.mkdir(parents=True)
            bash.touch()
            native = subprocess.CompletedProcess([], 0, "5.3.15(2)-release\ncygwin\n", "")
            with mock.patch.dict(os.environ, {"ProgramFiles": str(program_files)}, clear=True), \
                    mock.patch.object(shutil, "which", return_value=None), \
                    mock.patch.object(subprocess, "run", return_value=native):
                self.assertEqual(find_bash(windows=True), bash)

    def test_windows_rejects_a_non_native_shell_even_if_it_starts(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "Git"
            git, bash = root / "cmd" / "git.exe", root / "bin" / "bash.exe"
            for path in (git, bash):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            linux = subprocess.CompletedProcess([], 0, "5.2\nlinux-gnu\n", "")
            with mock.patch.dict(os.environ, {}, clear=True), \
                    mock.patch.object(shutil, "which", return_value=str(git)), \
                    mock.patch.object(subprocess, "run", return_value=linux):
                with self.assertRaisesRegex(RuntimeError, "native Git Bash"):
                    find_bash(windows=True)

    def test_missing_bash_is_a_setup_error_not_a_skipped_workflow_test(self):
        with mock.patch.object(shutil, "which", return_value=None):
            with self.assertRaisesRegex(RuntimeError, "require a working Bash"):
                find_bash(windows=False)


class ReleaseSourceWorkflowTests(unittest.TestCase):
    """Execute the real release verify step, replacing only GitHub and tag reads."""

    @classmethod
    def setUpClass(cls):
        cls.bash = find_bash()

    def run_verify(self, jobs, workflow_path=".github/workflows/ci.yml"):
        workflow = (REPO / ".github/workflows/release-beta.yml").read_text(encoding="utf-8")
        step = workflow.split("      - id: check\n", 1)[1]
        script_lines = step.split("        run: |\n", 1)[1].splitlines()
        body = []
        for line in script_lines:
            if line and not line.startswith("          "):
                break
            body.append(line[10:] if line else "")

        with tempfile.TemporaryDirectory(prefix="gapfill release source ") as directory:
            root = Path(directory)
            fixture = root / "jobs.json"
            fixture.write_text("\n".join(json.dumps(page) for page in pages_fixture(jobs)), encoding="utf-8")
            # Shell functions keep the fixtures in the verified interpreter;
            # /usr/bin/env bash in executable stubs can select WSL again.
            prelude = """git() { [[ $1 == ls-remote ]]; }
gh() {
  if [[ $1 == release && $2 == view ]]; then return 1; fi
  case "$*" in
    *'/jobs?'*) cat "$JOB_FIXTURE" ;;
    *'/artifacts'*)
      printf '%s\\n' gapfill-linux-x64 gapfill-windows-x64 gapfill-macos-arm64 gapfill-macos-x86_64 unit-test-results ;;
    *'actions/runs/'*) printf 'success\\t%s\\t%s\\n' "$GITHUB_SHA" "$SOURCE_WORKFLOW_PATH" ;;
    *) echo 'unexpected gh command' >&2; return 2 ;;
  esac
}
python3() { "$GAPFILL_TEST_PYTHON" "$@"; }
printf '%s\\n' "$GAPFILL_FIXTURE_READY"
"""
            output = root / "output"
            cmake = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
            version = re.search(r"project\(GapFill VERSION ([0-9.]+)", cmake).group(1)
            env = dict(bash_environment(self.bash),
                       INPUT_TAG=f"v{version}-beta2", INPUT_RUN_ID=str(RUN_ID), GITHUB_SHA=SHA,
                       GITHUB_REPOSITORY="djshellshoxxx/gapfill", GITHUB_OUTPUT=output.as_posix(),
                       RUNNER_TEMP=root.as_posix(), JOB_FIXTURE=fixture.as_posix(),
                       GAPFILL_TEST_PYTHON=Path(sys.executable).as_posix(), GAPFILL_FIXTURE_READY=FIXTURE_READY,
                       SOURCE_WORKFLOW_PATH=workflow_path)
            result = subprocess.run([str(self.bash), "--noprofile", "--norc", "-c", prelude + "\n".join(body)], cwd=REPO, env=env,
                                    text=True, capture_output=True, timeout=30)
            self.assertIn(FIXTURE_READY, result.stdout.splitlines(),
                          "The offline release fixture did not start: " + result.stdout + result.stderr)
            published_outputs = output.read_text() if output.exists() else ""
            return result, published_outputs

    def test_shell_startup_error_cannot_be_an_expected_release_rejection(self):
        failed_start = subprocess.CompletedProcess(
            ["bash"], 1, "Windows Subsystem for Linux has no installed distributions.\n", "")
        with mock.patch.object(subprocess, "run", return_value=failed_start):
            with self.assertRaisesRegex(AssertionError, "offline release fixture"):
                self.run_verify(jobs_fixture())

    def test_successful_ordinary_ci_cannot_qualify_a_release(self):
        jobs = [job for job in jobs_fixture() if not job["name"].startswith(PREFIX)]
        jobs.append({"id": 50, "run_id": RUN_ID, "head_sha": SHA,
                     "name": PREFIX.rstrip(" /"), "status": "completed", "conclusion": "skipped"})
        result, outputs = self.run_verify(jobs)
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("missing full assurance", result.stderr)
        self.assertNotIn("run_id=", outputs)

    def test_complete_assurance_can_proceed_to_packaging(self):
        result, outputs = self.run_verify(jobs_fixture())
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(f"run_id={RUN_ID}\n", outputs)

    def test_cancelled_assurance_cannot_publish_workflow_outputs(self):
        jobs = jobs_fixture()
        jobs[5]["conclusion"] = "cancelled"
        result, outputs = self.run_verify(jobs)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("cancelled", result.stderr)
        self.assertEqual(outputs, "")

    def test_assurance_from_another_commit_cannot_publish_workflow_outputs(self):
        jobs = jobs_fixture()
        jobs[0]["head_sha"] = "b" * 40
        result, outputs = self.run_verify(jobs)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("different run or commit", result.stderr)
        self.assertEqual(outputs, "")

    def test_a_workflow_with_only_a_matching_filename_prefix_does_not_qualify(self):
        result, outputs = self.run_verify(jobs_fixture(), ".github/workflows/ci.yml-other")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("not a CI workflow run", result.stdout)
        self.assertEqual(outputs, "")


if __name__ == "__main__":
    unittest.main()
