# Agent5 手工变异清单：(编号, 模块, 文件, 原文, 替换, 说明)
P = "src/core/domain/rebalance/RebalancePlanner.cpp"
IA = "src/core/domain/portfolio/IntraClassAllocation.cpp"
TR = "src/core/domain/rebalance/Triggers.cpp"
BL = "src/core/domain/rebalance/Baseline.cpp"
TS_ = "src/core/domain/rebalance/TriggerSuppressor.cpp"
TSH = "src/core/domain/rebalance/TriggerSuppressor.h"
MON = "src/core/app/RebalanceMonitor.cpp"
VA = "src/core/domain/portfolio/Valuation.cpp"
PO = "src/core/domain/portfolio/Position.cpp"
PR = "src/core/domain/pricing/PriceResolver.cpp"
OSM = "src/core/domain/order/OrderStateMachine.cpp"
I128 = "src/core/domain/numeric/Int128.cpp"
FP = "src/core/domain/numeric/FixedPoint.cpp"
CG = "src/core/app/CalculationGuard.cpp"
AM = "src/core/domain/account/AccountMode.cpp"
BG = "src/core/app/BrokerGuards.cpp"

FLOOR_EXPR = "int128::MulAddDiv(t, Quantity::kScale, -c, p.raw(), int128::CheckedMul(p.raw(), Quantity::kScale),\n                                                    RoundingMode::Floor);"

