#pragma once
/// @file Ledger.h
/// @brief 账本记录与"规范化账本导出"（NFR-04、ARC-04.AC1、ARC-05.AC3）。
///
/// NFR-04 规范化账本导出的定义（本文件是唯一定义处；变更须走 §9 第 6 条）：
/// - 编码 UTF-8（无 BOM），换行 LF，文件末尾有一个 LF；字段分隔符 ','；文本字段不含 ',' 与换行（写入前校验，违反则返回错误）。
/// - 分为 4 节，按顺序输出，每节以 "#section <名称>" 一行开头，紧跟表头行：
///   1. orders：order_id,source,instrument,side,total_qty,filled_qty,status,warning,pending_verification
///      排序键 = order_id 升序
///   2. fills：order_id,fill_seq,exec_id,time_utc,instrument,side,qty,price,commission,layer
///      排序键 = (order_id, fill_seq) 升序；fill_seq = 该订单内按记账顺序从 1 编号
///   3. positions：instrument,class,core,swing,intraday,intraday_quota,swing_cash,intraday_cash,intraday_unsettled_cash,stop_anchor,swing_entry
///      （intraday_unsettled_cash 由 06 IR-03 增加）
///      排序键 = instrument(conId) 升序
///   4. cash：account_cash,pending_buy_reservation,borrowed
/// - 定点数用 Fixed::ToString（固定小数位）；可空字段为空串；布尔为 0/1；时间为 ToIso8601；枚举为 ToString 的英文名
///   （source 列 = ToString(OrderSource)，如 Rebalance，06 C-03）。
/// - **账本中没有 double 字段**（ARC-05.AC3）：LedgerColumns() 列出全部列及其类型，测试断言其中无 Double。

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "domain/common/Result.h"
#include "domain/numeric/FixedPoint.h"
#include "domain/order/OrderStateMachine.h"
#include "domain/portfolio/Position.h"
#include "domain/time/Time.h"

namespace ts {

struct LedgerFill {
  OrderId orderId{0};
  int fillSeq{0};
  std::string execId;
  TimestampUtc time{};
  InstrumentId instrument{};
  Side side{Side::Buy};
  Quantity qty{};
  Price price{};
  std::optional<Money> commission;
  Layer layer{Layer::Core};
};

struct LedgerCash {
  Money accountCash{};
  Money pendingBuyReservation{};
  Money borrowed{};
};

/// @brief 账本（内存态）。
struct Ledger {
  std::vector<OrderRecord> orders;
  std::vector<LedgerFill> fills;
  std::vector<InstrumentPosition> positions;
  LedgerCash cash{};
};

/// @brief 账本列的存储类型（ARC-05.AC3 检查用；P1b 的 SQLite 表结构也必须与之一致）。
enum class LedgerColumnType : std::uint8_t { Int64, FixedMoney, FixedPrice, FixedQuantity, FixedRatio, Text, Bool, TimestampMs, Double };

struct LedgerColumnInfo {
  std::string_view section;  ///< orders / fills / positions / cash
  std::string_view column;
  LedgerColumnType type{LedgerColumnType::Text};
};

/// @brief 全部账本列（顺序 = 导出顺序）。@req ARC-05.AC3（无 Double）
std::span<const LedgerColumnInfo> LedgerColumns() noexcept;

/// @brief 生成规范化账本导出文本（格式见文件头）。
/// @return 失败：InvalidArgument（文本字段含 ',' 或换行；fills 中 fill_seq 不连续）
/// @req NFR-04, NFR-04.AC1, ARC-04.AC1
Result<std::string> ExportCanonicalLedger(const Ledger& ledger);

}  // namespace ts
