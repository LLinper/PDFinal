#pragma once

#include <cstdint>

namespace core {

struct Rng {
    std::uint32_t state;

    std::uint32_t Next();  // xorshift32
    std::uint32_t Range(std::uint32_t n);  // [0, n)
};

}  // namespace core
