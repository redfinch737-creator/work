#!/usr/bin/env python3
"""Agent5 独立复核 TD-PF 样本（只依据规格书 PF-07/PF-08⑤/PF-10 与 06 Q-03/04/05/07/10/17/27/IR-03）。
不读取被测代码；用 fractions 精确计算，只在规格规定的位置取整。
用法：python3 -I tdpf_recalc.py <TD-PF 目录>
"""
import json, sys, glob, os
from fractions import Fraction as F

ORDER = ["CORE_INSUFFICIENT", "LAYER_OVERWEIGHT", "INTEGER_SHARES", "CASH_INSUFFICIENT",
         "BELOW_MIN_TRADE", "STALE_PRICE", "FROZEN_SYMBOL"]
CLASSES = ["A", "B", "C"]


def rnd(x, scale):
    """四舍五入、0.5 远离零，到 1/scale。"""
    x = F(x) * scale
    n, d = x.numerator, x.denominator
    q, r = divmod(abs(n), d)
    if 2 * r >= d:
        q += 1
    return F(q if n >= 0 else -q, scale)


def m4(x): return rnd(x, 10_000)
def r6(x): return rnd(x, 1_000_000)


def floor_(x):
    x = F(x); return x.numerator // x.denominator


def D(s): return None if s is None else F(str(s))


def fmt(x):
    return str(x)


def sort_reasons(rs):
    return sorted(set(rs), key=ORDER.index)


def pf10_3_rule_07(ms):
    """PF-10③ 按 07 §1.4（Agent1 裁决）：先用精确有理数迭代确定承担集合 S，最后一次取整。
    ms：同一类的全部非 CASH 成员（含 core_target_raw、w）。就地写 core_target_final；返回该类是否 unreachable。
    本函数按 07 文字独立编写，没有参考被测代码。"""
    n = len(ms)
    raw = [m["core_target_raw"] for m in ms]
    Z = {i for i in range(n) if raw[i] < 0}
    for i in range(n):
        ms[i]["core_target_final"] = raw[i]
    if not Z:
        return False
    while True:
        A = [i for i in range(n) if i not in Z and ms[i]["w"] > 0]
        W = sum((ms[i]["w"] for i in A), F(0))
        if W == 0:
            for i in Z:
                ms[i]["core_target_final"] = F(0)
            return True
        Dk = -sum((raw[j] for j in Z), F(0))
        neg = {i for i in A if raw[i] - Dk * ms[i]["w"] / W < 0}
        if not neg:
            break
        Z |= neg
    for i in A:
        ms[i]["core_target_final"] = raw[i] - m4(Dk * ms[i]["w"] / W)
        assert ms[i]["core_target_final"] >= 0, "07 §1.4 第 4 步：final 应 ≥ 0"
    for i in Z:
        ms[i]["core_target_final"] = F(0)
    return False


RULE = "07"   # "07"（默认，07 §1.4 新规则）或 "old"（首次验收时的每轮取整读法）；命令行 --old 切换


