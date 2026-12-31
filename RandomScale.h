#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <type_traits>

namespace random_scale {
// The JPN unit is binary32 and includes 1.0f. Multiplying in binary64 by
// this reciprocal gives the same binary32 rounding as top / (2^32 - 1).
constexpr float unit(uint32_t top) {
    constexpr double reciprocal = 1.0 / 4294967295.0;
    return static_cast<float>(top * reciprocal);
}

// The product rounds before the addition (no fused multiply-add).
constexpr float fromUnit(float value, float min, float width) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12
    return min + __builtin_assoc_barrier(width * value);
#elif defined(__clang__)
    const float scaled = width * value;
    return min + scaled;
#else
    if (std::is_constant_evaluated()) return min + width * value;
    const volatile float scaled = width * value;
    return min + scaled;
#endif
}

// Integral template arguments also work on Clang/wasm. Round each endpoint
// before subtracting: e.g. 1.05f - 0.95f is not the same as 0.10f.
template<int Min, int Max, int Denominator = 1>
struct FloatRange {
    static_assert(Denominator > 0 && Min <= Max);
    static constexpr float low = float(Min) / Denominator;
    static constexpr float high = float(Max) / Denominator;
    static constexpr float width = high - low;

    static constexpr float apply(float value) {
        return fromUnit(value, low, width);
    }
};

// Two-draw normal attack. Doubling the unit is exact; centering it before
// the multiplication would change the intermediate binary32 roundings.
constexpr int attackDamage(float base, float spreadUnit, float attack) {
    const float width = base * 0.015625f; // (base / 4) / 16
    const float spread = fromUnit(spreadUnit + spreadUnit, -width, width);
    // base >= 1, so even the smallest possible result is greater than -1.
    return static_cast<int>((base * 0.25f + spread) + attack);
}

// Spacing of the JPN single-precision unit value in Q32. A nonzero input
// to bit_width also avoids a zero check in generic x86-64 builds.
constexpr uint64_t spacing(uint32_t top) {
    return 1u << (std::bit_width((top >> 23) | 1u) - 1);
}

// max: 1..10000. Division by 2^32-1 puts exact half cases above the
// midpoint. Keep the carry into bit 32 until the final saturation.
constexpr int scale(uint32_t top, int max) {
    const uint64_t step = spacing(top);
    const uint64_t unit = (uint64_t(top) + (step >> 1)) & -step;
    const uint64_t product = unit * max;
    // Half the float spacing just below the next integer, in Q32.
    const uint32_t bias = 128u << (std::bit_width(uint32_t(product >> 31) | 1u) - 1);
    return (std::min)(max - 1, int((product + bias) >> 32));
}

// First top for which the rounded result reaches k. Only evaluated at compile time.
consteval uint32_t threshold(int k, int max) {
    // In Q32 the two rounding errors are at most 128 and 256 respectively.
    const uint32_t center = (uint64_t(k) << 32) / max;
    uint32_t lo = center - 384, hi = center + 384;
    while (lo < hi) {
        const uint32_t mid = lo + ((hi - lo) >> 1);
        if (scale(mid, max) < k) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

inline constexpr auto percentThresholds = []() consteval {
    std::array<uint32_t, 99> table{};
    for (int i = 0; i < 99; ++i) table[i] = threshold(i + 1, 100);
    return table;
}();

inline constexpr auto byteBias = [] {
    std::array<uint8_t, 256> table{};
    for (unsigned i = 1; i < 255; ++i) table[i] = std::bit_floor(i);
    return table;
}();

template<int Max>
constexpr int scale(uint32_t top) {
    static_assert(Max > 0 && Max <= 10000);
    return scale(top, Max);
}

template<> constexpr int scale<2>(uint32_t top) {
    constexpr uint32_t half = threshold(1, 2);
    return top >= half;
}

template<> constexpr int scale<256>(uint32_t top) {
    return (top + byteBias[top >> 24]) >> 24;
}

template<> constexpr int scale<100>(uint32_t top) {
    // Each of the 99 equal bins contains exactly one rounded boundary.
    const uint32_t bin = (uint64_t(top) * 99) >> 32;
    return bin + (top >= percentThresholds[bin]);
}
} // namespace random_scale
