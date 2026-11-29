#include "FakeMiscPorts.h"

#include <algorithm>
#include <utility>

namespace ts::fakes {

// ---------------------------------------------------------------------------
FakeHistoricalData::FakeHistoricalData(FakeClock& clock, FaultRegistry* /*faults*/) : clock_(clock) {}
void FakeHistoricalData::SetListener(IHistoricalDataListener* listener) { listener_ = listener; }

Status FakeHistoricalData::RequestBars(const HistoricalRequest& request) {
  ++requests_;
  std::vector<Bar> out;
  for (const auto& b : bars_) {
    if (b.instrument == request.instrument && b.size == request.size && b.start <= request.endUtc) out.push_back(b);
  }
  const std::int64_t reqId = request.reqId;
  clock_.ScheduleAt(clock_.NowUtc(), [this, reqId, out](TimerId, TimestampUtc) {
    if (listener_ != nullptr) listener_->OnBars(reqId, out, true);
  });
  return OkStatus();
}

Status FakeHistoricalData::RequestHeadTimestamp(std::int64_t reqId, const Instrument& instrument) {
  ++requests_;
  std::optional<TimestampUtc> earliest;
  for (const auto& b : bars_) {
    if (b.instrument == instrument.id && (!earliest || b.start < *earliest)) earliest = b.start;
  }
  clock_.ScheduleAt(clock_.NowUtc(), [this, reqId, earliest](TimerId, TimestampUtc) {
    if (listener_ == nullptr) return;
    if (earliest) {
      listener_->OnHeadTimestamp(reqId, *earliest);
    } else {
      listener_->OnHistoricalError(reqId, 162, "HMDS query returned no data");
    }
  });
  return OkStatus();
}

Status FakeHistoricalData::Cancel(std::int64_t /*reqId*/) { return OkStatus(); }
void FakeHistoricalData::SeedBars(std::vector<Bar> bars) { bars_ = std::move(bars); }
std::size_t FakeHistoricalData::RequestCount() const noexcept { return requests_; }

// ---------------------------------------------------------------------------
Status FakeInstrumentRepository::Upsert(const Instrument& instrument) { return catalog_.Upsert(instrument); }
Result<Instrument> FakeInstrumentRepository::Get(InstrumentId id) const { return catalog_.Get(id); }
Result<Instrument> FakeInstrumentRepository::FindBySymbol(std::string_view symbol, SecType secType,
                                                          std::string_view primaryOrIndexExchange) const {
  return catalog_.FindBySymbol(symbol, secType, primaryOrIndexExchange);
}

// ---------------------------------------------------------------------------
// 06 第二轮 Fake 约定 #11：未设定任何日期时 First/Last = CivilDate{}、全部查询 CalendarOutOfRange；
// [First, Last] 内未设定的日期 = 休市（kind = Holiday）。
namespace {
CivilDate NextDay(CivilDate d, int n) { return CivilDate{std::chrono::sys_days(d) + std::chrono::days{n}}; }
}  // namespace

void FakeTradingCalendar::SetSession(const TradingSession& session) {
  const auto it = std::find_if(sessions_.begin(), sessions_.end(), [&](const TradingSession& s) { return s.etDate == session.etDate; });
  if (it != sessions_.end()) {
    *it = session;
  } else {
    sessions_.push_back(session);
  }
  std::sort(sessions_.begin(), sessions_.end(), [](const TradingSession& a, const TradingSession& b) { return a.etDate < b.etDate; });
}

CivilDate FakeTradingCalendar::FirstDate() const { return sessions_.empty() ? CivilDate{} : sessions_.front().etDate; }
CivilDate FakeTradingCalendar::LastDate() const { return sessions_.empty() ? CivilDate{} : sessions_.back().etDate; }

Result<TradingSession> FakeTradingCalendar::SessionOn(CivilDate etDate) const {
  if (sessions_.empty() || etDate < FirstDate() || etDate > LastDate()) {
    return MakeError(ErrorCode::CalendarOutOfRange, "FakeTradingCalendar: date not set");
  }
  for (const auto& s : sessions_) {
    if (s.etDate == etDate) return s;
  }
  TradingSession closed;
  closed.etDate = etDate;
  closed.kind = SessionKind::Holiday;
  closed.note = "FakeTradingCalendar: unset date inside range";
  return closed;
}

Result<bool> FakeTradingCalendar::IsTradingDay(CivilDate etDate) const {
  const auto s = SessionOn(etDate);
  if (!s) return s.error();
  return s.value().IsOpenDay();
}

Result<TradingSession> FakeTradingCalendar::NextTradingSession(CivilDate etDate) const {
  for (CivilDate d = NextDay(etDate, 1);; d = NextDay(d, 1)) {
    auto s = SessionOn(d);
    if (!s || s.value().IsOpenDay()) return s;
  }
}

Result<TradingSession> FakeTradingCalendar::PreviousTradingSession(CivilDate etDate) const {
  for (CivilDate d = NextDay(etDate, -1);; d = NextDay(d, -1)) {
    auto s = SessionOn(d);
    if (!s || s.value().IsOpenDay()) return s;
  }
}

Result<bool> FakeTradingCalendar::IsWithinRth(TimestampUtc t) const {
  const auto s = SessionContaining(t);
  if (!s) return s.error();
  return s.value().IsOpenDay() && s.value().openUtc <= t && t < s.value().closeUtc;
}

Result<TradingSession> FakeTradingCalendar::SessionContaining(TimestampUtc t) const { return SessionOn(eastern::FromUtc(t).date); }

Result<TradingSession> FakeTradingCalendar::NextOpenAfter(TimestampUtc t) const {
  auto s = SessionContaining(t);
  if (!s || (s.value().IsOpenDay() && t < s.value().openUtc)) return s;
  return NextTradingSession(s.value().etDate);
}

// ---------------------------------------------------------------------------
void FakeConfigStore::SetStored(StoredConfig config) { stored_ = std::move(config); }
Result<StoredConfig> FakeConfigStore::Load() {
  if (!stored_) return MakeError(ErrorCode::NotFound, "FakeConfigStore: no config");
  return *stored_;
}
Status FakeConfigStore::Save(std::string_view text) {
  stored_ = StoredConfig{std::string(text), true};
  ++saves_;
  return OkStatus();
}
std::size_t FakeConfigStore::SaveCount() const noexcept { return saves_; }

// ---------------------------------------------------------------------------
void FakeAccountData::SetSummary(AccountSummary summary) { summary_ = std::move(summary); }
Status FakeAccountData::RequestRefresh() { return OkStatus(); }
Result<AccountSummary> FakeAccountData::Latest() const {
  if (!summary_) return MakeError(ErrorCode::NotFound, "FakeAccountData: no summary yet");
  return *summary_;
}

// ---------------------------------------------------------------------------
Status FakeSecretStore::Put(std::string_view name, std::string_view secret) {
  secrets_[std::string(name)] = std::string(secret);
  return OkStatus();
}
Result<std::string> FakeSecretStore::Get(std::string_view name) {
  const auto it = secrets_.find(name);
  if (it == secrets_.end()) return MakeError(ErrorCode::NotFound, "FakeSecretStore: not found");
  if (undecryptable_) return MakeError(ErrorCode::PreconditionFailed, "FakeSecretStore: cannot decrypt (ACC-04.AC2)");
  return it->second;
}
void FakeSecretStore::SimulateUndecryptable(bool on) noexcept { undecryptable_ = on; }

// ---------------------------------------------------------------------------
FakeJournal::FakeJournal(FaultRegistry* faults) : faults_(faults) {}
Result<std::uint64_t> FakeJournal::Append(std::string_view recordType, std::string_view payload, JournalFlush flush) {
  if (faults_ != nullptr && faults_->Hit(fault::kJournalWriteFail)) {
    return MakeError(ErrorCode::IoError, "FakeJournal: injected write failure");
  }
  const std::uint64_t seq = entries_.size() + 1;
  entries_.push_back(JournalEntry{seq, std::string(recordType), std::string(payload), flush});
  return seq;
}
Status FakeJournal::Flush() { return OkStatus(); }
const std::vector<JournalEntry>& FakeJournal::Entries() const noexcept { return entries_; }

// ---------------------------------------------------------------------------
void FakeFlexReport::SetReport(std::string queryId, std::string content) { reports_[std::move(queryId)] = std::move(content); }
Result<std::string> FakeFlexReport::Download(std::string_view queryId) {
  const auto it = reports_.find(queryId);
  if (it == reports_.end()) return MakeError(ErrorCode::NotFound, "FakeFlexReport: no report");
  return it->second;
}

// ---------------------------------------------------------------------------
void FakeSingleInstanceLock::SetHeldByOtherInstance(bool held) noexcept { heldByOther_ = held; }
bool FakeSingleInstanceLock::TryAcquire() {
  if (heldByOther_) return false;
  held_ = true;
  return true;
}
void FakeSingleInstanceLock::Release() { held_ = false; }
bool FakeSingleInstanceLock::Held() const noexcept { return held_; }

// ---------------------------------------------------------------------------
void FakeAppEventSink::Publish(const app::AppEvent& event) { events_.push_back(event); }
const std::vector<app::AppEvent>& FakeAppEventSink::Events() const noexcept { return events_; }
std::size_t FakeAppEventSink::Count(app::AppEventKind kind) const noexcept {
  return static_cast<std::size_t>(
      std::count_if(events_.begin(), events_.end(), [kind](const app::AppEvent& e) { return e.kind == kind; }));
}
void FakeAppEventSink::Clear() noexcept { events_.clear(); }

// ---------------------------------------------------------------------------
FakeFeeEstimator::FakeFeeEstimator(Money perOrder, Money perShare) : perOrder_(perOrder), perShare_(perShare) {}
// 06 第二轮 Fake 约定 #10：每单金额 + 每股金额 × 股数；shares ≤ 0 → 0（与 FixedFeeEstimator 一致）
Money FakeFeeEstimator::Estimate(InstrumentId /*instrument*/, Side /*side*/, std::int64_t shares, Price /*price*/) const {
  if (shares <= 0) return Money{};
  return perOrder_ + perShare_.MulInt(shares);
}

}  // namespace ts::fakes
