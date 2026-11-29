#!/usr/bin/env python3
"""追溯表生成（规格书 §9 第 4、5 条）——跨平台实现，scripts/trace.ps1 调用它。Agent5 阶段验收使用。

输入：
  - GoogleTest XML（TradingTests --gtest_output=xml:<文件>），测试中用 ts::testing::Trace() 写入 property：
    req / ac / ex / dataset / rule / type（见 tests/support/Trace.h）
  - 规格书 markdown（--spec），用于取得每条需求的阶段与验收点数量（验收标准中的 ①②③…）以及 EX 场景表

输出（--out 目录）：
  - trace.csv / trace.md：每个测试一行。列 = 需求、需求版本、验收点、测试编号、GoogleTest 名称、层级/类型、测试数据集、
    设计章节、源文件、最近结果、构建号/日期、备注（§9 第 4 条）
  - summary.md：每条需求的验收点数、已有测试数、通过数、状态；EX 场景同表；
    以及"没有测试的验收点"和"没有需求编号的测试"两个清单（§9 第 5 条：阶段退出时二者都必须为空，工具类测试除外）

退出码：0 = 所选阶段无缺口；1 = 有缺口或有失败测试；2 = 参数 / 输入错误。

骨架说明（P0）：解析与汇总已可用；"需求版本"列暂取规格书标题中的版本号（v1.2.1），§10 变更记录中逐条版本号 +1 的处理、
"设计章节"与"源文件"列的自动填充（从测试源码 / Doxygen @req 反查）留待 Agent5 验收前补齐（TODO 标记处）。
"""
from __future__ import annotations

import argparse
import csv
import datetime as dt
import re
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

CIRCLED = "①②③④⑤⑥⑦⑧⑨⑩"
REQ_ID = re.compile(r"^(ARC|ACC|CON|DAT|PF|STR|TRD|AUT|OMS|RSK|EVT|LOG|REV|UI|NFR|TST|DOC)-\d{2}[ab]?$")
EX_ID = re.compile(r"^EX-[A-Z]{2}-\d{2}$")
TOOL_SUITES = {"TST_02"}  # 工具类测试（如冒烟测试），§9 第 5 条"工具类除外"


@dataclass
class Requirement:
    rid: str
    phase: str
    ac_count: int
    kind: str = "REQ"  # REQ / EX
    tests: list = field(default_factory=list)


@dataclass
class TestRecord:
    suite: str
    name: str
    result: str
    props: dict
    source: str = ""

    @property
    def layer(self) -> str:
        return self.suite.split("_", 1)[0] if "_" in self.suite else ""

    @property
    def req_from_name(self) -> str:
        # Unit_PF_10 → PF-10；Unit_CON_05a → CON-05a
        parts = self.suite.split("_")
        return "-".join(parts[1:3]) if len(parts) >= 3 else ""

    @property
    def test_id(self) -> str:
        m = re.match(r"T(\d+)_", self.name)
        return f"T-{self.req_from_name}-{m.group(1)}" if m and self.req_from_name else ""


def split_md_row(line: str) -> list[str]:
    cells = re.split(r"(?<!\\)\|", line.strip())
    return [c.strip() for c in cells[1:-1]]


def parse_spec(path: Path) -> tuple[str, dict[str, Requirement]]:
    text = path.read_text(encoding="utf-8")
    m = re.search(r"v(\d+\.\d+(?:\.\d+)?)", text.splitlines()[0])
    version = m.group(1) if m else "?"
    reqs: dict[str, Requirement] = {}
    for line in text.splitlines():
        if not line.startswith("| "):
            continue
        cells = split_md_row(line)
        if len(cells) >= 5 and REQ_ID.match(cells[0]):
            acs = {ch for ch in cells[2] if ch in CIRCLED}
            reqs[cells[0]] = Requirement(cells[0], cells[3], max(len(acs), 1))
        elif len(cells) >= 6 and EX_ID.match(cells[0]):
            reqs[cells[0]] = Requirement(cells[0], cells[4], 1, kind="EX")
    return version, reqs


def parse_xml(paths: list[Path]) -> list[TestRecord]:
    records = []
    for p in paths:
        root = ET.parse(p).getroot()
        for case in root.iter("testcase"):
            if case.get("result") == "suppressed":
                continue
            props = {pr.get("name"): pr.get("value") for pr in case.iter("property")}
            if case.find("failure") is not None:
                result = "FAIL"
            elif case.find("skipped") is not None or case.get("status") == "notrun":
                result = "SKIP"
            else:
                result = "PASS"
            records.append(TestRecord(case.get("classname", ""), case.get("name", ""), result, props, case.get("file", "")))
    return records


