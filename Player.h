#pragma once

struct Player {
    int hp{}, maxHp{}, mp{}, atk{}, def{}, speed{};
    enum class CharmAilment { None, Paralysis, Confusion };
    CharmAilment charmAilment = CharmAilment::None;
    int charmTurns{}; // Positive: guaranteed duration. 0..-3: recovery checks.
    void setCharmAilment(CharmAilment ailment) noexcept {
        charmAilment = ailment;
        charmTurns = ailment == CharmAilment::None ? 0 : 3;
    }
    bool alive() const noexcept { return hp > 0; }
    bool operator==(const Player&) const = default;
};
