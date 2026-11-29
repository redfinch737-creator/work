#!/usr/bin/env python3
"""静态检查（跨平台，Linux / Windows 通用）。

子命令（可同时给多个；`all` = 全部）：
  includes        ARC-01.AC2：TradingCore 不 include Windows / Qt / TWS / SQLite / nlohmann_json（06 Q-24）头文件；
                  TradingApp 只 include TradingCore 的 app/ 头文件与 TradingInfra 的工厂头文件（src/app 为空时跳过）；
                  ARC-01.AC3：TradingApp 源码中不出现定点金额类型的算术运算（启发式，src/app 为空时跳过）
  keywords        ACC-03.AC2：源码中 password / pwd / passwd / secret 只出现在排除清单 scripts/acc03-allowlist.txt 内
  no-sleep        NFR-08.AC1：单元与集成测试、TradingCore 中调用真实睡眠 / 真实时钟的次数 = 0
  forbidden-calls RSK-09 / RT-15：任何源码不得调用 reqGlobalCancel；不得使用 std::execution 并行策略（NFR-04 禁用并行归约）；
                  最小连接程序目录 src/infra/tools/ib_connect_smoke（07 §4.1 第 3 条，CON-08 只读）不得出现任何下单 / 撤单 /
                  行权类 TWS 调用（placeOrder、cancelOrder、reqGlobalCancel、exerciseOptions、reqAutoOpenOrders 等）
                  且不得 include TWS 的 Order.h / OrderState.h；该目录不存在也算失败（L6）
  licenses        NFR-07.AC1：输出依赖与许可清单（dependencies.json），检查 Qt 模块名单中无 GPL 模块
  accounts        TST-07：testdata 中的账户号只能是占位值（DU/U 后接 0000 开头的数字）
  stubs           P0 实现完成后：任何源文件不得再包含 domain/common/Stub.h 或使用 TS_NOT_IMPLEMENTED（失败）；
                  返回 ErrorCode::NotImplemented 的只允许是明确推迟到后续阶段的接口（scripts 中的白名单，须写明阶段）
  calendar-copy   06 IR-07：内置日历 src/core/domain/calendar/data/nyse-calendar.csv 必须与 testdata/TD-CAL-01/
                  nyse-calendar.builtin.vN.csv（最新 N）逐字节相同；内置日历尚未交付时报告"未交付、跳过"（不失败）

选项：
  --results <文件.tsv>  把每个检查的结果按"需求 / 验收点 / 结果"写成 TSV，供 scripts/trace.py --results 并入追溯表
                        （映射见 TRACE_MAP；整项或部分跳过的检查记为 SKIP，不算通过）

退出码：0 = 全部通过；1 = 有检查失败；2 = 参数错误。
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_EXT = {".h", ".hpp", ".cpp", ".cc", ".cxx", ".ipp"}


def iter_sources(*dirs: Path):
    for d in dirs:
        if not d.exists():
            continue
        for p in sorted(d.rglob("*")):
            if p.is_file() and p.suffix in SRC_EXT:
                yield p


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def rel(p: Path) -> str:
    return p.relative_to(ROOT).as_posix()


# ----------------------------------------------------------------------------- includes
FORBIDDEN_CORE_INCLUDE = re.compile(
    r'#\s*include\s*[<"]\s*('
    r"windows\.h|winsock2?\.h|ws2tcpip\.h|dpapi\.h|wincrypt\.h|"  # Windows
    r"Q[A-Z]\w*|Qt\w*/[^>\"]*|"  # Qt
    r"EClient\w*\.h|EWrapper\w*\.h|EReader\w*\.h|Contract\.h|Order\.h|Execution\.h|twsapi/[^>\"]*|"  # TWS API
    r"sqlite3\.h|"  # SQLite
    r"nlohmann/[^>\"]*"  # nlohmann/json：只能被 TradingTests 使用（06 Q-24）
    r')\s*[>"]'
)
APP_ALLOWED_INCLUDE = re.compile(r'#\s*include\s*"(app/|infra/factory/)')
FIXED_ARITH = re.compile(r"\b(Money|Price|Quantity|Ratio)\b[^;\n]*[+\-*/]=?|\b(MulPriceQty|MulMoneyRatio|RatioOf|DivMoneyBy\w+)\s*\(")


# 检查被整项或部分跳过时记在这里（检查名 → 说明），--results 输出中记为 SKIP
SKIPPED: dict[str, str] = {}


def check_includes() -> list[str]:
    errors = []
    for p in iter_sources(ROOT / "src/core"):
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if FORBIDDEN_CORE_INCLUDE.search(line):
                errors.append(f"{rel(p)}:{n}: TradingCore 不得包含外部平台头文件（ARC-01.AC2）：{line.strip()}")
    app_sources = list(iter_sources(ROOT / "src/app"))
    if not app_sources:
        print("[includes] src/app 中没有源码（本环境不构建 TradingApp），ARC-01.AC2 第二部分与 AC3 跳过")
        SKIPPED["includes"] = "src/app 为空：只检查了 TradingCore 部分，TradingApp 部分（AC2 第二部分、AC3）跳过"
    for p in app_sources:
        text = strip_comments(p.read_text(encoding="utf-8"))
        for n, line in enumerate(text.splitlines(), 1):
            m = re.match(r'\s*#\s*include\s*"([^"]+)"', line)
            if m and (m.group(1).startswith("domain/") or m.group(1).startswith("infra/")) and not APP_ALLOWED_INCLUDE.match(line.strip()):
                errors.append(f"{rel(p)}:{n}: TradingApp 只能 include app/ 与 infra/factory/ 头文件（ARC-01.AC2）")
            if FIXED_ARITH.search(line):
                errors.append(f"{rel(p)}:{n}: TradingApp 中疑似定点金额算术（ARC-01.AC3），请移到 TradingCore：{line.strip()}")
    return errors


# ----------------------------------------------------------------------------- keywords
SECRET_WORDS = re.compile(r"password|passwd|pwd|secret", re.I)


def load_allowlist() -> list[tuple[re.Pattern, str]]:
    path = ROOT / "scripts/acc03-allowlist.txt"
    items = []
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            pattern, _, reason = line.partition("#")
            if not reason.strip():
                raise SystemExit(f"acc03-allowlist.txt: 每条排除必须写理由：{line}")
            items.append((re.compile(pattern.strip()), reason.strip()))
    return items


def check_keywords() -> list[str]:
    allow = load_allowlist()
    errors = []
    for p in iter_sources(ROOT / "src", ROOT / "tests"):
        for n, line in enumerate(p.read_text(encoding="utf-8").splitlines(), 1):
            if SECRET_WORDS.search(line):
                key = f"{rel(p)}:{n}:{line.strip()}"
                if not any(pat.search(key) for pat, _ in allow):
                    errors.append(f"{rel(p)}:{n}: 出现 password/pwd/passwd/secret 且不在排除清单中（ACC-03.AC2）：{line.strip()}")
    return errors


# ----------------------------------------------------------------------------- no-sleep
REAL_TIME = re.compile(
    r"\bsleep_for\b|\bsleep_until\b|\bSleep\s*\(|\busleep\s*\(|\bnanosleep\s*\(|"
    r"\bsystem_clock::now\b|\bsteady_clock::now\b|\bhigh_resolution_clock::now\b|\btime\s*\(\s*(nullptr|NULL|0)\s*\)"
)


def check_no_sleep() -> list[str]:
    errors = []
    for p in iter_sources(ROOT / "src/core", ROOT / "tests/unit", ROOT / "tests/int", ROOT / "tests/fakes", ROOT / "tests/support"):
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if REAL_TIME.search(line):
                errors.append(f"{rel(p)}:{n}: 真实睡眠 / 真实时钟调用（NFR-08.AC1，应使用 IClock / FakeClock）：{line.strip()}")
    return errors


# ----------------------------------------------------------------------------- forbidden-calls
FORBIDDEN_CALLS = re.compile(r"\breqGlobalCancel\b|\bstd::execution::(par|par_unseq|unseq)\b|#\s*pragma\s+omp")


# 最小连接程序（07 §4.1 第 3 条）：只读，不得出现任何会改变券商侧订单 / 持仓的 TWS 调用
IB_SMOKE_DIR = ROOT / "src/infra/tools/ib_connect_smoke"
IB_SMOKE_FORBIDDEN = re.compile(
    r"\b(placeOrder|cancelOrder|reqGlobalCancel|exerciseOptions|reqAutoOpenOrders|reqOpenOrders|reqAllOpenOrders|"
    r"reqCompletedOrders|reqExecutions|reqMktData|reqHistoricalData|reqIds)\b"
    r'|#\s*include\s*[<"]\s*(Order|OrderState|OrderCancel)\.h\s*[>"]'
)


def check_forbidden_calls() -> list[str]:
    errors = []
    for p in iter_sources(ROOT / "src", ROOT / "tests"):
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if FORBIDDEN_CALLS.search(line):
                errors.append(f"{rel(p)}:{n}: 禁止的调用（RSK-09 reqGlobalCancel / NFR-04 并行归约）：{line.strip()}")
    smoke_files = list(iter_sources(IB_SMOKE_DIR))
    if not smoke_files:
        errors.append(f"{rel(IB_SMOKE_DIR)} 不存在或没有源码（07 §4.1：最小连接程序须交付，并纳入本检查）")
    for p in smoke_files:
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if IB_SMOKE_FORBIDDEN.search(line):
                errors.append(f"{rel(p)}:{n}: 最小连接程序只读（07 §4.1 第 3 条、CON-08），不得出现：{line.strip()}")
    print(f"[forbidden-calls] 最小连接程序目录 {rel(IB_SMOKE_DIR)}：扫描 {len(smoke_files)} 个文件（只读检查）")
    return errors


# ----------------------------------------------------------------------------- licenses
def check_licenses() -> list[str]:
    errors = []
    data = json.loads((ROOT / "dependencies.json").read_text(encoding="utf-8"))
    print(f"{'依赖':<22}{'版本':<16}{'许可':<28}{'用于':<20}状态")
    for dep in data["dependencies"]:
        print(f"{dep['name']:<22}{dep['version']:<16}{dep['license']:<28}{dep['usedBy']:<20}{dep.get('status', '')}")
        for field in ("name", "version", "license", "usedBy"):
            if not dep.get(field):
                errors.append(f"dependencies.json: {dep.get('name', '?')} 缺少字段 {field}（NFR-07：新增依赖须先登记许可）")
    gpl = {m.lower() for m in data["qt"]["forbiddenGplModules"]}
    for m in data["qt"]["allowedModules"]:
        if m.lower() in gpl:
            errors.append(f"dependencies.json: Qt 模块 {m} 是 GPL 模块，禁止使用（NFR-07）")
    print(f"Qt 允许模块：{', '.join(data['qt']['allowedModules'])}；禁止：{', '.join(data['qt']['forbiddenGplModules'])}")
    return errors


# ----------------------------------------------------------------------------- accounts
ACCOUNT_LIKE = re.compile(r"\b(DU|DF|U)(\d{5,9})\b")


def check_accounts() -> list[str]:
    errors = []
    for p in sorted((ROOT / "testdata").rglob("*")):
        if not p.is_file() or "real" in p.parts:
            continue
        try:
            text = p.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            continue
        for n, line in enumerate(text.splitlines(), 1):
            for m in ACCOUNT_LIKE.finditer(line):
                if not m.group(2).startswith("0000"):
                    errors.append(f"{rel(p)}:{n}: 疑似真实账户号 {m.group(0)}（TST-07：须替换为 DU0000000 之类占位值）")
    return errors


# ----------------------------------------------------------------------------- stubs
# 明确推迟到后续阶段、仍返回 NotImplemented 的接口（文件 → 阶段）。新增条目须写明阶段并经评审。
DEFERRED_NOT_IMPLEMENTED = {
    "src/core/domain/marketdata/MarketDataLineAllocator.cpp": "DAT-12 / P1b（06 Q-25）",
}


def check_stubs() -> list[str]:
    errors = []
    if (ROOT / "src/core/domain/common/Stub.h").exists():
        errors.append("src/core/domain/common/Stub.h 仍存在（P0 骨架专用，实现阶段应删除）")
    for p in iter_sources(ROOT / "src", ROOT / "tests"):
        text = strip_comments(p.read_text(encoding="utf-8"))
        if '"domain/common/Stub.h"' in text or "TS_NOT_IMPLEMENTED" in text:
            errors.append(f"{rel(p)}: 仍使用 Stub.h / TS_NOT_IMPLEMENTED")
        in_src = rel(p).startswith("src/")
        if in_src and "NotImplementedError(" in text and rel(p) not in DEFERRED_NOT_IMPLEMENTED and not rel(p).endswith("Result.h"):
            errors.append(f"{rel(p)}: 返回 NotImplemented，但不在推迟清单 DEFERRED_NOT_IMPLEMENTED 中")
    for f, phase in DEFERRED_NOT_IMPLEMENTED.items():
        print(f"[stubs] 推迟到后续阶段、保留 NotImplemented：{f}（{phase}）")
    return errors


# ----------------------------------------------------------------------------- calendar-copy
BUILTIN_CALENDAR = ROOT / "src/core/domain/calendar/data/nyse-calendar.csv"
CALENDAR_COPY = re.compile(r"^nyse-calendar\.builtin\.v(\d+)\.csv$")


def check_calendar_copy() -> list[str]:
    copies = sorted(
        ((int(m.group(1)), p) for p in (ROOT / "testdata/TD-CAL-01").glob("nyse-calendar.builtin.v*.csv") if (m := CALENDAR_COPY.match(p.name))),
        key=lambda x: x[0],
    )
    if not BUILTIN_CALENDAR.exists():
        print("[calendar-copy] 内置日历 src/core/domain/calendar/data/nyse-calendar.csv 尚未交付（IR-07），检查跳过")
        SKIPPED["calendar-copy"] = "内置日历未交付、跳过（06 IR-07）"
        if copies:
            return [f"testdata 中已有 {copies[-1][1].name}，但内置日历不存在：两者必须同时交付（IR-07）"]
        return []
    if not copies:
        return ["内置日历已交付，但 testdata/TD-CAL-01 中没有 nyse-calendar.builtin.vN.csv 副本（IR-07）"]
    version, latest = copies[-1]
    if latest.read_bytes() != BUILTIN_CALENDAR.read_bytes():
        return [f"{rel(latest)} 与 {rel(BUILTIN_CALENDAR)} 不是逐字节相同（IR-07：内置日历每次更新须新增 v{version + 1} 副本）"]
    print(f"[calendar-copy] {rel(BUILTIN_CALENDAR)} == {rel(latest)}（v{version}）")
    return []


CHECKS = {
    "includes": check_includes,
    "keywords": check_keywords,
    "no-sleep": check_no_sleep,
    "forbidden-calls": check_forbidden_calls,
    "licenses": check_licenses,
    "accounts": check_accounts,
    "stubs": check_stubs,
    "calendar-copy": check_calendar_copy,
}


# 检查 → 追溯（需求, 验收点列表）。只列有验收点对应关系的检查；其余检查只出现在控制台输出中。
TRACE_MAP = {
    "includes": ("ARC-01", ["ARC-01.AC2", "ARC-01.AC3"]),
    "keywords": ("ACC-03", ["ACC-03.AC2"]),
    "no-sleep": ("NFR-08", ["NFR-08.AC1"]),
    "forbidden-calls": ("RSK-09,NFR-04", []),
    "licenses": ("NFR-07", ["NFR-07.AC1"]),
    "accounts": ("TST-07", ["TST-07.AC1"]),
    "calendar-copy": ("ARC-03", []),
}


def main(argv: list[str]) -> int:
    results_path = None
    if "--results" in argv:
        i = argv.index("--results")
        if i + 1 >= len(argv):
            print("--results 需要文件路径", file=sys.stderr)
            return 2
        results_path = Path(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    names = argv or ["all"]
    if "all" in names:
        names = list(CHECKS)
    unknown = [n for n in names if n not in CHECKS]
    if unknown:
        print(f"未知子命令：{unknown}；可用：{list(CHECKS)} 或 all", file=sys.stderr)
        return 2
    failed = False
    rows = []
    for name in names:
        errors = CHECKS[name]()
        status = "PASS" if not errors else f"FAIL（{len(errors)} 处）"
        print(f"[{name}] {status}")
        for e in errors:
            print(f"  {e}")
        failed = failed or bool(errors)
        if name in TRACE_MAP:
            req, acs = TRACE_MAP[name]
            result = "FAIL" if errors else ("SKIP" if name in SKIPPED else "PASS")
            note = SKIPPED.get(name, "") if not errors else f"{len(errors)} 处问题"
            # includes 在 src/app 为空时：TradingCore 部分已通过，但 AC2 第二部分与 AC3 未检查 → 两个验收点都记 SKIP（不算通过）
            if name == "calendar-copy" and result == "SKIP":
                req = ""  # 未交付：不计入 ARC-03 的通过 / 未通过
            for ac in acs or [""]:
                rows.append([req if not ac else ac.split(".")[0], ac, "Script", f"static_checks.py {name}", result, note])
    if results_path is not None:
        import datetime
        results_path.parent.mkdir(parents=True, exist_ok=True)
        today = datetime.date.today().isoformat()
        with results_path.open("w", encoding="utf-8") as f:
            f.write("需求\t验收点\t方式\t证据\t结果\t日期\t备注\n")
            for r in rows:
                f.write("\t".join([r[0], r[1], r[2], r[3], r[4], today, r[5]]) + "\n")
        print(f"结果已写入 {results_path}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
