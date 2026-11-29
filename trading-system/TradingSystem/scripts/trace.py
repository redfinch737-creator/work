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

退出码：0 = 所选阶段无缺口；1 = 有缺口或有失败测试；2 = 参数 / 输入错误；
        3 = 只在 --strict 下：无缺口、无失败，但存在跳过 / 待执行 / 待评审项，或所选阶段有状态为「未完成」的需求 / EX 场景。
--strict（07 D-13）：**阶段退出判定一律用 --strict**（或以 summary.md 为准）；平时流水线不加，行为与以前相同
（跳过 / 待执行只列出、不影响退出码）。summary.md 在 --strict 下另列"未完成的需求 / 场景"一节。

按验收点推迟的阶段写法（06 Q-29）：阶段列形如"P0（③ 在 P3a）""P0（④ 在 P1a）""P0（② 在 P2）"时，
被点名的验收点属于括号内的阶段，其余验收点属于括号前的阶段；--phase P0 时推迟的验收点不计入 P0 验收点数，也不算 P0 缺口
（多个推迟可写成"③ 在 P3a、④ 在 P1a"或"③④ 在 P3a"）。

脚本 / 人工结果并入（--results，可多次给出）：
  - .md：markdown 表格，表头须含"需求""验收点""结果"三列（可选"方式""证据""日期""备注"），例：docs/manual-results.md；
  - .tsv：制表符分隔、首行为表头（同上列名），例：scripts/static_checks.py all --results build/trace/static-checks.tsv 的输出。
  每一行作为一条"测试"记入追溯表（层级 = Script / Manual，类型 = 该行"类型"列，缺省 Script → "-"、Manual → "M"）。
  结果取值：PASS / 通过 → PASS；FAIL / 失败 → FAIL；其他（SKIP、跳过、待执行、未执行……）→ SKIP（不算通过）。

现状（P0 实现阶段）："需求版本"列取规格书标题中的版本号；§10 变更记录中逐条版本号 +1 与"需复核"标记、
"设计章节"列从 Doxygen @req 反查，仍留待 Agent5 验收前补齐（TODO 标记处）。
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
TOOL_SUITES = {"TST_02"}
DEFER_ITEM = re.compile(r"([" + CIRCLED + r"]+)\s*在\s*(P\d[ab]?)")
DEFER_PAREN = re.compile(r"[（(][^）)]*在\s*P\d[ab]?[^）)]*[）)]")  # 工具类测试（如冒烟测试），§9 第 5 条"工具类除外"


@dataclass
class Requirement:
    rid: str
    phase: str
    ac_count: int
    kind: str = "REQ"  # REQ / EX
    tests: list = field(default_factory=list)
    deferred: dict = field(default_factory=dict)  # 验收点序号 → 推迟到的阶段（06 Q-29）

    def ac_indices(self) -> list[int]:
        return list(range(1, self.ac_count + 1))

    def ac_phase(self, idx: int) -> str:
        return self.deferred.get(idx, self.base_phase)

    @property
    def base_phase(self) -> str:
        """阶段列去掉"（… 在 Pn）"推迟说明之后的部分。"""
        return DEFER_PAREN.sub("", self.phase).strip() if self.deferred else self.phase

    def acs_in_phase(self, phase: str | None) -> list[int]:
        if not phase:
            return self.ac_indices()
        return [i for i in self.ac_indices() if phase_matches(self.ac_phase(i), phase)]


@dataclass
class TestRecord:
    suite: str
    name: str
    result: str
    props: dict
    source: str = ""
    extra: str = ""  # 脚本 / 人工结果的日期、备注

    @property
    def layer(self) -> str:
        if self.suite in ("Script", "Manual"):
            return self.suite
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
            n = max((CIRCLED.index(ch) + 1 for ch in acs), default=1)
            r = Requirement(cells[0], cells[3], n)
            for m in DEFER_ITEM.finditer(cells[3]):
                for ch in m.group(1):
                    r.deferred[CIRCLED.index(ch) + 1] = m.group(2)
            reqs[cells[0]] = r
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