def compute(doc):
    inp = doc["input"]
    cfg = inp.get("config_overrides") or {}
    assert not cfg, "config_overrides not supported"
    # 价格（TD-PF README 读取规则；本批样本均为开盘、未过期）
    prices, usable = {}, {}
    for cid, q in inp["quotes"].items():
        cid = int(cid)
        if inp["market_open"] and not q.get("stale"):
            prices[cid] = D(q["last"]); usable[cid] = True
        elif q.get("stale"):
            prices[cid] = D(q["last_valid"]); usable[cid] = False
        else:
            prices[cid] = D(q["last_close"]); usable[cid] = False
    pos = {p["con_id"]: p for p in inp["positions"]}
    acct_cash = D(inp["account_cash"])
    # ---- 估值（PF-07、§4.1、IR-03）
    contrib, noncore = {}, {}
    layer_cash_total = F(0)
    nav = acct_cash - D(inp.get("borrowed", "0"))
    for cid, p in pos.items():
        P = prices[cid]
        core, swing, intr, quota = D(p["core"]), D(p["swing"]), D(p["intraday"]), D(p["intraday_quota"])
        sc, ic = D(p["swing_cash"]), D(p["intraday_cash"])
        uc = D(p.get("intraday_unsettled_cash", "0"))
        nc = m4(swing * P) + sc + m4(quota * P) + ic
        noncore[cid] = nc
        contrib[cid] = m4(core * P) + nc
        layer_cash_total += sc + ic + uc
        nav += m4((core + swing + intr) * P)
    free_cash = acct_cash - layer_cash_total - D(inp.get("pending_buy_reservation", "0"))
    class_value = {c: F(0) for c in CLASSES}
    for cid, p in pos.items():
        class_value[p["class"]] += contrib[cid]
    class_value["C"] += free_cash
    total = sum(class_value.values())
    valuation = {"class_value": class_value, "free_cash": free_cash, "class_total": total,
                 "actual": {c: r6(class_value[c] / total) for c in CLASSES}}
    # ---- PF-08⑤ / Q-10
    broker = D(inp["broker_net_liquidation"])
    if abs(nav - broker) > F(5, 1000) * broker:
        return {"error": "NET_LIQ_DEVIATION", "nav": nav, "valuation": valuation}
    min_trade = max(F(200), m4(nav * F(2, 1000)))
    buffer_ = max(F(500), m4(nav * F(5, 1000)))
    # ---- 有效目标
    eff = inp.get("effective_target")
    tgt = inp["target"]
    share, weights = {}, {}
    for c in CLASSES:
        if eff:
            share[c] = D(eff["class_share"][c])
            weights[c] = [(w["member"], D(w["weight"])) for w in eff["weights"].get(c, [])]
        else:
            share[c] = F(tgt["abc"][c], 100)
            weights[c] = [(w["member"], F(w["percent"], 100)) for w in tgt["weights"].get(c, [])]
    frozen = set(inp.get("frozen", []))
    members = []  # 按 A→B→C、列表顺序
    classes = {}
    for c in CLASSES:
        ct = m4(nav * share[c])
        classes[c] = {"target_value": ct, "current_value": class_value[c], "unreachable": False}
        ms = []
        for mid, w in weights[c]:
            ms.append({"member": mid, "class": c, "w": w, "member_target": m4(ct * w) if share[c] != 0 else F(0),
                       "note_nonempty": False})
        # Q-04：CASH 提升到缓冲
        cash = [m for m in ms if m["member"] == "CASH"]
        if cash and cash[0]["member_target"] < buffer_:
            R = buffer_ - cash[0]["member_target"]
            cash[0]["member_target"] = buffer_
            cash[0]["note_nonempty"] = True
            others = [m for m in ms if m["member"] != "CASH" and m["member"] not in frozen and m["w"] > 0]
            sw = sum(m["w"] for m in others)
            for m in others:
                ded = m4(R * m["w"] / sw)
                m["member_target"] = max(F(0), m["member_target"] - ded)
        # Q-03：目标为 0 的类，未列出的持仓按成员目标 0 追加
        listed = {m["member"] for m in ms}
        for cid, p in pos.items():
            if p["class"] == c and cid not in listed:
                assert share[c] == 0, "held instrument not in weight list"
                ms.append({"member": cid, "class": c, "w": F(0), "member_target": F(0), "note_nonempty": False})
        members.extend(ms)
    # ---- ③ Core 目标
    for m in members:
        if m["member"] == "CASH":
            continue
        cid = m["member"]
        m["non_core_value"] = noncore.get(cid, F(0))
        m["current_core"] = D(pos[cid]["core"]) if cid in pos else F(0)
        m["core_target_raw"] = m["member_target"] - m["non_core_value"]
        m["core_target_final"] = m["core_target_raw"]
        m["reasons"] = ["LAYER_OVERWEIGHT"] if m["core_target_raw"] < 0 else []
        m["absorb"] = True
    for c in CLASSES:
        ms = [m for m in members if m["class"] == c and m["member"] != "CASH"]
        if RULE == "old":
            # 旧读法（首次验收时的复核器）：每轮取整、直接改 final
            while True:
                excess = F(0)
                for m in ms:
                    if m["core_target_final"] < 0:
                        excess += -m["core_target_final"]; m["core_target_final"] = F(0); m["absorb"] = False
                if excess == 0:
                    break
                pool = [m for m in ms if m["absorb"] and m["w"] > 0]
                pw = sum(m["w"] for m in pool)
                if pw == 0:
                    classes[c]["unreachable"] = True
                    break
                for m in pool:
                    m["core_target_final"] -= m4(excess * m["w"] / pw)
        else:
            if pf10_3_rule_07(ms):
                classes[c]["unreachable"] = True
    # ---- ④⑤⑥
    items = []
    for m in members:
        m.setdefault("reasons", [])
        m["planned_shares"] = 0
        m["buy"] = m["sell"] = m["fee"] = F(0)
        if m["member"] == "CASH":
            continue
        cid = m["member"]
        if cid in frozen:
            m["reasons"].append("FROZEN_SYMBOL")
        if cid not in prices or not usable[cid]:
            m["reasons"].append("STALE_PRICE"); continue
        P = prices[cid]
        d = m["core_target_final"] / P - m["current_core"]
        if d == 0:
            continue
        if d > 0:
            if cid in frozen:
                continue
            n = floor_(d); side = "BUY"
            if n == 0:
                m["reasons"].append("INTEGER_SHARES"); continue
        else:
            side = "SELL"
            n = -floor_(d)  # ceil(|d|)
            whole = floor_(m["current_core"])
            if n > whole:
                n = whole; m["reasons"].append("CORE_INSUFFICIENT")
                if n == 0:
                    continue
        amt = m4(P * n)
        if amt < min_trade:
            m["reasons"].append("BELOW_MIN_TRADE"); continue
        fee = m4(D(inp["fees"]["per_order"]) + D(inp["fees"]["per_share"]) * n)
        items.append({"con_id": cid, "class": m["class"], "side": side, "shares": n, "reference_price": P,
                      "estimated_amount": amt, "estimated_fee": fee})
        m["fee"] = fee
        if side == "BUY":
            m["buy"] = amt; m["planned_shares"] = n
        else:
            m["sell"] = amt; m["planned_shares"] = -n
    items = [i for i in items if i["side"] == "SELL"] + [i for i in items if i["side"] == "BUY"]
    for k, i in enumerate(items, 1):
        i["sequence"] = k
    tot_sell = sum((i["estimated_amount"] for i in items if i["side"] == "SELL"), F(0))
    tot_buy = sum((i["estimated_amount"] for i in items if i["side"] == "BUY"), F(0))
    tot_fee = sum((i["estimated_fee"] for i in items), F(0))
    sell_net = sum((i["estimated_amount"] - i["estimated_fee"] for i in items if i["side"] == "SELL"), F(0))
    buy_gross = sum((i["estimated_amount"] + i["estimated_fee"] for i in items if i["side"] == "BUY"), F(0))
    available = free_cash + sell_net - buffer_
    if buy_gross - available > 0:
        for m in members:
            if m["planned_shares"] > 0:
                m["reasons"].append("CASH_INSUFFICIENT")
    # ---- ⑧
    proj = {c: F(0) for c in CLASSES}
    for m in members:
        if m["member"] == "CASH":
            continue
        proj[m["class"]] += contrib.get(m["member"], F(0)) + m["buy"] - m["sell"]
    proj["C"] += free_cash + tot_sell - tot_buy - tot_fee
    ptot = sum(proj.values())
    union = {c: [] for c in CLASSES}
    for m in members:
        m["reasons"] = sort_reasons(m["reasons"])
        union[m["class"]] += m["reasons"]
    for c in CLASSES:
        classes[c]["projected_value"] = proj[c]
        dev = abs(r6(proj[c] / ptot) - share[c])
        classes[c]["projected_deviation_pp"] = dev
        rs = sort_reasons(union[c])
        if not rs and dev >= F(1, 100):
            rs = sort_reasons([r for o in CLASSES if o != c for r in union[o]])
            if not rs:
                rs = ["INTEGER_SHARES"]
        classes[c]["reasons"] = rs
    return {"plan": {"is_empty": not items, "net_liquidation": nav, "min_trade_amount": min_trade, "cash_buffer": buffer_,
                     "total_estimated_fee": tot_fee, "items": items, "classes": classes, "members": members},
            "valuation": valuation}


