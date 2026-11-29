import json, sys, glob, os, copy
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # 与 tdpf_recalc.py 同目录
import tdpf_recalc as t
d = sys.argv[1]
total = 0; detected = 0; allprobes = 0
for f in sorted(glob.glob(os.path.join(d, "*.json"))):
    doc = json.load(open(f, encoding="utf-8"))
    if doc["expected"].get("_status"): continue
    got = t.compute(doc)
    # 统计被比较的字段数
    ep = doc["expected"]
    n = 0
    if "plan" in ep:
        p = ep["plan"]
        n += sum(1 for k in ["is_empty","net_liquidation","min_trade_amount","cash_buffer","total_estimated_fee"] if k in p)
        n += sum(len(i) for i in p.get("items", []))
        n += sum(len(c) for c in p.get("classes", {}).values())
        n += sum(len([k for k in m if k not in ("member","note")]) for m in p.get("members", []))
    if "valuation" in ep:
        n += sum(len(v) if isinstance(v, dict) else 1 for v in ep["valuation"].values())
    if isinstance(ep["result"], dict): n += 1
    total += n
    # 扰动：把每个数值字段改 0.0001，看比较器能否发现
    probes = 0; caught = 0
    if "plan" in ep:
        for m_i, m in enumerate(ep["plan"].get("members", [])):
            for k, v in m.items():
                if isinstance(v, str) and k not in ("member","class","note"):
                    try: x = t.F(v)
                    except Exception: continue
                    d2 = copy.deepcopy(doc); d2["expected"]["plan"]["members"][m_i][k] = str(x + t.F(1, 10000))
                    probes += 1; caught += bool(t.compare(d2, got))
    allprobes += probes; detected += caught
    print(os.path.basename(f), "比较字段数", n, "扰动", probes, "检出", caught)
print("合计比较字段", total, "扰动", allprobes, "检出", detected)
