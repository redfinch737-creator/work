#!/usr/bin/env python3
"""生成 TD-PF-17..21 的 input（手写）+ expected（由 pf_calc.py 独立精确计算，再与 07 文件 / 手算值逐项核对）。"""
import json, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from pf_calc import compute

OUT = sys.argv[1]


def pos(con, sym, cls, core="0", swing="0", anchor=None, entry=None, cost=None):
    return {"con_id": con, "symbol": sym, "class": cls, "core": core, "swing": swing, "intraday": "0", "intraday_quota": "0",
            "swing_cash": "0", "intraday_cash": "0", "stop_anchor": anchor, "swing_entry": entry, "broker_avg_cost": cost}


def q(px):
    return {"last": px, "bid": None, "ask": None, "last_close": px, "last_valid": px, "status": "realtime", "stale": False}


def base(cash, nav, abc, weights, positions, quotes, fee_order="0", as_of="2026-03-09T15:00:00Z"):
    return {"as_of_utc": as_of, "market_open": True, "account_cash": cash, "pending_buy_reservation": "0", "borrowed": "0",
            "broker_net_liquidation": nav, "target": {"version": 1, "abc": abc, "weights": weights}, "frozen": [],
            "frozen_allocation": "cash_placeholder", "positions": positions, "quotes": quotes,
            "fees": {"per_order": fee_order, "per_share": "0"}, "config_overrides": {}}


S = []

# ---------------------------------------------------------------- TD-PF-17（07 §1.4 算例 A）
S.append(dict(
    file="td-pf-17-multi-round-negative-deduction.json", id="TD-PF-17",
    title="PF-10③ 多轮负值扣减（07 §1.4 算例 A）：B 类 X 先为负，按剩余权重扣减后 Y 也变负 → 承担集合 S = {Z, W}；精确计算、最后一次取整 → Z、W 各 8,250.0000、各买 100 股（每轮取整的旧算法得 8,249.9999、买 99 股）",
    covers={"req": ["PF-10.AC1", "PF-10.AC2", "PF-10.AC3"], "ex": ["EX-PF-06"]},
    calc=[
        "依据：07-p0-fix-round-decisions §1.4（#4 裁决：先定承担集合 S，精确有理数计算，最后一次取整；CASH 与权重 0 的成员不承担）+ 06 Q-27",
        "NAV = 40,000(SPY Core 80×500) + 5,000(X Swing 50×100) + 8,500(Y Swing 85×100) + 15,000(TLT Core 150×100) + 31,500(现金) = 100,000；券商 100,000；Z、W 无持仓（股数 0，列在 positions 中以提供价格 82.5）",
        "最小交易额 = max(200, 100,000×0.2%) = 200；现金缓冲 = max(500, 100,000×0.5%) = 500",
        "类目标：A 40,000；B 30,000；C 30,000。当前：A 40,000；B 5,000 + 8,500 = 13,500；C 15,000 + 31,500 = 46,500",
        "B 成员目标：X 30,000×10% = 3,000；Y 9,000；Z 9,000；W 9,000。非 Core：X 5,000、Y 8,500、Z 0、W 0",
        "raw = 成员目标 − 非 Core：X −2,000；Y +500；Z 9,000；W 9,000 → Z₀ = {X}（X 标 LAYER_OVERWEIGHT）",
        "第 0 轮：A₀ = {Y, Z, W}，W₀ = 0.9，D₀ = 2,000 → x_Y = 500 − 2,000×0.3÷0.9 = −166.666… < 0 → Z₁ = {X, Y}（Y 的 raw ≥ 0，不标 LAYER_OVERWEIGHT）",
        "第 1 轮：A₁ = {Z, W}，W₁ = 0.6，D₁ = −(−2,000 + 500) = 1,500 → x_Z = x_W = 9,000 − 1,500×0.3÷0.6 = 8,250 ≥ 0 → S = {Z, W}",
        "取整（只此一次）：扣减额 round(1,500×0.3÷0.6) = 750.0000 → final：X 0、Y 0、Z 8,250.0000、W 8,250.0000",
        "股数：Z d = 8,250 ÷ 82.5 − 0 = 100（整数）→ 买 100 = 8,250（≥ 200）；W 同；X、Y final 0 且 Core 0 → d = 0 无订单、无原因；SPY d = 40,000÷500 − 80 = 0；TLT 15,000÷100 − 150 = 0",
        "C 类：TLT 50% → 15,000；CASH 50% → 15,000（≥ 缓冲 500，不提升）",
        "现金核对（Q-17）：可用 = 31,500 + 0 − 500 = 31,000 ≥ 买入 16,500 + 手续费 0 → 无缺口",
        "计划后：A 40,000；B 5,000 + 8,500 + 8,250 + 8,250 = 30,000；C = 15,000 + (31,500 − 16,500) = 30,000；合计 100,000；三类偏离 0",
        "原因：X [LAYER_OVERWEIGHT]；Y、Z、W []；B 类 = 成员并集 [LAYER_OVERWEIGHT]；A、C 成员并集为空且偏离 < 1pp → []",
        "对照（每轮取整的旧实现 / 变异 M:PF10-10）：旧实现第 0 轮扣 666.6667、第 1 轮扣 83.3334 → Z = W = 8,249.9999 → d = 99.99999 → 买 99；若 Y 不退出承担集合（只做一轮）→ Z = W = 8,333.3333 → 买 101，Y final 为负。本样本能区分"
    ],
    input=base("31500", "100000", {"A": 40, "B": 30, "C": 30},
               {"A": [{"member": 900001701, "percent": 100}],
                "B": [{"member": 900001702, "percent": 10}, {"member": 900001703, "percent": 30},
                      {"member": 900001704, "percent": 30}, {"member": 900001705, "percent": 30}],
                "C": [{"member": 900001706, "percent": 50}, {"member": "CASH", "percent": 50}]},
               [pos(900001701, "SPY*", "A", core="80", anchor="480", cost="480"),
                pos(900001702, "X*", "B", swing="50", anchor="95", entry="95"),
                pos(900001703, "Y*", "B", swing="85", anchor="95", entry="95"),
                pos(900001704, "Z*", "B"),
                pos(900001705, "W*", "B"),
                pos(900001706, "TLT*", "C", core="150", anchor="98", cost="98")],
               {"900001701": q("500"), "900001702": q("100"), "900001703": q("100"), "900001704": q("82.5"),
                "900001705": q("82.5"), "900001706": q("100")}),
    check={"Z_final": "8250", "W_final": "8250", "Z_shares": 100}))

