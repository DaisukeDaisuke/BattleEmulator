//
// Created by Owner on 2024/02/05.
//

#include "lcg.h"

#include <cassert>
#include <cstdint>

uint64_t lcg::lcg_advance(uint64_t seed, uint64_t delta) {
    // Exponentiation by squaring for LCG: f(x)=a*x+c (mod 2^64).
    uint64_t a = LCG_MULTIPLIER;
    uint64_t c = LCG_INCREMENT;
    uint64_t acc_mult = 1;
    uint64_t acc_plus = 0;

    while (delta) {
        if (delta & 1ULL) {
            acc_mult = acc_mult * a;
            acc_plus = acc_plus * a + c;
        }
        c = c * (a + 1);
        a = a * a;
        delta >>= 1ULL;
    }

    return acc_mult * seed + acc_plus;
}

void lcg::GenerateifNeed(int need) {
    // Zero is a valid initial seed (the increment is nonzero).
    assert(need > 0 && need < ARRAY_SIZE);

    // init_mode=false ではキャッシュ運用自体をしない
    if (!init_mode) {
        return;
    }

    // 配列に値を再計算して格納する
    if (nowCounter > need) {
        return;
    }
    for (int i = nowCounter; i < need; ++i) {
        now_seed = lcg_rand(now_seed);
        samples[++nowCounter] = Sample::make(static_cast<uint32_t>(now_seed >> 32));
    }
}

/**
 * 指定された乱数シードで線形合同法生成器を初期化します。
 *
 * @param seed 初期化に使用する乱数シード
 * @param init 必要に応じて初期乱数列をすべて生成するかどうかを制御するフラグ、trueに設定すると動的生成が無効になる。
 */
void lcg::init(uint64_t seed, bool init) {
    now_seed    = seed;
    nowCounter  = 0;
    init_mode   = init;

    if (init_mode) {
        GenerateifNeed(ARRAY_SIZE - 3);
    }
}

lcg::RuntimeState lcg::CaptureRuntimeState() noexcept {
    return {now_seed, nowCounter, init_mode};
}

void lcg::RestoreRuntimeState(const RuntimeState state) noexcept {
    now_seed = state.seed;
    nowCounter = state.counter;
    init_mode = state.cached;
}

uint8_t lcg::getSeed(int *position) {
    return getTop32(position) & 1;
}

/**
 *(void)lcg::getPercent(position, 100); 禁止な。(*position)++;とかけ。
 * @param position
 * @param max
 * @return
 */
[[nodiscard]] int lcg::getPercent(int *position, int max) {
    return random_scale::scale(static_cast<uint32_t>(getTop32(position)), max);
}

/**
 * 指定された範囲内で整数型の乱数を生成します。
 *
 * @param position 現在の生成位置を表すポインタ
 * @param min 生成する乱数の最小値
 * @param max 生成する乱数の最大値
 * @return minからmaxの範囲内の乱数
 *
 * @throw std::invalid_argument positionがnullptrの場合にスローされます。
 * @note 指定されたpositionはインクリメントされます。
 * @note minおよびmaxは端の値を含みます。
 */
[[nodiscard]] int lcg::intRangeRand(int *position, int min, int max) {
    assert(position != nullptr);
    assert((*position) >= 0);
    return min + getPercent(position, max - min + 1);
}
