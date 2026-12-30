#pragma once

struct Player {
    int hp{}, maxHp{}, mp{}, atk{}, def{}, speed{};
    bool alive() const noexcept { return hp > 0; }
    bool operator==(const Player&) const = default;
};
