"""Validator crash diagnostics must never turn a failed validation into a pass."""

import hashlib
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

from tools.qa import run_matrix as matrix
from tools.qa import validator_crash as diagnostic


class ValidatorCrashIntegrationTests(unittest.TestCase):
    def test_success_then_sigsegv_stays_failed_when_diagnostic_replay_succeeds(self):
        output = "Random seed: 0x7914a01\nSUCCESS\n"
        program = (
            "import os,resource,signal; resource.setrlimit(resource.RLIMIT_CORE,(0,0)); "
            f"print({output!r},end='',flush=True); os.kill(os.getpid(),signal.SIGSEGV)"
        )
        command = [sys.executable, "-I", "-c", program]
        # Exercise an actual signalled child on Linux. Elsewhere, verify the same
        # Linux evidence contract without making assumptions about native signals.
        runner = subprocess.run if sys.platform.startswith("linux") else (
            lambda *args, **kwargs: subprocess.CompletedProcess(command, -11, output, ""))
        with tempfile.TemporaryDirectory() as directory, \
             mock.patch.object(matrix, "diagnose_pluginval_crash", create=True,
                               return_value={"status": "completed", "exit_code": 0}) as diagnose:
            row = matrix.run_step(matrix.StepSpec("pluginval", command), cwd=Path(directory),
                                  log_dir=Path(directory), runner=runner)
            self.assertEqual(row["status"], "fail")
            self.assertEqual(row["exit_code"], -11)
            self.assertEqual(row["signal"], 11)
            self.assertTrue(row["crash"])
            self.assertEqual(Path(row["log"]).read_text(), output)
            diagnose.assert_called_once()
            self.assertEqual(row["crash_diagnostic"]["status"], "completed")

    def test_successful_validator_does_not_run_a_diagnostic_replay(self):
        command = [sys.executable, "-I", "-c", "print('SUCCESS')"]
        with tempfile.TemporaryDirectory() as directory, \
             mock.patch.object(matrix, "diagnose_pluginval_crash", create=True) as diagnose:
            row = matrix.run_step(matrix.StepSpec("pluginval", command), cwd=Path(directory),
                                  log_dir=Path(directory))
            self.assertEqual(row["status"], "pass")
            self.assertEqual(row["exit_code"], 0)
            diagnose.assert_not_called()

    def test_ordinary_failure_or_other_crashed_step_does_not_replay(self):
        for name, code in (("pluginval", 1), ("pluginval", 139), ("unit-all", -11)):
            with self.subTest(name=name, code=code), tempfile.TemporaryDirectory() as directory, \
                 mock.patch.object(matrix, "diagnose_pluginval_crash") as diagnose:
                runner = lambda *args, **kwargs: subprocess.CompletedProcess(["tool"], code, "", "")
                row = matrix.run_step(matrix.StepSpec(name, ["tool"]), cwd=Path(directory),
                                      log_dir=Path(directory), runner=runner)
                self.assertEqual(row["status"], "fail")
                diagnose.assert_not_called()


class ValidatorCrashDiagnosticTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.command = ["/tools with spaces/pluginval", "--strictness-level", "10",
                        "--validate-in-process", "--validate", "/plugins with spaces/GapFill.vst3"]
        self.output = "Random seed: 0x7914a01\nSUCCESS\n"

    def diagnose(self, **kwargs):
        options = dict(cwd=self.root, log_dir=self.root, system="Linux",
                       which=lambda name: "/usr/bin/gdb")
        options.update(kwargs)
        return diagnostic.diagnose_pluginval_crash(self.command, self.output, **options)

    def test_replay_keeps_validation_options_and_pins_observed_seed(self):
        calls = []
        def runner(command, **kwargs):
            calls.append((command, kwargs))
            kwargs["stdout"].write(b"Thread 1 received signal SIGSEGV\n#0 host_cleanup ()\n")
            return subprocess.CompletedProcess(command, 0)
        result = self.diagnose(runner=runner)
        self.assertEqual(len(calls), 1)
        command, arguments = calls[0]
        replay = command[command.index("--args") + 1:]
        expected = self.command[:-2] + ["--random-seed", "0x7914a01", *self.command[-2:]]
        self.assertEqual(replay, expected)
        self.assertIn("--nx", command)
        self.assertIn("set startup-with-shell off", command)
        self.assertIn("set print frame-arguments none", command)
        self.assertIn("thread apply all bt 64", command)
        self.assertIn("info sharedlibrary", command)
        self.assertNotIn("--skip-gui-tests", command)
        self.assertEqual(arguments["timeout"], 120)
        self.assertEqual(result["status"], "completed")
        self.assertEqual(result["observed_signal"], "SIGSEGV")
        self.assertTrue(result["backtrace_present"])
        self.assertEqual(result["log_sha256"], hashlib.sha256(Path(result["log"]).read_bytes()).hexdigest())

    def test_existing_seed_must_match_and_is_not_duplicated(self):
        self.command[1:1] = ["--random-seed", str(int("7914a01", 16))]
        replay, seed = diagnostic.replay_command(self.command, self.output)
        self.assertEqual(replay, self.command)
        self.assertEqual(seed, "0x7914a01")
        self.command[2] = "42"
        with self.assertRaisesRegex(ValueError, "disagrees"):
            diagnostic.replay_command(self.command, self.output)

    def test_missing_ambiguous_or_invalid_seed_never_starts_debugger(self):
        for output in ("SUCCESS\n", self.output + "Random seed: 42\n",
                       "Random seed: 18446744073709551616\n",
                       "Random seed: 0x7914a01; shell-command\n"):
            with self.subTest(output=output):
                self.output = output
                runner = mock.Mock()
                result = self.diagnose(runner=runner)
                self.assertEqual(result["status"], "unavailable")
                self.assertFalse(result["attempted"])
                runner.assert_not_called()

    def test_missing_validation_mode_is_not_silently_replaced(self):
        self.command.remove("--validate-in-process")
        runner = mock.Mock()
        result = self.diagnose(runner=runner)
        self.assertEqual(result["status"], "unavailable")
        runner.assert_not_called()

    def test_missing_debugger_and_other_platform_remain_unavailable(self):
        runner = mock.Mock()
        for options in (dict(which=lambda name: None), dict(system="Windows")):
            with self.subTest(options=options):
                result = self.diagnose(runner=runner, **options)
                self.assertEqual(result["status"], "unavailable")
                self.assertFalse(result["attempted"])
        runner.assert_not_called()

    def test_debugger_timeout_preserves_partial_log_and_never_claims_pass(self):
        def runner(command, **kwargs):
            kwargs["stdout"].write(b"partial debugger output\n")
            raise subprocess.TimeoutExpired(command, kwargs["timeout"])
        result = self.diagnose(runner=runner)
        self.assertEqual(result["status"], "timeout")
        self.assertIsNone(result["exit_code"])
        self.assertTrue(result["attempted"])
        self.assertEqual(Path(result["log"]).read_text(), "partial debugger output\n")

    def test_debugger_start_failure_and_nonzero_exit_are_reported(self):
        with self.subTest(case="start failed"):
            result = self.diagnose(runner=mock.Mock(side_effect=PermissionError("not executable")))
            self.assertEqual(result["status"], "unavailable")
            self.assertIn("not executable", result["detail"])
        def runner(command, **kwargs):
            kwargs["stdout"].write(b"cannot trace inferior\n")
            return subprocess.CompletedProcess(command, 1)
        with self.subTest(case="gdb failed"):
            result = self.diagnose(runner=runner)
            self.assertEqual(result["status"], "failed")
            self.assertEqual(result["exit_code"], 1)
            self.assertFalse(result["backtrace_present"])

    def test_large_debugger_log_retains_bounded_tail(self):
        def runner(command, **kwargs):
            kwargs["stdout"].write(b"x" * 4096 + b"\n#0 teardown ()\n")
            return subprocess.CompletedProcess(command, 0)
        with mock.patch.object(diagnostic, "MAX_LOG_BYTES", 128):
            result = self.diagnose(runner=runner)
        saved = Path(result["log"]).read_bytes()
        self.assertTrue(result["output_truncated"])
        self.assertLessEqual(len(saved), 180)
        self.assertTrue(saved.endswith(b"#0 teardown ()\n"))

    def test_cleanup_does_not_signal_a_reused_pid_from_another_session(self):
        with mock.patch.object(diagnostic.Path, "iterdir", return_value=[]), \
             mock.patch.object(diagnostic.os, "pidfd_open", create=True, return_value=17), \
             mock.patch.object(diagnostic.os, "getsid", create=True, return_value=999), \
             mock.patch.object(diagnostic.os, "close") as close, \
             mock.patch.object(diagnostic.signal, "pidfd_send_signal", create=True) as send:
            diagnostic._kill_session(123)
            send.assert_not_called()
            close.assert_called_once_with(17)

    @unittest.skipUnless(sys.platform.startswith("linux"), "Linux-only debugger session cleanup")
    def test_debugger_exit_keeps_code_and_kills_inferior_in_another_process_group(self):
        for exit_code in (0, 7):
            with self.subTest(exit_code=exit_code):
                child_pid = self.root / f"inferior-{exit_code}.pid"
                # The child also expires independently, so a failing cleanup
                # regression cannot leave a long-running process behind.
                program = (
                    "import os,subprocess,sys; from pathlib import Path; "
                    "child=subprocess.Popen([sys.executable,'-I','-c','import time; time.sleep(2)'],preexec_fn=os.setpgrp); "
                    f"Path({str(child_pid)!r}).write_text(str(child.pid)); "
                    f"print('debugger exited {exit_code}',flush=True); sys.exit({exit_code})"
                )
                with tempfile.TemporaryFile() as output:
                    result = diagnostic._run_debugger([sys.executable, "-I", "-c", program],
                                                      cwd=self.root, stdout=output, timeout=2)
                    self.assertEqual(result.returncode, exit_code)
                    output.seek(0)
                    self.assertEqual(output.read(), f"debugger exited {exit_code}\n".encode())
                pid = int(child_pid.read_text())
                status = Path(f"/proc/{pid}/stat")
                deadline = time.monotonic() + 0.5
                while True:
                    try:
                        state = status.read_text().rsplit(")", 1)[1].split()[0]
                    except FileNotFoundError:
                        break
                    if state == "Z":
                        break
                    if time.monotonic() >= deadline:
                        self.fail(f"inferior {pid} remains alive after debugger exit ({state})")
                    time.sleep(0.01)

    @unittest.skipUnless(sys.platform.startswith("linux"), "Linux-only debugger session cleanup")
    def test_timeout_reaps_debugger_and_kills_inferior_in_another_process_group(self):
        child_pid = self.root / "inferior.pid"
        program = (
            "import os,subprocess,sys,time; from pathlib import Path; "
            "child=subprocess.Popen([sys.executable,'-I','-c','import time; time.sleep(60)'],preexec_fn=os.setpgrp); "
            f"Path({str(child_pid)!r}).write_text(str(child.pid)); time.sleep(60)"
        )
        with tempfile.TemporaryFile() as output, self.assertRaises(subprocess.TimeoutExpired):
            diagnostic._run_debugger([sys.executable, "-I", "-c", program], cwd=self.root,
                                     stdout=output, timeout=2)
        pid = int(child_pid.read_text())
        status = Path(f"/proc/{pid}/stat")
        if status.exists():
            # A dead child may await the CI init process's reap; it must not run.
            self.assertEqual(status.read_text().rsplit(")", 1)[1].split()[0], "Z")


if __name__ == "__main__":
    unittest.main()
