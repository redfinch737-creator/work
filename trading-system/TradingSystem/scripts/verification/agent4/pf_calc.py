#!/usr/bin/env python3
"""Agent4 一次性手算核对器（不在仓库中、不读被测代码）：按规格书 PF-07 / PF-10 ①–⑧、06 Q-03/04/05/07/17/27 与
07 §1.4（PF-10③ 承担集合、精确计算、最后一次取整）用 fractions 精确计算，打印 expected。
用法：python3 -I pf_calc.py <sample.json>   （只读 input 部分）"""
import json, sys
from fractions import Fraction as F

ORDER = ["CORE_INSUFFICIENT", "LAYER_OVERWEIGHT", "INTEGER_SHARES", "CASH_INSUFFICIENT",
         "BELOW_MIN_TRADE", "STALE_PRICE", "FROZEN_SYMBOL"]
CL = ["A", "B", "C"]


def rnd(x, scale):
    x = F(x) * scale
    n, d = x.numerator, x.denominator
    q, r = divmod(abs(n), d)
    if 2 * r >= d:
        q += 1
    return F(q if n >= 0 else -q, scale)


m4 = lambda x: rnd(x, 10_000)
r6 = lambda x: rnd(x, 1_000_000)


def floor_(x):
    x = F(x)
    return x.numerator // x.denominator


def D(s):
    return F(str(s))


