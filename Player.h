#pragma once

struct Player {
    int hp{}, maxHp{}, mp{}, atk{}, def{}, speed{};
    enum class CharmAilment { None, Paralysis, Confusion };
    CharmAilment charmAilment = CharmAilment::None;
    bool alive() const noexcept { return hp > 0; }
    bool operator==(const Player&) const = default;
};
