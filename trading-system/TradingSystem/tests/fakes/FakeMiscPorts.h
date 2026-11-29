#pragma once
/// @file FakeMiscPorts.h
/// @brief 其余接口的 Fake（ARC-02.AC1：每个接口都有 Fake）：
///   FakeHistoricalData、FakeInstrumentRepository、FakeTradingCalendar、FakeConfigStore、FakeAccountData、FakeSecretStore、
///   FakeJournal、FakeFlexReport、FakeSingleInstanceLock，以及 P0 应用层测试需要的 FakeAppEventSink、FakeFeeEstimator。

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "FakeClock.h"
#include "FaultRegistry.h"
#include "app/AppEvents.h"
#include "domain/calendar/TradingCalendar.h"
#include "domain/instrument/Instrument.h"
#include "domain/ports/IAccountData.h"
#include "domain/ports/IConfigStore.h"
#include "domain/ports/IFlexReport.h"
#include "domain/ports/IHistoricalData.h"
#include "domain/ports/IInstrumentRepository.h"
#include "domain/ports/IJournal.h"
#include "domain/ports/ISecretStore.h"
#include "domain/ports/ISingleInstanceLock.h"
#include "domain/ports/ITradingCalendar.h"
#include "domain/rebalance/RebalancePlanner.h"

namespace ts::fakes {

// ---------------------------------------------------------------------------
/// @brief Fake 历史数据源（DAT-04/06 在 P1b 使用）：预置 K 线；RequestBars 后在下一次 AdvanceBy(0) 时回调
///        OnBars(reqId, 与请求标的与周期一致且 start ≤ endUtc 的 K 线, finished = true)。错误注入（162 等）在 P1b 加注入点。
class FakeHistoricalData final : public IHistoricalData {
 public:
  explicit FakeHistoricalData(FakeClock& clock, FaultRegistry* faults = nullptr);
  void SetListener(IHistoricalDataListener* listener) override;
  Status RequestBars(const HistoricalRequest& request) override;
  Status RequestHeadTimestamp(std::int64_t reqId, const Instrument& instrument) override;
  Status Cancel(std::int64_t reqId) override;

  void SeedBars(std::vector<Bar> bars);
  [[nodiscard]] std::size_t RequestCount() const noexcept;

 private:
  FakeClock& clock_;
  IHistoricalDataListener* listener_{nullptr};
  std::vector<Bar> bars_;
  std::size_t requests_{0};
};

// ---------------------------------------------------------------------------
/// @brief Fake 合约仓库：直接复用 InstrumentCatalog 的语义。
class FakeInstrumentRepository final : public IInstrumentRepository {
 public:
  Status Upsert(const Instrument& instrument) override;
  [[nodiscard]] Result<Instrument> Get(InstrumentId id) const override;
  [[nodiscard]] Result<Instrument> FindBySymbol(std::string_view symbol, SecType secType,
                                                std::string_view primaryOrIndexExchange) const override;

 private:
  InstrumentCatalog catalog_;
};

// ---------------------------------------------------------------------------
/// @brief Fake 交易日历：测试逐日设定时段（不需要数据文件），未设定的日期返回 CalendarOutOfRange。
///        需要真实日历行为的测试请用 DataTradingCalendar + TD-CAL-01。
class FakeTradingCalendar final : public ITradingCalendar {
 public:
  void SetSession(const TradingSession& session);
  [[nodiscard]] CivilDate FirstDate() const override;
  [[nodiscard]] CivilDate LastDate() const override;
  [[nodiscard]] Result<TradingSession> SessionOn(CivilDate etDate) const override;
  [[nodiscard]] Result<bool> IsTradingDay(CivilDate etDate) const override;
  [[nodiscard]] Result<TradingSession> NextTradingSession(CivilDate etDate) const override;
  [[nodiscard]] Result<TradingSession> PreviousTradingSession(CivilDate etDate) const override;
  [[nodiscard]] Result<bool> IsWithinRth(TimestampUtc t) const override;
  [[nodiscard]] Result<TradingSession> SessionContaining(TimestampUtc t) const override;
  [[nodiscard]] Result<TradingSession> NextOpenAfter(TimestampUtc t) const override;

