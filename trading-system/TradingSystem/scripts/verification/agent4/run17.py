#!/usr/bin/env python3
"""A4：在 /tmp/a4-mut 副本中逐个应用 17 个存活变异（Agent5 mutants.py 原文；M:PF10-10 按 07 §2.3 对新实现重新定义），
每次：增量构建 → 跑全部测试 → 记录失败测试 → 还原。原仓库不动。"""
import json, os, re, subprocess, sys
sys.path.insert(0, "/home/claude/work/trading-system/TradingSystem/scripts/verification")
from mutants import MUTANTS, P

ROOT = "/tmp/a4-mut"
BUILD = os.path.join(ROOT, "build/mut")
EXE = os.path.join(BUILD, "tests/TradingTests")
WANT = ["PF10-07", "PF10-09", "PF10-12", "PF10-14", "PF10-19", "PF20-03", "PF20-10", "PF20-14", "PF07-06", "PF08-01",
        "OMS-01", "OMS-15", "OMS-18", "CON-04", "CON-08", "CON-09"]
sel = [m for m in MUTANTS if m[0] in WANT]

# M:PF10-10 重新定义（07 §2.3："Z_k 成员仍留在 A_k 中"）。新实现中没有 Agent5 的原文，给出三个变体：
sel += [
    ("PF10-10a", "PF-10", P,
     "          w->canAbsorb = false;\n          newZero = true;",
     "          newZero = false;",
     "后几轮变负的成员不退出承担集合（只做第 0 轮，S = A₀）"),
    ("PF10-10b", "PF-10", P,
     "        } else if (w->weight > Ratio{}) {\n          poolWeight",
     "        }\n        if (w->weight > Ratio{} && !(w->detail.coreTargetRaw.IsNegative())) {\n          poolWeight",
     "后几轮被取 0 的成员（raw ≥ 0）仍计入承担权重 W_k"),
    ("PF10-10c", "PF-10", P,
     "        } else if (w->weight > Ratio{}) {\n          poolWeight",
     "        }\n        if (w->weight > Ratio{}) {\n          poolWeight",
     "全部被取 0 的成员（含 Z₀）仍计入承担权重 W_k"),
]
only = set(sys.argv[1:])
for mid, module, rel, old, new, desc in sel:
    if only and mid not in only:
        continue
    path = os.path.join(ROOT, rel)
    src = open(path, encoding="utf-8").read()
    n = src.count(old)
    rec = {"id": mid, "file": rel, "desc": desc}
    if n != 1:
        rec.update(result="INVALID", detail=f"original text occurs {n} times")
    else:
        open(path, "w", encoding="utf-8").write(src.replace(old, new))
        try:
            b = subprocess.run(["cmake", "--build", BUILD, "--parallel", "2"], capture_output=True, text=True)
            if b.returncode != 0:
                rec.update(result="BUILD_FAIL", detail=" | ".join([l for l in b.stdout.splitlines() if "error" in l][:3]))
            else:
                try:
                    r = subprocess.run([EXE, "--gtest_brief=1"], capture_output=True, text=True, timeout=300)
                    failed = sorted(set(f for f in re.findall(r"^\[  FAILED  \] (\S+?)(?:,| \(|$)", r.stdout, re.M) if "." in f))
                    rec.update(result="SURVIVED" if r.returncode == 0 else "KILLED", failed=failed)
                    if r.returncode < 0:
                        rec["detail"] = f"crash signal {-r.returncode}"
                except subprocess.TimeoutExpired:
                    rec.update(result="KILLED", detail="timeout (infinite loop?)", failed=[])
        finally:
            open(path, "w", encoding="utf-8").write(src)
    print(json.dumps(rec, ensure_ascii=False), flush=True)
subprocess.run(["cmake", "--build", BUILD, "--parallel", "2"], capture_output=True)
print("DONE", flush=True)
