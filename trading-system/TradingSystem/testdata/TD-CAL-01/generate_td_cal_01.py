#!/usr/bin/env python3
"""TD-CAL-01 v2 生成脚本（TST-07：生成方法 = 本脚本，无随机数）。作者：Agent4，2026-11-29。

两份独立来源互相核对，任何不一致都让脚本失败（不写文件）：
  来源 A：规则推算（NYSE Rule 7.2 的节假日规则 + 复活节算法 + 周六 / 周日顺延规则 + 已知临时休市）
  来源 B：逐年手工抄录的 NYSE 公告（2020–2027 节假日与 13:00 提前收盘日；2026–2027 已与
          NYSE Group 2025-12-23 新闻稿 "2026, 2027 and 2028 Holiday and Early Closings Calendar" 核对）
UTC 换算只用美国夏令时规则（2007 起：3 月第 2 个周日 02:00 → 11 月第 1 个周日 02:00），与被测代码无关。

输出：
  td-cal-01.v2.csv                    逐日预期表（2020-01-01..2027-12-31 每个日历日，含周末）
  nyse-exceptions-2020-2027.v1.csv    同一来源写成"内置日历数据文件"格式（只列例外日），作为 DataTradingCalendar 的测试输入
用法：python3 generate_td_cal_01.py <输出目录>
"""
import datetime as dt
import sys
from pathlib import Path

FIRST, LAST = dt.date(2020, 1, 1), dt.date(2027, 12, 31)


# ---------------- 来源 A：规则 ----------------
def nth_weekday(y, m, weekday, n):
    d = dt.date(y, m, 1)
    d += dt.timedelta((weekday - d.weekday()) % 7)
    return d + dt.timedelta(weeks=n - 1)


def last_weekday(y, m, weekday):
    d = dt.date(y, m + 1, 1) - dt.timedelta(1) if m < 12 else dt.date(y, 12, 31)
    return d - dt.timedelta((d.weekday() - weekday) % 7)


def easter(y):  # Anonymous Gregorian algorithm
    a, b, c = y % 19, y // 100, y % 100
    d, e = b // 4, b % 4
    f = (b + 8) // 25
    g = (b - f + 1) // 3
    h = (19 * a + b - d - g + 15) % 30
    i, k = c // 4, c % 4
    l = (32 + 2 * e + 2 * i - h - k) % 7
    m = (a + 11 * h + 22 * l) // 451
    month = (h + l - 7 * m + 114) // 31
    day = ((h + l - 7 * m + 114) % 31) + 1
    return dt.date(y, month, day)


def observed(d, new_year=False):
    if d.weekday() == 6:
        return d + dt.timedelta(1)
    if d.weekday() == 5:
        return None if new_year else d - dt.timedelta(1)  # NYSE：元旦逢周六不在前一个周五补休
    return d


def rule_holidays(y):
    h = {}
    ny = observed(dt.date(y, 1, 1), new_year=True)
    if ny:
        h[ny] = "New Year's Day"
    h[nth_weekday(y, 1, 0, 3)] = "Martin Luther King Jr. Day"
    h[nth_weekday(y, 2, 0, 3)] = "Washington's Birthday"
    h[easter(y) - dt.timedelta(2)] = "Good Friday"
    h[last_weekday(y, 5, 0)] = "Memorial Day"
    if y >= 2022:
        h[observed(dt.date(y, 6, 19))] = "Juneteenth"
    h[observed(dt.date(y, 7, 4))] = "Independence Day"
    h[nth_weekday(y, 9, 0, 1)] = "Labor Day"
    h[nth_weekday(y, 11, 3, 4)] = "Thanksgiving Day"
    h[observed(dt.date(y, 12, 25))] = "Christmas Day"
    return h


def rule_early_closes(y):
    e = {}
    e[nth_weekday(y, 11, 3, 4) + dt.timedelta(1)] = "Day after Thanksgiving"
    jul3 = dt.date(y, 7, 3)
    if jul3.weekday() < 5 and observed(dt.date(y, 7, 4)) == dt.date(y, 7, 4):  # 7/4 当天休市、7/3 为工作日
        e[jul3] = "Day before Independence Day"
    dec24 = dt.date(y, 12, 24)
    if dec24.weekday() < 5 and observed(dt.date(y, 12, 25)) == dt.date(y, 12, 25):
        e[dec24] = "Christmas Eve"
    return e


SPECIAL_CLOSURES = {dt.date(2025, 1, 9): "National Day of Mourning (President Carter)"}

