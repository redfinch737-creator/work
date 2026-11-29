#!/usr/bin/env python3
"""A4-21：用 Python 任意精度整数独立计算 ARC-05 四个函数在边界值上的预期（生成 C++ 表）。"""
from fractions import Fraction as F

MAX = 2**63 - 1
MIN = -2**63
MODES = ["HalfAwayFromZero", "Floor", "Ceil", "TowardZero"]


def rnd(n, d, mode):
    x = F(n, d)
    fl = x.numerator // x.denominator
    if x == fl:
        return fl
    if mode == "Floor":
        return fl
    if mode == "Ceil":
        return fl + 1
    if mode == "TowardZero":
        return fl if x > 0 else fl + 1
    # half away from zero
    a = abs(x)
    q = a.numerator // a.denominator
    if 2 * (a - q) >= 1:
        q += 1
    return q if x > 0 else -q


def res(n, d, mode):
    if d == 0:
        return ("DIV0", 0)
    q = rnd(n, d, mode)
    if q > MAX or q < MIN:
        return ("OVF", 0)
    return ("OK", q)


def lit(v):
    if v == MAX:
        return "kMax"
    if v == MIN:
        return "kMin"
    if v == MAX - 1:
        return "kMax - 1"
    if v == MIN + 1:
        return "kMin + 1"
    if v == -MAX:
        return "-kMax"
    return f"{v}LL" if abs(v) > 2**31 else str(v)


rows = []
H = 2**32
muldiv = [(MAX, MAX, MAX), (MIN, MIN, MIN), (MAX, MAX, -MAX), (MAX, 2, 2), (MIN, 2, 2), (MIN, 2, -2), (MAX, 2, 1), (MIN, 1, -1),
          (MIN, -1, 1), (MAX, 3, 2), (MAX, 1, 2), (MAX, -1, 2), (MIN + 1, 1, 2), (5, 1, -2), (-5, 1, -2), (H - 1, H + 1, 2),
          (-(H - 1), H + 1, 2), (H - 1, H + 1, -2), (MAX, MAX, MIN), (MIN, MIN, MAX), (7, 3, 0)]
for a, b, d in muldiv:
    for m in MODES:
        rows.append(("MulDiv", (a, b, 0, 0, d), m, res(a * b, d, m)))
muladd = [(MAX, 2, 1, 1, 2), (-MAX, 2, -1, 1, 2), (MAX, MAX, MIN, MIN, MAX), (MAX, MAX, MIN, MIN, MIN), (MAX, MAX, -MAX, MAX, 7),
          (1, 1, 1, 1, 4), (-1, 1, -1, 1, 4), (2, 1, 3, 1, -2), (MIN, MIN, MAX, MAX, -MAX), (MAX, MAX, MAX, MAX, MAX),
          (MIN, 1, MIN, 1, 2), (MIN, 1, MIN, 1, -2), (1, 2, 3, 4, 0)]
for a, b, c, d, dv in muladd:
    for m in MODES:
        rows.append(("MulAddDiv", (a, b, c, d, dv), m, res(a * b + c * d, dv, m)))
cmp_ = [(MAX, MAX, MIN, MIN), (MIN, MIN, MIN, MIN), (MIN, 1, 1, MIN), (MIN, -1, MAX, 1), (MAX, -1, MIN, 1), (H, H, MAX, 2),
        (-1, MIN, MAX, 1), (3037000499, 3037000499, MAX, 1), (3037000500, 3037000500, MAX, 1), (MIN, MAX, MAX, MIN), (0, MIN, 0, MAX)]
for a, b, c, d in cmp_:
    l, r = a * b, c * d
    rows.append(("CompareProducts", (a, b, c, d, 0), "HalfAwayFromZero", ("CMP", (l > r) - (l < r))))
divr = [(MIN, -1), (MIN, 1), (MAX, -1), (MAX, 2), (MIN, 2), (MIN, -2), (MIN + 1, -2), (7, -2), (-7, -2), (MAX, MIN), (MIN, MAX),
        (MIN, MIN), (MAX, MAX), (1, MIN), (2**62, MAX), (2**62 - 1, MAX), (-(2**62), MAX), (5, 0)]
for n, d in divr:
    for m in MODES:
        rows.append(("DivRound", (n, d, 0, 0, 0), m, res(n, d, m)))

print("// clang-format off")
for fn, args, m, (kind, v) in rows:
    exp = {"OK": f"Expect::Value, {lit(v)}", "OVF": "Expect::Overflow, 0", "DIV0": "Expect::DivByZero, 0",
           "CMP": f"Expect::Value, {v}"}[kind]
    print(f"    {{Fn::{fn}, {{{', '.join(lit(x) for x in args)}}}, RoundingMode::{m}, {exp}}},")
print("// clang-format on")
print(len(rows), "rows")
