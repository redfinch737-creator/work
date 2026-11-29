# 内置交易日历数据文件（ARC-03、§8 第 9 项）

- 格式：见 `../TradingCalendar.h` 文件头（只列例外日；其余周一至周五 = Regular 09:30–16:00 ET）。
- 覆盖：2000-01-01 至当年 +1 年；**每年人工更新一次并评审**（ARC-03）。整理：Agent2；评审：Agent3（§8 第 9 项）。
- 本目录当前只有 `nyse-calendar.sample.csv`（几行示例，用于说明格式），**不是**正式数据。正式文件 `nyse-calendar.csv` 待 Agent2 整理。
- 运行时由 TradingInfra / TradingApp 读取文件字节交给 `ts::ParseCalendarCsv`；TradingCore 不做文件 IO 路径假设。
- 与测试预期表 `testdata/TD-CAL-01/` 是两份独立来源，测试用后者校验前者。