# ---------------------------------------------------------------- TD-PF-18 / 19（07 A4-03 / A4-04，NVDA 价格按 §4.6 调整，见 calculation）
ADJ = ("与 07 A4-03/A4-04 原数字的差异（Agent4，须 Agent1 确认）：07 写的 NVDA 100 股 @500 使 NAV = 100,495，§4.6 现金缓冲 = max(500, 100,495×0.5%) = 502.4750"
       "（不是 500），可用现金 = 995 − 502.475 = 492.525，TD-PF-19 的缺口为 2.475 而不是 0，无法检验'缺口恰好为 0'。为保持 07 的意图与关键数字（缓冲 500、可用 495、"
       "SPY 买 1 股 495、NVDA INTEGER_SHARES、CASH 0 → 500、缺口 1 / 0），把 NVDA 价格改为 495.05（100 股 = 49,505），NAV = 100,000")


def fee_case(fid, fname, fee, title, gap_line, reason_lines, after_line):
    return dict(
        file=fname, id=fid, title=title,
        covers={"req": ["PF-10.AC1", "PF-10.AC3", "PF-05.AC3"], "ex": []},
        calc=[
            "依据：06 Q-17（计划阶段不缩减买单，现金缺口 > 0 标 CASH_INSUFFICIENT）、PF-10⑥（预估手续费计入现金需求）、Q-04 算例 3（C 只有 CASH）",
            ADJ,
            "NAV = 49,500(SPY 100×495) + 49,505(NVDA 100×495.05) + 995(现金) = 100,000；券商 100,000",
            "最小交易额 200；现金缓冲 500；FakeFeeEstimator 每单 " + fee + "、每股 0",
            "A 目标 50,000 → SPY d = 50,000/495 − 100 = 1.010101… → floor 1 → 买 1 = 495（≥ 200），手续费 " + fee,
            "B 目标 50,000 → NVDA d = 50,000/495.05 − 100 = 0.999899… → floor 0 → 买不起 1 股 → INTEGER_SHARES",
            "C 目标 0 → CASH 目标 0 < 缓冲 500 → 提升到 500；C 类无其他成员可扣 → C 超出目标 500（Q-04 算例 3）；note 非空",
            gap_line,
        ] + reason_lines + [after_line],
        input=base("995", "100000", {"A": 50, "B": 50, "C": 0},
                   {"A": [{"member": int(fid[-2:]) * 100 + 900000001, "percent": 100}],
                    "B": [{"member": int(fid[-2:]) * 100 + 900000002, "percent": 100}],
                    "C": [{"member": "CASH", "percent": 100}]},
                   [pos(int(fid[-2:]) * 100 + 900000001, "SPY*", "A", core="100", anchor="480", cost="480"),
                    pos(int(fid[-2:]) * 100 + 900000002, "NVDA*", "B", core="100", anchor="450", cost="450")],
                   {str(int(fid[-2:]) * 100 + 900000001): q("495"), str(int(fid[-2:]) * 100 + 900000002): q("495.05")},
                   fee_order=fee))


