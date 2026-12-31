#ifndef NEWDIRECTORY_CAMERA_H
#define NEWDIRECTORY_CAMERA_H

#include <array>
#include <cstdint>

class camera {
public:
    // Turn-end restore clears the transient goals and returns both battle
    // transforms to their bases. Only the recentered presentation cells persist.
    struct RuntimeSnapshot {
        std::array<std::uint8_t, 2> startNodes{58, 22}; // hero, ぬしさま
        constexpr bool operator==(const RuntimeSnapshot&) const = default;
    };

    static constexpr bool SameState(const RuntimeSnapshot& left, const RuntimeSnapshot& right) noexcept {
        return left == right;
    }

    // Binds the next Main only. Weapon order: 素手, うみなりの杖, いなずまのやり, ガナンのおうしゃく.
    static void BindRuntimeState(RuntimeSnapshot* state, int weaponIndex, bool traceBoundaries = false) noexcept;
    static void Main(int* position, const int32_t actions[5], uint64_t* NowState, bool preemptive, bool bakuti);
};

#endif // NEWDIRECTORY_CAMERA_H