RESULT_MAP = {"PASS": "PASS", "通过": "PASS", "FAIL": "FAIL", "失败": "FAIL"}


def parse_results(paths: list[Path]) -> list[TestRecord]:
    """脚本 / 人工结果（.md 表格或 .tsv）→ TestRecord。"""
    records = []
    for p in paths:
        lines = p.read_text(encoding="utf-8").splitlines()
        if p.suffix == ".tsv":
            table = [ln.split("\t") for ln in lines if ln.strip()]
        else:
            table = [split_md_row(ln) for ln in lines if ln.startswith("|") and not re.match(r"^\|[\s:|-]+\|$", ln)]
        header = None
        for row in table:
            if header is None or ("需求" in row and "验收点" in row and "结果" in row):
                if "需求" in row and "验收点" in row and "结果" in row:
                    header = row
                continue
            cell = dict(zip(header, row))
            method = cell.get("方式", "Script" if p.suffix == ".tsv" else "Manual")
            layer = "Manual" if method in ("Manual", "人工") else "Script"
            props = {"req": cell.get("需求", ""), "ac": cell.get("验收点", "")}
            props["type"] = cell.get("类型") or ("M" if layer == "Manual" else "-")
            if cell.get("数据集"):
                props["dataset"] = cell["数据集"]
            result = RESULT_MAP.get(cell.get("结果", "").strip().upper(), RESULT_MAP.get(cell.get("结果", "").strip(), "SKIP"))
            evidence = cell.get("证据", "") or cell.get("检查", "")
            rec = TestRecord(layer, evidence, result, props, p.as_posix())
            rec.extra = "；".join(x for x in (cell.get("日期", ""), cell.get("备注", "")) if x)
            records.append(rec)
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
    ap.add_argument("--results", action="append", type=Path, default=[],
                    help="脚本 / 人工结果文件（.md 表格或 .tsv），可多次给出，如 docs/manual-results.md")
    ap.add_argument("--strict", action="store_true",
                    help="阶段退出判定：存在跳过 / 待执行 / 待评审项或「未完成」的需求时退出码 3（缺口 / 失败仍为 1）")
    args = ap.parse_args()

    if not args.spec.exists():
        print(f"规格书不存在：{args.spec}", file=sys.stderr)
        return 2
    version, reqs = parse_spec(args.spec)
    tests = parse_xml([p for p in args.xml if p.exists()])
    missing = [p for p in args.results if not p.exists()]
    if missing:
        print(f"结果文件不存在：{missing}", file=sys.stderr)
        return 2
    tests += parse_results(args.results)
    args.out.mkdir(parents=True, exist_ok=True)

    rows, untraced = [], []
    covered_acs: dict[str, dict[str, list[str]]] = defaultdict(lambda: defaultdict(list))
    for t in tests:
        req_list = [r.strip() for r in (t.props.get("req") or t.req_from_name).split(",") if r.strip()]
        ac_list = [a.strip() for a in t.props.get("ac", "").split(",") if a.strip()]
        ex_list = [e.strip() for e in t.props.get("ex", "").split(",") if e.strip()]
        if not req_list and t.suite.split("_", 1)[-1] not in TOOL_SUITES and t.layer not in ("Script", "Manual"):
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
            t.result, args.build_id, "；".join(x for x in (",".join(ex_list), t.extra) if x),
        ])

    header = ["需求", "需求版本", "验收点", "测试编号", "GoogleTest 名称", "层级/类型", "测试数据集", "设计章节", "源文件", "最近结果", "构建号/日期", "备注"]
    with (args.out / "trace.csv").open("w", newline="", encoding="utf-8-sig") as f:
        csv.writer(f).writerows([header, *rows])
    with (args.out / "trace.md").open("w", encoding="utf-8") as f:
        f.write("| " + " | ".join(header) + " |\n|" + "---|" * len(header) + "\n")
        for r in rows:
            f.write("| " + " | ".join(r) + " |\n")

    gaps, failures, incomplete = [], [], []
    with (args.out / "summary.md").open("w", encoding="utf-8") as f:
        f.write(f"# 追溯汇总（规格书 v{version}，阶段 {args.phase or '全部'}，{args.build_id}）\n\n")
        f.write("| 需求 / 场景 | 阶段 | 验收点数 | 已覆盖验收点 | 测试数 | 通过数 | 状态 | 推迟的验收点 |\n|---|---|---|---|---|---|---|---|\n")
        for rid, r in sorted(reqs.items()):
            if r.kind == "EX":
                if not phase_matches(r.phase, args.phase):
                    continue
                in_phase = [1]
                acs = covered_acs.get(rid, {})
                n_cov = len(acs)
            else:
                in_phase = r.acs_in_phase(args.phase)
                if not in_phase:
                    continue
                acs = covered_acs.get(rid, {})
                n_cov = len({a for a in acs if a in {f"{rid}.AC{i}" for i in in_phase}})
            n_ac = len(in_phase)
            n_pass = sum(1 for t in r.tests if t.result == "PASS")
            ok = n_cov >= n_ac and r.tests and all(t.result == "PASS" for t in r.tests)
            status = "完成" if ok else "未完成"
            if not ok:
                incomplete.append(rid)
            deferred = "、".join(f"AC{i} → {ph}" for i, ph in sorted(r.deferred.items()))
            f.write(f"| {rid} | {r.phase} | {n_ac} | {n_cov} | {len(r.tests)} | {n_pass} | {status} | {deferred} |\n")
            if n_cov < n_ac:
                missing_acs = [f"AC{i}" for i in in_phase if f"{rid}.AC{i}" not in acs] if r.kind == "REQ" else []
                gaps.append(f"{rid}：{n_ac} 个本阶段验收点中只有 {n_cov} 个有测试" + (f"（缺 {'、'.join(missing_acs)}）" if missing_acs else ""))
            failures += [f"{rid}：{t.suite}.{t.name}" for t in r.tests if t.result == "FAIL"]
        f.write("\n## 没有测试的验收点\n\n" + ("\n".join(f"- {g}" for g in gaps) or "（无）") + "\n")
        f.write("\n## 没有需求编号的测试（工具类除外）\n\n" + ("\n".join(f"- {t.suite}.{t.name}" for t in untraced) or "（无）") + "\n")
        f.write("\n## 失败的测试\n\n" + ("\n".join(f"- {x}" for x in failures) or "（无）") + "\n")
        pending = [t for t in tests if t.result == "SKIP"]
        f.write("\n## 跳过 / 待执行 / 待评审（不算通过，相关需求状态为「未完成」）\n\n" +
                ("\n".join(f"- [{t.layer}] {t.props.get('ac') or t.props.get('req') or '（无需求）'}：{t.name}" + (f"（{t.extra}）" if t.extra else "")
                           for t in pending) or "（无）") + "\n")
        if args.strict:
            f.write("\n## 未完成的需求 / 场景（--strict：阶段退出判定）\n\n" +
                    ("\n".join(f"- {rid}" for rid in incomplete) or "（无）") + "\n")

    print(f"追溯表：{args.out / 'trace.csv'}；汇总：{args.out / 'summary.md'}")
    n_pending = sum(1 for t in tests if t.result == "SKIP")
    print(f"缺口 {len(gaps)} 项，未标需求的测试 {len(untraced)} 个，失败 {len(failures)} 个，跳过 / 待执行 {n_pending} 项，"
          f"未完成的需求 / 场景 {len(incomplete)} 条")
    if gaps or untraced or failures:
        return 1
    if args.strict and (n_pending or incomplete):
        print(f"--strict：存在跳过 / 待执行 / 待评审 {n_pending} 项、未完成 {len(incomplete)} 条（{'、'.join(incomplete)}）→ 退出码 3（阶段不能退出）")
        return 3
    return 0


if __name__ == "__main__":
    sys.exit(main())