def fmt(x):
    x = F(x)
    if x.denominator == 1:
        return str(x.numerator)
    # 有限小数输出
    s = "-" if x < 0 else ""
    x = abs(x)
    ip = x.numerator // x.denominator
    fr = x - ip
    digits = ""
    while fr and len(digits) < 12:
        fr *= 10
        digits += str(fr.numerator // fr.denominator)
        fr -= fr.numerator // fr.denominator
    assert fr == 0, x
    return f"{s}{ip}.{digits}"


def compute(inp):
    prices, usable = {}, {}
    for cid, q in inp["quotes"].items():
        cid = int(cid)
        assert inp["market_open"] and not q["stale"]
        prices[cid] = D(q["last"])
        usable[cid] = True
    pos = {p["con_id"]: p for p in inp["positions"]}
    cash = D(inp["account_cash"])
    contrib, noncore, layer = {}, {}, F(0)
    nav = cash - D(inp["borrowed"])
    for cid, p in pos.items():
        P = prices[cid]
        nc = m4(D(p["swing"]) * P) + D(p["swing_cash"]) + m4(D(p["intraday_quota"]) * P) + D(p["intraday_cash"])
        noncore[cid] = nc
        contrib[cid] = m4(D(p["core"]) * P) + nc
        layer += D(p["swing_cash"]) + D(p["intraday_cash"])
        nav += m4((D(p["core"]) + D(p["swing"]) + D(p["intraday"])) * P)
    free = cash - layer - D(inp["pending_buy_reservation"])
    cv = {c: F(0) for c in CL}
    for cid, p in pos.items():
        cv[p["class"]] += contrib[cid]
    cv["C"] += free
    broker = D(inp["broker_net_liquidation"])
    assert abs(nav - broker) <= F(5, 1000) * broker
    min_trade = max(F(200), m4(nav * F(2, 1000)))
    buf = max(F(500), m4(nav * F(5, 1000)))
    fee_o, fee_s = D(inp["fees"]["per_order"]), D(inp["fees"]["per_share"])
    tgt = inp["target"]
    share = {c: F(tgt["abc"][c], 100) for c in CL}
    frozen = set(inp["frozen"])
    assert not frozen and "effective_target" not in inp
    classes, members = {}, []
    for c in CL:
        ct = m4(nav * share[c])
        classes[c] = {"target_value": ct, "current_value": cv[c], "unreachable": False, "reasons": []}
        ms = []
        for w in tgt["weights"][c]:
            ms.append({"member": w["member"], "class": c, "w": F(w["percent"], 100),
                       "member_target": m4(ct * F(w["percent"], 100)), "reasons": [], "note_nonempty": False})
        cm = [m for m in ms if m["member"] == "CASH"]
        if cm and cm[0]["member_target"] < buf:  # Q-04
            R = buf - cm[0]["member_target"]
            cm[0]["member_target"] = buf
            cm[0]["note_nonempty"] = True
            others = [m for m in ms if m["member"] != "CASH" and m["w"] > 0]
            sw = sum(m["w"] for m in others)
            for m in others:
                m["member_target"] = max(F(0), m["member_target"] - m4(R * m["w"] / sw))
        # ③ 07 §1.4
        N = [m for m in ms if m["member"] != "CASH"]
        for m in N:
            m["nc"] = noncore.get(m["member"], F(0))
            m["raw"] = m["member_target"] - m["nc"]
            m["final"] = m["raw"]
            if m["raw"] < 0:
                m["reasons"].append("LAYER_OVERWEIGHT")
        Z = {id(m) for m in N if m["raw"] < 0}
        if Z:
            while True:
                A = [m for m in N if id(m) not in Z and m["w"] > 0]
                W = sum(m["w"] for m in A)
                Dk = -sum(m["raw"] for m in N if id(m) in Z)
                if W == 0:
                    classes[c]["unreachable"] = True
                    for m in N:
                        if id(m) in Z:
                            m["final"] = F(0)
                    break
                neg = [m for m in A if m["raw"] - Dk * m["w"] / W < 0]
                if not neg:
                    for m in N:
                        if id(m) in Z:
                            m["final"] = F(0)
                    for m in A:
                        m["final"] = m["raw"] - m4(Dk * m["w"] / W)
                    break
                Z |= {id(m) for m in neg}
        members += ms
    # ④⑤⑥
    items = []
    tot_sell = tot_sell_net = tot_buy = tot_buy_gross = tot_fee = F(0)
    for m in members:
        m["planned"] = 0
        m["buy"] = m["sell"] = F(0)
        if m["member"] == "CASH":
            continue
        cid = m["member"]
        P = prices[cid]
        core = D(pos[cid]["core"]) if cid in pos else F(0)
        m["core"] = core
        d = m["final"] / P - core
        if d == 0:
            continue
        if d > 0:
            sh = floor_(d)
            if sh == 0:
                m["reasons"].append("INTEGER_SHARES")
                continue
            side = "BUY"
        else:
            sh = -floor_(d)
            whole = floor_(core)
            if sh > whole:
                sh = whole
                m["reasons"].append("CORE_INSUFFICIENT")
                if sh == 0:
                    continue
            side = "SELL"
        amt = P * sh
        if amt < min_trade:
            m["reasons"].append("BELOW_MIN_TRADE")
            continue
        fee = fee_o + fee_s * sh
        items.append({"con_id": cid, "class": m["class"], "side": side, "shares": sh, "reference_price": P,
                      "estimated_amount": amt, "estimated_fee": fee})
        tot_fee += fee
        if side == "BUY":
            m["buy"] = amt; m["planned"] = sh; tot_buy += amt; tot_buy_gross += amt + fee
        else:
            m["sell"] = amt; m["planned"] = -sh; tot_sell += amt; tot_sell_net += amt - fee
    items = [i for i in items if i["side"] == "SELL"] + [i for i in items if i["side"] == "BUY"]
    for k, i in enumerate(items):
        i["sequence"] = k + 1
    avail = free + tot_sell_net - buf
    gap = tot_buy_gross - avail
    if tot_buy_gross > avail:
        for m in members:
            if m["planned"] > 0:
                m["reasons"].append("CASH_INSUFFICIENT")
    proj = {c: cv[c] + sum(m["buy"] - m["sell"] for m in members if m["class"] == c) for c in CL}
    proj["C"] += tot_sell - tot_buy - tot_fee
    total = sum(proj.values())
    union = {c: sorted(set(r for m in members if m["class"] == c for r in m["reasons"]), key=ORDER.index) for c in CL}
    for c in CL:
        dev = abs(r6(proj[c] / total) - share[c])
        classes[c]["projected_value"] = proj[c]
        classes[c]["projected_deviation_pp"] = dev
        rs = list(union[c])
        if not rs and dev >= F(1, 100):
            for o in CL:
                if o != c:
                    rs += union[o]
            if not rs:
                rs = ["INTEGER_SHARES"]
        classes[c]["reasons"] = sorted(set(rs), key=ORDER.index)
    out = {
        "is_empty": not items, "net_liquidation": fmt(nav), "min_trade_amount": fmt(min_trade), "cash_buffer": fmt(buf),
        "total_estimated_fee": fmt(tot_fee),
        "items": [{"sequence": i["sequence"], "con_id": i["con_id"], "class": i["class"], "side": i["side"], "shares": i["shares"],
                   "reference_price": fmt(i["reference_price"]), "estimated_amount": fmt(i["estimated_amount"]),
                   "estimated_fee": fmt(i["estimated_fee"])} for i in items],
        "classes": {c: {"target_value": fmt(classes[c]["target_value"]), "current_value": fmt(classes[c]["current_value"]),
                        "projected_value": fmt(classes[c]["projected_value"]),
                        "projected_deviation_pp": fmt(classes[c]["projected_deviation_pp"]),
                        "reasons": classes[c]["reasons"], "unreachable": classes[c]["unreachable"]} for c in CL},
        "members": [],
    }
    for m in members:
        m["reasons"] = sorted(set(m["reasons"]), key=ORDER.index)
        if m["member"] == "CASH":
            e = {"member": "CASH", "class": m["class"], "member_target": fmt(m["member_target"]), "planned_shares": 0,
                 "reasons": m["reasons"]}
            e["note_nonempty"] = m["note_nonempty"]
        else:
            e = {"member": m["member"], "class": m["class"], "member_target": fmt(m["member_target"]), "non_core_value": fmt(m["nc"]),
                 "core_target_raw": fmt(m["raw"]), "core_target_final": fmt(m["final"]), "current_core": fmt(m["core"]),
                 "planned_shares": m["planned"], "reasons": m["reasons"]}
        out["members"].append(e)
    info = {"nav": fmt(nav), "free_cash": fmt(free), "available": fmt(avail), "buy_gross": fmt(tot_buy_gross), "gap": fmt(gap),
            "cash_after": fmt(free + tot_sell - tot_buy - tot_fee), "total_after": fmt(total)}
    return out, info


if __name__ == "__main__":
    doc = json.load(open(sys.argv[1], encoding="utf-8"))
    plan, info = compute(doc["input"])
    print(json.dumps(info, ensure_ascii=False))
    print(json.dumps(plan, ensure_ascii=False, indent=1))
