"""Bounded, diagnostic-only Linux pluginval replay after a signalled failure.

The caller owns acceptance: this module never replaces the original validator
exit status. Debugger timing can hide a race, so a clean replay proves no fix.
"""

from __future__ import annotations

import hashlib
import os
from pathlib import Path
import platform
import re
import select
import shutil
import signal
import subprocess
import tempfile

TIMEOUT_SECONDS = 120
MAX_LOG_BYTES = 1024 * 1024
SEED = re.compile(r"^Random seed:\s*(0x[0-9a-fA-F]{1,16}|[0-9]{1,20})\s*$", re.M)


def _seed_number(value: str) -> int:
    number = int(value, 16 if value.lower().startswith("0x") else 10)
    if not 0 <= number < 2**64:
        raise ValueError("random seed is outside the unsigned 64-bit range")
    return number


def replay_command(command: list[str], original_output: str) -> tuple[list[str], str]:
    """Keep the original strictness, GUI coverage and target; pin the observed seed."""
    matches = SEED.findall(original_output)
    if not matches or len({_seed_number(seed) for seed in matches}) != 1:
        raise ValueError("a single unambiguous random seed was not captured")
    seed = matches[0]
    if "--validate-in-process" not in command or "--strictness-level" not in command or "--validate" not in command:
        raise ValueError("expected an explicit strictness and in-process validation command")
    strictness = command.index("--strictness-level")
    target = command.index("--validate")
    if strictness + 1 >= len(command) or command[strictness + 1] not in tuple(map(str, range(1, 11))):
        raise ValueError("validation strictness is missing or invalid")
    if target + 1 >= len(command) or not command[target + 1]:
        raise ValueError("validation target is missing")
    replay = list(command)
    if "--random-seed" in replay:
        index = replay.index("--random-seed")
        if replay.count("--random-seed") != 1 or index + 1 >= len(replay) or _seed_number(replay[index + 1]) != _seed_number(seed):
            raise ValueError("command seed disagrees with the captured seed")
    else:
        replay[target:target] = ["--random-seed", seed]
    return replay, seed


def _kill_session(session_id: int) -> None:
    """Stop only the newly created debugger session, including inferior process groups."""
    members = {session_id}
    try:
        entries = list(Path("/proc").iterdir())
    except OSError:
        entries = []
    for entry in entries:
        if not entry.name.isdigit():
            continue
        try:
            # comm is parenthesized and may itself contain parentheses or spaces.
            fields = (entry / "stat").read_text().rsplit(")", 1)[1].split()
            if int(fields[3]) == session_id:
                members.add(int(entry.name))
        except (OSError, ValueError, IndexError):
            continue
    for pid in sorted(members, key=lambda value: value == session_id):
        try:
            handle = os.pidfd_open(pid)
            try:
                # Recheck membership after obtaining a stable process handle.
                # A recycled PID must never redirect cleanup to another task.
                if os.getsid(pid) == session_id:
                    signal.pidfd_send_signal(handle, signal.SIGKILL)
            finally:
                os.close(handle)
        except OSError:
            pass


def _run_debugger(command, *, cwd, stdout, timeout):
    if not hasattr(os, "pidfd_open") or not hasattr(signal, "pidfd_send_signal"):
        raise OSError("safe debugger cleanup requires Linux process handles (pidfds)")
    # Fail before starting an inferior when this kernel or sandbox lacks pidfds.
    handle = os.pidfd_open(os.getpid())
    os.close(handle)
    process = subprocess.Popen(command, cwd=cwd, stdin=subprocess.DEVNULL,
                               stdout=stdout, stderr=subprocess.STDOUT, start_new_session=True)
    handle = None
    try:
        handle = os.pidfd_open(process.pid)
        waiter = select.poll()
        waiter.register(handle, select.POLLIN)
        events = waiter.poll(int(timeout * 1000))
        if not events:
            raise subprocess.TimeoutExpired(command, timeout)
        if not events[0][1] & select.POLLIN:
            raise OSError("cannot observe debugger completion through its process handle")
    finally:
        # Do not reap the session leader until cleanup: even an exited debugger
        # can leave a live/stopped inferior, and its unreaped PID pins the session
        # identity against reuse. A pidfd waits for exit without reaping it.
        _kill_session(process.pid)
        if handle is not None:
            os.close(handle)
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            pass
    if process.returncode is None:
        raise OSError("debugger did not exit after session cleanup")
    return subprocess.CompletedProcess(command, process.returncode)


def diagnose_pluginval_crash(command: list[str], original_output: str, *, cwd: Path, log_dir: Path,
                            runner=_run_debugger, system: str | None = None, which=shutil.which) -> dict:
    """Attempt one replay; return observed debugger evidence, never a validation pass."""
    result = {"kind": "gdb-replay", "status": "unavailable", "attempted": False,
              "exit_code": None, "log": "", "log_sha256": ""}
    if (system or platform.system()) != "Linux":
        return {**result, "detail": "automatic debugger replay is supported on Linux only"}
    try:
        replay, seed = replay_command(command, original_output)
    except ValueError as exc:
        return {**result, "detail": str(exc)}
    result.update(observed_seed=seed, replay_argv=replay)
    debugger = which("gdb")
    if not debugger:
        return {**result, "detail": "gdb is unavailable; original validation remains failed"}

    argv = [debugger, "--batch", "--quiet", "--nx",
            "-ex", "set pagination off", "-ex", "set confirm off",
            "-ex", "set startup-with-shell off", "-ex", "set disable-randomization off",
            "-ex", "set print frame-arguments none", "-ex", "run",
            "-ex", "thread apply all bt 64", "-ex", "info sharedlibrary", "--args", *replay]
    result.update(attempted=True, debugger_argv=argv, timeout_seconds=TIMEOUT_SECONDS)
    log_path = log_dir / "pluginval-crash-debugger.log"
    try:
        log_dir.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryFile(dir=log_dir) as stream:
            try:
                proc = runner(argv, cwd=str(cwd), stdout=stream, timeout=TIMEOUT_SECONDS)
                result.update(status="completed" if proc.returncode == 0 else "failed",
                              exit_code=proc.returncode)
            except subprocess.TimeoutExpired:
                result.update(status="timeout", detail=f"debugger replay exceeded {TIMEOUT_SECONDS} seconds")
            except OSError as exc:
                result.update(status="unavailable", detail=f"debugger could not complete: {exc}")
            stream.flush()
            length = stream.seek(0, os.SEEK_END)
            stream.seek(max(0, length - MAX_LOG_BYTES))
            output = stream.read().decode("utf-8", "replace")
        if length > MAX_LOG_BYTES:
            output = "[earlier debugger output omitted]\n" + output
        # newline="\n": keep the evidence byte-identical to the debugger output on every OS (no CRLF on Windows).
        log_path.write_text(output, encoding="utf-8", newline="\n")
        result.update(log=str(log_path), log_sha256=hashlib.sha256(log_path.read_bytes()).hexdigest(),
                      output_truncated=length > MAX_LOG_BYTES,
                      backtrace_present=bool(re.search(r"^#\d+\s", output, re.M)))
        signals = re.findall(r"received signal (SIG[A-Z0-9]+)", output)
        if signals:
            result["observed_signal"] = signals[-1]
    except OSError as exc:
        result.update(status="failed", detail=f"cannot preserve debugger evidence: {exc}")
    return result