def cmp_val(a, b):
    """a 期望（JSON），b 计算值。"""
    if isinstance(b, bool) or a is None or isinstance(a, bool):
        return a == b
    if isinstance(b, (F, int)):
        try:
            return F(str(a)) == F(b)
        except Exception:
            return False
    if isinstance(b, list):
        return list(a) == list(b)
    return a == b


def compare(doc, got):
    diffs = []
    exp = doc["expected"]
    if isinstance(exp["result"], dict):
        if "error" not in got:
            diffs.append(f"result: 期望 error={exp['result']['error']}，复核得到 ok")
        elif got["error"] != exp["result"]["error"]:
            diffs.append(f"error: {exp['result']['error']} vs {got['error']}")
        return diffs
    if "error" in got:
        return [f"result: 期望 ok，复核得到 error={got['error']}"]
    if "valuation" in exp:
        ev, gv = exp["valuation"], got["valuation"]
        for k, v in ev.items():
            if isinstance(v, dict):
                for c, x in v.items():
                    if not cmp_val(x, gv[k][c]): diffs.append(f"valuation.{k}.{c}: 样本 {x} vs 复核 {fmt(gv[k][c])}")
            elif not cmp_val(v, gv[k]):
                diffs.append(f"valuation.{k}: 样本 {v} vs 复核 {fmt(gv[k])}")
    ep, gp = exp["plan"], got["plan"]
    for k in ["is_empty", "net_liquidation", "min_trade_amount", "cash_buffer", "total_estimated_fee"]:
        if k in ep and not cmp_val(ep[k], gp[k]):
            diffs.append(f"plan.{k}: 样本 {ep[k]} vs 复核 {fmt(gp[k])}")
    if "items" in ep:
        if len(ep["items"]) != len(gp["items"]):
            diffs.append(f"items 数量: 样本 {len(ep['items'])} vs 复核 {len(gp['items'])}: {[(i['side'], i['con_id'], i['shares']) for i in gp['items']]}")
        for ei, gi in zip(ep["items"], gp["items"]):
            for k, v in ei.items():
                if not cmp_val(v, gi[k]): diffs.append(f"item#{ei.get('sequence')}.{k}: 样本 {v} vs 复核 {fmt(gi[k])}")
    for c, ec in ep.get("classes", {}).items():
        for k, v in ec.items():
            if not cmp_val(v, gp["classes"][c][k]): diffs.append(f"classes.{c}.{k}: 样本 {v} vs 复核 {fmt(gp['classes'][c][k])}")
    if "members" in ep:
        if len(ep["members"]) != len(gp["members"]):
            diffs.append(f"members 数量: 样本 {len(ep['members'])} vs 复核 {len(gp['members'])}")
        for em, gm in zip(ep["members"], gp["members"]):
            if em["member"] != gm["member"]:
                diffs.append(f"member 顺序: 样本 {em['member']} vs 复核 {gm['member']}"); continue
            for k, v in em.items():
                if k in ("member",):
                    continue
                if k == "note":  # 说明文字不比较
                    continue
                if k not in gm:
                    diffs.append(f"member {em['member']}.{k}: 复核无此字段"); continue
                if not cmp_val(v, gm[k]): diffs.append(f"member {em['member']}.{k}: 样本 {v} vs 复核 {fmt(gm[k])}")
    return diffs


