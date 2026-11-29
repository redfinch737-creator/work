#!/usr/bin/env python3
"""覆盖率门槛检查（TST-01①②、06-p0-clarifications Q-30）。

输入：llvm-cov export -format=lcov 的输出（只含 src/core/domain/** 与 src/core/app/**，
      coverage-exclusions.txt 的文件级排除已由 coverage.sh 传给 -ignore-filename-regex）。

规则（Q-30）：
  1. 行级排除标记 `// TS_COV_EXCL(<理由>)` 写在被排除行的行尾，或写在上一行（该行只有这条注释）；
     理由不得为空；一个标记只排除一行。
  2. 从未覆盖行中扣除带标记的行；全项目标记总数 > 30 或有空理由 → 失败；输出标记清单（文件、行号、理由）。
  3. 带标记但实际已覆盖（或不是可执行行）的，列为"多余标记"（不失败，提示删除）。
  门槛：领域层与应用层行覆盖 100%（扣除标记后）。分支覆盖只报告（TST-01：领域层 ≥ 90%、应用层 ≥ 85%，
  未达标时打印"未达分支门槛"，P0 是否判定见 docs/p0-implementation-notes.md）。

用法：coverage_gate.py <lcov.info> [--root <仓库根>] [--strict-branches]
退出码：0 达标；1 不达标；2 用法 / 输入错误。
"""
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

MARKER = re.compile(r"//\s*TS_COV_EXCL\((?P<reason>[^)]*)\)")
MAX_MARKERS = 30
LAYERS = {"domain": ("src/core/domain/", 90.0), "app": ("src/core/app/", 85.0)}


@dataclass
class FileCov:
    lines: dict[int, int] = field(default_factory=dict)  # 行号 → 执行次数
    branches_found: int = 0
    branches_hit: int = 0
    functions_found: int = 0
    functions_hit: int = 0


def parse_lcov(path: Path) -> dict[str, FileCov]:
    files: dict[str, FileCov] = {}
    cur: FileCov | None = None
    for raw in path.read_text(encoding="utf-8").splitlines():
        if raw.startswith("SF:"):
            cur = files.setdefault(raw[3:], FileCov())
        elif cur is None:
            continue
        elif raw.startswith("DA:"):
            ln, cnt = raw[3:].split(",")[:2]
            cur.lines[int(ln)] = max(cur.lines.get(int(ln), 0), int(cnt))
        elif raw.startswith("BRF:"):
            cur.branches_found += int(raw[4:])
        elif raw.startswith("BRH:"):
            cur.branches_hit += int(raw[4:])
        elif raw.startswith("FNF:"):
            cur.functions_found += int(raw[4:])
        elif raw.startswith("FNH:"):
            cur.functions_hit += int(raw[4:])
        elif raw == "end_of_record":
            cur = None
    return files


def find_markers(root: Path) -> list[tuple[str, int, int, str]]:
    """返回 (相对路径, 标记所在行, 被排除行, 理由)。"""
    out = []
    for layer_dir, _ in LAYERS.values():
        for p in sorted((root / layer_dir).rglob("*")):
            if p.suffix not in {".cpp", ".h"}:
                continue
            lines = p.read_text(encoding="utf-8").splitlines()
            for i, text in enumerate(lines, start=1):
                m = MARKER.search(text)
                if not m:
                    continue
                comment_only = text.strip().startswith("//")
                out.append((p.relative_to(root).as_posix(), i, i + 1 if comment_only else i, m.group("reason").strip()))
    return out


def pct(hit: int, total: int) -> str:
    return "100.00%" if total == 0 else f"{100.0 * hit / total:.2f}%"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("lcov", type=Path)
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent)
    ap.add_argument("--strict-branches", action="store_true", help="分支覆盖未达 TST-01 门槛也判失败")
    args = ap.parse_args()
    root = args.root.resolve()
    if not args.lcov.exists():
        print(f"找不到 {args.lcov}", file=sys.stderr)
        return 2

    files = {}
    for name, cov in parse_lcov(args.lcov).items():
        p = Path(name)
        relp = (p.resolve().relative_to(root) if p.is_absolute() else p).as_posix()
        files[relp] = cov

    markers = find_markers(root)
    excluded = {(f, target) for f, _, target, _ in markers}
    errors: list[str] = []

    print(f"== 行级排除标记（TS_COV_EXCL）：{len(markers)} 处（上限 {MAX_MARKERS}）")
    for f, at, target, reason in markers:
        print(f"  {f}:{target}  理由：{reason or '（空）'}" + (f"（标记在第 {at} 行）" if at != target else ""))
        if not reason:
            errors.append(f"{f}:{at}: TS_COV_EXCL 理由为空")
    if len(markers) > MAX_MARKERS:
        errors.append(f"TS_COV_EXCL 共 {len(markers)} 处，超过上限 {MAX_MARKERS}")

    redundant = [(f, t) for f, _, t, _ in markers if files.get(f) is None or files[f].lines.get(t, 1) > 0]
    if redundant:
        print("== 多余标记（该行已覆盖或不是可执行行，请删除）：")
        for f, t in redundant:
            print(f"  {f}:{t}")

    for layer, (prefix, branch_gate) in LAYERS.items():
        lf = lh = bf = bh = ff = fh = 0
        uncovered: list[str] = []
        for f, cov in sorted(files.items()):
            if not f.startswith(prefix):
                continue
            for ln, cnt in sorted(cov.lines.items()):
                if (f, ln) in excluded and cnt == 0:
                    continue
                lf += 1
                if cnt > 0:
                    lh += 1
                else:
                    uncovered.append(f"{f}:{ln}")
            bf += cov.branches_found
            bh += cov.branches_hit
            ff += cov.functions_found
            fh += cov.functions_hit
        print(f"== {layer}（{prefix}）：行 {lh}/{lf} = {pct(lh, lf)}（已扣除标记行）；"
              f"分支 {bh}/{bf} = {pct(bh, bf)}（门槛 {branch_gate:.0f}%）；函数 {fh}/{ff} = {pct(fh, ff)}")
        if uncovered:
            errors.append(f"{layer} 行覆盖未达 100%，未覆盖 {len(uncovered)} 行")
            for u in uncovered:
                print(f"  未覆盖：{u}")
        if bf and 100.0 * bh / bf < branch_gate:
            msg = f"{layer} 分支覆盖 {pct(bh, bf)} 未达分支门槛 {branch_gate:.0f}%"
            if args.strict_branches:
                errors.append(msg)
            else:
                print(f"  提示：{msg}（未加 --strict-branches，只报告）")

    if errors:
        print("== 覆盖率门槛：FAIL")
        for e in errors:
            print(f"  - {e}")
        return 1
    print("== 覆盖率门槛：PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