S.append(fee_case("TD-PF-18", "td-pf-18-fee-causes-cash-gap.json", "1",
                  "手续费造成现金缺口（07 A4-03，M:PF10-09）：可用现金 495 恰好够买 SPY 1 股 495，加上手续费 1.00 后需求 496 → 缺口 1 > 0 → CASH_INSUFFICIENT",
                  "现金核对（Q-17、PF-10⑥）：可用 = 自由现金 995 + 卖出净额 0 − 缓冲 500 = 495；需求 = 495 + 手续费 1 = 496；缺口 = 496 − 495 = 1 > 0 → 买单股数不变；SPY 原因 [CASH_INSUFFICIENT]（若需求不计手续费：495 − 495 = 0，不会标——变异 M:PF10-09 会漏掉）",
                  ["原因：SPY [CASH_INSUFFICIENT]；NVDA [INTEGER_SHARES]；A 类 = [CASH_INSUFFICIENT]；B 类 = [INTEGER_SHARES]",
                   "计划后：A 49,500 + 495 = 49,995；B 49,505；C = 995 − 495 − 1 = 499；合计 99,999（手续费离开组合）",
                   "偏离：A |49,995/99,999 → 0.499955 − 0.5| = 0.000045；B |0.495055 − 0.5| = 0.004945；C |0.004990 − 0| = 0.00499；C 成员并集为空且 < 1pp → []"],
                  "total_estimated_fee = 1；CASH 计划后 499（07：计划后 CASH 499）"))
S.append(fee_case("TD-PF-19", "td-pf-19-cash-gap-exactly-zero.json", "0",
                  "现金缺口恰好为 0（07 A4-04，M:PF10-07）：同 TD-PF-18 但手续费 0 → 需求 495 = 可用 495 → 缺口 0，不标 CASH_INSUFFICIENT",
                  "现金核对（Q-17）：可用 = 995 + 0 − 500 = 495；需求 = 495 + 0 = 495；缺口 = 495 − 495 = 0，不是 > 0 → **不**标 CASH_INSUFFICIENT（变异 M:PF10-07 把 > 改成 ≥ 会误标）",
                  ["原因：SPY []；NVDA [INTEGER_SHARES]；A 类：成员并集为空，偏离 < 1pp → []；B 类 [INTEGER_SHARES]",
                   "计划后：A 49,995；B 49,505；C = 995 − 495 = 500；合计 100,000",
                   "偏离：A |0.49995 − 0.5| = 0.00005；B |0.49505 − 0.5| = 0.00495；C |0.005 − 0| = 0.005；C 成员并集为空且 < 1pp → []"],
                  "total_estimated_fee = 0；CASH 计划后 500（07：计划后 CASH 500）"))

# ---------------------------------------------------------------- TD-PF-20（07 A4-05）
S.append(dict(
    file="td-pf-20-deviation-exactly-1pp.json", id="TD-PF-20",
    title="计划后偏离恰好 1 个百分点（07 A4-05，M:PF10-12、Q-27⑥）：A 高价股买不起 1 股 → A 偏离 1.000000pp [INTEGER_SHARES]；C 只有 CASH，偏离 1.000000pp 且成员无原因 → 取其他类成员原因并集 [INTEGER_SHARES]；空计划",
    covers={"req": ["PF-10.AC1", "PF-10.AC3"], "ex": []},
    calc=[
        "依据：PF-10⑧（任一类计划后偏离 ≥ 1 个百分点必须带原因，含等于）、06 Q-27⑥（类别成员并集为空且偏离 ≥ 1pp → 取其他类成员原因并集，仍空 → INTEGER_SHARES）",
        "NAV = 39,000(H Core 19.5×2,000) + 30,000(B1 Core 300×100) + 31,000(现金) = 100,000；券商 100,000",
        "最小交易额 200；现金缓冲 500",
        "A 目标 40,000 → H d = 40,000/2,000 − 19.5 = 0.5 → floor 0 → 买不起 1 股 → INTEGER_SHARES；无订单",
        "B 目标 30,000 → B1 d = 30,000/100 − 300 = 0",
        "C 目标 30,000 → CASH 30,000（≥ 500，不提升）；CASH 无股数",
        "计划为空（is_empty = true）；计划后 = 计划前：A 39,000、B 30,000、C 31,000，合计 100,000",
        "偏离：A |0.39 − 0.40| = 0.010000（恰好 1pp）；B 0；C |0.31 − 0.30| = 0.010000（恰好 1pp）",
        "原因：A 成员并集 [INTEGER_SHARES]；B []（偏离 0）；C 成员并集为空且偏离 = 1pp（≥ 含等于）→ 取 A、B 成员并集 = [INTEGER_SHARES]（变异 M:PF10-12 把 ≥ 改成 > 会得 []）"
    ],
    input=base("31000", "100000", {"A": 40, "B": 30, "C": 30},
               {"A": [{"member": 900002001, "percent": 100}],
                "B": [{"member": 900002002, "percent": 100}],
                "C": [{"member": "CASH", "percent": 100}]},
               [pos(900002001, "HIGH*", "A", core="19.5", anchor="1900", cost="1900"),
                pos(900002002, "B1*", "B", core="300", anchor="95", cost="95")],
               {"900002001": q("2000"), "900002002": q("100")})))