def count_fields(doc):
    """比较的字段数（与 compare 的比较范围一致）。"""
    exp = doc["expected"]
    if isinstance(exp["result"], dict):
        return 1
    n = 0
    for v in exp.get("valuation", {}).values():
        n += len(v) if isinstance(v, dict) else 1
    ep = exp["plan"]
    n += sum(1 for k in ["is_empty", "net_liquidation", "min_trade_amount", "cash_buffer", "total_estimated_fee"] if k in ep)
    n += sum(len(i) for i in ep.get("items", []))
    n += sum(len(c) for c in ep.get("classes", {}).values())
    n += sum(len([k for k in m if k not in ("member", "note")]) for m in ep.get("members", []))
    return n


def main(d, only=None):
    ok = bad = 0
    total_fields = 0
    for f in sorted(glob.glob(os.path.join(d, "*.json"))):
        if only and not any(os.path.basename(f).startswith(o) for o in only):
            continue
        doc = json.load(open(f, encoding="utf-8"))
        if doc["expected"].get("_status"):
            print(f"SKIP-DRAFT {os.path.basename(f)}: {doc['expected']['_status'][:40]}")
            got = compute(doc)
            print("    复核值（供参考）：", compare(doc, got) or "与草稿中已写字段一致")
            continue
        got = compute(doc)
        diffs = compare(doc, got)
        nfield = count_fields(doc)
        total_fields += nfield
        print(("OK  " if not diffs else "DIFF") + f" {os.path.basename(f)}  ({nfield} 个字段)")
        for x in diffs:
            print("     ", x)
        if diffs: bad += 1
        else: ok += 1
    print(f"规则 {RULE}：一致 {ok}，不一致 {bad}，比较字段 {total_fields}")


if __name__ == "__main__":
    # 用法：python3 -I tdpf_recalc.py [--old] <TD-PF 目录> [文件名前缀 ...]
    args = sys.argv[1:]
    if args and args[0] == "--old":
        RULE = "old"; args = args[1:]
    main(args[0], args[1:])
