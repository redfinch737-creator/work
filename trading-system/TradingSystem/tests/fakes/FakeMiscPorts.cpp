#include "FakeMiscPorts.h"

#include <utility>

#include "domain/common/Stub.h"

namespace ts::fakes {

// ============ 全部为 P0 空实现 ============

FakeHistoricalData::FakeHistoricalData(FakeClock& clock, FaultRegistry* faults) : clock_(clock), faults_(faults) {}
void FakeHistoricalData::SetListener(IHistoricalDataListener* listener) { listener_ = listener; }
Status FakeHistoricalData::RequestBars(const HistoricalRequest& /*request*/) { TS_NOT_IMPLEMENTED(); }
Status FakeHistoricalData::RequestHeadTimestamp(std::int64_t /*reqId*/, const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }
Status FakeHistoricalData::Cancel(std::int64_t /*reqId*/) { TS_NOT_IMPLEMENTED(); }
void FakeHistoricalData::SeedBars(std::vector<Bar> bars) { bars_ = std::move(bars); }
std::size_t FakeHistoricalData::RequestCount() const noexcept { return requests_; }

Status FakeInstrumentRepository::Upsert(const Instrument& /*instrument*/) { TS_NOT_IMPLEMENTED(); }
Result<Instrument> FakeInstrumentRepository::Get(InstrumentId /*id*/) const { TS_NOT_IMPLEMENTED(); }
Result<Instrument> FakeInstrumentRepository::FindBySymbol(std::string_view /*symbol*/, SecType /*secType*/,
                                                          std::string_view /*primaryOrIndexExchange*/) const {
  TS_NOT_IMPLEMENTED();
}

void FakeTradingCalendar::SetSession(const TradingSession& /*session*/) {}
CivilDate FakeTradingCalendar::FirstDate() const { return CivilDate{}; }
CivilDate FakeTradingCalendar::LastDate() const { return CivilDate{}; }
Result<TradingSession> FakeTradingCalendar::SessionOn(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<bool> FakeTradingCalendar::IsTradingDay(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> FakeTradingCalendar::NextTradingSession(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> FakeTradingCalendar::PreviousTradingSession(CivilDate /*etDate*/) const { TS_NOT_IMPLEMENTED(); }
Result<bool> FakeTradingCalendar::IsWithinRth(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> FakeTradingCalendar::SessionContaining(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }
Result<TradingSession> FakeTradingCalendar::NextOpenAfter(TimestampUtc /*t*/) const { TS_NOT_IMPLEMENTED(); }

void FakeConfigStore::SetStored(StoredConfig config) { stored_ = std::move(config); }
Result<StoredConfig> FakeConfigStore::Load() { TS_NOT_IMPLEMENTED(); }
Status FakeConfigStore::Save(std::string_view /*text*/) { TS_NOT_IMPLEMENTED(); }
std::size_t FakeConfigStore::SaveCount() const noexcept { return saves_; }

void FakeAccountData::SetSummary(AccountSummary summary) { summary_ = std::move(summary); }
Status FakeAccountData::RequestRefresh() { TS_NOT_IMPLEMENTED(); }
Result<AccountSummary> FakeAccountData::Latest() const { TS_NOT_IMPLEMENTED(); }

Status FakeSecretStore::Put(std::string_view /*name*/, std::string_view /*secret*/) { TS_NOT_IMPLEMENTED(); }
Result<std::string> FakeSecretStore::Get(std::string_view /*name*/) { TS_NOT_IMPLEMENTED(); }
void FakeSecretStore::SimulateUndecryptable(bool on) noexcept { undecryptable_ = on; }

FakeJournal::FakeJournal(FaultRegistry* faults) : faults_(faults) {}
Result<std::uint64_t> FakeJournal::Append(std::string_view /*recordType*/, std::string_view /*payload*/, JournalFlush /*flush*/) {
  TS_NOT_IMPLEMENTED();
}
Status FakeJournal::Flush() { TS_NOT_IMPLEMENTED(); }
const std::vector<JournalEntry>& FakeJournal::Entries() const noexcept { return entries_; }

void FakeFlexReport::SetReport(std::string /*queryId*/, std::string /*content*/) {}
Result<std::string> FakeFlexReport::Download(std::string_view /*queryId*/) { TS_NOT_IMPLEMENTED(); }

void FakeSingleInstanceLock::SetHeldByOtherInstance(bool held) noexcept { heldByOther_ = held; }
bool FakeSingleInstanceLock::TryAcquire() { return false; }
void FakeSingleInstanceLock::Release() {}
bool FakeSingleInstanceLock::Held() const noexcept { return held_; }

void FakeAppEventSink::Publish(const app::AppEvent& /*event*/) {}
const std::vector<app::AppEvent>& FakeAppEventSink::Events() const noexcept { return events_; }
std::size_t FakeAppEventSink::Count(app::AppEventKind /*kind*/) const noexcept { return 0; }
void FakeAppEventSink::Clear() noexcept { events_.clear(); }

FakeFeeEstimator::FakeFeeEstimator(Money perOrder, Money perShare) : perOrder_(perOrder), perShare_(perShare) {}
Money FakeFeeEstimator::Estimate(InstrumentId /*instrument*/, Side /*side*/, std::int64_t /*shares*/, Price /*price*/) const {
  return Money{};
}

}  // namespace ts::fakes
