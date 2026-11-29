#include "domain/numeric/FixedPoint.h"

#include "domain/common/Stub.h"

namespace ts {

// ---- Fixed<Tag, Scale> 成员：P0 空实现返回 0 / NotImplemented ----
template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::FromUnits(std::int64_t /*units*/) { return Fixed{}; }

template <class Tag, std::int64_t Scale>
Result<Fixed<Tag, Scale>> Fixed<Tag, Scale>::Parse(std::string_view /*text*/, RoundingMode /*mode*/) { TS_NOT_IMPLEMENTED(); }

template <class Tag, std::int64_t Scale>
Result<Fixed<Tag, Scale>> Fixed<Tag, Scale>::FromDouble(double /*value*/, RoundingMode /*mode*/) { TS_NOT_IMPLEMENTED(); }

template <class Tag, std::int64_t Scale>
std::string Fixed<Tag, Scale>::ToString() const { return {}; }

template <class Tag, std::int64_t Scale>
double Fixed<Tag, Scale>::ToDoubleForDisplay() const noexcept { return 0.0; }

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::MulInt(std::int64_t /*k*/) const { return Fixed{}; }

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Abs() const { return Fixed{}; }

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Add(Fixed /*a*/, Fixed /*b*/) { return Fixed{}; }

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Sub(Fixed /*a*/, Fixed /*b*/) { return Fixed{}; }

template <class Tag, std::int64_t Scale>
Fixed<Tag, Scale> Fixed<Tag, Scale>::Neg(Fixed /*a*/) { return Fixed{}; }

// 显式实例化（ARC-05 的四种定点类型）
template class Fixed<MoneyTag, 10'000>;
template class Fixed<PriceTag, 10'000>;
template class Fixed<QuantityTag, 10'000>;
template class Fixed<RatioTag, 1'000'000>;

// ---- 跨类型运算：P0 空实现 ----
Ratio PercentPoints(std::int64_t /*pp*/) { return Ratio{}; }
Ratio PercentPointsE4(std::int64_t /*ppTimes1e4*/) { return Ratio{}; }
Money MulPriceQty(Price /*price*/, Quantity /*qty*/, RoundingMode /*mode*/) { return Money{}; }
Money MulMoneyRatio(Money /*amount*/, Ratio /*ratio*/, RoundingMode /*mode*/) { return Money{}; }
Result<Ratio> RatioOf(Money /*part*/, Money /*whole*/, RoundingMode /*mode*/) { TS_NOT_IMPLEMENTED(); }
Result<Quantity> DivMoneyByPrice(Money /*amount*/, Price /*price*/, RoundingMode /*mode*/) { TS_NOT_IMPLEMENTED(); }
Result<Price> DivMoneyByQty(Money /*amount*/, Quantity /*qty*/, RoundingMode /*mode*/) { TS_NOT_IMPLEMENTED(); }
Price MulPriceRatio(Price /*price*/, Ratio /*ratio*/, RoundingMode /*mode*/) { return Price{}; }
std::int64_t WholeShares(Quantity /*qty*/) noexcept { return 0; }
Quantity FractionalShares(Quantity /*qty*/) noexcept { return Quantity{}; }
Quantity SharesToQuantity(std::int64_t /*shares*/) { return Quantity{}; }

}  // namespace ts
