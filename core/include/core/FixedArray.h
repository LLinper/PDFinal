// FixedArray.h —— 容量在编译期固定的定长数组
//
// 用途：内容表、测试里的定长集合这类"不需要进快照"的地方。
// 战斗状态里仍然是裸数组 + count（见 Battle.h），因为整包要能逐字段序列化、
// 要能 trivially copyable，不适合塞额外的方法。
#pragma once

#include <cstddef>
#include <cstdint>

namespace core {

template <typename T, std::size_t N>
struct FixedArray {
    T           values[N]{};
    std::size_t count = 0;

    static constexpr std::size_t Capacity() { return N; }

    constexpr std::size_t Size() const { return count; }
    constexpr bool        Empty() const { return count == 0; }
    constexpr bool        Full() const { return count >= N; }

    // 满了返回 false，不覆盖任何元素
    constexpr bool Push(const T& value) {
        if (count >= N) {
            return false;
        }
        values[count++] = value;
        return true;
    }

    constexpr void Clear() { count = 0; }

    constexpr const T& operator[](std::size_t index) const { return values[index]; }
    constexpr T&       operator[](std::size_t index) { return values[index]; }

    constexpr const T* Begin() const { return values; }
    constexpr const T* End() const { return values + count; }
};

}  // namespace core
