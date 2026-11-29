#include "domain/portfolio/LargestRemainder.h"

#include <algorithm>

namespace ts {

Result<std::vector<int>> LargestRemainderPercent(std::span<const Ratio> shares) {
  if (shares.empty()) return MakeError(ErrorCode::InvalidArgument, "LargestRemainderPercent: empty input");
  std::int64_t sum = 0;
  for (const Ratio r : shares) {
    if (r.IsNegative()) return MakeError(ErrorCode::InvalidArgument, "LargestRemainderPercent: negative share");
    sum += r.raw();
  }
  // 允许前一步逐项舍入到 10⁻⁶ 造成的偏差：|Σ − 1.0| ≤ 项数 个 raw 单位
  const auto n = static_cast<std::int64_t>(shares.size());
  if (sum < Ratio::kScale - n || sum > Ratio::kScale + n) {
    return MakeError(ErrorCode::InvalidArgument, "LargestRemainderPercent: shares do not sum to 1.0");
  }
  constexpr std::int64_t kPerPercent = Ratio::kScale / 100;  // 1% = 10'000 raw
  std::vector<int> out(shares.size());
  std::vector<std::size_t> order(shares.size());
  int assigned = 0;
  for (std::size_t i = 0; i < shares.size(); ++i) {
    out[i] = static_cast<int>(shares[i].raw() / kPerPercent);
    assigned += out[i];
    order[i] = i;
  }
  // 余数大者优先 +1；余数相同按下标（A → B → C / 列表顺序）
  std::stable_sort(order.begin(), order.end(),
                   [&](std::size_t a, std::size_t b) { return shares[a].raw() % kPerPercent > shares[b].raw() % kPerPercent; });
  // Σ 在 1.0 ± n raw 内时，floor 之和 ∈ [100 − n, 100]，因此缺口 ≤ 项数
  for (int k = 0; k < 100 - assigned; ++k) ++out[order[static_cast<std::size_t>(k)]];
  return out;
}

Result<TargetPercent> SuggestInitialTarget(const PerClass<Money>& classValues) {
  Money total{};
  for (const auto cls : kAllClasses) {
    if (classValues[cls].IsNegative()) return MakeError(ErrorCode::InvalidArgument, "SuggestInitialTarget: negative class value");
    total += classValues[cls];
  }
  if (total.IsZero()) return MakeError(ErrorCode::EmptyPortfolio, "SuggestInitialTarget: portfolio value is 0");
  std::vector<Ratio> ratios;
  for (const auto cls : kAllClasses) ratios.push_back(RatioOf(classValues[cls], total).value());  // total > 0
  const auto pct = LargestRemainderPercent(ratios).value();  // 逐项舍入后的和必在 1.0 ± 3 raw 内
  TargetPercent t;
  for (const auto cls : kAllClasses) t.percent[cls] = pct[static_cast<std::size_t>(cls)];
  return t;
}

Result<std::vector<int>> EqualWeightPercents(std::size_t n) {
  if (n == 0) return MakeError(ErrorCode::InvalidArgument, "EqualWeightPercents: n must be > 0");
  const int base = 100 / static_cast<int>(n);
  const int extra = 100 % static_cast<int>(n);
  std::vector<int> out(n, base);
  for (int i = 0; i < extra; ++i) ++out[static_cast<std::size_t>(i)];  // 余数相同按列表顺序（PF-05.AC1）
  return out;
}

Result<std::vector<int>> SuggestWeightsFromValues(std::span<const Money> memberValues) {
  if (memberValues.empty()) return MakeError(ErrorCode::InvalidArgument, "SuggestWeightsFromValues: no members");
  Money total{};
  for (const Money m : memberValues) {
    if (m.IsNegative()) return MakeError(ErrorCode::InvalidArgument, "SuggestWeightsFromValues: negative value");
    total += m;
  }
  if (total.IsZero()) return MakeError(ErrorCode::EmptyPortfolio, "SuggestWeightsFromValues: total value is 0");
  std::vector<Ratio> ratios;
  for (const Money m : memberValues) ratios.push_back(RatioOf(m, total).value());
  return LargestRemainderPercent(ratios);  // 逐项舍入：Σ 必在 1.0 ± 项数 raw 内
}

}  // namespace ts
