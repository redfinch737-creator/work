#!/usr/bin/env python3
"""Agent5 手工变异执行器。逐个应用 mutants.py 中的变异：每次只改一处 → 增量构建 → 跑全部测试 → 记录失败的测试 → 还原。
只在副本目录中运行，不动仓库。

用法：
  python3 run_mutants.py --root <TradingSystem 副本> [--build <构建目录>] [--out <结果 jsonl>] [--set all|orig|new] [编号 ...]
  构建目录须事先配置好（例如 gcc Debug、关 -Werror：
    cmake -S <root> -B <root>/build/mut -G Ninja -DCMAKE_BUILD_TYPE=Debug -DTS_WARNINGS_AS_ERRORS=OFF）。
  已在结果文件中出现的编号会跳过（断点续跑）；显式给出编号时总是重跑。
复验（2026-11-29）改动：路径改为参数（首次验收时写死 /tmp/a5-tools、/tmp/a5-mut）；加入 MUTANTS_NEW；构建失败另记 BUILD_FAIL。
"""
import argparse, json, os, re, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from mutants import MUTANTS, MUTANTS_NEW  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--root", required=True)
ap.add_argument("--build")
ap.add_argument("--out", default=os.path.join(HERE, "mutation-results-reverify.jsonl"))
ap.add_argument("--set", default="all", choices=["all", "orig", "new"])
ap.add_argument("--jobs", default="2")
ap.add_argument("ids", nargs="*")
a = ap.parse_args()
ROOT = os.path.abspath(a.root)
BUILD = os.path.abspath(a.build or os.path.join(ROOT, "build/mut"))
EXE = os.path.join(BUILD, "tests/TradingTests")
only = set(a.ids)
todo = (MUTANTS if a.set in ("all", "orig") else []) + (MUTANTS_NEW if a.set in ("all", "new") else [])

done = set()
if os.path.exists(a.out):
    for line in open(a.out, encoding="utf-8"):
        done.add(json.loads(line)["id"])

for mid, module, rel, old, new, desc in todo:
    if only and mid not in only:
        continue
    if mid in done and not only:
        continue
    path = os.path.join(ROOT, rel)
    src = open(path, encoding="utf-8").read()
    n = src.count(old)
    rec = {"id": mid, "module": module, "file": rel, "desc": desc}
    if n != 1:
        rec.update(result="INVALID", detail=f"original text occurs {n} times")
    else:
        open(path, "w", encoding="utf-8").write(src.replace(old, new))
        try:
            t0 = time.time()
            b = subprocess.run(["cmake", "--build", BUILD, "--parallel", a.jobs], capture_output=True, text=True)
            if b.returncode != 0:
                errs = [l for l in b.stdout.splitlines() if "error" in l][:3]
                rec.update(result="BUILD_FAIL", detail=" | ".join(errs))
            else:
                try:
                    r = subprocess.run([EXE, "--gtest_brief=1"], capture_output=True, text=True, timeout=300)
                    failed = sorted(set(re.findall(r"^\[  FAILED  \] (\S+?)(?:,| \(|$)", r.stdout, re.M)))
                    failed = [f for f in failed if "." in f]
                    if r.returncode == 0:
                        rec.update(result="SURVIVED", failed=[])
                    elif r.returncode < 0:
                        rec.update(result="KILLED", detail=f"crash signal {-r.returncode}", failed=failed)
                    else:
                        rec.update(result="KILLED", failed=failed)
                except subprocess.TimeoutExpired:
                    rec.update(result="KILLED", detail="timeout", failed=[])
            rec["secs"] = round(time.time() - t0, 1)
        finally:
            open(path, "w", encoding="utf-8").write(src)
    with open(a.out, "a", encoding="utf-8") as f:
        f.write(json.dumps(rec, ensure_ascii=False) + "\n")
    print(mid, rec["result"], len(rec.get("failed", [])), rec.get("detail", ""), flush=True)

# 恢复后重建一次
subprocess.run(["cmake", "--build", BUILD, "--parallel", a.jobs], capture_output=True)
print("DONE", flush=True)
