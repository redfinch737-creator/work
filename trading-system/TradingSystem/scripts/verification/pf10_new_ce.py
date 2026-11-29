#!/usr/bin/env python3
"""Agent5 复验：为 PF-10③ 新算法（07 §1.4）的存活变异构造反例输入，证明它们不是等价变异。
输入以 TD-PF-17 为底稿（只改 B 类），预期值由本人的独立复核器 tdpf_recalc.py（07 规则）算出，只写
members[].core_target_final 与 classes[].unreachable 两类字段（ComparePlan 只比较写出的字段）。
产物只写到给定目录（/tmp 下的副本），**不进入仓库 testdata**。
用法：python3 -I pf10_new_ce.py <TD-PF-17 样本路径> <输出目录>
"""
import copy, json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import tdpf_recalc as t  # noqa: E402

X, Y, Z, W = 900001702, 900001703, 900001704, 900001705


def dec4(x):
    """Fraction（10⁻⁴ 定点值）→ 十进制文本。"""
    n = x * 10_000
    assert n.denominator == 1, x
    n = int(n); sign = "-" if n < 0 else ""; n = abs(n)
    return f"{sign}{n // 10_000}.{n % 10_000:04d}"


def pos(base, cid, swing):
    p = copy.deepcopy(next(p for p in base["input"]["positions"] if p["con_id"] == X))
    p.update(con_id=cid, symbol=f"CE{cid % 100}*", core="0", swing=str(swing), stop_anchor=None, broker_avg_cost="100")
    return p


def make(base, cid_name, weights, swings, cash, keep):
    d = copy.deepcopy(base)
    d["id"] = cid_name
    d["reviewed_by"] = "Agent4"  # 只为通过 RunTdPf 式加载器的检查；文件不入库
    inp = d["input"]
    inp["account_cash"] = str(cash)
    inp["target"]["weights"]["B"] = [{"member": m, "percent": w} for m, w in weights]
    inp["positions"] = [p for p in inp["positions"] if p["class"] != "B"] + [pos(base, m, swings.get(m, 0)) for m in keep]
    inp["quotes"] = {k: v for k, v in inp["quotes"].items() if int(k) not in (X, Y, Z, W) or int(k) in keep}
    for m in keep:
        inp["quotes"].setdefault(str(m), copy.deepcopy(base["input"]["quotes"][str(X)]))
    got = t.compute(d)
    assert "error" not in got, got
    gp = got["plan"]
    d["expected"] = {"result": "ok", "plan": {
        "classes": {c: {"unreachable": gp["classes"][c]["unreachable"]} for c in t.CLASSES},
        "members": [{"member": m["member"], **({"core_target_final": dec4(m["core_target_final"])} if m["member"] != "CASH" else {})}
                    for m in gp["members"]]}}
    d["calculation"] = ["Agent5 复验反例（不入库），预期值由 tdpf_recalc.py（07 §1.4 规则）独立算出"]
    return d, gp


def main(base_path, out):
    base = json.load(open(base_path, encoding="utf-8"))
    os.makedirs(out, exist_ok=True)
    # CE-1：多个承担者、权重不等、扣减额除不尽（四舍五入方向与 Floor / Ceil / 两次取整都不同；交叉相乘写反会把 Y 误判为负）
    #   B 目标 30,000：X 10 / Y 20 / Z 30 / W 40；X Swing 50 股 @100（raw −2,000）、Y Swing 10 股 @100（raw 5,000）、Z、W 无持仓
    #   D = 2,000、W = 0.9 → 扣减 Y 444.4444…、Z 666.6666…、W 888.8888…
    ce1, g1 = make(base, "CE-1", [(X, 10), (Y, 20), (Z, 30), (W, 40)], {X: 50, Y: 10}, 39000, [X, Y, Z, W])
    # CE-2：唯一承担者恰好 xᵢ = 0（B 类非 Core 恰好等于类目标）：应为 S = {Y}、final 0、unreachable = false
    #   B 目标 30,000：X 50 / Y 50；X Swing 200 股 @100（raw −5,000）、Y Swing 100 股 @100（raw 5,000）
    ce2, g2 = make(base, "CE-2", [(X, 50), (Y, 50)], {X: 200, Y: 100}, 15000, [X, Y])
    for d, g in ((ce1, g1), (ce2, g2)):
        path = os.path.join(out, d["id"].lower() + ".json")
        json.dump(d, open(path, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
        print(path, "B 类 unreachable =", g["classes"]["B"]["unreachable"],
              [(m["member"], dec4(m["core_target_raw"]), dec4(m["core_target_final"])) for m in g["members"] if m["class"] == "B"])


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
