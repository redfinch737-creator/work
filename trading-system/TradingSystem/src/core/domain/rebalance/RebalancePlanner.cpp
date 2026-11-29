#include "domain/rebalance/RebalancePlanner.h"

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

#include "domain/numeric/Int128.h"
#include "domain/portfolio/IntraClassAllocation.h"

namespace ts {

// ============================================================================ FixedFeeEstimator（06 Q-18 / IR-01）
FixedFeeEstimator::FixedFeeEstimator(Price perShare, Money minPerOrder, Ratio maxPctOfValue)
    : perShare_(perShare), minPerOrder_(minPerOrder), maxPctOfValue_(maxPctOfValue) {}

Money FixedFeeEstimator::Estimate(InstrumentId /*instrument*/, Side /*side*/, std::int64_t shares, Price price) const {
  if (shares <= 0 || price <= Price{}) return Money{};
  // 每股 × 股数是精确的 10⁻⁴（Price raw × 整数股）；取最低后与"成交额 × 上限比例"精确比较，只在取上限时舍入一次
  const std::int64_t perShareTotal = int128::CheckedMul(shares, perShare_.raw());
  const std::int64_t floorApplied = std::max(perShareTotal, minPerOrder_.raw());
  const std::int64_t notionalRaw = int128::CheckedMul(shares, price.raw());  // 成交额 raw（股数为整数）
  if (int128::CompareProducts(floorApplied, Ratio::kScale, notionalRaw, maxPctOfValue_.raw()) <= 0) return Money::FromRaw(floorApplied);
  return Money::FromRaw(int128::MulDiv(notionalRaw, maxPctOfValue_.raw(), Ratio::kScale));
}

// ============================================================================ RebalancePlanner
namespace {

void AddReason(std::vector<PlanReason>& reasons, PlanReason r) {
  if (std::find(reasons.begin(), reasons.end(), r) == reasons.end()) reasons.push_back(r);
}

void SortReasons(std::vector<PlanReason>& reasons) { std::sort(reasons.begin(), reasons.end()); }  // 按 PlanReason 声明顺序（Q-27⑤）

/// 计划计算中一个成员的中间状态。
struct Work {
  MemberPlanDetail detail;
  Ratio weight{};
  const InstrumentPosition* position{nullptr};
  const ResolvedPrice* price{nullptr};
  Money classContribution{};  ///< 计划前该成员计入类别的金额（Q-27③）
  bool frozen{false};
  bool canAbsorb{true};       ///< PF-10③：false ⇔ 属于被取 0 的集合 Z（07 §1.4），不再承担扣减
  Money buyAmount{};
  Money sellAmount{};
  Money fee{};
};

}  // namespace

RebalancePlanner::RebalancePlanner(PlannerConfig config, const IFeeEstimator& fees) : config_(std::move(config)), fees_(fees) {}

Result<RebalancePlan> RebalancePlanner::Compute(const PlannerInput& input) const {
  const PortfolioSnapshot& snap = input.snapshot;
  const EffectiveTarget& target = input.target;
  if (!snap.brokerNetLiquidation) return MakeError(ErrorCode::InvalidArgument, "RebalancePlanner: snapshot has no broker NetLiquidation");

  // PF-08⑤：本地净值与券商净值偏差 > 容差 → 不生成计划
  const auto nav = ComputeNetLiquidation(snap);
  if (!nav) return nav.error();
  if (auto s = CheckNetLiquidationDeviation(nav.value(), *snap.brokerNetLiquidation, config_.netLiqTolerance); !s) return s.error();
  const auto valuation = ValuePortfolio(snap);
  if (!valuation) return valuation.error();
  const PortfolioValuation& val = valuation.value();

  RebalancePlan plan;
  plan.createdAt = input.now;
  plan.targetVersion = target.targetVersion;
  plan.netLiquidation = nav.value();
  plan.minTradeAmount = MaxOfFloorAndNavPct(config_.minTradeFloor, config_.minTradePctOfNav, nav.value());
  plan.cashBuffer = MaxOfFloorAndNavPct(config_.cashBufferFloor, config_.cashBufferPctOfNav, nav.value());

  std::map<InstrumentId, const InstrumentPosition*> positions;
  std::map<InstrumentId, const InstrumentValuation*> itemValues;
  for (const auto& p : snap.positions) positions[p.instrument] = &p;
  for (const auto& iv : val.items) itemValues[iv.instrument] = &iv;

  // ---------------------------------------------------------------- ①② 类目标与成员目标
  PerClass<std::vector<Work>> work;
  for (const auto cls : kAllClasses) {
    ClassPlanSummary& summary = plan.classes[cls];
    summary.assetClass = cls;
    summary.targetValue = MulMoneyRatio(nav.value(), target.classShare[cls]);  // PF-10①：总净值 × 有效目标
    summary.currentValue = val.classValue[cls];
    const auto& weights = target.memberWeights[cls];
    Ratio weightSum{};
    for (const auto& w : weights) weightSum += w.weight;
    std::vector<MemberTarget> targets;
    if (!target.classShare[cls].IsZero() || weightSum == Ratio::FromRaw(Ratio::kScale)) {
      auto t = AllocateClassTarget(cls, summary.targetValue, weights, plan.cashBuffer);
      if (!t) return t.error();
      targets = std::move(t).value();
    } else {
      // 06 Q-03：有效目标为 0 的类允许权重列表为空（或只剩冻结条目）：成员目标一律为 0
      for (const auto& w : weights) targets.push_back(MemberTarget{w.member, Money{}, false, {}});
    }
    for (std::size_t i = 0; i < targets.size(); ++i) {
      Work w;
      w.detail.member = targets[i].member;
      w.detail.assetClass = cls;
      w.detail.memberTarget = targets[i].target;
      w.detail.note = targets[i].note;
      w.weight = weights[i].weight;
      work[cls].push_back(std::move(w));
    }
    // 持仓标的必须在其类别的成员列表中（有效目标 > 0 的类）；目标为 0 的类把未列出的持仓按"成员目标 = 0"追加（Q-03 第 1 条）
    for (const auto& p : snap.positions) {
      if (p.assetClass != cls) continue;
      const bool listed = std::any_of(work[cls].begin(), work[cls].end(),
                                      [&](const Work& w) { return w.detail.member == ClassMember::Of(p.instrument); });
      if (listed) continue;
      if (!target.classShare[cls].IsZero()) {
        return MakeError(ErrorCode::InvalidArgument, "RebalancePlanner: held instrument " + std::to_string(p.instrument.conId) +
                                                         " is not in the weight list of class " + std::string(ToString(cls)));
      }
      Work w;
      w.detail.member = ClassMember::Of(p.instrument);
      w.detail.assetClass = cls;
      work[cls].push_back(std::move(w));
    }
  }
  // 成员必须在正确的类别里：标的成员的持仓类别须与所在列表一致
  for (const auto cls : kAllClasses) {
    for (auto& w : work[cls]) {
      if (w.detail.member.IsCash()) continue;
      const InstrumentId id = w.detail.member.instrument;
      const auto pos = positions.find(id);
      if (pos != positions.end()) {
        if (pos->second->assetClass != cls) {
          return MakeError(ErrorCode::InvalidArgument, "RebalancePlanner: instrument " + std::to_string(id.conId) + " is held in another class");
        }
        w.position = pos->second;
        w.classContribution = itemValues.at(id)->classContribution;
        w.detail.nonCoreValue = itemValues.at(id)->nonCoreValue;
        w.detail.currentCore = pos->second->core;
      }
      const auto price = snap.prices.find(id);
      if (price != snap.prices.end()) w.price = &price->second;
      w.frozen = target.frozen.count(id) != 0;
    }
  }

  // ---------------------------------------------------------------- ③ Core 目标、负值取 0 并在同类按权重扣减（07 §1.4）
  // 规则（07 §1.4，补充 PF-10③ / 06 通用约定 2）：先用精确有理数迭代确定"承担集合" S，再对 S 的每个成员一次 MulDiv 取整扣减。
  //   Z₀ = { raw < 0 }；第 k 轮：A_k = { 非 CASH、不在 Z_k、w > 0 }，W_k = Σ_{A_k} w，D_k = −Σ_{Z_k} raw（后几轮被取 0 的成员按 raw 原值计入）；
  //   A_k 为空 → unreachable，Z_k 成员 final = 0，其余 final = raw；
  //   xᵢ = rawᵢ − D_k·wᵢ ÷ W_k 全部 ≥ 0（精确比较 rawᵢ·W_k ≥ D_k·wᵢ）→ S = A_k；否则 Z_{k+1} = Z_k ∪ { xᵢ < 0 } 继续。
  //   取整只此一次：i ∈ S：final = raw − round(D·wᵢ ÷ W)（不分配残差，同 Q-04 / Q-05）；i ∈ Z：final = 0；其余（w = 0 且 raw ≥ 0）：final = raw。
  //   结果与成员顺序、"合计还是逐个"无关；CASH 与权重为 0 的成员不承担（07 §1.5）。
  //   原因码按 06 Q-27：LAYER_OVERWEIGHT 只看 core_target_raw < 0（后几轮才取 0 的成员不标）。
  for (const auto cls : kAllClasses) {
    std::vector<Work*> members;  // N = 该类全部非 CASH 成员
    for (auto& w : work[cls]) {
      if (w.detail.member.IsCash()) continue;
      w.detail.coreTargetRaw = w.detail.memberTarget - w.detail.nonCoreValue;
      w.detail.coreTargetFinal = w.detail.coreTargetRaw;
      w.canAbsorb = !w.detail.coreTargetRaw.IsNegative();  // canAbsorb == false ⇔ i ∈ Z_k
      if (!w.canAbsorb) AddReason(w.detail.reasons, PlanReason::LAYER_OVERWEIGHT);
      members.push_back(&w);
    }
    if (std::all_of(members.begin(), members.end(), [](const Work* w) { return w->canAbsorb; })) continue;  // Z₀ 为空：不扣减

    std::int64_t deficit = 0;      // D_k（raw，10⁻⁴ 美元）
    std::int64_t poolWeight = 0;   // W_k（Ratio raw）
    for (;;) {
      deficit = 0;
      poolWeight = 0;
      for (const Work* w : members) {
        if (!w->canAbsorb) {
          deficit = int128::CheckedSub(deficit, w->detail.coreTargetRaw.raw());
        } else if (w->weight > Ratio{}) {
          poolWeight = int128::CheckedAdd(poolWeight, w->weight.raw());
        }
      }
      if (poolWeight == 0) break;  // A_k 为空
      bool newZero = false;
      for (Work* w : members) {
        if (!w->canAbsorb || w->weight <= Ratio{}) continue;
        // xᵢ < 0 ⇔ rawᵢ × W_k < D_k × wᵢ（W_k > 0，精确 128 位比较，不取整）
        if (int128::CompareProducts(w->detail.coreTargetRaw.raw(), poolWeight, deficit, w->weight.raw()) < 0) {
          w->canAbsorb = false;
          newZero = true;
        }
      }
      if (!newZero) break;  // S = A_k
    }

    for (Work* w : members) {
      if (!w->canAbsorb) w->detail.coreTargetFinal = Money{};
    }
    if (poolWeight == 0) {
      plan.classes[cls].unreachable = true;  // "该类因 Swing/Intraday 过大无法达标"（PF-10③、§4.3 第 7 条）；其余成员 final = raw
      continue;
    }
    for (Work* w : members) {
      if (!w->canAbsorb || w->weight <= Ratio{}) continue;
      // 06 通用约定 2：D × wᵢ ÷ W 一次计算、四舍五入远离零到 10⁻⁴（07 §1.4 第 4 步；可证 final ≥ 0）
      w->detail.coreTargetFinal -= Money::FromRaw(int128::MulDiv(deficit, w->weight.raw(), poolWeight));
    }
  }

  // ---------------------------------------------------------------- ④⑤⑥ 股数、最小交易额、手续费
  Money totalSell{};
  Money totalSellNet{};
  Money totalBuy{};
  Money totalBuyGross{};
  for (const auto cls : kAllClasses) {
    for (auto& w : work[cls]) {
      if (w.detail.member.IsCash()) continue;
      if (w.frozen) AddReason(w.detail.reasons, PlanReason::FROZEN_SYMBOL);
      if (w.price == nullptr || !w.price->usableForOrders) {
        AddReason(w.detail.reasons, PlanReason::STALE_PRICE);  // PF-08④：价格不可用于下单 → 不生成该标的订单
        continue;
      }
      const Price p = w.price->price;
      const std::int64_t t = w.detail.coreTargetFinal.raw();
      const std::int64_t c = w.detail.currentCore.raw();
      // 06 Q-07：d = (T × 10⁴ − C × P) ÷ (P × 10⁴)，精确有理数一次 floor / ceil；realDelta 只用于显示
      w.detail.realDelta = Quantity::FromRaw(int128::MulAddDiv(t, Quantity::kScale, -c, p.raw(), p.raw()));
      const int sign = int128::CompareProducts(t, Quantity::kScale, c, p.raw());
      if (sign == 0) continue;
      const std::int64_t floorD = int128::MulAddDiv(t, Quantity::kScale, -c, p.raw(), int128::CheckedMul(p.raw(), Quantity::kScale),
                                                    RoundingMode::Floor);
      std::int64_t shares = 0;
      Side side = Side::Buy;
      if (sign > 0) {
        if (w.frozen) continue;  // §4.2 第 13 行：冻结标的不出现在任何买入计划中
        shares = floorD;
        if (shares == 0) {
          AddReason(w.detail.reasons, PlanReason::INTEGER_SHARES);  // 买不起 1 股
          continue;
        }
      } else {
        side = Side::Sell;
        shares = -floorD;  // ceil(|d|)
        const std::int64_t whole = WholeShares(w.detail.currentCore);
        if (shares > whole) {
          shares = whole;  // 不超过 Core 当前整数股（§4.1 小数股留在 Core）
          AddReason(w.detail.reasons, PlanReason::CORE_INSUFFICIENT);
          if (shares == 0) continue;
        }
      }
      const Money amount = MulPriceQty(p, SharesToQuantity(shares));
      if (amount < plan.minTradeAmount) {
        AddReason(w.detail.reasons, PlanReason::BELOW_MIN_TRADE);  // 严格小于才不下单（Q-07）
        continue;
      }
      const Money fee = fees_.Estimate(w.detail.member.instrument, side, shares, p);
      PlanItem item;
      item.instrument = w.detail.member.instrument;
      item.assetClass = cls;
      item.side = side;
      item.shares = shares;
      item.referencePrice = p;
      item.estimatedAmount = amount;
      item.estimatedFee = fee;
      w.fee = fee;
      if (side == Side::Buy) {
        w.buyAmount = amount;
        w.detail.plannedShares = shares;
        totalBuy += amount;
        totalBuyGross += amount + fee;
      } else {
        w.sellAmount = amount;
        w.detail.plannedShares = -shares;
        totalSell += amount;
        totalSellNet += amount - fee;
      }
      plan.totalEstimatedFee += fee;
      plan.items.push_back(item);
    }
  }
  // ⑦ 先卖后买；同一方向内按成员顺序（A → B → C，Q-27②）
  std::stable_partition(plan.items.begin(), plan.items.end(), [](const PlanItem& i) { return i.side == Side::Sell; });
  for (std::size_t i = 0; i < plan.items.size(); ++i) plan.items[i].sequence = static_cast<int>(i) + 1;

  // 06 Q-17：计划阶段不缩减买单；有现金缺口时每个有买单的成员标 CASH_INSUFFICIENT
  const Money available = val.freeCash + totalSellNet - plan.cashBuffer;
  if (totalBuyGross > available) {
    for (const auto cls : kAllClasses) {
      for (auto& w : work[cls]) {
        if (w.detail.plannedShares > 0) AddReason(w.detail.reasons, PlanReason::CASH_INSUFFICIENT);
      }
    }
  }

  // ---------------------------------------------------------------- ⑧ 计划后预计市值、偏离与原因（Q-27③–⑥）
  PerClass<Money> projected;
  Money projectedTotal{};
  for (const auto cls : kAllClasses) {
    projected[cls] = val.classValue[cls];
    for (const auto& w : work[cls]) projected[cls] += w.buyAmount - w.sellAmount;
  }
  projected[AssetClass::C] += totalSell - totalBuy - plan.totalEstimatedFee;  // CASH = 自由现金 + Σ卖出 − Σ买入 − Σ全部手续费
  for (const auto cls : kAllClasses) projectedTotal += projected[cls];
  if (projectedTotal <= Money{}) return MakeError(ErrorCode::EmptyPortfolio, "RebalancePlanner: projected portfolio value <= 0");
  PerClass<std::vector<PlanReason>> memberUnion;
  for (const auto cls : kAllClasses) {
    for (auto& w : work[cls]) {
      SortReasons(w.detail.reasons);
      for (const auto r : w.detail.reasons) AddReason(memberUnion[cls], r);
    }
  }
  for (const auto cls : kAllClasses) {
    ClassPlanSummary& s = plan.classes[cls];
    s.projectedValue = projected[cls];
    s.projectedDeviationPp = (RatioOf(projected[cls], projectedTotal).value() - target.classShare[cls]).Abs();
    s.reasons = memberUnion[cls];
    if (s.reasons.empty() && s.projectedDeviationPp >= config_.reasonRequiredDeviationPp) {
      for (const auto other : kAllClasses) {
        if (other == cls) continue;
        for (const auto r : memberUnion[other]) AddReason(s.reasons, r);
      }
      if (s.reasons.empty()) s.reasons.push_back(PlanReason::INTEGER_SHARES);  // 只剩取整残差
    }
    SortReasons(s.reasons);
  }
  for (const auto cls : kAllClasses) {
    for (auto& w : work[cls]) plan.members.push_back(std::move(w.detail));
  }
  return plan;
}

}  // namespace ts
