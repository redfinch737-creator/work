#!/usr/bin/env python3
"""TD-BAR-01 v2 生成脚本（TST-07：生成方法 = 本脚本，确定性公式，无随机数）。作者：Agent4，2026-11-29。

3 个虚构标的 × 5 个交易日（2026-03-05、03-06、03-09、03-10、03-11，跨夏令时开始日 2026-03-08）× 每日 390 根 1 分钟 bar。
全部价格用整数 raw（× 10⁴）计算后再格式化，避免浮点误差。

公式（i = 当日第 i 根 bar，0..389；d = 第 d 个交易日，0..4）：
  FAKEA（≥ 1 美元，最小价位 0.01）：d = 0、1 下跌，d = 2 起跳空高开后上涨（均线交叉）。
      d = 0：日开盘 10.00，close(i) = 10.00 − 0.01 × floor((i + 1) / 5)
      d = 1：日开盘 = 前日收盘，close(i) = 日开盘 − 0.01 × floor((i + 1) / 5)
      d = 2：**跳空**：日开盘 = 前日收盘 + 0.50；close(i) = 日开盘 + 0.01 × floor((i + 1) / 5)
      d = 3、4：日开盘 = 前日收盘，close(i) = 日开盘 + 0.01 × floor((i + 1) / 5)
      open(i) = 第 0 根为日开盘，其余为 close(i − 1)；high = max(open, close) + 0.01；low = min(open, close) − 0.01
  FAKEB（100 美元附近）：三角波，周期 40 根：tri(i) = i mod 40 ≤ 20 ? i mod 40 : 40 − i mod 40（0..20）
      close(i) = 100.00 + 0.025 × tri(i) → 100.0000..100.5000；open(i) = close(i − 1)（第 0 根 = 100.0000）
      high = max(open, close)，low = min(open, close)：**恰好触及限价 100.50**（每个周期峰值 high = 100.5000，不超过）；
      例外：d = 3（2026-03-10）第 200 根 high = 100.5100（**穿过 1 个最小价位**）
  FAKEC（< 1 美元，最小价位 0.0001）：close(i) = 0.5000 + 0.0001 × ((i mod 20) − 10)，open(i) = close(i − 1)（第 0 根 = 0.5000），
      high = max + 0.0001，low = min − 0.0001
  volume：FAKEA 1000 + 10 × (i mod 7)；FAKEB 500 + 5 × (i mod 3)；FAKEC 20000 + 100 × (i mod 11)
期望合成（DAT-02，P1b 使用）：5 分钟线（O = 首根 open、H = 最高、L = 最低、C = 末根 close、V = 合计）与日线，同列格式。
用法：python3 generate_td_bar_01.py <输出目录>
"""
import datetime as dt
import sys
from pathlib import Path

DAYS = [dt.date(2026, 3, 5), dt.date(2026, 3, 6), dt.date(2026, 3, 9), dt.date(2026, 3, 10), dt.date(2026, 3, 11)]
DST_START = dt.date(2026, 3, 8)
SYMS = [(900000001, "FAKEA"), (900000002, "FAKEB"), (900000003, "FAKEC")]


def fmt(raw):
    sign = "-" if raw < 0 else ""
    raw = abs(raw)
    return f"{sign}{raw // 10000}.{raw % 10000:04d}"


def open_utc(day):
    hours = 13 if day >= DST_START else 14  # 09:30 EDT = 13:30Z；09:30 EST = 14:30Z
    return dt.datetime(day.year, day.month, day.day, hours, 30)


def bars():
    out = {sym: [] for _, sym in SYMS}
    prev_close_a = None
    for d, day in enumerate(DAYS):
        t0 = open_utc(day)
        # FAKEA
        if d == 0:
            day_open = 100000
        elif d == 2:
            day_open = prev_close_a + 5000
        else:
            day_open = prev_close_a
        direction = -1 if d < 2 else 1
        o = day_open
        for i in range(390):
            c = day_open + direction * 100 * ((i + 1) // 5)
            out["FAKEA"].append((t0 + dt.timedelta(minutes=i), o, max(o, c) + 100, min(o, c) - 100, c, 1000 + 10 * (i % 7)))
            o = c
        prev_close_a = o
        # FAKEB
        o = 1000000
        for i in range(390):
            k = i % 40
            tri = k if k <= 20 else 40 - k
            c = 1000000 + 250 * tri
            hi, lo = max(o, c), min(o, c)
            if d == 3 and i == 200:
                hi = 1005100
            out["FAKEB"].append((t0 + dt.timedelta(minutes=i), o, hi, lo, c, 500 + 5 * (i % 3)))
            o = c
        # FAKEC
        o = 5000
        for i in range(390):
            c = 5000 + ((i % 20) - 10)
            out["FAKEC"].append((t0 + dt.timedelta(minutes=i), o, max(o, c) + 1, min(o, c) - 1, c, 20000 + 100 * (i % 11)))
            o = c
    return out


def aggregate(rows, size):
    res = []
    for k in range(0, len(rows), size):
        grp = rows[k:k + size]
        res.append((grp[0][0], grp[0][1], max(r[2] for r in grp), min(r[3] for r in grp), grp[-1][4], sum(r[5] for r in grp)))
    return res


def write(path, size_label, data):
    lines = ["con_id,symbol,bar_size,start_utc,open,high,low,close,volume"]
    for con, sym in SYMS:
        for t, o, h, l, c, v in data[sym]:
            lines.append(f"{con},{sym},{size_label},{t.strftime('%Y-%m-%dT%H:%M:%SZ')},{fmt(o)},{fmt(h)},{fmt(l)},{fmt(c)},{v}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return len(lines) - 1


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent
    b = bars()
    for sym, rows in b.items():
        for r in rows:
            assert r[3] <= min(r[1], r[4]) and r[2] >= max(r[1], r[4]) and r[3] > 0, (sym, r)
    n1 = write(out / "td-bar-01.v2.csv", "1m", b)
    n5 = write(out / "td-bar-01.expected-5m.v2.csv", "5m", {s: aggregate(r, 5) for s, r in b.items()})
    nd = write(out / "td-bar-01.expected-1d.v2.csv", "1d", {s: aggregate(r, 390) for s, r in b.items()})
    print(f"1m {n1} 行，5m {n5} 行，1d {nd} 行")


if __name__ == "__main__":
    main()