 private:
  std::vector<TradingSession> sessions_;
};

// ---------------------------------------------------------------------------
class FakeConfigStore final : public IConfigStore {
 public:
  void SetStored(StoredConfig config);
  Result<StoredConfig> Load() override;
  Status Save(std::string_view text) override;
  [[nodiscard]] std::size_t SaveCount() const noexcept;

 private:
  std::optional<StoredConfig> stored_;
  std::size_t saves_{0};
};

// ---------------------------------------------------------------------------
class FakeAccountData final : public IAccountData {
 public:
  void SetSummary(AccountSummary summary);
  Status RequestRefresh() override;
  [[nodiscard]] Result<AccountSummary> Latest() const override;

 private:
  std::optional<AccountSummary> summary_;
};

// ---------------------------------------------------------------------------
class FakeSecretStore final : public ISecretStore {
 public:
  Status Put(std::string_view name, std::string_view secret) override;
  Result<std::string> Get(std::string_view name) override;
  /// @brief 模拟"换电脑 / 换用户后无法解密"（ACC-04.AC2）。
  void SimulateUndecryptable(bool on) noexcept;

 private:
  std::map<std::string, std::string, std::less<>> secrets_;
  bool undecryptable_{false};
};

// ---------------------------------------------------------------------------
struct JournalEntry {
  std::uint64_t sequence{0};
  std::string recordType;
  std::string payload;
  JournalFlush flush{JournalFlush::Batched};
};

/// @brief Fake 日志文件：内存记录；支持 fault::kJournalWriteFail。
class FakeJournal final : public IJournal {
 public:
  explicit FakeJournal(FaultRegistry* faults = nullptr);
  Result<std::uint64_t> Append(std::string_view recordType, std::string_view payload, JournalFlush flush) override;
  Status Flush() override;
  [[nodiscard]] const std::vector<JournalEntry>& Entries() const noexcept;

 private:
  FaultRegistry* faults_;
  std::vector<JournalEntry> entries_;
};

// ---------------------------------------------------------------------------
class FakeFlexReport final : public IFlexReport {
 public:
  void SetReport(std::string queryId, std::string content);
  Result<std::string> Download(std::string_view queryId) override;

 private:
  std::map<std::string, std::string, std::less<>> reports_;
};

// ---------------------------------------------------------------------------
/// @brief Fake 单实例锁：SetHeldByOtherInstance(true) 模拟"已有实例运行"（ARC-08.AC1、EX-AD-01）。
class FakeSingleInstanceLock final : public ISingleInstanceLock {
 public:
  void SetHeldByOtherInstance(bool held) noexcept;
  bool TryAcquire() override;
  void Release() override;
  [[nodiscard]] bool Held() const noexcept;

 private:
  bool heldByOther_{false};
  bool held_{false};
};

// ---------------------------------------------------------------------------
/// @brief 记录全部应用事件。
class FakeAppEventSink final : public app::IAppEventSink {
 public:
  void Publish(const app::AppEvent& event) override;
  [[nodiscard]] const std::vector<app::AppEvent>& Events() const noexcept;
  [[nodiscard]] std::size_t Count(app::AppEventKind kind) const noexcept;
  void Clear() noexcept;

 private:
  std::vector<app::AppEvent> events_;
};

// ---------------------------------------------------------------------------
/// @brief Fake 手续费估算（PF-10⑥）：每单固定金额 + 每股金额（默认均为 0）。真实费率模型见 06 Q-18、IR-01（FixedFeeEstimator）。
class FakeFeeEstimator final : public IFeeEstimator {
 public:
  FakeFeeEstimator(Money perOrder = Money{}, Money perShare = Money{});
  [[nodiscard]] Money Estimate(InstrumentId instrument, Side side, std::int64_t shares, Price price) const override;

 private:
  Money perOrder_;
  Money perShare_;
};

}  // namespace ts::fakes
