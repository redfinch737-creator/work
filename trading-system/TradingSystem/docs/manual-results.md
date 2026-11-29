# 脚本 / 人工验收结果（并入追溯表）

用途：GoogleTest 覆盖不到的验收点（构建命令、覆盖率报告、代码评审、Windows 冒烟、性能报告等）在这里登记结果，
由 `scripts/trace.py --results docs/manual-results.md` 并入追溯表（§9 第 4、5 条）。静态检查的结果不在这里手填，
由 `scripts/static_checks.py all --results build/trace/static-checks.tsv` 生成后同样用 `--results` 并入。

填写规则：
- 每个验收点一行；"结果"只能写 PASS / FAIL / 待执行 / 待评审 / SKIP。只有 PASS 计为通过，其余都按"未通过"统计（trace.py 记为 SKIP）。
- "证据"写可复现的命令或报告路径；"日期"写执行日期；人工项（M 类）由执行人（Agent5 / Agent1）在"备注"中签名。
- 本文件不得写未实际执行的结果。Agent3 只登记本环境（Linux）实际跑过的脚本项，其余留给对应执行人。

| 需求 | 验收点 | 方式 | 类型 | 证据 | 结果 | 日期 | 备注 |
|---|---|---|---|---|---|---|---|
| ARC-01 | ARC-01.AC1 | Manual | M | Windows：`msbuild TradingSystem.sln /p:Configuration=Release;Platform=x64`（干净检出） | 待执行 | | 本环境无 MSVC / Windows，由 Windows 构建机执行（Agent5） |
| ARC-02 | ARC-02.AC2 | Script | - | `cmake --preset linux-clang-coverage && cmake --build --preset linux-clang-coverage`（clang 18，-Werror） | PASS | 2026-11-29 | Agent3，Linux；0 警告。Windows clang-cl 预设未验证（RT-17） |
| NFR-01 | NFR-01.AC1 | Manual | M | Win10 22H2 与 Win11 各一次冒烟测试 | 待执行 | | 每阶段末执行（Agent5） |
| NFR-01 | NFR-01.AC2 | Script | - | `scripts/deps-check.ps1`（依赖版本清单与锁定一致） | 待执行 | | Windows 脚本，本环境未执行 |
| NFR-08 | NFR-08.AC2 | Manual | M | 性能报告（参考机信息 + 三个统计值） | 待执行 | | Agent5 |
| TST-01 | TST-01.AC1 | Script | - | `scripts/coverage.sh` → build/linux-clang-coverage/coverage/gate.txt：domain / app 行覆盖 100%，分支 91.51% / 87.00%，TS_COV_EXCL 0 处 | 待评审 | 2026-11-29 | 报告已达标（Agent3，Linux）；验收点还要求"排除清单有 Agent1 评审记录"，评审后改为 PASS |
| TST-05 | TST-05.AC1 | Manual | M | 代码评审检查 | 待执行 | | Agent1 / Agent5 |