# ---------------- 来源 B：NYSE 公告逐年抄录 ----------------
D = dt.date
NYSE_HOLIDAYS = {
    2020: [D(2020, 1, 1), D(2020, 1, 20), D(2020, 2, 17), D(2020, 4, 10), D(2020, 5, 25), D(2020, 7, 3), D(2020, 9, 7), D(2020, 11, 26), D(2020, 12, 25)],
    2021: [D(2021, 1, 1), D(2021, 1, 18), D(2021, 2, 15), D(2021, 4, 2), D(2021, 5, 31), D(2021, 7, 5), D(2021, 9, 6), D(2021, 11, 25), D(2021, 12, 24)],
    2022: [D(2022, 1, 17), D(2022, 2, 21), D(2022, 4, 15), D(2022, 5, 30), D(2022, 6, 20), D(2022, 7, 4), D(2022, 9, 5), D(2022, 11, 24), D(2022, 12, 26)],
    2023: [D(2023, 1, 2), D(2023, 1, 16), D(2023, 2, 20), D(2023, 4, 7), D(2023, 5, 29), D(2023, 6, 19), D(2023, 7, 4), D(2023, 9, 4), D(2023, 11, 23), D(2023, 12, 25)],
    2024: [D(2024, 1, 1), D(2024, 1, 15), D(2024, 2, 19), D(2024, 3, 29), D(2024, 5, 27), D(2024, 6, 19), D(2024, 7, 4), D(2024, 9, 2), D(2024, 11, 28), D(2024, 12, 25)],
    2025: [D(2025, 1, 1), D(2025, 1, 20), D(2025, 2, 17), D(2025, 4, 18), D(2025, 5, 26), D(2025, 6, 19), D(2025, 7, 4), D(2025, 9, 1), D(2025, 11, 27), D(2025, 12, 25)],
    2026: [D(2026, 1, 1), D(2026, 1, 19), D(2026, 2, 16), D(2026, 4, 3), D(2026, 5, 25), D(2026, 6, 19), D(2026, 7, 3), D(2026, 9, 7), D(2026, 11, 26), D(2026, 12, 25)],
    2027: [D(2027, 1, 1), D(2027, 1, 18), D(2027, 2, 15), D(2027, 3, 26), D(2027, 5, 31), D(2027, 6, 18), D(2027, 7, 5), D(2027, 9, 6), D(2027, 11, 25), D(2027, 12, 24)],
}
NYSE_EARLY = {
    2020: [D(2020, 11, 27), D(2020, 12, 24)],
    2021: [D(2021, 11, 26)],
    2022: [D(2022, 11, 25)],
    2023: [D(2023, 7, 3), D(2023, 11, 24)],
    2024: [D(2024, 7, 3), D(2024, 11, 29), D(2024, 12, 24)],
    2025: [D(2025, 7, 3), D(2025, 11, 28), D(2025, 12, 24)],
    2026: [D(2026, 11, 27), D(2026, 12, 24)],
    2027: [D(2027, 11, 26)],
}


# ---------------- 美东 → UTC ----------------
def dst_window(y):
    start = nth_weekday(y, 3, 6, 2)  # 3 月第 2 个周日
    end = nth_weekday(y, 11, 6, 1)   # 11 月第 1 个周日
    return start, end


def is_edt(d):  # 09:30 ET 时是否夏令时（切换在 02:00，因此按日期判断即可）
    s, e = dst_window(d.year)
    return s <= d < e


def et_to_utc(d, hh, mm):
    off = 4 if is_edt(d) else 5
    return dt.datetime(d.year, d.month, d.day, hh, mm) + dt.timedelta(hours=off)


def iso(t):
    return t.strftime("%Y-%m-%dT%H:%M:%SZ")


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent
    hol, early = {}, {}
    for y in range(2020, 2028):
        a_h, a_e = rule_holidays(y), rule_early_closes(y)
        if sorted(a_h) != sorted(NYSE_HOLIDAYS[y]):
            sys.exit(f"{y} 节假日不一致：规则 {sorted(a_h)} vs 公告 {NYSE_HOLIDAYS[y]}")
        if sorted(a_e) != sorted(NYSE_EARLY[y]):
            sys.exit(f"{y} 提前收盘日不一致：规则 {sorted(a_e)} vs 公告 {NYSE_EARLY[y]}")
        hol.update(a_h)
        early.update(a_e)

    rows = ["date_et,kind,open_utc,close_utc,dst,note"]
    exc = ["# nyse-calendar TD-CAL-01 test input v1 (Agent4 2026-11-29), coverage 2020-01-01..2027-12-31, reviewed-by pending",
           "date,kind,close_et,note"]
    d = FIRST
    while d <= LAST:
        dst = "1" if is_edt(d) else "0"
        if d in SPECIAL_CLOSURES:
            rows.append(f"{d},SPECIAL_CLOSURE,,,{dst},{SPECIAL_CLOSURES[d]}")
            exc.append(f"{d},SPECIAL_CLOSURE,,{SPECIAL_CLOSURES[d]}")
        elif d.weekday() >= 5:
            note = ""
            if d == dst_window(d.year)[0]:
                note = "DST starts 02:00 ET"
            elif d == dst_window(d.year)[1]:
                note = "DST ends 02:00 ET"
            rows.append(f"{d},WEEKEND,,,{dst},{note}")
        elif d in hol:
            rows.append(f"{d},HOLIDAY,,,{dst},{hol[d]}")
            exc.append(f"{d},HOLIDAY,,{hol[d]}")
        elif d in early:
            rows.append(f"{d},EARLY_CLOSE,{iso(et_to_utc(d, 9, 30))},{iso(et_to_utc(d, 13, 0))},{dst},{early[d]}")
            exc.append(f"{d},EARLY_CLOSE,13:00,{early[d]}")
        else:
            rows.append(f"{d},REGULAR,{iso(et_to_utc(d, 9, 30))},{iso(et_to_utc(d, 16, 0))},{dst},")
        d += dt.timedelta(1)
    (out / "td-cal-01.v2.csv").write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    (out / "nyse-exceptions-2020-2027.v1.csv").write_text("\n".join(exc) + "\n", encoding="utf-8", newline="\n")
    print(f"td-cal-01.v2.csv: {len(rows) - 1} 行；nyse-exceptions-2020-2027.v1.csv: {len(exc) - 2} 个例外日")


if __name__ == "__main__":
    main()