MUTANTS = [
  # ---------------- PF-10 再平衡计划
  ("PF10-01", "PF-10", P, FLOOR_EXPR, FLOOR_EXPR.replace("RoundingMode::Floor", "RoundingMode::HalfAwayFromZero"), "d 的 floor 改为四舍五入（买卖都受影响）"),
  ("PF10-02", "PF-10", P, "        shares = floorD;\n", "        shares = floorD + (int128::CompareProducts(t, Quantity::kScale, c, p.raw()) > 0 && int128::MulAddDiv(t, Quantity::kScale, -c, p.raw(), int128::CheckedMul(p.raw(), Quantity::kScale), RoundingMode::Ceil) != floorD ? 1 : 0);\n", "买入 floor 改为 ceil"),
  ("PF10-03", "PF-10", P, "        shares = -floorD;  // ceil(|d|)", "        shares = -int128::MulAddDiv(t, Quantity::kScale, -c, p.raw(), int128::CheckedMul(p.raw(), Quantity::kScale), RoundingMode::Ceil);", "卖出 ceil(|d|) 改为 floor(|d|)"),
  ("PF10-04", "PF-10", P, "        if (shares > whole) {", "        if (shares >= whole) {", "卖出封顶判定 > 改为 ≥（恰好等于整数股时误报 CORE_INSUFFICIENT）"),
  ("PF10-05", "PF-10", P, "      if (amount < plan.minTradeAmount) {", "      if (amount <= plan.minTradeAmount) {", "最小交易额 < 改为 ≤"),
  ("PF10-06", "PF-10", P, "[](const PlanItem& i) { return i.side == Side::Sell; }", "[](const PlanItem& i) { return i.side == Side::Buy; }", "先卖后买改为先买后卖"),
  ("PF10-07", "PF-10", P, "  if (totalBuyGross > available) {", "  if (totalBuyGross >= available) {", "现金缺口 > 改为 ≥"),
  ("PF10-08", "PF-10", P, "val.freeCash + totalSellNet - plan.cashBuffer;", "val.freeCash + totalSellNet;", "可用现金不扣现金缓冲"),
  ("PF10-09", "PF-10", P, "        totalBuyGross += amount + fee;", "        totalBuyGross += amount;", "买入现金需求不含手续费（PF-10⑥）"),
  # PF10-10：原文在 07 §1.4 新实现中不存在。按 07 §2.3"Z_k 成员仍留在 A_k 中"重新定义为 3 个变体（沿用 Agent4 run17.py 的定义，
  # Agent5 复验时逐字核对过与新代码匹配）；统计时 PF10-10 计 1 个原变异，3 个变体全部被杀死才算杀死。
  ("PF10-10a", "PF-10", P, "          w->canAbsorb = false;\n          newZero = true;", "          newZero = false;", "（复验重定义 a）后几轮变负的成员不退出承担集合（S = A₀）"),
  ("PF10-10b", "PF-10", P, "        } else if (w->weight > Ratio{}) {\n          poolWeight", "        }\n        if (w->weight > Ratio{} && !(w->detail.coreTargetRaw.IsNegative())) {\n          poolWeight", "（复验重定义 b）后几轮被取 0 的成员（raw ≥ 0）仍计入承担权重 W_k"),
  ("PF10-10c", "PF-10", P, "        } else if (w->weight > Ratio{}) {\n          poolWeight", "        }\n        if (w->weight > Ratio{}) {\n          poolWeight", "（复验重定义 c）全部被取 0 的成员（含 Z₀）仍计入承担权重 W_k"),
  ("PF10-11", "PF-10", P, "totalSell - totalBuy - plan.totalEstimatedFee;", "totalSell - totalBuy;", "计划后 CASH 不扣手续费"),
  ("PF10-12", "PF-10", P, "s.projectedDeviationPp >= config_.reasonRequiredDeviationPp", "s.projectedDeviationPp > config_.reasonRequiredDeviationPp", "原因兜底阈值 ≥1pp 改为 >1pp"),
  ("PF10-13", "PF-10", P, "      if (!w.canAbsorb) AddReason(w.detail.reasons, PlanReason::LAYER_OVERWEIGHT);", "", "不标 LAYER_OVERWEIGHT（复验：原文随 07 §1.4 改写更新）"),
  ("PF10-14", "PF-10", P, "        if (w.frozen) continue;  // §4.2", "        if (false) continue;  // §4.2", "冻结标的仍生成买单"),
  ("PF10-15", "PF-10", P, "      plan.classes[cls].unreachable = true;", "      (void)0;", "不标该类无法达标（复验：原文缩进随改写更新）"),
  ("PF10-16", "PF-10", P, "      if (s.reasons.empty()) s.reasons.push_back(PlanReason::INTEGER_SHARES);", "", "去掉 INTEGER_SHARES 兜底"),
  ("PF10-17", "PF-10", P, "MulDiv(deficit, w->weight.raw(), poolWeight))", "MulDiv(deficit, w->weight.raw(), Ratio::kScale))", "扣减不按剩余成员权重归一（复验：原文随改写更新）"),
  ("PF10-18", "PF-10", P, "      if (w.frozen) AddReason(w.detail.reasons, PlanReason::FROZEN_SYMBOL);", "", "不标 FROZEN_SYMBOL"),
  ("PF10-19", "PF-10", IA, "const Money take = want <= out[i].target ? want : out[i].target;", "const Money take = want;", "Q-04 缓冲扣减不封底（成员目标可为负）"),
  ("PF10-20", "PF-10", IA, "  if (cashIndex && out[*cashIndex].target < cashBuffer) {", "  if (false) {", "CASH 目标不提升到现金缓冲"),
  ("PF10-21", "PF-10", P, "  if (!snap.brokerNetLiquidation) return", "  if (false) return", "缺券商净值不报错（解引用前去掉检查——预期崩溃或被杀）"),
  # ---------------- PF-06 触发器
  ("PF06-01", "PF-06", TR, "    if (deviation < threshold_) continue;", "    if (deviation <= threshold_) continue;", "偏离 ≥ 改为 >"),
  ("PF06-02", "PF-06", TR, "threshold_.raw(), ctx.classValue[cls].raw()) < 0) continue;", "threshold_.raw(), ctx.classValue[cls].raw()) <= 0) continue;", "盈亏 ≥ 改为 >"),
  ("PF06-03", "PF-06", TR, "ctx.classValue[cls] <= Money{}) continue;", "ctx.classValue[cls] < Money{}) continue;", "Q-11 市值 ≤0 改为 <0"),
  ("PF06-04", "PF-06", TR, "    if (!ctx.classEvaluable[cls]) continue;  // PF-06 / 06 Q-13", "    if (false) continue;  // PF-06 / 06 Q-13", "权重偏离不看 classEvaluable"),
  ("PF06-05", "PF-06", TR, "  if (ctx.now < evalAt.value()) return hits;", "  if (ctx.now <= evalAt.value()) return hits;", "定期触发 10:00 整点不命中"),
  ("PF06-06", "PF-06", TR, "  firedPeriods_.push_back(key);", "  (void)key;", "定期触发同一期重复命中"),
  ("PF06-07", "PF-06", TR, "interval == PeriodicInterval::Monthly ? month : (month - 1) / 3 * 3 + 1;", "interval == PeriodicInterval::Monthly ? month : month;", "季度首日按月计算"),
  ("PF06-08", "PF-06", TR, "  if (!open.value()) {", "  if (false) {", "定期触发日休市不顺延"),
  ("PF06-09", "PF-06", TR, "  const Money absPnL = ctx.classPnL[cls].Abs();", "  const Money absPnL = ctx.classPnL[cls];", "盈亏不取绝对值（亏损不触发）"),
  ("PF06-10", "PF-06", BL, "+ flows.DividendsAddBack()[cls];", "- flows.DividendsAddBack()[cls];", "分红加回改为扣减"),
  ("PF06-11", "PF-06", BL, "- flows.NetInflow()[cls] +", "+ flows.NetInflow()[cls] +", "期间净流入符号反"),
  ("PF06-12", "PF-06", BL, "if (leg == CashLeg::LayerCash || cls == AssetClass::C) return OkStatus();", "if (leg == CashLeg::LayerCash) return OkStatus();", "C 类内部买卖也计流入"),
  ("PF06-13", "PF-06", MON, "  if (!rth.value()) return OkStatus();", "  if (false) return OkStatus();", "休市也评估"),
  ("PF06-14", "PF-06", BL, "if (leg == CashLeg::LayerCash || cls == AssetClass::C) return OkStatus();", "if (cls == AssetClass::C) return OkStatus();", "层现金买卖也计流入"),
  # ---------------- PF-20 抑制与冷却
  ("PF20-01", "PF-20", TSH, "Ratio cooldownDeviationIncreasePp{Ratio::FromRaw(20'000)};", "Ratio cooldownDeviationIncreasePp{Ratio::FromRaw(10'000)};", "冷却阈值 2pp 改为 1pp（默认值）"),
  ("PF20-02", "PF-20", TS_, "    if (hit.magnitude.Abs() < cd->second.magnitudeAtLastTrigger + increase)", "    if (hit.magnitude.Abs() <= cd->second.magnitudeAtLastTrigger + increase)", "冷却解除 ≥ 改为 >"),
  ("PF20-03", "PF-20", TS_, "if (cd != cooldowns_.end() && now < cd->second.until) {", "if (cd != cooldowns_.end() && now <= cd->second.until) {", "开盘时刻仍在冷却"),
  ("PF20-04", "PF-20", TS_, "s.closeUtc - config_.noNewTriggerBeforeClose <= now", "s.closeUtc - config_.noNewTriggerBeforeClose < now", "收盘前 30 分钟起点不含"),
  ("PF20-05", "PF-20", TS_, "    if (paused_[*hit.assetClass]) return D::SuppressedClassPaused;              // 7\n    if (ctx.classPlanExecuting[*hit.assetClass]) return D::SuppressedPlanExecuting;  // 6",
                            "    if (ctx.classPlanExecuting[*hit.assetClass]) return D::SuppressedPlanExecuting;  // 6\n    if (paused_[*hit.assetClass]) return D::SuppressedClassPaused;              // 7", "交换规则 7 与 6 的判定顺序"),
  ("PF20-06", "PF-20", TS_, "  if (pendingByKey_.count(key) != 0) return D::SuppressedPendingEvent;  // 1", "", "去掉规则 1"),
  ("PF20-07", "PF-20", TS_, "  if (outcome != EventOutcome::Approved) {", "  if (true) {", "同意后也进冷却"),
  ("PF20-08", "PF-20", TS_, "  for (std::size_t i = 0; i < keys.size(); ++i) cooldowns_[keys[i]] = Cooldown{magnitudesAtTrigger[i], until.value()};", "", "空计划不进冷却（Q-16b）"),
  ("PF20-09", "PF-20", TS_, "hit.kind == TriggerKind::ClassPnL\n", "hit.kind == TriggerKind::Periodic\n", "盈亏触发器冷却用 2pp 而非 Y/2"),
  ("PF20-10", "PF-20", TS_, "  cooldowns_.erase(key);  // 新事件生成后以新值为基准（Q-14）", "", "新事件生成时不清除旧冷却"),
  ("PF20-11", "PF-20", TS_, "  if (ctx.readOnly) return D::SuppressedReadOnly;  // 8", "", "去掉规则 8"),
  ("PF20-12", "PF-20", MON, "      state_.ResetBaseline(MakeBaselineAtCompletion(t, val.classValue));", "", "空计划不重置基准"),
  ("PF20-13", "PF-20", MON, "      suppressor_.PauseClass(cls, ev.summary);", "", "无法达标不暂停该类"),
  ("PF20-14", "PF-20", TS_, "  const auto next = calendar_.NextTradingSession(eastern::TradingDayKeyOf(at));", "  const auto next = calendar_.NextTradingSession(eastern::FromUtc(at).date);", "冷却结束不按美东 04:00 交易日边界"),
  # ---------------- PF-07 市值与层现金
  ("PF07-01", "PF-07", VA, "MulPriceQty(price.price, p.intradayQuota);", "MulPriceQty(price.price, p.intraday);", "日内用实际股数代替额度"),
  ("PF07-02", "PF-07", VA, "    layerCash += p.swingCash + p.intradayCash + p.intradayUnsettledCash;", "    layerCash += p.swingCash + p.intradayCash;", "自由现金不扣未结算日内现金"),
  ("PF07-03", "PF-07", VA, "iv.swingValue + iv.swingCash + iv.intradayQuotaValue", "iv.swingValue + iv.intradayQuotaValue", "Swing 层现金不计入类别"),
  ("PF07-04", "PF-07", VA, "snapshot.accountCash - layerCash - snapshot.pendingBuyReservation;", "snapshot.accountCash - layerCash;", "自由现金不扣在途买单"),
  ("PF07-05", "PF-07", VA, "    if (!price.usableForTriggers) v.classEvaluable[p.assetClass] = false;", "", "过期标的不使类别不可评估"),
  ("PF07-06", "PF-07", VA, "    if (marketClosed) v.classEvaluable[cls] = false;", "", "休市不使类别不可评估"),
  ("PF07-07", "PF-07", VA, "iv.intradayQuotaValue + iv.intradayCash;", "iv.intradayQuotaValue;", "Intraday 层现金不计入类别"),
  ("PF07-08", "PF-07", PO, "    next.intradayUnsettledCash += amount;  // 06 IR-03", "    next.intradayCash += amount;  // 06 IR-03", "日内卖出直接进 Intraday 层现金"),
  ("PF07-09", "PF-07", VA, "  v.classValue[AssetClass::C] += v.freeCash;", "", "自由现金不计入 C 类"),
  # ---------------- PF-08 价格与锚点
  ("PF08-01", "PF-08", PO, "next.stopAnchor = WeightedAverage(p.stopAnchor, p.core + p.swing, price, qty);", "next.stopAnchor = WeightedAverage(p.stopAnchor, p.core, price, qty);", "锚点权重不含 Swing 股数"),
  ("PF08-02", "PF-08", PO, "  if ((next.core + next.swing).IsZero()) next.stopAnchor.reset();", "  next.stopAnchor.reset();", "任何卖出都清空锚点"),
  ("PF08-03", "PF-08", PO, "int128::CheckedMul(Ratio::kScale, tick), RoundingMode::Ceil);", "int128::CheckedMul(Ratio::kScale, tick), RoundingMode::HalfAwayFromZero);", "止损价向上取整改为四舍五入"),
  ("PF08-04", "PF-08", PO, "Price::kScale, Ratio::kScale) >= 0;", "Price::kScale, Ratio::kScale) > 0;", "价位推断：恰好 1 美元按 <1 处理"),
  ("PF08-05", "PF-08", PO, "next.swingEntry = WeightedAverage(p.swingEntry, p.swing, latestPrice, qty);", "next.swingEntry = latestPrice;", "Core→Swing 划拨入场价直接覆盖"),
  ("PF08-06", "PF-08", PR, "    r.stale = true;\n    r.usableForTriggers = false;\n    r.usableForOrders = false;", "    r.stale = true;\n    r.usableForTriggers = false;\n    r.usableForOrders = true;", "过期价仍可下单"),
  ("PF08-07", "PF-08", PR, "    r.price = *quote.lastClose;", "    r.price = quote.lastTrade ? *quote.lastTrade : *quote.lastClose;", "休市优先用最新成交价"),
  ("PF08-08", "PF-08", VA, "Money nav = snapshot.accountCash - snapshot.borrowed;", "Money nav = snapshot.accountCash;", "净值不扣借款"),
  ("PF08-09", "PF-08", VA, "MulPriceQty(it->second.price, TotalShares(p));", "MulPriceQty(it->second.price, p.core + p.swing);", "净值不含 Intraday 实际持股"),
  ("PF08-10", "PF-08", VA, "tolerance.raw(), brokerNetLiq.raw()) > 0) {", "tolerance.raw(), brokerNetLiq.raw()) >= 0) {", "净值偏差 > 改为 ≥"),
  ("PF08-11", "PF-08", PO, "price.raw(), qty.raw(), total.raw()));", "price.raw(), qty.raw(), total.raw(), RoundingMode::Floor));", "加权平均向下取整"),
  ("PF08-12", "PF-08", PR, "2, RoundingMode::HalfAwayFromZero));", "2, RoundingMode::Floor));", "中间价向下取整"),
  ("PF08-13", "PF-08", PO, "    return OkStatus();  // Intraday 层买入不更新锚点（06 Q-08）", "    next.stopAnchor = WeightedAverage(p.stopAnchor, p.core + p.swing, price, qty);\n    p = next;\n    return OkStatus();", "Intraday 买入也更新锚点"),
  # ---------------- OMS-02 订单状态机
  ("OMS-01", "OMS-02", OSM, "    if (IsWorking(s) && atSessionClose) return", "    if (atSessionClose) return", "第 22 行条件不排除 PendingCancel"),
  ("OMS-02", "OMS-02", OSM, "    if (IsWorking(s)) b.Alert(\"order cancelled by broker\");", "", "券商主动撤单不告警（Q-19#2）"),
  ("OMS-03", "OMS-02", OSM, "return Builder(rec, 4).To(st).Do(A::StopAckTimer).r;", "return Builder(rec, 4).To(st).r;", "第 4 行不停回报计时"),
  ("OMS-04", "OMS-02", OSM, "    if (s == S::Filled) return IllegalTransition(rec, 25, \"Filled received non-Filled status\");\n", "", "去掉第 25 行（落到表外非法 row 0）"),
  ("OMS-05", "OMS-02", OSM, "    if (st == s) return Builder(rec, 26).Do(A::IgnoreDuplicate).r;\n", "", "去掉第 26 行幂等"),
  ("OMS-06", "OMS-02", OSM, "    if (s == S::Inactive && IsWorking(st)) return", "    if (false) return", "去掉第 24 行"),
  ("OMS-07", "OMS-02", OSM, "    if (rec.side == Side::Sell) r.actions.push_back(A::RestoreProtectiveQty);", "    if (rec.side == Side::Buy) r.actions.push_back(A::RestoreProtectiveQty);", "保护单加回条件 卖→买"),
  ("OMS-08", "OMS-02", OSM, "    if (r.from == S::Unknown && r.to != S::Unknown) r.actions.push_back(A::UnblockSymbolAutoOrders);", "", "离开 Unknown 不解除禁令（C-02#4）"),
  ("OMS-09", "OMS-02", OSM, ".Do(A::QueryOpenOrdersAndExecutions).Do(A::BlockSymbolAutoOrders).r", ".Do(A::QueryOpenOrdersAndExecutions).r", "第 6 行不禁止新自动单"),
  ("OMS-10", "OMS-02", OSM, "      if (input.queryAttempt == 1) return Builder(record, 8).r;", "      if (input.queryAttempt >= 1) return Builder(record, 8).r;", "第 8 行第 2 次未找到仍保持 Unknown"),
  ("OMS-11", "OMS-02", OSM, "    b.Alert(\"fill after cancel (EX-AD-09)\").Do(A::UpdatePlanRemaining);", "    b.Do(A::UpdatePlanRemaining);", "第 23 行撤单后成交不告警"),
  ("OMS-12", "OMS-02", OSM, "  if (filled > rec.totalQty) return Illegal(\"cumulative", "  if (filled >= rec.totalQty) return Illegal(\"cumulative", "超量成交 > 改为 ≥"),
  ("OMS-13", "OMS-02", OSM, "  const bool complete = filled == rec.totalQty;", "  const bool complete = false;", "累计成交 = 订单量不转 Filled（第 10 行）"),
  ("OMS-14", "OMS-02", OSM, "IsWorking(s) ? 9 : 14;", "IsWorking(s) ? 14 : 9;", "第 9 / 14 行号交换"),
  ("OMS-15", "OMS-02", OSM, "      if (s != S::PreSubmitted && s != S::Submitted) return IllegalTransition(record, 0, \"cancel requested", "      if (s != S::PreSubmitted && s != S::Submitted && s != S::PendingSubmit) return IllegalTransition(record, 0, \"cancel requested", "PendingSubmit 也允许撤单（第 11 行）"),
  ("OMS-16", "OMS-02", OSM, "    if (o.status == S::Unknown) {", "    if (o.status == S::PendingSubmit) {", "第 29 行判断错状态"),
  ("OMS-17", "OMS-02", OSM, "rec.filledQty - original.shares + e.shares;", "rec.filledQty + e.shares;", "成交更正重复计量（第 28 行）"),
  ("OMS-18", "OMS-02", OSM, "  if (st == S::Inactive) return Builder(rec, 18).To(st).Alert(\"order inactive\").Do(A::MarkPlanItemFailed).RestoreIfSell().r;", "  if (st == S::Inactive) return Builder(rec, 18).To(st).Alert(\"order inactive\").RestoreIfSell().r;", "第 18 行不标计划条目失败"),
  ("OMS-19", "OMS-02", OSM, "s == OrderStatus::ApiCancelled || s == OrderStatus::Inactive;", "s == OrderStatus::ApiCancelled;", "Inactive 不算终态"),
  ("OMS-20", "OMS-02", OSM, "  if (st == S::ApiCancelled) return Builder(rec, 17).To(st).RestoreIfSell().Do(A::UpdatePlanRemaining).r;\n  if (st == S::Inactive)",
                            "  if (st == S::ApiCancelled) return Builder(rec, 18).To(st).Alert(\"order inactive\").Do(A::MarkPlanItemFailed).RestoreIfSell().r;\n  if (st == S::Inactive)", "第 17 行按第 18 行处理（两行交换）"),
  ("OMS-21", "OMS-02", OSM, "  if (s == S::PendingCancel && st == S::PreCancelled) return Builder(rec, 12).To(st).r;", "", "去掉第 12 行"),
  ("OMS-22", "OMS-02", OSM, "      return Commit(record, Builder(record, 16).To(S::Unknown).Do(A::QueryOpenOrdersAndExecutions).r);", "      return Commit(record, Builder(record, 16).To(S::Cancelled).Do(A::QueryOpenOrdersAndExecutions).r);", "第 16 行撤单超时转 Cancelled"),
  # ---------------- ARC-05 定点数与溢出
  ("NUM-01", "ARC-05", I128, "if ((r < 0 ? -r : r) * 2 >= (d < 0 ? -d : d))", "if ((r < 0 ? -r : r) * 2 > (d < 0 ? -d : d))", "128 位除法 0.5 不远离零"),
  ("NUM-02", "ARC-05", I128, "      if (negative) q -= 1;", "", "Floor 退化为截断"),
  ("NUM-03", "ARC-05", I128, "      if (!negative) q += 1;", "", "Ceil 退化为截断"),
  ("NUM-04", "ARC-05", I128, "    return false;\n  }\n  out = static_cast<std::int64_t>(v);", "  }\n  out = static_cast<std::int64_t>(v);", "128→64 位不检查溢出（截断继续）"),
  ("NUM-05", "ARC-05", FP, "    case RoundingMode::HalfAwayFromZero: roundUp = firstDropped >= 5; break;", "    case RoundingMode::HalfAwayFromZero: roundUp = firstDropped > 5; break;", "Parse 0.5 不进位"),
  ("NUM-06", "ARC-05", FP, "  const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), value);", "  const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), value, std::chars_format::fixed, 30);", "FromDouble 按二进制精确值舍入"),
  ("NUM-07", "ARC-05", FP, "    case RoundingMode::Floor: roundUp = negative && anyDropped; break;", "    case RoundingMode::Floor: roundUp = anyDropped; break;", "Parse Floor 对正数也进位"),
  ("NUM-08", "ARC-05", CG, "    autoTrading_.Pause(PauseReason::CalculationError, what);", "", "溢出后不暂停自动交易"),
  ("NUM-09", "ARC-05", I128, "std::int64_t CheckedMul(std::int64_t a, std::int64_t b) { return Narrow(WideMul(a, b), \"CheckedMul: overflow\"); }", "std::int64_t CheckedMul(std::int64_t a, std::int64_t b) { return static_cast<std::int64_t>(static_cast<std::uint64_t>(a) * static_cast<std::uint64_t>(b)); }", "CheckedMul 不检查溢出"),
  ("NUM-10", "ARC-05", FP, "  if (!std::isfinite(value)) return MakeError", "  if (false) return MakeError", "FromDouble 不拒绝 NaN/Inf"),
  ("NUM-11", "ARC-05", CG, "    events_.Publish(ev);\n", "", "溢出后不发计算错误事件"),
  # ---------------- CON-04 账户模式
  ("CON-01", "CON-04", AM, "return mode == RunMode::Paper ? StartsWithDu(account) : !StartsWithDu(account);", "return mode == RunMode::Paper ? StartsWithDu(account) : true;", "Live 接受 DU 账户"),
  ("CON-02", "CON-04", AM, "  if (portMode && *portMode != config.mode) {", "  if (false) {", "不检查默认端口与模式"),
  ("CON-03", "CON-04", AM, "    case 4002:  // IB Gateway Paper", "    case 4003:  // IB Gateway Paper", "Gateway Paper 端口映射错"),
  ("CON-04", "CON-04", AM, "  if (!listed || config.accountId.empty() || !PrefixMatchesMode(config.mode, config.accountId)) {", "  if (!listed) {", "managedAccounts 只查是否列出、不查前缀"),
  ("CON-05", "CON-04", BG, "Status AccountVerifiedBroker::RequestPositions() { return verified_ ? inner_.RequestPositions() : NotVerified(); }", "Status AccountVerifiedBroker::RequestPositions() { return inner_.RequestPositions(); }", "校验前放行 RequestPositions"),
  ("CON-06", "CON-04", BG, "    inner_.Disconnect();\n    AppEvent ev;", "    AppEvent ev;", "账户不符不断开"),
  ("CON-07", "CON-04", AM, "*enteredLast4 == account.substr(account.size() - 4);", "*enteredLast4 == account.substr(0, 4);", "后 4 位比较成前 4 位"),
  ("CON-08", "CON-04", AM, "  if (config.mode == RunMode::Replay) return OkStatus();  // 06 Q-21", "  if (false) return OkStatus();  // 06 Q-21", "Replay 也做 CON-04①"),
  ("CON-09", "CON-04", AM, "account.substr(0, 2) == \"DU\";", "account.substr(0, 1) == \"D\";", "DU 前缀判定放宽为 D"),
  ("CON-10", "CON-04", BG, "Status AccountVerifiedBroker::PlaceOrder(const OrderRequest& order) { return verified_ ? inner_.PlaceOrder(order) : NotVerified(); }", "Status AccountVerifiedBroker::PlaceOrder(const OrderRequest& order) { return inner_.PlaceOrder(order); }", "校验前放行 PlaceOrder"),
  ("CON-11", "CON-04", AM, "  if (config.accountId.empty()) return MakeError(ErrorCode::InvalidArgument, \"CON-04①: account id is empty\");", "", "空账户号不拒绝"),
]


