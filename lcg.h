#pragma once
#include "RandomScale.h"
#include <cassert>

namespace lcg {
constexpr uint64_t advance(uint64_t value) {
    return value * 0x5d588b656c078965ULL + 0x269ec3;
}

// f^i(seed) = mul[i] * seed + add[i] (mod 2^64). Only coefficients are
// shared: a skipped sample costs no per-seed work. Rewinding a branch only
// requires its position, not a saved generator or a cache refill.
struct Jump { uint64_t mul, add; };
inline constexpr auto jumps = [] {
    std::array<Jump,7000> t{};
    Jump j{1,0};
    for (auto& slot : t) {
        slot = j;
        j.mul *= 0x5d588b656c078965ULL;
        j.add = advance(j.add);
    }
    return t;
}();
inline thread_local uint64_t seed;
inline void init(uint64_t value) { seed = value; }
inline uint64_t stateAt(int consumed) {
    assert(consumed >= 0 && static_cast<size_t>(consumed) < jumps.size());
    const auto j = jumps[consumed];
    return seed * j.mul + j.add;
}
inline uint32_t next(int* position) {
    return uint32_t(stateAt((*position)++) >> 32);
}
template<int Max> int getPercent(int* position) {
    return random_scale::scale<Max>(next(position));
}
inline int getPercent(int* position, int max) {
    return random_scale::scale(next(position),max);
}
template<int Min, int Max, int Scale = 1> float floatRand(int* position) {
    return random_scale::FloatRange<Min,Max,Scale>::apply(random_scale::unit(next(position)));
}
}
