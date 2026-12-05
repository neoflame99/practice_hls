"""Merge RTL coverage and summarize the CTest/UVM regression."""

import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET


COVERAGE_TYPES = ("line", "branch", "expr", "toggle")
HANDSHAKES = [(port, str(valid), str(ready))
              for port in ("write", "read") for valid in range(2) for ready in range(2)]


def rtl_counts(merged_file):
    counts = Counter()
    hit_counts = Counter()
    for line in merged_file.read_text().splitlines():
        if not line.startswith("C '"):
            continue
        point, hits = line.rsplit("' ", 1)
        fields = dict(field.split("\x02", 1) for field in point.split("\x01")[1:])
        kind = fields["t"]
        if kind in COVERAGE_TYPES:
            source = Path(fields["f"]).name
            for key in ((source, kind), ("Total", kind)):
                counts[key] += 1
                hit_counts[key] += int(hits) > 0
    if not counts:
        raise ValueError(f"No RTL coverage points found in {merged_file}")
    return counts, hit_counts


def functional_counts(report_dir, tests):
    by_test = {}
    for test in tests:
        with (report_dir / test / "functional.csv").open(newline="") as source:
            counts = {(row["port"], row["valid"], row["ready"]): int(row["hits"])
                      for row in csv.DictReader(source)}
        if counts.keys() != set(HANDSHAKES):
            raise ValueError(f"Unexpected functional bins for {test}")
        by_test[test] = counts
    return by_test


def coverage_cell(hits, total):
    return f"{hits}/{total} ({100 * hits / total:.1f}%)" if total else "—"


def uvm_rows(report_dir, tests, functional):
    cases = {case.attrib["name"]: case for case in
             ET.parse(report_dir / "ctest.xml").iter("testcase")}
    for test in tests:
        case = cases[test]
        log = case.findtext("system-out", "")
        severity = {name: int(count) for name, count in
                    re.findall(r"^UVM_(WARNING|ERROR|FATAL)\s*:\s*(\d+)\s*$", log, re.M)}
        checked = re.search(
            r"\[FIFO_COUNT\] Expected \d+ transfers each way, observed "
            r"(\d+) inputs, (\d+) outputs and 0 pending words", log)
        if case.get("status") != "run" or set(severity) != {"WARNING", "ERROR", "FATAL"}:
            raise ValueError(f"Missing completed UVM summary for {test}")
        if case.find("failure") is not None or severity["ERROR"] or severity["FATAL"]:
            raise ValueError(f"UVM failure reported for {test}")
        writes, reads = (functional[test][port, "1", "1"] for port in ("write", "read"))
        if not checked or (writes, reads) != tuple(map(int, checked.groups())):
            raise ValueError(f"RTL handshake totals disagree with the UVM scoreboard for {test}")
        yield (f"| {test} | PASS | {writes} | {reads} | "
               f"{severity['WARNING']} | {severity['ERROR']} | {severity['FATAL']} |")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("coverage_tool")
    parser.add_argument("report_dir", type=Path)
    parser.add_argument("tests", nargs="+")
    args = parser.parse_args()
    report_dir = args.report_dir
    data_files = [report_dir / test / "coverage.dat" for test in args.tests]
    merged_file = report_dir / "merged.dat"
    subprocess.run([args.coverage_tool, "--write", merged_file, *data_files], check=True)
    subprocess.run([args.coverage_tool, "--annotate", report_dir / "annotated",
                    "--annotate-all", "--annotate-points", "--annotate-min", "1", merged_file],
                   check=True)
    subprocess.run([args.coverage_tool, "--write-info", report_dir / "merged.info", merged_file],
                   check=True)

    functional = functional_counts(report_dir, args.tests)
    counts, hits = rtl_counts(merged_file)
    files = sorted({file for file, _ in counts if file != "Total"})
    lines = [
        "# AsyncFifo RTL verification",
        "",
        "## UVM-SystemC regression",
        "",
        "| CTest case | Result | RTL writes | RTL reads | UVM warnings | UVM errors | UVM fatals |",
        "| --- | --- | ---: | ---: | ---: | ---: | ---: |",
        *uvm_rows(report_dir, args.tests, functional),
        "",
        "Every row compares rising-edge RTL handshakes against the UVM scoreboard totals.",
        "",
        "## Verilator code coverage",
        "",
        "A point is covered when it executes at least once across the suite.",
        "Toggle counts distinguish each bit's 0→1 and 1→0 directions.",
        "The verification wrapper is excluded. A dash means Verilator emitted no points of that type.",
        "",
        "| Source | Line | Branch | Expression | Toggle |",
        "| --- | ---: | ---: | ---: | ---: |",
    ]
    for source in [*files, "Total"]:
        cells = [coverage_cell(hits[source, kind], counts[source, kind])
                 for kind in COVERAGE_TYPES]
        lines.append(f"| {source} | " + " | ".join(cells) + " |")

    columns = [test.removeprefix("asyncfifo_") for test in args.tests]
    lines += [
        "",
        "## Functional handshake coverage",
        "",
        "Sampled on each port's rising clock edge while that port is out of reset.",
        "",
        "| Port | VALID | READY | " + " | ".join(columns) + " | Total |",
        "| --- | ---: | ---: | " + " | ".join(["---:"] * (len(columns) + 1)) + " |",
    ]
    hit_bins = 0
    for key in HANDSHAKES:
        observed = [functional[test][key] for test in args.tests]
        total = sum(observed)
        hit_bins += total > 0
        lines.append("| " + " | ".join(str(value) for value in (*key, *observed, total)) + " |")
    lines += [
        "",
        f"Covered handshake bins **{coverage_cell(hit_bins, len(HANDSHAKES))}**.",
        "",
        "This suite tests digital RTL behavior with startup reset, varied clocks, and seeded traffic.",
        "Mid-stream reset, CDC sign-off, and timing sign-off are outside this run.",
        "",
        "See [annotated RTL](annotated/), [LCOV data](merged.info), and [CTest logs](ctest.xml).",
        "",
    ]
    report_file = report_dir / "REPORT.md"
    report_file.write_text("\n".join(lines), encoding="utf-8")
    print(f"Coverage report: {report_file}")


if __name__ == "__main__":
    main()
