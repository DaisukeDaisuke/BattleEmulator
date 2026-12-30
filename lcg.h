//
// Created by Owner on 2024/02/05.
//

#ifndef NEWDIRECTORY_LCG_H
#define NEWDIRECTORY_LCG_H


#include <cassert>
#include <cstdint>
#include "RandomScale.h"

class lcg {
private:
    struct Sample {
        uint32_t top;
        float unit;
        float attack;
        float speed;

        static constexpr Sample make(uint32_t top) {
            const float u = random_scale::unit(top);
            return {top, u, random_scale::FloatRange<-1, 1>::apply(u),
                    random_scale::FloatRange<51, 100, 100>::apply(u)};
        }
    };

    static constexpr int ARRAY_SIZE = 7000;
#if defined(OPTIMIZE_MODE)
    inline static thread_local Sample samples[ARRAY_SIZE]{};
    inline static thread_local int nowCounter = 1;
    inline static thread_local uint64_t now_seed = 0;
    inline static thread_local bool init_mode = false;
#else
    // Precomputed once before parallel search; workers only read this table.
    inline static Sample samples[ARRAY_SIZE]{};
    inline static int nowCounter = 1;
    inline static uint64_t now_seed = 0;
    inline static bool init_mode = false;
#endif

    static void GenerateifNeed(int need);

    static constexpr uint64_t LCG_MULTIPLIER = 0x5d588b656c078965ULL;
    static constexpr uint64_t LCG_INCREMENT = 0x269ec3ULL;

    static constexpr uint64_t lcg_rand(uint64_t seed) {
        return seed * LCG_MULTIPLIER + LCG_INCREMENT;
    }

    static uint64_t lcg_advance(uint64_t seed, uint64_t delta);

    // Streaming seed scan: advance over skipped positions without constructing
    // samples. Only the requested top word is converted by the caller.
    static uint32_t nextTop32NoCache(int *position) {
        assert(position && *position >= 0 && *position < ARRAY_SIZE);
        const int index = (*position)++;
        assert(index >= nowCounter);
        const int delta = index - nowCounter;
        if (delta == 1) {
            now_seed = lcg_rand(now_seed);
        } else if (delta > 16) {
            now_seed = lcg_advance(now_seed, delta);
        } else {
            for (int i = 0; i < delta; ++i) now_seed = lcg_rand(now_seed);
        }
        nowCounter = index;
        return static_cast<uint32_t>(now_seed >> 32);
    }

    static const Sample &cachedDraw(int *position) {
        assert(position && *position >= 0 && *position < ARRAY_SIZE);
        const int index = (*position)++;
        if (index > nowCounter) [[unlikely]] GenerateifNeed(index);
        return samples[index];
    }

    static float drawUnit(int *position) {
        return init_mode ? cachedDraw(position).unit : random_scale::unit(nextTop32NoCache(position));
    }

public:
    struct RuntimeState {
        uint64_t seed;
        int counter;
        bool cached;
    };

    static void init(uint64_t seed, bool init = false);
    // Checkpoints belong to the same initialized seed; the cached table is shared.
    static RuntimeState CaptureRuntimeState() noexcept;
    static void RestoreRuntimeState(RuntimeState state) noexcept;

    /**
     * Do not write `(void)lcg::getPercent(position, max)` when only the RNG
     * consumption matters. Write `(*position)++` and preserve the ROM LR in
     * the call-site comment so RNG traces remain debuggable.
     * @param position
     * @param max
     * @return
     */
    static int getPercent(int *position, int max);

    template<int Max>
    static int getPercent(int *position) {
        return random_scale::scale<Max>(static_cast<uint32_t>(getTop32(position)));
    }

    struct AttackRolls {
        float spreadUnit;
        float attack;
    };

    static AttackRolls attackRolls(int *position) {
        assert(position && *position >= 0 && *position < ARRAY_SIZE - 1);
        const int index = *position;
        if (init_mode && index + 1 <= nowCounter) [[likely]] {
            *position = index + 2;
            const Sample *first = samples + index;
            return {first[0].unit, first[1].attack};
        }
        const float spreadUnit = drawUnit(position);
        return {spreadUnit, floatRandAttack(position)};
    }

    static float floatRand(int *position, float min, float max) {
        return random_scale::fromUnit(drawUnit(position), min, max - min);
    }

    template<int Min, int Max, int Denominator = 1>
    static float floatRand(int *position) {
        using Range = random_scale::FloatRange<Min, Max, Denominator>;
        if constexpr (Min == Max) {
            assert(position && *position >= 0 && *position < ARRAY_SIZE);
            ++*position; // A fixed interval still consumes one draw.
            return Range::low;
        } else if (!init_mode) {
            return Range::apply(random_scale::unit(nextTop32NoCache(position)));
        } else if constexpr (Range::low == 0.51f && Range::high == 1.0f) {
            return cachedDraw(position).speed;
        } else if constexpr (Range::low == -1.0f && Range::high == 1.0f) {
            return cachedDraw(position).attack;
        } else {
            return Range::apply(cachedDraw(position).unit);
        }
    }

    static float floatRand051_1(int *position) {
        return floatRand<51, 100, 100>(position);
    }

    static float floatRandAttack(int *position) {
        return floatRand<-1, 1>(position);
    }

    static int intRangeRand(int *position, int min, int max);

    static uint8_t getSeed(int * position);

    static int32_t getTop32(int *position) {
        return init_mode ? cachedDraw(position).top : nextTop32NoCache(position);
    }
};


#endif //NEWDIRECTORY_LCG_H