def phase_matches(phase_cell: str, phase: str | None) -> bool:
    if not phase:
        return True
    return re.search(rf"(?<![A-Za-z0-9]){re.escape(phase)}(?![0-9a-z])", phase_cell) is not None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("xml", nargs="+", type=Path, help="GoogleTest XML 结果文件")
    ap.add_argument("--spec", type=Path, required=True, help="规格书 markdown（03-requirements-spec-v1.2.md）")
    ap.add_argument("--phase", default=None, help="只统计该阶段的需求与 EX 场景，如 P0")
    ap.add_argument("--out", type=Path, default=Path("build/trace"))
    ap.add_argument("--build-id", default=dt.date.today().isoformat())
    args = ap.parse_args()

    if not args.spec.exists():
        print(f"规格书不存在：{args.spec}", file=sys.stderr)
        return 2
    version, reqs = parse_spec(args.spec)
    tests = parse_xml([p for p in args.xml if p.exists()])
    args.out.mkdir(parents=True, exist_ok=True)

    rows, untraced = [], []
    covered_acs: dict[str, dict[str, list[str]]] = defaultdict(lambda: defaultdict(list))
    for t in tests:
        req_list = [r.strip() for r in (t.props.get("req") or t.req_from_name).split(",") if r.strip()]
        ac_list = [a.strip() for a in t.props.get("ac", "").split(",") if a.strip()]
        ex_list = [e.strip() for e in t.props.get("ex", "").split(",") if e.strip()]
        if not req_list and t.suite.split("_", 1)[-1] not in TOOL_SUITES:
            untraced.append(t)
        for r in req_list:
            if r in reqs:
                reqs[r].tests.append(t)
            for a in ac_list or [f"{r}.AC?"]:
                if a.startswith(r + "."):
                    covered_acs[r][a].append(t.result)
        for e in ex_list:
            if e in reqs:
                reqs[e].tests.append(t)
                covered_acs[e][e].append(t.result)
        rows.append([
            ",".join(req_list), version, ",".join(ac_list), t.test_id, f"{t.suite}.{t.name}",
            f"{t.layer}/{t.props.get('type', '')}", t.props.get("dataset", ""),
            t.props.get("rule", ""),  # TODO(Agent5)：设计章节可从 Doxygen @req 反查
            t.source,                  # TODO(Agent5)：GoogleTest XML 的 file 属性（1.15 已提供）
            t.result, args.build_id, ",".join(ex_list),
        ])

    header = ["需求", "需求版本", "验收点", "测试编号", "GoogleTest 名称", "层级/类型", "测试数据集", "设计章节", "源文件", "最近结果", "构建号/日期", "备注"]
    with (args.out / "trace.csv").open("w", newline="", encoding="utf-8-sig") as f:
        csv.writer(f).writerows([header, *rows])
    with (args.out / "trace.md").open("w", encoding="utf-8") as f:
        f.write("| " + " | ".join(header) + " |\n|" + "---|" * len(header) + "\n")
        for r in rows:
            f.write("| " + " | ".join(r) + " |\n")

    gaps, failures = [], []
    with (args.out / "summary.md").open("w", encoding="utf-8") as f:
        f.write(f"# 追溯汇总（规格书 v{version}，阶段 {args.phase or '全部'}，{args.build_id}）\n\n")
        f.write("| 需求 / 场景 | 阶段 | 验收点数 | 已覆盖验收点 | 测试数 | 通过数 | 状态 |\n|---|---|---|---|---|---|---|\n")
        for rid, r in sorted(reqs.items()):
            if not phase_matches(r.phase, args.phase):
                continue
            acs = covered_acs.get(rid, {})
            n_cov = len([a for a in acs if not a.endswith(".AC?")]) if r.kind == "REQ" else len(acs)
            n_pass = sum(1 for t in r.tests if t.result == "PASS")
            ok = n_cov >= r.ac_count and r.tests and all(t.result == "PASS" for t in r.tests)
            status = "完成" if ok else "未完成"
            f.write(f"| {rid} | {r.phase} | {r.ac_count} | {n_cov} | {len(r.tests)} | {n_pass} | {status} |\n")
            if n_cov < r.ac_count:
                gaps.append(f"{rid}：{r.ac_count} 个验收点中只有 {n_cov} 个有测试")
            failures += [f"{rid}：{t.suite}.{t.name}" for t in r.tests if t.result == "FAIL"]
        f.write("\n## 没有测试的验收点\n\n" + ("\n".join(f"- {g}" for g in gaps) or "（无）") + "\n")
        f.write("\n## 没有需求编号的测试（工具类除外）\n\n" + ("\n".join(f"- {t.suite}.{t.name}" for t in untraced) or "（无）") + "\n")
        f.write("\n## 失败的测试\n\n" + ("\n".join(f"- {x}" for x in failures) or "（无）") + "\n")

    print(f"追溯表：{args.out / 'trace.csv'}；汇总：{args.out / 'summary.md'}")
    print(f"缺口 {len(gaps)} 项，未标需求的测试 {len(untraced)} 个，失败 {len(failures)} 个")
    return 1 if (gaps or untraced or failures) else 0


if __name__ == "__main__":
    sys.exit(main())
