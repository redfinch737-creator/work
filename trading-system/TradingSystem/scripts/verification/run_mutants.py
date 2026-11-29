#!/usr/bin/env python3
import json, os, re, subprocess, sys, time
sys.path.insert(0, "/tmp/a5-tools")
from mutants import MUTANTS

ROOT = "/tmp/a5-mut"
BUILD = os.path.join(ROOT, "build/mut")
EXE = os.path.join(BUILD, "tests/TradingTests")
OUT = "/tmp/a5-tools/mutation-results.jsonl"
only = set(sys.argv[1:])

done = set()
if os.path.exists(OUT):
    for line in open(OUT, encoding="utf-8"):
        done.add(json.loads(line)["id"])

for mid, module, rel, old, new, desc in MUTANTS:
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
            b = subprocess.run(["cmake", "--build", BUILD, "--parallel"], capture_output=True, text=True)
            if b.returncode != 0:
                errs = [l for l in b.stdout.splitlines() if "error" in l][:3]
                rec.update(result="BUILD_FAIL", detail=" | ".join(errs))
            else:
                try:
                    r = subprocess.run([EXE, "--gtest_brief=1"], capture_output=True, text=True, timeout=180)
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
    with open(OUT, "a", encoding="utf-8") as f:
        f.write(json.dumps(rec, ensure_ascii=False) + "\n")
    print(mid, rec["result"], len(rec.get("failed", [])), rec.get("detail", ""), flush=True)

# 恢复后重建一次
subprocess.run(["cmake", "--build", BUILD, "--parallel"], capture_output=True)
print("DONE", flush=True)