# ---------------------------------------------------------------- TD-PF-21（07 A4-08）
S.append(dict(
    file="td-pf-21-all-classes-down.json", id="TD-PF-21",
    title="三类同跌（07 A4-08，§6.3、EX-PF-07 的同跌版本）：TD-PF-08 的持仓股数不变、价格统一下跌 10%，各类仍在目标上 → 计划为空",
    covers={"req": ["PF-10.AC1", "PF-20"], "ex": ["EX-PF-07"]},
    calc=[
        "与 TD-PF-08 相同的持仓股数（SPY 110、TSLA 44、NVDA 132、TLT 297）与权重；TD-PF-08 的价格 400/300/150/100 统一下跌 10% → 360/270/135/90",
        "现金 = C 类 CASH 成员的目标 2,970（TD-PF-08 的 3,300 同比 −10%，使 C 类的 CASH 成员同样在目标上；现金本身不会因下跌减少，本样本只验证'各类都在目标时 Planner 给出空计划'，同 TD-PF-08 的说明）",
        "跌后：SPY 110×360 = 39,600；TSLA 44×270 = 11,880；NVDA 132×135 = 17,820；TLT 297×90 = 26,730；现金 2,970；NAV = 99,000；券商 99,000",
        "类别：A 39,600（40%）、B 29,700（30%）、C 26,730 + 2,970 = 29,700（30%）",
        "最小交易额 = max(200, 99,000×0.2% = 198) = 200；现金缓冲 = max(500, 99,000×0.5% = 495) = 500",
        "成员目标：SPY 39,600；TSLA 29,700×40% = 11,880；NVDA 29,700×60% = 17,820；TLT 29,700×90% = 26,730；CASH 29,700×10% = 2,970（≥ 500，不提升）",
        "全部 d = 0（39,600/360 − 110 = 0；11,880/270 − 44 = 0；17,820/135 − 132 = 0；26,730/90 − 297 = 0）→ 计划为空；计划后 = 计划前；偏离全 0；原因全空"
    ],
    input=base("2970", "99000", {"A": 40, "B": 30, "C": 30},
               {"A": [{"member": 900002101, "percent": 100}],
                "B": [{"member": 900002102, "percent": 40}, {"member": 900002103, "percent": 60}],
                "C": [{"member": 900002104, "percent": 90}, {"member": "CASH", "percent": 10}]},
               [pos(900002101, "SPY*", "A", core="110", anchor="363.6364", cost="363.6364"),
                pos(900002102, "TSLA*", "B", core="44", anchor="272.7273", cost="272.7273"),
                pos(900002103, "NVDA*", "B", core="132", anchor="136.3636", cost="136.3636"),
                pos(900002104, "TLT*", "C", core="297", anchor="90", cost="90")],
               {"900002101": q("360"), "900002102": q("270"), "900002103": q("135"), "900002104": q("90")},
               as_of="2026-03-10T15:00:00Z")))

for s in S:
    plan, info = compute(s["input"])
    print(s["id"], json.dumps(info, ensure_ascii=False))
    doc = {"id": s["id"], "version": 1, "title": s["title"], "source": "manual", "reviewed_by": "Agent4", "second_review": None,
           "covers": s["covers"], "calculation": s["calc"], "input": s["input"],
           "expected": {"result": "ok", "plan": plan}}
    text = json.dumps(doc, ensure_ascii=False, indent=2) + "\n"
    open(os.path.join(OUT, s["file"]), "w", encoding="utf-8").write(text)