# ---------------- 复验（2026-11-29）新增：针对 07 §1.4 PF-10③ 新算法（承担集合 + 一次取整）的变异
MUTANTS_NEW = [
  ("PF10N-01", "PF-10③新", P, "MulDiv(deficit, w->weight.raw(), poolWeight))", "MulDiv(deficit, w->weight.raw(), poolWeight, RoundingMode::Floor))", "最终扣减额向下取整（应四舍五入远离零）"),
  ("PF10N-02", "PF-10③新", P, "MulDiv(deficit, w->weight.raw(), poolWeight))", "MulDiv(deficit, w->weight.raw(), poolWeight, RoundingMode::Ceil))", "最终扣减额向上取整（应四舍五入远离零）"),
  ("PF10N-03", "PF-10③新", P, "deficit, w->weight.raw()) < 0) {", "deficit, w->weight.raw()) <= 0) {", "xᵢ = 0 的成员也被取 0（应 xᵢ ≥ 0 留在承担集合）"),
  ("PF10N-04", "PF-10③新", P, "          deficit = int128::CheckedSub(deficit, w->detail.coreTargetRaw.raw());", "          if (w->detail.coreTargetRaw.IsNegative()) deficit = int128::CheckedSub(deficit, w->detail.coreTargetRaw.raw());", "D_k 只计 raw < 0 的成员（后几轮取 0 的成员的正 raw 不抵减）"),
  ("PF10N-05", "PF-10③新", P, "      w.canAbsorb = !w.detail.coreTargetRaw.IsNegative();", "      w.canAbsorb = w.detail.coreTargetRaw > Money{};", "Z₀ 含 raw = 0 的成员（应只含 raw < 0）"),
  ("PF10N-06", "PF-10③新", P, "CompareProducts(w->detail.coreTargetRaw.raw(), poolWeight, deficit, w->weight.raw()) < 0", "CompareProducts(w->detail.coreTargetRaw.raw(), w->weight.raw(), deficit, poolWeight) < 0", "负值判定的交叉相乘写反（rawᵢ·wᵢ 对 D·W）"),
  ("PF10N-07", "PF-10③新", P, "    if (std::all_of(members.begin(), members.end(), [](const Work* w) { return w->canAbsorb; })) continue;", "    if (false) continue;", "去掉\"Z₀ 为空不扣减\"的提前结束"),
  ("PF10N-08", "PF-10③新", P, "      if (!w->canAbsorb) w->detail.coreTargetFinal = Money{};", "      (void)0;", "被取 0 的成员 final 不置 0（保留 raw）"),
  ("PF10N-09", "PF-10③新", P, "      if (!newZero) break;  // S = A_k", "      break;  // S = A_k", "发现新负值后不重算 D_k / W_k（用第 0 轮的 D、W 扣减）"),
  ("PF10N-10", "PF-10③新", P, "MulDiv(deficit, w->weight.raw(), poolWeight))", "MulDiv(deficit, int128::MulDiv(w->weight.raw(), Ratio::kScale, poolWeight), Ratio::kScale))", "先把 wᵢ ÷ W 取整到 10⁻⁶ 再乘 D（两次取整，违反通用约定 2）"),
]
