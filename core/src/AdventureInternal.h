#pragma once

#include "core/Core.h"

namespace core {

// 冒险快照与测试共用；不代替 Load 对状态合法性的检查。
std::uint32_t RunChecksum(const RunState& state);

}  // namespace core
