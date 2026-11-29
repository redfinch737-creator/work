#pragma once
/// @file Stub.h
/// @brief P0 骨架专用：空实现的统一写法。**实现阶段逐个删除使用处；P0 退出前本文件应不再被任何 .cpp 包含**
///        （scripts/static_checks.py stubs 子命令会列出剩余使用处）。

#include "domain/common/Result.h"

/// 在返回 Result<T> / Status 的函数中使用：返回 ErrorCode::NotImplemented。
#define TS_NOT_IMPLEMENTED() return ::ts::NotImplementedError(__func__)
