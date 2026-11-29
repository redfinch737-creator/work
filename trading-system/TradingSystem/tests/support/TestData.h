#pragma once
/// @file TestData.h
/// @brief 测试数据访问（TST-02③：单元与集成测试只能读测试数据目录内的文件；TST-07：启动时校验 SHA-256）。

#include <filesystem>
#include <string>
#include <string_view>

#include "domain/common/Result.h"

namespace ts::testing {

/// @brief testdata/ 目录的绝对路径（编译时由 CMake 定义 TS_TESTDATA_DIR）。
std::filesystem::path TestDataDir();

/// @brief 读取 testdata/ 下的文件（二进制原样）。
/// @param relativePath 相对 testdata/ 的路径，如 "TD-CAL-01/td-cal-01.csv"
/// @return 失败：InvalidArgument（路径为绝对路径或经 .. 逃出 testdata/，TST-02③）、NotFound、IoError
Result<std::string> ReadTestDataFile(std::string_view relativePath);

/// @brief TST-07：按 testdata/MANIFEST.sha256（每行 "<64 位小写十六进制>  <相对路径>"）校验数据集。
/// @return 成功 = 全部一致或清单不存在（P0：清单待 Agent4 填数据后生成，此时打印提示）；
///         失败：ParseError（清单格式错误）、InvalidArgument（摘要不一致，message 列出文件）
Status VerifyTestDataManifest();

}  // namespace ts::testing
