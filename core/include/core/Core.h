// Core.h —— 规则层公共头文件的唯一入口
//
// game / net / tests 只 include 这一个文件，不直接 include 内部子头：
//
//   #include "core/Core.h"
//
// 目录与契约见 docs/01_接口约定.md。
#pragma once

#include "core/Types.h"
#include "core/FixedArray.h"
#include "core/Content.h"
#include "core/Battle.h"
#include "core/Run.h"
