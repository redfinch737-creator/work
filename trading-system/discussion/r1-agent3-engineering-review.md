# 第 1 轮评审：Agent3（生产工程）对需求规格书 v1.1 的工程审查

> 审查对象：02-requirements-spec-v1.1.md
> 参考：00-original-request.md、01-requirements-clarification-v1.0.md、01b-design-review-v0.4.md
> 角度：能不能做、怎么做、哪里有坑。不写代码，不构成投资建议。
> IBKR 行为凡能查到的都附了官方文档链接；查不到或文档写得含糊的，标"需实测"。查询日期 2026-11-29。

## 总评

v1.1 的业务逻辑已经比较完整，编号、验收、阶段、测试的追溯框架也可以直接用于开发。从实现角度看，主要问题集中在 IBKR 接口的实际限制上：**外部手工单识别、止损单和可卖股数的关系、每周重新登录、拆股后历史数据被券商回溯调整、成交历史只能查当天、行情线默认只有 100 条**，这几处按现在的写法要么做不出来，要么验收标准无法测试。架构上，三个 project 的划分和"核心库不碰 TWS 头文件"互相矛盾，另外缺了合约主数据、交易日历、配置、行情线分配、错误码映射等几个必需模块。阶段划分有两处依赖倒挂（PF-15 依赖 P4 的预判，P1 的对账依赖 P3 的 CON-05），P1 和 P3 的工作量明显偏重。建议先改完末尾列出的"必须修改"各条再冻结；P0 的纯逻辑部分可以按原计划并行开工。

---

## 一、架构

### E-01 三个 project 与"核心库不含 TWS 头文件"冲突，适配层没有归属

