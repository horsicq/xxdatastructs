#!/usr/bin/env python3
"""Check XXDS_PROFILE through actual scans, field hooks and shutdown."""

import os
from pathlib import Path
import re
import subprocess
import sys


def run(probe, value):
    environment = os.environ.copy()
    environment.pop("XXDS_PROFILE", None)
    if value is not None:
        environment["XXDS_PROFILE"] = value
    result = subprocess.run(
        [str(probe)], env=environment, capture_output=True, text=True, timeout=20
    )
    if result.returncode:
        raise AssertionError(f"XXDS_PROFILE={value!r} failed:\n{result.stderr}")
    markers = (
        "profile-test: scan complete\n",
        "profile-test: records complete\n",
        "profile-test: before shutdown\n",
        "profile-test: after shutdown\n",
    )
    segments = []
    remaining = result.stderr
    for marker in markers:
        before, separator, remaining = remaining.partition(marker)
        assert separator, f"XXDS_PROFILE={value!r}: missing {marker!r}:\n{result.stderr}"
        segments.append(before)
    assert not remaining, f"XXDS_PROFILE={value!r}: unexpected stderr:\n{remaining}"
    return result.stdout, segments


def main():
    probe = Path(sys.argv[1]).resolve()
    expected_output = "structures=3 header_records=5\n"
    statement_report = re.compile(r"xxds profile: ([1-9][0-9]*) statements in ([1-9][0-9]*) functions; top functions:\n")
    for value in (None, "0", "1", "2", "3"):
        output, segments = run(probe, value)
        assert output == expected_output, f"XXDS_PROFILE={value!r} changed records: {output!r}"
        scan, records, before_shutdown, shutdown = segments
        if value in (None, "0"):
            assert not any(segments), f"XXDS_PROFILE={value!r} emitted profiling output: {segments!r}"
        else:
            assert "xxds profile: qoi: File natives " in scan, f"level {value}: missing scan counters: {scan}"
            assert not records and not before_shutdown, f"level {value}: unexpected early report: {segments!r}"
            if value == "1":
                assert not statement_report.search(scan) and not shutdown, "level 1 enabled statement profiling"
            elif value == "2":
                assert statement_report.search(scan), "level 2 did not report scan statements"
                assert not shutdown, "level 2 left a report for shutdown"
            else:
                assert not statement_report.search(scan), "level 3 reported statements before field hooks"
                assert statement_report.search(shutdown), "level 3 did not report field statements at shutdown"
        print(f"XXDS_PROFILE={value if value is not None else '<unset>'}: ok")


if __name__ == "__main__":
    main()
