#!/usr/bin/env python3
"""静态检查（跨平台，Linux / Windows 通用）。

子命令（可同时给多个；`all` = 全部）：
  includes        ARC-01.AC2：TradingCore 不 include Windows / Qt / TWS / SQLite 头文件；
                  TradingApp 只 include TradingCore 的 app/ 头文件与 TradingInfra 的工厂头文件（src/app 为空时跳过）；
                  ARC-01.AC3：TradingApp 源码中不出现定点金额类型的算术运算（启发式，src/app 为空时跳过）
  keywords        ACC-03.AC2：源码中 password / pwd / passwd / secret 只出现在排除清单 scripts/acc03-allowlist.txt 内
  no-sleep        NFR-08.AC1：单元与集成测试、TradingCore 中调用真实睡眠 / 真实时钟的次数 = 0
  forbidden-calls RSK-09 / RT-15：任何源码不得调用 reqGlobalCancel；不得使用 std::execution 并行策略（NFR-04 禁用并行归约）
  licenses        NFR-07.AC1：输出依赖与许可清单（dependencies.json），检查 Qt 模块名单中无 GPL 模块
  accounts        TST-07：testdata 中的账户号只能是占位值（DU/U 后接 0000 开头的数字）
  stubs           报告：仍包含 domain/common/Stub.h 的源文件（P0 骨架空实现，实现阶段应逐步归零；只报告不失败）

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
    r"sqlite3\.h"  # SQLite
    r')\s*[>"]'
)
APP_ALLOWED_INCLUDE = re.compile(r'#\s*include\s*"(app/|infra/factory/)')
FIXED_ARITH = re.compile(r"\b(Money|Price|Quantity|Ratio)\b[^;\n]*[+\-*/]=?|\b(MulPriceQty|MulMoneyRatio|RatioOf|DivMoneyBy\w+)\s*\(")


def check_includes() -> list[str]:
    errors = []
    for p in iter_sources(ROOT / "src/core"):
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if FORBIDDEN_CORE_INCLUDE.search(line):
                errors.append(f"{rel(p)}:{n}: TradingCore 不得包含外部平台头文件（ARC-01.AC2）：{line.strip()}")
    app_sources = list(iter_sources(ROOT / "src/app"))
    if not app_sources:
        print("[includes] src/app 中没有源码（本环境不构建 TradingApp），ARC-01.AC2 第二部分与 AC3 跳过")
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


def check_forbidden_calls() -> list[str]:
    errors = []
    for p in iter_sources(ROOT / "src", ROOT / "tests"):
        for n, line in enumerate(strip_comments(p.read_text(encoding="utf-8")).splitlines(), 1):
            if FORBIDDEN_CALLS.search(line):
                errors.append(f"{rel(p)}:{n}: 禁止的调用（RSK-09 reqGlobalCancel / NFR-04 并行归约）：{line.strip()}")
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
def report_stubs() -> list[str]:
    users = [rel(p) for p in iter_sources(ROOT / "src", ROOT / "tests") if '#include "domain/common/Stub.h"' in p.read_text(encoding="utf-8")]
    print(f"[stubs] 仍包含 Stub.h 的源文件：{len(users)} 个")
    for u in users:
        print(f"  {u}")
    return []


CHECKS = {
    "includes": check_includes,
    "keywords": check_keywords,
    "no-sleep": check_no_sleep,
    "forbidden-calls": check_forbidden_calls,
    "licenses": check_licenses,
    "accounts": check_accounts,
    "stubs": report_stubs,
}


def main(argv: list[str]) -> int:
    names = argv or ["all"]
    if "all" in names:
        names = list(CHECKS)
    unknown = [n for n in names if n not in CHECKS]
    if unknown:
        print(f"未知子命令：{unknown}；可用：{list(CHECKS)} 或 all", file=sys.stderr)
        return 2
    failed = False
    for name in names:
        errors = CHECKS[name]()
        status = "PASS" if not errors else f"FAIL（{len(errors)} 处）"
        print(f"[{name}] {status}")
        for e in errors:
            print(f"  {e}")
        failed = failed or bool(errors)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
