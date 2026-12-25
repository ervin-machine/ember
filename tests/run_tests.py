#!/usr/bin/env python3
"""Ember test runner.

Runs every .ember file under the given test directories and checks the
interpreter's output against expectations written as comments in the file:

    print 1 + 2;          // expect: 3
    print nope;           // expect runtime error: Undefined variable 'nope'.
    var a = ;             // [line 3] Error at ';': Expect expression.
    var b = ;             // Error at ';': Expect expression.   (line inferred)

Rules
  * `// expect: X`       stdout must contain exactly these lines, in order.
  * `// expect runtime error: MSG`
                         first stderr line must be MSG, exit code must be 70.
                         The runner also expects a "[line N]" trace line
                         pointing at the line holding the comment.
  * `// Error ...` / `// [line N] Error ...`
                         each becomes an expected stderr line
                         "[line N] Error ..."; exit code must be 65.
  * `// skip`            anywhere in the file skips it (for unfinished features).

Usage
  run_tests.py <ember-binary> [paths...]   paths: dirs or .ember files
  options: -v (show passing tests), -k SUBSTR (only tests whose path matches)
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

EXIT_COMPILE_ERROR = 65
EXIT_RUNTIME_ERROR = 70
TIMEOUT_SECONDS = 10

EXPECT_RE = re.compile(r"// expect: ?(.*)")
RUNTIME_ERROR_RE = re.compile(r"// expect runtime error: (.+)")
ERROR_RE = re.compile(r"// (Error.*)")
LINE_ERROR_RE = re.compile(r"// \[line (\d+)\] (Error.*)")
SKIP_RE = re.compile(r"// skip\b")
STACK_TRACE_RE = re.compile(r"\[line (\d+)\]")

USE_COLOR = sys.stdout.isatty()


def color(text: str, code: str) -> str:
    return f"\033[{code}m{text}\033[0m" if USE_COLOR else text


def green(t: str) -> str: return color(t, "32")
def red(t: str) -> str: return color(t, "31")
def yellow(t: str) -> str: return color(t, "33")
def gray(t: str) -> str: return color(t, "90")


@dataclass
class Expectations:
    output: list[tuple[str, int]] = field(default_factory=list)  # (text, line)
    compile_errors: set[str] = field(default_factory=set)
    runtime_error: str | None = None
    runtime_error_line: int = 0
    exit_code: int = 0
    skip: bool = False


def parse(path: Path) -> Expectations:
    exp = Expectations()
    text = path.read_text(encoding="utf-8")
    for line_num, line in enumerate(text.splitlines(), start=1):
        if SKIP_RE.search(line):
            exp.skip = True
        if m := EXPECT_RE.search(line):
            exp.output.append((m.group(1), line_num))
        elif m := RUNTIME_ERROR_RE.search(line):
            exp.runtime_error = m.group(1)
            exp.runtime_error_line = line_num
            exp.exit_code = EXIT_RUNTIME_ERROR
        elif m := LINE_ERROR_RE.search(line):
            exp.compile_errors.add(f"[line {m.group(1)}] {m.group(2)}")
            exp.exit_code = EXIT_COMPILE_ERROR
        elif m := ERROR_RE.search(line):
            exp.compile_errors.add(f"[line {line_num}] {m.group(1)}")
            exp.exit_code = EXIT_COMPILE_ERROR

    if exp.runtime_error and exp.compile_errors:
        raise ValueError(f"{path}: cannot expect both compile and runtime errors")
    return exp


def check(path: Path, exp: Expectations, binary: str) -> list[str]:
    """Run one test. Returns a list of failure messages (empty = pass)."""
    try:
        proc = subprocess.run(
            [binary, str(path)],
            capture_output=True,
            text=True,
            timeout=TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        return [f"timed out after {TIMEOUT_SECONDS}s (infinite loop?)"]

    failures: list[str] = []
    out_lines = proc.stdout.splitlines()
    err_lines = proc.stderr.splitlines()

    # Sanitizer reports go to stderr; surface them loudly whatever the test.
    # Both ASan and UBSan end their reports with "SUMMARY: ...Sanitizer: ...".
    if any("Sanitizer" in l for l in err_lines):
        failures.append("sanitizer report:\n      " + "\n      ".join(err_lines[:20]))
        return failures

    # --- stderr ---
    if exp.runtime_error is not None:
        if not err_lines:
            failures.append(f"expected runtime error '{exp.runtime_error}', got none")
        elif err_lines[0] != exp.runtime_error:
            failures.append(
                f"expected runtime error '{exp.runtime_error}', got '{err_lines[0]}'")
        else:
            traces = [STACK_TRACE_RE.search(l) for l in err_lines[1:]]
            traces = [m for m in traces if m]
            if not traces:
                failures.append("expected a '[line N]' stack trace after the error")
            elif int(traces[0].group(1)) != exp.runtime_error_line:
                failures.append(
                    f"expected runtime error on line {exp.runtime_error_line}, "
                    f"trace says line {traces[0].group(1)}")
    else:
        seen = set()
        for line in err_lines:
            if line in exp.compile_errors:
                seen.add(line)
            elif line.strip():
                failures.append(f"unexpected stderr: {line}")
        for missing in sorted(exp.compile_errors - seen):
            failures.append(f"missing expected error: {missing}")

    # --- exit code ---
    if proc.returncode != exp.exit_code:
        failures.append(f"expected exit code {exp.exit_code}, got {proc.returncode}")

    # --- stdout ---
    for i, (expected, line_num) in enumerate(exp.output):
        if i >= len(out_lines):
            failures.append(f"missing output '{expected}' (line {line_num})")
        elif out_lines[i] != expected:
            failures.append(
                f"expected '{expected}' on line {line_num}, got '{out_lines[i]}'")
    for extra in out_lines[len(exp.output):]:
        failures.append(f"unexpected output: '{extra}'")

    return failures


def collect(paths: list[Path]) -> list[Path]:
    files: list[Path] = []
    for p in paths:
        if p.is_dir():
            files.extend(sorted(p.rglob("*.ember")))
        elif p.suffix == ".ember":
            files.append(p)
        else:
            print(yellow(f"ignoring {p}: not a directory or .ember file"))
    return files


def main() -> int:
    ap = argparse.ArgumentParser(description="Run Ember tests.")
    ap.add_argument("binary", help="path to the ember executable")
    ap.add_argument("paths", nargs="*", type=Path,
                    help="test dirs or files (default: the tests/ dir)")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("-k", dest="filter", default="",
                    help="only run tests whose path contains this text")
    args = ap.parse_args()

    if not Path(args.binary).exists():
        print(red(f"ember binary not found: {args.binary}"))
        return 2

    paths = args.paths or [Path(__file__).resolve().parent]
    tests = [t for t in collect(paths) if args.filter in str(t)]

    passed = failed = skipped = 0
    for test in tests:
        try:
            exp = parse(test)
        except ValueError as e:
            print(red(f"BAD TEST  {e}"))
            failed += 1
            continue
        if exp.skip:
            skipped += 1
            if args.verbose:
                print(yellow(f"SKIP  {test}"))
            continue

        failures = check(test, exp, args.binary)
        if failures:
            failed += 1
            print(red(f"FAIL  {test}"))
            for f in failures:
                print(f"      {f}")
        else:
            passed += 1
            if args.verbose:
                print(green(f"PASS  {test}"))

    summary = f"{passed} passed, {failed} failed, {skipped} skipped"
    print(gray("-" * len(summary)))
    print(red(summary) if failed else green(summary))
    if not tests:
        print(yellow("no .ember tests found"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