- **涉及条目**：ARC-01、ARC-02、TST-01、TST-03
- **问题**：ARC-02 要求 TradingCore 不 include TWS API 头文件，ARC-01 又说 TradingApp 是"界面薄壳"。那么 TWS 适配器、SQLite 存储、DPAPI、日志文件写入这些真实实现放在哪里？放进 TradingApp，测试工程链接不到，TST-03 的契约测试就跑不了；放进 TradingCore，就违反 ARC-02，覆盖率排除清单也很难划清。
- **依据**：工程结构常识；TST-03 要求契约测试直接调用真实适配器。另外 TWS API 自 10.35.01 起改用 Protobuf，官方建议 C++ 客户端静态链接（[Protobuf 介绍](https://www.interactivebrokers.com/docs/tws-api/protobuf/introduction)、[C++ DLL 与静态链接](https://www.interactivebrokers.com/docs/tws-api/doc/notes-limitations/limitations/c-dl-ls-and-static-linking)），所以 TWS API 源码本身最好也单独编成一个静态库。
- **建议改法**（替换 ARC-01）：
  > ARC-01：Solution 含 5 个 project：
  > ① **TradingCore**（静态库）：领域层与应用层，只依赖 C++ 标准库，不 include Windows、Qt、TWS、SQLite 头文件；可在 Linux/clang 下编译（供 TST-04 变异测试使用）。
  > ② **TradingInfra**（静态库）：IBroker / IMarketDataFeed / IHistoricalData / IStorage / ISecretStore / IJournal 等接口的真实实现（TWS、SQLite、DPAPI、文件日志）。
  > ③ **TwsApiClient**（静态库）：IBKR 官方 C++ 客户端源码与其 Protobuf 生成代码，原样编译，不改源码。
  > ④ **TradingApp**（Qt 6 exe）：界面与 ViewModel 绑定，组装各层，不含业务计算。
  > ⑤ **TradingTests**（GoogleTest exe）：链接 ①②，单元测试只用 ①，契约/集成测试用 ②。
  > 验收：VS 2026 打开 .sln 一次构建通过；依赖检查脚本确认 ① 不 include 上述外部头文件；TradingApp 中无业务计算。
  >
  > 同时把第 0.3 节"三个 project"一行改为"五个 project（核心、适配、TWS 客户端、界面、测试）"。孟军原文要求两个 project，这里属于有意偏离，需告知。
- **严重程度**：高

### E-02 缺少几个必需模块和接口

- **涉及条目**：ARC-02、ARC-03、STR-07、PF-10、RSK-10、DAT-01、OMS-01
- **问题**：规格书列出的 6 个接口不够。以下内容每一项都会被多个需求用到，现在没有编号，开发时只能各自临时实现：
  1. **合约主数据**：标的用 IBKR 的 conId 做主键（同名代码不唯一，VIX 是指数 secType=IND，需要 exchange=CBOE），保存 primaryExchange、最小价位（STR-07 的"1 个最小价位"要用）、交易时段、代码变更记录。
  2. **交易日历**：IBKR API 没有历史节假日表，`reqContractDetails` 返回的交易时段只覆盖最近几天（需实测具体天数）。回放和回测需要 2000 年至今的完整日历，只能内置一份数据文件并每年更新，再用合约明细里的交易时段做交叉核对。
  3. **配置管理**：配置 schema、版本号、迁移（NFR-05 已提到）、默认值、哪些项可在运行中修改。
  4. **账户数据**：净值、现金、可用资金、当日盈亏（RSK-10、PF-10 ① 的"总净值"都要用）。IBKR 有 `reqAccountSummary`、`reqPnL` 等，但字段口径需要实测确认。
  5. **错误码映射表**：IBKR 错误码 → 内部分类（连接 / 行情 / 订单拒绝 / 限速 / 仅提示）→ 处理动作。IBKR 的 2104、2106、2158 等其实是"正常"提示，不能当错误处理（见 [错误码](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes)）。
  6. **订单编号与 clientId 管理**：`nextValidId` 的持久化、clientId 固定分配（改单必须用原来的 clientId，见 E-08）。
  7. **行情线分配器**：见 E-14。
  8. **密钥存储**（ISecretStore，DPAPI 实现）和**日志文件**（IJournal，LOG-03 的实现）。
- **依据**：[错误码](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes)；[改单规则](https://interactivebrokers.github.io/tws-api/modifying_orders.html)；交易日历与合约明细覆盖天数"需实测"。
- **建议改法**（在第 2 节新增）：
  > ARC-07：新增接口 IInstrumentRepository（合约主数据，主键 conId）、ITradingCalendar（内置 NYSE 日历文件 + 合约交易时段核对）、IConfigStore（带 schema 版本与迁移）、IAccountData（净值/现金/当日盈亏）、ISecretStore、IJournal；新增模块 ErrorCodeMap（错误码分类表，每个码有处理动作和测试）、OrderIdAllocator（持久化 nextValidId 与固定 clientId）、MarketDataLineBudget（见 E-14）。每个接口有真实实现和 Fake 实现。阶段：P0（接口与 Fake）、P1（真实实现）。
  > 验收：交易日历覆盖 2000-01-01 至当年 +1 年，与合约交易时段核对不一致时生成告警；错误码表覆盖本文出现的所有错误码。
- **严重程度**：高

### E-03 "单线程事件循环"要写清楚线程划分

- **涉及条目**：ARC-04、NFR-02、LOG-03、STR-06
- **问题**：TWS API 的 C++ 客户端必须有一个 EReader 线程负责读 socket；Qt 界面必须在主线程；SQLite 异步落库、历史数据下载解析、回测都不能放在业务线程里（否则一次回测就会卡住风控）。"业务逻辑单线程"本身是对的，但现在的写法容易被理解成整个程序单线程。
- **依据**：TWS API 的 EReader/EReaderOSSignal 结构（官方示例程序均如此，[初始设置](https://interactivebrokers.github.io/tws-api/initial_setup.html)）；NFR-02 的 50 ms 要求业务线程不能被长任务阻塞。
- **建议改法**（替换 ARC-04）：
  > ARC-04：线程模型固定为：① 界面线程（Qt 主线程，只读 ViewModel 快照、发命令）；② 业务线程（唯一修改账本、订单、组合状态的线程，单线程事件队列）；③ EReader 线程（只解码 IBKR 消息并转成事件投递到 ②，不做业务判断）；④ 存储线程（SQLite 写入）；⑤ 后台任务线程池（历史下载、回测、质量检查，结果以事件形式回到 ②）。② 之外的线程不得修改业务状态。
  > 验收：同一输入事件序列多次运行，账本逐字节一致；回测运行期间注入行情，NFR-02 仍达标。
- **严重程度**：中

### E-04 定点数的细节没写，MSVC 有一个具体的坑

- **涉及条目**：ARC-05、NFR-04、PF-10、OMS-03
- **问题**：
  1. 价格 × 股数 × 比例这类连乘，中间结果会超过 int64。GCC/Clang 有 `__int128`，**MSVC 没有**，要用 `_mul128` 内建函数或自写 128 位乘除。
  2. 没写取整规则（四舍五入、银行家舍入、向零取整），NFR-04 逐字节一致的前提是全系统同一规则。
  3. IBKR 回传的价格、平均成本、佣金都是 double，数量是 Decimal 类型（可能有小数股）。从 double 转定点的那一刻就要定好规则，否则"账本无浮点"只是表面上的。
  4. 股数用什么类型没写。IBKR 支持小数股，分红再投、拆股零头都可能产生小数持仓。
- **依据**：MSVC 不支持 `__int128` 属于编译器已知限制；IBKR 数量为 Decimal 类型见 [Intel 十进制库说明](https://www.interactivebrokers.com/docs/tws-api/doc/unique-configurations/implementing-the-intel-decimal-library-for-mac-os-and-linux)。
- **建议改法**（替换 ARC-05）：
  > ARC-05：金额、价格用 int64 定点（× 10⁴）；股数用 int64 定点（× 10⁴，支持小数股，下单时按合约规则取整）；比例与百分比用 int64 定点（× 10⁶）。中间乘积用 128 位运算（MSVC 下用 `_mul128`/`_umul128` 封装），结果超出 int64 报错不截断。取整规则统一为"四舍五入（远离零）"，例外须单列（PF-10 的买入 floor、卖出 ceil）。IBKR 传来的 double 在适配层边界一次性转换为定点并记录原值。指标计算用 double。
  > 验收：溢出、取整边界、double 边界值（如 0.1+0.2）各有测试；账本中无 double 字段。
- **严重程度**：中

### E-05 时间口径要补 IBKR 时间格式

- **涉及条目**：ARC-03、DAT-04、DAT-05
- **问题**：IBKR 历史数据返回的时间格式取决于请求参数：日线返回不带时区的日期字符串，分钟线可以返回时间戳或"日期 时间 时区"字符串；请求参数 endDateTime 不写时区时按 TWS 登录时区解释。用户的电脑在美国中部时区，TWS 登录时区也可能不是美东，处理不好就会整体错一小时或错一天。
- **依据**：[历史 K 线](https://interactivebrokers.github.io/tws-api/historical_bars.html)（formatDate 参数）；具体时区行为"需实测"。
- **建议改法**（在 ARC-03 验收标准后追加）：
  > 适配层请求历史数据一律用 formatDate=2（时间戳）并在 endDateTime 中显式写 "US/Eastern"；日线日期按美东交易日解释；入库前统一转 UTC。电脑系统时区、TWS 登录时区分别设为美东与美中时各跑一次契约测试，结果一致。
- **严重程度**：中

### E-06 日志"先写文件再写库"要定义清楚语义

- **涉及条目**：LOG-03、NFR-03
- **问题**："批量刷盘"和"强杀进程后账本不丢"放在一起有歧义：进程被强杀时，已经调用过 WriteFile 的数据在系统缓存里，不会丢；断电时没刷盘的那一批会丢。另外"崩溃恢复以日志文件为准"不够，真正的最终依据是券商（重启后必须对账）。最关键的一点没写：**下单前必须先把"准备下单"记录同步刷盘**，否则崩溃后会出现"券商有单、本地无记录"，这张单会被误判成外部手工单（见 E-07）。
- **依据**：Windows 文件写入语义（WriteFile 写入系统缓存，FlushFileBuffers 才落盘）；E-07 的分析。
- **建议改法**（替换 LOG-03）：
  > LOG-03：业务事件先顺序追加到日志文件（每条带序号和 CRC32），再由存储线程写入 SQLite。订单类事件（准备下单、改单、撤单）在发给券商**之前**同步落盘（FlushFileBuffers）；行情和界面类事件可批量落盘（默认每 200 ms 或每 100 条）。重启时：先按日志文件重放补齐 SQLite，再与券商对账（CON-05），以券商为准并记录差异。
  > 验收：① 在"准备下单已落盘、尚未发出"和"已发出、未收到回报"两个时间点分别强杀进程，重启后无重复下单、无遗漏记录；② 模拟断电（丢弃最后一批未刷盘数据）后重启，订单类记录不丢。
- **严重程度**：中

---

## 二、券商接口可行性

### E-07 外部手工单识别：orderRef 方法有三个漏洞

- **涉及条目**：LOG-02、OMS-04、PF-09
- **问题**：
  1. **看不到别人的单**：不用"主 clientId"连接时，只能收到本连接自己 clientId 的订单和成交，TWS 手工单、手机下单根本收不到，自然无法标为"手动-外部"。
  2. **orderRef 可以被人手填**：TWS 下单界面里也能填 Order Ref，前缀"PPQ-"不能证明来源。规格书已要求"且本地有记录"，这一点是对的，但应以本地记录为主，前缀只是辅助。
  3. **崩溃窗口**：下单发出后、本地记录写入前崩溃，重启后这张单会被判为外部单（见 E-06）。
  4. **IB Gateway 只能查当天成交**：程序晚上挂了、第二天才起来，前一天的成交用 API 补不回来（见 E-20）。
- **依据**：[ClientId 0 与主 Client ID](https://www.interactivebrokers.com/docs/tws-api/doc/order-management/client-id-0-and-the-master-client-id)（不用主 Client ID 时只返回本 clientId 的交易）；[成交与佣金](https://interactivebrokers.github.io/tws-api/executions_commissions.html)（要收到所有客户端的佣金报告须用主 Client ID 连接；IB Gateway 无法改 Trade Log 设置，只返回当天成交）。
- **建议改法**（替换 LOG-02，并修改 OMS-04）：
  > OMS-04：本系统使用固定 clientId（配置项，默认 7），并在 TWS/Gateway 中把"Master API client ID"设为同一值，以便接收全部订单与成交。每张订单的 orderRef = "PPQ-" + 本地订单编号；下单前先落盘本地记录（LOG-03）。
  > LOG-02：成交来源判定按以下顺序：① 本地有该 orderId+clientId（或 permId）的记录 → 本系统（按记录里的来源区分"自动"与"手动-本系统界面"）；② 成交的 clientId 不等于本系统 clientId，或 orderRef 不能匹配本地记录 → 手动-外部；③ orderRef 带前缀但本地无记录 → 标为"来源待确认"，生成事件请用户确认，不自动归类。
  > 验收：① TWS 手工下单 → 手动-外部；② 在 TWS 手工单里填入 "PPQ-123" → 不被误判为本系统；③ 发单后、记录前强杀进程 → 重启后不出现"手动-外部"误判。
- **严重程度**：高

### E-08 券商端止损单和"可卖股数"互相矛盾，数量调整有超卖风险

- **涉及条目**：RSK-02、RSK-04、RSK-03、PF-10、STR-08
- **问题**：
  1. **逻辑矛盾**：RSK-02 让止损单占用 Core + Swing 全部股数，RSK-04 又规定"可卖股数 = 持股 − 保护单占用"。这样一来，只有 Intraday 层能卖，而 P0–P3 日内层固定为 0，于是**Swing 策略卖不了，再平衡卖 Core 也被拦截**。
  2. **调整时的超卖窗口**：要卖 Swing 层 30 股，必须先把止损单从 100 股改到 70 股，等券商确认后再发卖单。如果先发卖单，止损同时触发就会多卖 30 股，保证金账户里变成做空。
  3. **改单的限制**：改单必须用原 clientId；手工单需要 clientId 0 绑定后才能改；官方建议只改价格、数量、有效期。
  4. **止损单要是 GTC 才能"程序退出后仍在"**；拆股等公司行动后 GTC 单是否被券商取消，需实测。
- **依据**：[改单](https://interactivebrokers.github.io/tws-api/modifying_orders.html)（须同一 clientId；建议只改价格、数量、tif）；[OCA 组](https://interactivebrokers.github.io/tws-api/oca.html)（ocaType 2/3 为"其余订单按比例减量"，"with block"带防超额成交保护）。GTC 止损单在公司行动后的处理、OCA 减量是否按成交股数精确减少："需实测"。
- **建议改法**（替换 RSK-04，并在 RSK-02 追加）：
  > RSK-04：可卖股数按层计算：某层可卖 = 该层股数 − 该层已有在途卖单。卖出 Core 或 Swing 层股数时，OMS 按"两步法"执行：① 先把保护止损单数量减去本次卖出股数，等券商回报确认新数量；② 再发卖单；③ 卖单撤销或部分成交后，把未卖出的股数加回止损单。第 ① 步失败则不发卖单并告警。
  > RSK-02 追加：保护止损单一律 GTC，使用本系统固定 clientId 下单；每次持仓变化（含外部手工单、公司行动）后 5 秒内核对"止损单数量 ≤ Core + Swing 股数"，超出则立即减量并告警。备选方案（P3 前实测决定）：把卖单与止损单放入同一 OCA 组（ocaType=2），用券商端减量代替两步法。
  > 验收：止损触发与卖单同时成交的故障注入测试中，持仓不出现负数。
- **严重程度**：高

### E-09 订单状态列表不准确

- **涉及条目**：OMS-02
- **问题**：规格书列的状态里缺 PendingCancel、ApiCancelled，新版文档还有 PreCancelled、WarnState；"部分成交"不是一个状态，而是 Submitted 状态下 filled > 0。另外官方说明会经常收到内容相同的重复 orderStatus 消息。
- **依据**：[新版订单状态说明](https://www.interactivebrokers.com/docs/tws-api/doc/order-management/order-status/understanding-order-status-message)（Inactive、PendingSubmit、PreSubmitted、Submitted、Filled、PendingCancel、PreCancelled、Cancelled、WarnState；PendingCancel 期间仍可能成交）；[旧版下单说明](https://interactivebrokers.github.io/tws-api/order_submission.html)（ApiPending、ApiCancelled；"通常会收到内容相同的重复 orderStatus 消息"）。
- **建议改法**（替换 OMS-02）：
  > OMS-02：本地订单状态机覆盖 IBKR 状态 ApiPending、PendingSubmit、PreSubmitted、Submitted、PendingCancel、PreCancelled、ApiCancelled、Cancelled、Filled、Inactive、WarnState，另加本地状态 Created（已落盘未发送）与 Unknown（PendingSubmit 超时 N 秒无回报，主动查询对账）。部分成交用 Submitted + 已成交数量 > 0 表示。成交数量以 execDetails 为准，orderStatus 只用于状态显示；重复的 orderStatus 消息幂等处理。PendingCancel/PreCancelled 期间到达的成交必须记账。
  > 验收：状态转换表全覆盖；"撤单途中成交"测试通过。
- **严重程度**：中

### E-10 消息速率是全局的，下单、撤单、行情请求、历史请求共用一个额度

- **涉及条目**：OMS-05、DAT-06、RSK-09
- **问题**：IBKR 的限制是客户端发往 TWS 的**所有**消息每秒最多 50 条（等于行情线数 / 2），超出会被拒绝或断开。OMS-05 和 DAT-06 分开限速，加起来可能超标。Kill Switch 一次撤很多单、断线重连后一次性重新订阅 100 个标的，都会冲到这个上限。
- **依据**：[错误码 100](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes)（超过每秒 50 条消息，TWS 可能断开客户端）；[限速说明](https://www.interactivebrokers.com/docs/tws-api/doc/pacing-limitations/introduction)（每秒最多请求数 = 最大行情线数 / 2）；[限速行为](https://www.interactivebrokers.com/docs/tws-api/doc/pacing-limitations/pacing-behavior)（TWS 中有"拒绝超速消息 / 自动排队"选项；违规三次会话结束）。
- **建议改法**（替换 OMS-05）：
  > OMS-05：适配层设一个全局发送限速器（令牌桶，默认 40 条/秒，上限 = 行情线数 / 2 − 余量），所有发往 TWS 的消息都经过它，按优先级排队：撤单与止损改单 > 下单 > 行情订阅 > 历史数据请求。另设在途订单数上限（可配置）。TWS 中勾选"Reject messages above maximum allowed message rate"，以便超速时收到错误码 100 而不是被静默延迟。
  > 验收：Kill Switch 撤 100 张单与重订阅 100 个标的同时发生，不触发错误码 100，撤单全部在 3 秒内发出。
  >
  > 同时把 RSK-09 验收改为"触发后 1 秒内开始撤单，撤单请求按限速器优先级最先发出"。
- **严重程度**：中

### E-11 断线重连要区分"TWS 和券商断开"与"程序和 TWS 断开"

- **涉及条目**：CON-02、CON-03、CON-05
- **问题**：IBKR 有两种断线：① TWS/Gateway 与券商服务器断开（错误码 1100），这时 API socket 还连着，**不应断开重连**，等 1101（恢复但数据丢失，需重新订阅行情）或 1102（恢复且数据保留）；② 程序与 TWS 的 socket 断开（connectionClosed、504、502），这才需要按 5 分钟重连。另外断开后马上用同一 clientId 重连，可能收到 326（clientId 已占用）。
- **依据**：[旧版消息码](https://interactivebrokers.github.io/tws-api/message_codes.html)（1100 / 1101 / 1102 / 1300 / 326 / 2110 的说明）。
- **建议改法**（替换 CON-02）：
  > CON-02：① 收到 1100/2110：进入"券商断开"状态，自动交易暂停，不断开 socket，等待恢复；收到 1101 时重新订阅全部行情并对账，收到 1102 时直接对账。② socket 断开（connectionClosed / 502 / 504）：等 5 分钟后重连，失败则每 5 分钟重试；收到 326 时等 30 秒再试，不更换 clientId。③ 收到 1300 时按新端口重连并告警。
  > 验收：Fake 券商分别模拟 1100→1101、1100→1102、socket 断开、326 四种场景，行为符合上述规则。
- **严重程度**：中

### E-12 "每周重新登录"没有专门的错误码，原验收无法测试

- **涉及条目**：CON-06、TST-03
- **问题**：CON-06 的验收是"收到相应错误码时提醒用户"，但 IBKR 错误码表里**没有**表示"需要人工二次验证"的码。实际表现是：每天自动重启不需要人工（开了 Auto restart 时），每周一次的重新认证需要人工输入密码和二次验证，这期间 TWS/Gateway 停在登录界面，API 端口不可用，程序只会看到"连不上"（502）。
- **依据**：[错误码](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes) 与 [旧版消息码](https://interactivebrokers.github.io/tws-api/message_codes.html) 中均无登录/二次验证相关代码；[每日与每周重新认证](https://www.interactivebrokers.com/docs/tws-api/doc/tws-settings/daily-weekly-reauthentication)（建议 API 用户选择"Never lock"和"Auto restart"；每周认证周期从周一开始）。认证截止的具体时刻"需实测"。
- **建议改法**（替换 CON-06）：
  > CON-06：用以下规则推断"可能需要人工登录"并提醒用户：① socket 连续 3 次重连失败（502）；或 ② 检测到本机 TWS/Gateway 进程存在但端口不监听；或 ③ 处于每周认证窗口（时间段可配置，P1 实测后填入）且连接失败。提醒通过系统通知（INotifier）和界面红色横幅发出，提醒后仍按 CON-02 每 5 分钟重试，但不重复弹窗。不尝试自动输入密码或绕过二次验证。
  > 验收：Fake 环境模拟"端口不监听"与"进程不存在"两种情况，各在第 3 次失败后发出一次提醒。
  >
  > 可选（需孟军同意）：第三方开源工具 IBC 可自动处理每日重启弹窗，但不能代替每周二次验证，且需单独评估。
- **严重程度**：高（原写法无法实现）

### E-13 行情类型识别可以做，但要写清楚请求方式和过期判断

- **涉及条目**：CON-07、RSK-08、PF-08
- **问题**：
  1. 只有请求了延迟类型（reqMarketDataType(3)），IBKR 才会在没有实时订阅时自动退回延迟数据，并通过 marketDataType 回调告知。如果请求实时类型（1）而无订阅，会收到错误 354。两种做法行为不同，规格书要定一种。
  2. "过期超过 N 秒"对冷门股会误判：冷门股几分钟没有成交很正常。
  3. 收盘后返回"冻结"（Frozen）是正常现象，不应报警。
  4. 用户在手机上登录实盘、程序连 Paper 时，会收到 10197（竞争会话，无行情）。
- **依据**：[行情类型](https://interactivebrokers.github.io/tws-api/market_data_type.html)（四种类型；请求类型 3 时无订阅自动切换延迟，并回调 marketDataType）；[错误码](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes)（354 无实时行情；10197 同时登录模拟与实盘）；[行情推送频率](https://www.interactivebrokers.com/docs/tws-api/doc/md/streaming-data)（美股约 250 ms 一次快照，不是逐笔）。
- **建议改法**（替换 CON-07）：
  > CON-07：连接后固定调用 reqMarketDataType(1)（只要实时）。每个标的的行情状态 = 实时 / 冻结 / 延迟 / 无订阅（354）/ 竞争会话（10197）/ 过期。"过期"按标的单独判断：开盘时段内超过 max(N 秒, 该标的近 20 日平均成交间隔 × 3) 没有任何报价更新（买价、卖价或成交价）。收盘后的冻结状态只显示不报警。只有"实时且未过期"才允许自动交易（RSK-08）。
  > 验收：Fake 行情分别注入 354、10197、marketDataType=2/3、冷门股长时间无成交，状态判断正确。
- **严重程度**：中

### E-14 行情线默认 100 条，不够同时盯 100 个标的加指数和观察池

- **涉及条目**：NFR-02、UI-03、UI-04、AUT-01、DAT-01、AS-02
- **问题**：IBKR 默认最少 100 条行情线，按"佣金 / 8"或"净值 × 100 / 100 万美元"取大者，大多数个人账户就是 100 条。NFR-02 的压力测试就按 100 个标的，再加上 SPY、QQQ、VIX、板块 ETF、观察池，必然超额。用户同时开着 TWS 看盘也会占用同一份额度（文档说额度可用于 TWS 或 API，是否共用一池需实测）。规格书里没有任何关于超额时怎么办的需求。
- **依据**：[行情线分配](https://www.interactivebrokers.com/docs/general/market-data-subscriptions/market-data-lines/how-market-data-is-allocated)（初始 100 条并发实时行情线，可在 TWS 或 API 中显示；之后按佣金/8、净值×100/100 万、100 三者取大）。5 秒 K 线（reqRealTimeBars）和 keepUpToDate 是否占线、是否另有上限："需实测"。
- **建议改法**（新增 DAT-11，并修改 NFR-02 验收）：
  > DAT-11：行情线分配器（MarketDataLineBudget）：可用额度为配置项（默认 80，给 TWS 留 20）。按优先级分配：① 有在途订单或已开启自动策略的持仓；② 其余持仓；③ 策略引用的指数/ETF；④ 观察池。超额部分改为每 60 秒轮询快照（snapshot）并在界面标注"轮询"，轮询标的不得用于自动交易。收到"已达最大行情数"错误时降低额度并告警。
  > 验收：配置额度 10、请求 30 个标的时，前 10 个实时、其余轮询，且自动交易只作用于实时标的。
  >
  > NFR-02 验收改为："压力测试 80 个实时标的 + 20 个轮询标的"。
- **严重程度**：高

### E-15 实盘 1 分钟 K 线与历史 1 分钟 K 线来源不同，结果会不一致

- **涉及条目**：AUT-01、STR-06、REV-04、AS-04
- **问题**：规格书没有说实盘时 1/5 分钟 K 线从哪里来。可选来源有三种：① 用 reqMktData 的报价自己合成（这是约 250 ms 的快照，不是逐笔，成交量不准）；② 用 reqRealTimeBars 的 5 秒 K 线合成；③ 用 reqHistoricalData 的 keepUpToDate。官方明确说**历史数据会过滤掉 NBBO 之外的成交，成交量通常低于实时数据，VWAP 也会不同**。所以实盘算出的指标和回测用的指标天然有差异，策略"回测能触发、实盘不触发"会经常发生。
- **依据**：[行情限制](https://www.interactivebrokers.com/docs/tws-api/doc/md/market-data-limitations)（历史数据排除 NBBO 外成交，量与 VWAP 不同）；[历史 K 线](https://interactivebrokers.github.io/tws-api/historical_bars.html)（keepUpToDate 只能用于 5 秒及以上 K 线，且 endDate 须为空）；[行情推送频率](https://www.interactivebrokers.com/docs/tws-api/doc/md/streaming-data)。
- **建议改法**（新增 DAT-12）：
  > DAT-12：实盘 1 分钟 K 线由 reqRealTimeBars（5 秒，TRADES）合成，标记为"实时合成"；每日收盘后用历史接口下载的 1 分钟 K 线替换当日数据，标记为"历史"。回测只用"历史"数据。AUT-03 快照记录所用 K 线的来源标记。每日生成"实时合成 vs 历史"差异报告（收盘价、成交量、VWAP），差异超阈值告警。
  > 验收：差异报告每日生成；回测引擎拒绝读取"实时合成"数据。
- **严重程度**：中

---

## 三、数据管理

### E-16 "下载全部历史"做不到也不划算：退市股没有、1 分钟数据量巨大

- **涉及条目**：DAT-03、DAT-01、STR-06
- **问题**：
  1. **退市股票没有历史数据**，搬到其他交易所的股票在迁移之前的数据也常常没有。这意味着回测必然有幸存者偏差，规格书应写明。
  2. **1 分钟 K 线每次请求最长 1 天**（官方步长表：1 D 对应 1 分钟到 1 天）。100 个标的 × 5 年 × 252 天 ≈ 12.6 万次请求。1 分钟及以上周期没有硬限速但有"软限速"，实际速度需实测；即使每 2 秒一次也要约 3 天，每 10 秒一次要两周多。
  3. 各标的 1 分钟数据最早能到哪一年，文档没写，只能用 reqHeadTimestamp 逐个查。
- **依据**：[历史数据限制](https://interactivebrokers.github.io/tws-api/historical_limitations.html)（"不再交易的证券的数据"不可得；迁移交易所前的数据常不可得；步长表；同时最多 50 个未完成的历史请求；1 分钟以上取消硬限制但仍有软限速，请求过多会被节流并断开）；[最早数据时间](https://interactivebrokers.github.io/tws-api/head_timestamp.html)。实际下载速度与 1 分钟数据最早年份："需实测"。
- **建议改法**（替换 DAT-03）：
  > DAT-03：下载起点按周期分开：日线/周线/月线取 reqHeadTimestamp 给出的最早日期（全部历史）；1 分钟线默认取最近 2 年（可配置），且不早于 max(需求最早日, 回测起点 − 预热 bar 数)。下载前先估算请求次数与预计耗时并显示给用户确认。已退市或无数据的标的在清单中标为"无数据"，回测报告注明"存在幸存者偏差：退市标的不在数据集中"。
  > 验收：下载前显示预计耗时；对一个已退市代码请求时记录为"无数据"而不是反复重试。
- **严重程度**：高

### E-17 限速要按 IBKR 实际规则写，并给默认值

- **涉及条目**：DAT-06
- **问题**：A7 已指出硬限速只针对 30 秒及以下的小周期。本系统最小用 1 分钟，所以真正要防的是：同时未完成请求不超过 50 个、软限速导致的节流和断线、以及 E-10 的全局消息速率。现在 DAT-06 只写了"实测后固化"，没有默认值，开发和测试都无从下手。
- **依据**：[历史数据限制](https://interactivebrokers.github.io/tws-api/historical_limitations.html)；[行情限制](https://www.interactivebrokers.com/docs/tws-api/doc/md/market-data-limitations)（小周期的三条规则；BID_ASK 计两次）。
- **建议改法**（替换 DAT-06）：
  > DAT-06：历史请求限速参数按周期分组配置，初始默认：① ≤30 秒周期（首版不用）：遵守"15 秒内不发相同请求、同一合约 2 秒内不超过 5 个、10 分钟内不超过 60 个"；② ≥1 分钟周期：同时在途请求 ≤ 5 个，相邻请求间隔 ≥ 1 秒。所有请求经过 E-10 的全局限速器。收到错误码 162（含 pacing 字样）或请求 60 秒无响应时，按 30 秒、60 秒、120 秒……指数退避，上限 10 分钟。P1 实测后把实测值写回配置并记入变更记录。
  > 验收：Fake 历史服务注入 162 错误后按退避序列重试；实测报告附在 P1 退出材料中。
- **严重程度**：中

### E-18 合成数据与券商日线的核对标准过严

- **涉及条目**：DAT-02
- **问题**：日线收盘价是交易所的正式收盘价（收盘竞价），可能与当天最后一根 1 分钟 K 线收盘价不同；成交量也不会相等（见 E-15 的 NBBO 过滤）。"容差 1 分"作为硬验收会经常失败。另外日线、周线、月线直接下载只需很少几次请求，没必要由 1 分钟合成。
- **依据**：[行情限制](https://www.interactivebrokers.com/docs/tws-api/doc/md/market-data-limitations)（历史数据过滤导致量和 VWAP 差异）；收盘竞价与最后一分钟价格差异的幅度"需实测"。
- **建议改法**（替换 DAT-02）：
  > DAT-02：日线、周线、月线直接从券商下载并作为准数据；5 分钟线由 1 分钟线合成。每日核对"1 分钟合成日线"与"券商日线"：开盘价、最高价、最低价、收盘价差异超过 max(0.01 美元, 0.1%) 的写入质量报告，不作为失败，也不修改数据。
  > 验收：核对报告对注入的差异全部列出；无差异时报告为空。
- **严重程度**：中

### E-19 拆股后券商会回溯调整历史数据，与"只追加不覆盖"冲突；公司行动没有数据来源

- **涉及条目**：DAT-10、DAT-07、PF-13、PF-08、RSK-02
- **问题**：
  1. IBKR 的 TRADES 历史数据**已按拆股调整，但不按分红调整**。某只股票拆股后，再下载的历史价格全部变了，和库里已有的数据接不上。DAT-04 的"水位续传"会把调整前和调整后的数据拼在一起，产生一个假的价格跳变。
  2. TWS API 没有提供公司行动（拆股、分红）的历史列表。能用的来源：ADJUSTED_LAST（同时按拆股和分红调整）与 TRADES 对比可以反推出调整因子；账户侧的分红到账和拆股记录可从 Flex 报表取得。
  3. 拆股会让持仓股数变化但没有成交记录，LOG-02 会无法归类；止损单数量也要随之调整（E-08）。
- **依据**：[历史 K 线](https://interactivebrokers.github.io/tws-api/historical_bars.html)（"TRADES 按拆股调整，不按分红调整"；"ADJUSTED_LAST 按拆股和分红调整"）；[ADJUSTED_LAST](https://www.interactivebrokers.com/docs/tws-api/doc/market-data-historical/historical-bar-what-to-show/adjusted-last)；[Flex Web Service](https://www.interactivebrokers.com/docs/web-api/flex-web-service/introduction)（以 HTTP 方式取得在网页端预先配置的 Flex 报表）。ADJUSTED_LAST 支持哪些周期、Flex 报表里公司行动字段的格式："需实测"。
- **建议改法**（替换 PF-13，并在 DAT-10 后追加）：
  > PF-13：公司行动来源：① 价格侧：每日增量更新时，重新下载最近 10 个交易日的日线与库内数据比对，若各日价格比值恒定且 ≠ 1，判定为拆股/合股，生成"公司行动"记录（比例、日期）；分红从 ADJUSTED_LAST 与 TRADES 日线比值的跳变反推。② 账户侧：每日从 Flex 报表导入公司行动与分红现金记录。③ 持仓股数无成交而变化时，与 ① ② 匹配；匹配不上则生成事件请用户确认。确认后：调整股数、成本价、再平衡基准价、止损锚点和止损单数量；除息日的价差不计入类别盈亏。
  > DAT-10 追加：检测到拆股时，该标的所有周期的历史数据作为新版本整体重新下载（标记调整批次号），旧版本保留；回测按指定调整批次读取，默认读最新批次。
  > 验收：用一只历史上拆过股的标的做回放测试，拆股前后价格连续、除息日不触发盈亏型再平衡、止损单数量同步调整。
- **严重程度**：高

### E-20 成交历史只能用 API 查当天，"历史成交过的标的"和对账都缺数据来源

- **涉及条目**：DAT-01、LOG-01、CON-05、NFR-03、REV-02
- **问题**：reqExecutions 只返回当天（午夜以来）的成交；TWS 改设置后最多 7 天；**IB Gateway 无法改这个设置，只能查当天**。所以：DAT-01 的"历史成交过的标的"在首次运行时拿不到；程序有一天没运行，那天的成交（比如用户在手机上下的单、券商端止损单的触发）就补不回来。
- **依据**：[请求成交明细](https://www.interactivebrokers.com/docs/tws-api/doc/order-management/execution-details/request-execution-details)（只能取当天成交）；[成交与佣金](https://interactivebrokers.github.io/tws-api/executions_commissions.html)（7 天需改 TWS 的 Trade Log 设置；IB Gateway 无法修改，只返回午夜以来的成交）；[Flex Web Service](https://www.interactivebrokers.com/docs/web-api/flex-web-service/introduction)。
- **建议改法**（新增 DAT-13，并修改 CON-05）：
  > DAT-13：历史成交与账户流水来源 = IBKR Flex Web Service（用户在网页端建好 Flex Query，把查询编号与令牌存入 ISecretStore）。首次运行导入全部可得的历史成交；之后每日开盘前导入前一交易日的成交、公司行动、分红与出入金。Flex 导入的成交与 API 收到的成交按 execId 去重。阶段：P1。
  > CON-05 修改：对账范围 = 持仓 + 未成交订单 + 当日成交（API）+ 上次运行以来的成交（Flex，开盘前执行）。
  > 验收：首次运行后 DAT-01 清单包含过去成交过的标的；模拟"隔日未运行期间有外部成交"，次日开盘前被导入并标为"手动-外部"。
- **严重程度**：高

### E-21 存储方案与"查询 < 1 秒"的验收需要具体化

- **涉及条目**：DAT-08、AS-05、B3
- **问题**：
  1. "按区间查询 < 1 秒"没说区间多大。单标的 1 个月（约 8 千根）毫秒级；单标的 5 年（约 50 万根）冷启动时 1 秒可能不够。
  2. "按月分表"会产生几十张表，跨月查询要拼 UNION，代码复杂而收益不大。SQLite 用 `WITHOUT ROWID` 表、主键 (标的, 时间) 时，同一标的的数据在磁盘上连续存放，区间查询已经很快。
  3. 数据量：只算常规时段，100 标的 × 5 年约 5000 万行，约 2–4 GB；如含盘前盘后约 2.5 倍。单个文件太大时备份（NFR-05）和损坏恢复都慢。
- **依据**：SQLite 存储结构常识；具体性能"需实测"（P1 第一周做基准测试）。
- **建议改法**（替换 DAT-08）：
  > DAT-08：首版本地 SQLite，WAL 模式。行情数据按"周期 × 年份"分库文件（如 bars_1m_2024.db），表结构为 WITHOUT ROWID、主键 (instrument_id, ts)；账本、订单、配置放在单独的主库文件。
  > 验收（参考机器：4 核、16 GB 内存、SSD）：① 单标的 1 年 1 分钟数据读取 < 300 ms；② 单标的 5 年 1 分钟数据读取 < 1.5 秒（冷缓存）；③ 100 标的同一交易日 1 分钟数据读取 < 1 秒；④ 写入 100 标的 × 1 天增量 < 10 秒。
- **严重程度**：中

---

## 四、性能与资源

### E-22 50 ms 指标本身容易达到，关键是定义测量起止点

- **涉及条目**：NFR-02
- **问题**：进程内从收到行情到风控判断，正常应在 1 ms 以内，50 ms 很宽松。真正的风险是业务线程被长任务卡住（见 E-03）。另外 IBKR 美股行情本身约 250 ms 一次快照，这部分延迟不在系统控制范围内。验收要写明从哪里开始计时。
- **依据**：[行情推送频率](https://www.interactivebrokers.com/docs/tws-api/doc/md/streaming-data)。
- **建议改法**（替换 NFR-02 验收）：
  > 计时起点 = EReader 线程收到 tickPrice 回调的时刻；终点 = 风控链给出通过/拒绝的时刻。条件：80 个实时标的，每标的每秒 4 次报价，同时运行一个回测和一个历史下载任务。P95 < 50 ms，P99 < 200 ms。
- **严重程度**：低

### E-23 10 万根 K 线 30 帧要靠"按像素合并"，不能逐根画

- **涉及条目**：REV-01
- **问题**：1920 像素宽的屏幕最多画两千来根可分辨的 K 线。10 万根逐根用 QPainter 画，每帧可能要几十毫秒，平移缩放时达不到 30 帧。正确做法是按缩放级别合并：每个像素列只画该列内的最高、最低、开、收。另外验收没有指定机器配置。
- **依据**：绘图常识；具体帧率"需实测"。
- **建议改法**（替换 REV-01 验收）：
  > REV-01 验收：数据集 10 万根 1 分钟 K 线全部载入；在参考机器（同 E-21）、1920×1080 窗口下，全量显示与局部放大两种状态的平移、缩放均 ≥ 30 帧。实现要求：按可视范围与像素宽度做多级合并（LOD），每帧绘制的图元数量与屏幕宽度成正比，与数据总量无关。
- **严重程度**：中

---

## 五、安全与账户

### E-24 DPAPI 可行，但要写清楚"换电脑/重装系统后解不开"

- **涉及条目**：ACC-04、NFR-05
- **问题**：DPAPI（CryptProtectData，当前用户范围）能防止配置文件被拷走后直接读出，实现简单。但：① 备份恢复到另一台电脑或重装系统后无法解密；② 防不了以当前用户身份运行的恶意程序。规格书需要写明这两点，并给出恢复流程。
- **依据**：Windows DPAPI 的设计（绑定当前用户凭据）；无需 IBKR 资料。
- **建议改法**（在 ACC-04 后追加）：
  > 加密范围为"当前 Windows 用户"。备份中的加密字段在别的电脑或别的用户下无法解开，此时程序提示用户重新输入账户号、NAS 凭据、Flex 令牌，不得以明文写入备份。验收增加：把配置文件拷到另一用户下打开，程序提示重新输入而不崩溃。
- **严重程度**：低

### E-25 几处安全条目的措辞需修正

- **涉及条目**：ACC-05、ACC-06、ACC-07
- **问题**：
  - ACC-05："受信任 IP 只填 127.0.0.1"是 TWS 里的设置，本程序管不到；TWS 有专门的"只允许本机连接"选项。
  - ACC-06："账户号、持仓金额以外的敏感信息打码"读起来像是账户号不打码，与 ACC-01 矛盾。
  - ACC-07：Windows 默认管理员组和 SYSTEM 对用户目录也有权限，"仅当前用户可读"要说清楚是否移除这两者。
- **依据**：[TWS 的 API 配置](https://www.interactivebrokers.com/docs/tws-api/doc/tws-settings/tws-configuration-for-api-use/introduction)。
- **建议改法**：
  > ACC-05：程序只连接 127.0.0.1；用户手册要求在 TWS/Gateway 中勾选"Allow connections from localhost only"。程序启动时若配置的地址不是 127.0.0.1，拒绝连接并告警。
  > ACC-06：日志与崩溃转储中，账户号只保留后 4 位；Flex 令牌、NAS 密码不得出现；持仓金额可以出现。
  > ACC-07：数据目录放在 %LOCALAPPDATA%\TradingSystem，取消继承权限，只保留当前用户与 SYSTEM 的访问权限。
- **严重程度**：低

### E-26 账户模式校验再加两道保险

- **涉及条目**：CON-04、ARC-06
- **问题**：DU 前缀校验可行，账户号应取自连接后 managedAccounts 回调，而不是配置文件（配置可能填错）。另外可以加端口校验作为第二道保险：TWS 模拟盘默认 7497、实盘 7496；Gateway 模拟盘 4002、实盘 4001（默认值，用户可改）。
- **依据**：[TWS 的 API 配置](https://www.interactivebrokers.com/docs/tws-api/doc/tws-settings/tws-configuration-for-api-use/introduction)；默认端口以用户实际设置为准，"需实测"。
- **建议改法**（替换 CON-04 验收）：
  > 以连接后 managedAccounts 回调返回的账户号为准判断（Paper 须以 DU 开头，Live 不得以 DU 开头），同时须与配置中的账户号一致；端口为默认值时还须与模式匹配。任一不符即断开、不下任何请求、提示用户。
- **严重程度**：低

### E-27 Kill Switch 不能用"全局撤单"

- **涉及条目**：RSK-09
- **问题**：TWS API 有 reqGlobalCancel，一次撤销账户所有挂单，会把券商端止损单和用户的手工单一起撤掉，与 RSK-09"保留券商端止损单"冲突。开发时容易图省事用它。
- **依据**：reqGlobalCancel 的行为（撤销所有未成交订单）"需在 Paper 实测确认"是否包含其他 clientId 的订单。
- **建议改法**（在 RSK-09 后追加）：
  > 禁止使用 reqGlobalCancel。Kill Switch 按本地订单表逐张撤销"本系统下的、非保护止损类"订单，撤单请求走 E-10 限速器的最高优先级。
- **严重程度**：低

### E-28 行情订阅和 Paper 账户的几个前提要写进假设

- **涉及条目**：AS-02、STR-05、CON-07
- **问题**：
  1. VIX 是指数，需要单独的指数行情订阅（CBOE），美股 Level 1 订阅不一定包含。
  2. Paper 账户本身没有行情订阅，要在账户设置里把实盘的行情"共享"给 Paper 账户。
  3. 实盘和 Paper 同时登录（比如手机上开着实盘）时，Paper 会收到 10197，没有行情。
- **依据**：[错误码 10197](https://www.interactivebrokers.com/docs/tws-api/ref/error-codes)（同时登录模拟与实盘）；[行情限制](https://www.interactivebrokers.com/docs/tws-api/doc/md/market-data-limitations)（通过 API 取行情一般需付费订阅）。VIX 所需订阅名称与 Paper 共享步骤"需在账户里确认"。
- **建议改法**（修改 AS-02"当前假设"一栏）：
  > 有 IBKR 美股实时行情订阅（Level 1），并有覆盖 VIX 等指数的指数行情订阅；实盘行情已共享给 Paper 账户；运行 Paper 时不在其他设备上同时登录实盘（否则行情中断，见 CON-07）。
- **严重程度**：中

### E-29 止盈建议用券商端跟踪止损单，并和止损单放进同一 OCA 组

- **涉及条目**：RSK-03、AS-03、RSK-02
- **问题**：RSK-03 要程序在本地实时更新止盈价。程序断线或崩溃时止盈失效，而 IBKR 本身有跟踪止损单（TRAIL，支持按百分比）可以挂在券商端。但如果 Swing 层既被止损单（Core + Swing）覆盖，又被跟踪止盈单覆盖，两张卖单可能同时触发而超卖。
- **依据**：[OCA 组](https://interactivebrokers.github.io/tws-api/oca.html)；TRAIL 单在 Paper 的触发行为"需实测"。
- **建议改法**（替换 RSK-03）：
  > RSK-03：AS-03 的百分比跟踪止盈优先用券商端 TRAIL 单（trailingPercent = X），数量 = Swing 股数；ATR 倍数方式用本地监控，每根 1 分钟 K 线收盘后更新止盈价（只上移不下移）。止损单与止盈单的覆盖股数之和不得超过 Core + Swing：止损单数量改为 Core 股数 + 未被止盈单覆盖的 Swing 股数；或把两者放入同一 OCA 组（P3 前实测选定）。
  > 验收：止损与止盈同时触发的故障注入中，卖出总数不超过持股数。
- **严重程度**：中

---

## 六、阶段划分

### E-30 依赖倒挂一：PF-15 日内择时依赖 P4 的预判

- **涉及条目**：PF-15（P3）、TRD-01..05（P4）、AUT-04（P4）
- **问题**：PF-15 的"日内择时（用 1/5 分钟 K 线与趋势预判找较优价格）"放在 P3，但趋势预判（TRD）和自动交易策略框架（AUT-04）都在 P4。
- **依据**：第 6 节阶段表。
- **建议改法**：
  > PF-15 拆为：PF-15a（P3）：立即执行；截止时间默认收盘前 15 分钟，到点后剩余部分改为可成交限价单；收盘前 2 分钟仍未成交则撤单告警。PF-15b（P4）：日内择时执行，依赖 TRD-05 与 AUT-04。
- **严重程度**：中

### E-31 依赖倒挂二：P1 的对账、提醒和 P2 的买卖点标记都缺前置

- **涉及条目**：CON-05（P3）、P1 退出标准、PF-01/CON-06/DAT-07（P1）、EVT（P3）、REV-02（P2）、LOG（P3）
- **问题**：
  1. P1 退出标准是"读持仓对账一致"，CON-02 重连也在 P1，但对账需求 CON-05 在 P3。
  2. P1 有多处要"提示用户"（PF-01 未分类、CON-06 需要登录、DAT-07 质量报告），但事件窗口在 P3，P1 没地方显示。
  3. REV-02 在 P2 要画买卖点，但真实成交的来源（LOG、DAT-13 Flex 导入）在 P3 或未定义；P2 只能画回测成交。
- **依据**：第 6 节阶段表。
- **建议改法**：
  > ① CON-05 拆为 CON-05a（P1）：重连后只读对账（持仓、未成交订单、当日成交），不一致时提醒；CON-05b（P3）：对账一致才恢复自动交易。
  > ② 新增 UI-08（P1）：通知栏（INotifier 的界面实现），显示只读提醒，不带确认/倒计时功能；P3 的事件窗口在此基础上扩展。
  > ③ REV-02 验收改为："P2：回测成交的标记位置正确；P3：真实成交（含 Flex 导入的历史成交）标记位置正确"。DAT-13 放 P1。
- **严重程度**：中

### E-32 P1、P3 工作量明显偏重，部分需求没有阶段

- **涉及条目**：第 6 节；NFR-05、NFR-06、TST-03、TST-04、ARC-07（新增）
- **问题**：
  - 粗估（按需求条数与实现难度）：P0 约 3 周，P1 约 8–10 周（连接、全部账户安全项、9 条数据需求、5 条组合需求、6 个界面），P2 约 5 周，P3 约 10–12 周（OMS、风控、事件、日志、再平衡执行、对账），P4 约 6 周。P1 和 P3 各自接近其他阶段的两倍，阶段中途很难判断进度。
  - NFR-05（备份）、NFR-06（日志轮转）、TST-03（契约测试）、TST-04（变异测试）没有写所属阶段。
- **依据**：工程估算，仅供参考，误差较大。
- **建议改法**（替换第 6 节对应行）：
  > P1a 连接与只读：ACC 全部、CON-01..04/06/07、CON-05a、ARC-07 真实实现、PF-01/04/14/16、UI-02/06/07/08、DAT-13、TST-03（契约测试起步）、NFR-06。退出：读持仓对账一致。
  > P1b 数据：DAT-01..08/10..12、PF-13、UI-03/04/05、NFR-05。退出：数据可用于回测；下载实测报告完成。
  > P3a 下单与风控：OMS 全部、RSK-01/02/04/05/08/09/10、LOG 全部、CON-05b、TST-04（订单状态机与风控链）。退出：Paper 下手动下单、止损、Kill Switch 全部通过故障注入。
  > P3b 再平衡与事件：EVT 全部、AUT-01..03/06、PF-02/09/11/12/15a、REV-03、UI-01、TST-04（再平衡）。退出：Paper 连续 10 个交易日稳定。
- **严重程度**：中

---

## 七、测试工具、依赖与许可

### E-33 VS 2026 Community 能测行覆盖，但测不了分支覆盖

- **涉及条目**：TST-01
- **问题**：微软文档说明 VS 2022 之后的版本，Community 版也有代码覆盖率（VS 2022 及以前只有 Enterprise 有），支持原生 C++（静态插桩），但统计单位是"块"和"行"，**没有分支覆盖**。TST-01 要求"分支覆盖 ≥ 90%"，需要另找工具。可选：VS 自带的 Clang 组件（clang-cl）+ LLVM 的源码级覆盖（llvm-cov 支持分支统计）；OpenCppCoverage 只有行覆盖。另外 TST-01 说"CI 报告"，但规格书没有定义 CI 在哪里跑。
- **依据**：[VS 代码覆盖率](https://learn.microsoft.com/visualstudio/test/using-code-coverage-to-determine-how-much-code-is-being-tested)（Community/Professional/Enterprise 均可用，VS 2022 及以前限 Enterprise；按块统计；可切换为行；页面另有一处旧文字说只有 Enterprise，存在矛盾）；[Microsoft.CodeCoverage.Console](https://learn.microsoft.com/visualstudio/test/microsoft-code-coverage-console-tool)（C++ 静态插桩）。clang-cl 下 llvm-cov 能否与 GoogleTest、MSVC 运行库一起工作："需实测"。
- **建议改法**（替换 TST-01 验收）：
  > 行覆盖用 VS 2026 自带覆盖率工具（Microsoft.CodeCoverage.Console）统计；分支覆盖用 clang-cl 构建 TradingCore + TradingTests 的覆盖率配置，用 llvm-cov 统计。两个报告都由 `scripts/coverage.ps1` 一键生成。CI = 孟军电脑上的本地构建脚本（或自建 Windows 运行器），每次合并前运行。若 P0 第一周实测 clang-cl 方案不可行，分支覆盖要求降为"订单状态机、再平衡、风控链三个模块人工审查分支表"，并记入变更记录。
- **严重程度**：中

### E-34 变异测试工具在 Windows 上基本没有现成方案

- **涉及条目**：TST-04
- **问题**：C++ 常用的变异测试工具 Mull 基于 LLVM，从项目资料看主要面向 Linux 和 macOS，没有看到 Windows/MSVC 支持。在 Windows 上直接跑变异测试大概率不可行。
- **依据**：[Mull 项目](https://github.com/mull-project/mull)（仓库只提供 Linux、macOS 的环境文件；未提到 Windows）。是否支持 Windows："需实测"。
- **建议改法**（替换 TST-04 验收）：
  > TST-04：TradingCore 与其单元测试须能在 Linux（WSL2 Ubuntu）上用 clang 编译（见 E-01 对 TradingCore 的约束）。变异测试在 WSL2 中用 Mull 运行，范围为订单状态机、再平衡计算、风控链，存活率 < 5%。所属阶段：P3a（状态机、风控）、P3b（再平衡）。若 Mull 不可用，改为手工变异清单（每模块 ≥ 30 个变异点）并记录结果。
- **严重程度**：中

### E-35 每晚契约测试的运行条件

- **涉及条目**：TST-03
- **问题**：每晚对 Paper 跑契约测试，需要：Gateway 一直登录（每周要人工登录，见 E-12）；避开 IBKR 每日维护重启时段；收盘后下单只会挂着不成交，"成交回报"类契约只能在交易时段测。
- **依据**：[每日与每周重新认证](https://www.interactivebrokers.com/docs/tws-api/doc/tws-settings/daily-weekly-reauthentication)；维护时段"需实测"。
- **建议改法**（替换 TST-03）：
  > TST-03：契约测试分两组：① 连接、合约、历史数据、错误码类，每晚运行（避开 Gateway 自动重启时段，时段可配置）；② 下单、改单、撤单、成交类，每个交易日开盘后 30 分钟内用 1 股低价 ETF 运行一次，结束时撤单并平掉测试仓位。Gateway 未登录时测试标为"跳过"并提醒，不算失败。
- **严重程度**：低

### E-36 Windows 10 与 Qt 版本：Qt 6.12 是最后一个支持 Windows 10 的版本

- **涉及条目**：NFR-01、AS-06、NFR-07
- **问题**：Qt 官方文档写明 **Qt 6.12 将是最后一个支持 Windows 10 的版本**；它同时支持 MSVC 2026 和 MSVC 2022。如果 NFR-01 要长期支持 Windows 10，就必须把 Qt 锁定在 6.12 及以前，以后不能随意升级。另外 Windows 10 本身已过微软支持期。VS 2026 的 v145 与 Qt 官方 MSVC 2022 预编译包属于 MSVC 14.x 同系二进制兼容（只要不跨版本用 /GL、/LTCG，且运行库不旧于最新的构建工具），可以混用，但需实测确认。
- **依据**：[Qt for Windows（Qt 6.12）](https://doc.qt.io/qt-6/windows.html)（支持 MSVC 2026、MSVC 2022；"Qt 6.12 will be the last version to support Windows 10"）；[MSVC 二进制兼容](https://learn.microsoft.com/cpp/porting/binary-compat-2015-2017)（14.x 系列兼容；/GL、/LTCG 不兼容；运行库须至少与最新构建工具一样新）。
- **建议改法**（替换 NFR-01，追加到 AS-06）：
  > NFR-01：平台为 Windows 11 64 位（主）与 Windows 10 22H2 64 位（兼容）。Qt 锁定 6.12.x（如需升级到 6.13 及以后，须放弃 Windows 10 并记入变更记录）。TWS API、Protobuf、Qt、GoogleTest、SQLite 版本全部在 vcpkg 清单（vcpkg.json + 固定 baseline）或第三方目录中锁定。发布构建不开 /GL 与 /LTCG（或所有静态库统一用同一版本工具链重新编译）。
- **严重程度**：中

### E-37 TWS API 的 C++ 构建依赖（Protobuf、Intel 十进制库）要在 P0 前打通

- **涉及条目**：AS-06、ARC-01、P0 退出标准"IBKR 最小连接验证"
- **问题**：TWS API 10.35.01 起改用 Protobuf，C++ 客户端需要链接 Protobuf 库，官方建议静态链接；数量字段用的 Decimal 类型依赖 Intel 十进制浮点库。TWS API 不在 vcpkg 里，需要手工下载。官方随包附带的 .pb.cc 生成文件必须和所用 Protobuf 库版本匹配，否则编译不过，这是 P0 最可能卡住的地方。
- **依据**：[Protobuf 介绍](https://www.interactivebrokers.com/docs/tws-api/protobuf/introduction)（10.35.01 起采用）；[C++ DLL 与静态链接](https://www.interactivebrokers.com/docs/tws-api/doc/notes-limitations/limitations/c-dl-ls-and-static-linking)；[Intel 十进制库说明](https://www.interactivebrokers.com/docs/tws-api/doc/unique-configurations/implementing-the-intel-decimal-library-for-mac-os-and-linux)。Windows 下 Protobuf 具体版本要求与 Intel 库是否随包提供："需实测"。
- **建议改法**（在 AS-06 追加，并作为 P0 第一项任务）：
  > TWS API 固定一个版本（P0 第 1 周选定当时的 Stable 版，≥ 10.35.01）；Protobuf 用 vcpkg 安装并锁定版本，若与随包生成代码不匹配，则用同版本 protoc 从 .proto 重新生成；Intel 十进制库使用 TWS API 随附版本或自行编译。产出 TwsApiClient 静态库和"连接 Paper → 读 managedAccounts → 读持仓 → 断开"的最小验证程序。
- **严重程度**：中

### E-38 依赖与许可清单

- **涉及条目**：NFR-07
- **问题**：Qt LGPL 动态链接、不用 Qt Charts 的方向是对的（Qt Graphs 同样是 GPL/商业，也不能用）。其余依赖许可都宽松，但规格书应列出清单，免得以后误引入 GPL 库。个人使用、不分发时，LGPL 的义务很轻；如果以后要卖或分发，须附带 Qt 许可文本并允许替换 Qt DLL。
- **依据**：各项目许可：GoogleTest（BSD-3）、SQLite（公有领域）、Protobuf（BSD-3）、Intel 十进制库（BSD 类）；TWS API 有 IBKR 自己的许可条款，分发前需阅读。IBC 为 GPLv3（独立进程使用不影响本程序）。
- **建议改法**（替换 NFR-07）：
  > NFR-07：允许的依赖与许可：Qt 6（LGPLv3，动态链接，仅用 Core/Gui/Widgets/Network/Sql 等 LGPL 模块，禁用 Qt Charts、Qt Graphs 等 GPL 模块）、GoogleTest（BSD-3）、SQLite（公有领域）、Protobuf（BSD-3）、Intel RDFP（BSD）、TWS API（IBKR 许可）。新增依赖须先登记许可。验收：构建脚本输出依赖与许可清单，并检查 Qt 模块名单。
- **严重程度**：低

---

## 八、汇总

### 意见分布

| 严重程度 | 数量 | 编号 |
|---|---|---|
| 高 | 9 | E-01、E-02、E-07、E-08、E-12、E-14、E-16、E-19、E-20 |
| 中 | 22 | E-03、E-04、E-05、E-06、E-09、E-10、E-11、E-13、E-15、E-17、E-18、E-21、E-23、E-28、E-29、E-30、E-31、E-32、E-33、E-34、E-36、E-37 |
| 低 | 7 | E-22、E-24、E-25、E-26、E-27、E-35、E-38 |
| 合计 | 38 | |

### 必须修改才能冻结需求的意见

- **全部"高"**：E-01、E-02、E-07、E-08、E-12、E-14、E-16、E-19、E-20
- **会改变需求条目或阶段归属的"中"**：E-09（OMS-02 状态列表有误）、E-10（限速口径）、E-30、E-31、E-32（阶段表）、E-36（平台与 Qt 版本锁定）

其余"中""低"可以在冻结后通过变更记录补充，不阻塞 P0。

### P0 开工前需要准备的环境清单

1. **电脑**：Windows 11 或 Windows 10 22H2，64 位；SSD 剩余空间 ≥ 100 GB（行情库 + 备份）。
2. **Visual Studio 2026 Community**：工作负载"使用 C++ 的桌面开发"，组件 MSVC v145、Windows SDK、C++ Clang 工具（clang-cl，用于分支覆盖）、Test Adapter for Google Test；扩展 Qt VS Tools（版本需支持 VS 2026，需实测）。
3. **vcpkg**（清单模式，固定 baseline）：gtest、sqlite3、protobuf（版本与 TWS API 匹配）；Qt 6.12.x 可用 vcpkg 的 qtbase（首次编译需数小时）或 Qt 在线安装器的 MSVC 预编译包（需 Qt 账号）。
4. **TWS API**：≥ 10.35.01 的 Stable 版 C++ 源码，含 Intel 十进制库。
5. **IBKR 端**：IB Gateway（Stable 版）与 TWS；Paper 账户（DU 开头）；实盘行情已共享给 Paper；美股 Level 1 与指数（VIX）行情订阅；API 设置：启用 socket、只允许本机连接、Read-Only API（P0–P2）、Master API client ID = 本系统固定 clientId、勾选"超速时拒绝消息"、Auto restart。
6. **Flex Web Service**：在 IBKR 网页端建好成交 / 公司行动 / 现金流水的 Flex Query，取得令牌（P1 使用，P0 先确认能建）。
7. **数据文件**：NYSE 交易日历 2000 年至次年（节假日与提前收盘日），由 Agent2/Agent3 整理并评审。
8. **WSL2 + Ubuntu + clang**（P3 前装好 Mull 即可，P0 只需确认 TradingCore 能在 clang 下编译）。
9. **Git 仓库**与目录约定：`/src/core`、`/src/infra`、`/src/app`、`/third_party/twsapi`、`/tests`、`/scripts`（build.ps1、coverage.ps1、deps-check.ps1）。
10. **用户需回答**（影响 P1 前的配置）：每周重新登录通常在什么时间做；是否会在其他设备上同时登录实盘；电脑上是否同时开 TWS 看盘（影响行情线额度分配，E-14）。
