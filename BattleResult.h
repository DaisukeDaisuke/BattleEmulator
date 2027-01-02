#pragma once
#include <array>

// The hero acts once; Baramos may act once or twice. An early KO cuts the
// sequence short. Keep chronological order for OCR, including reflected hits.
struct BattleResult {
    int position = 0;
    std::array<int, 3> actions{};
    std::array<int, 3> damages{};

    std::array<bool, 3> reflected{};

    void record(int action, int amount, bool reflection = false) {
        reflected[position] = reflection;
        actions[position] = action;
        damages[position] = amount;
        ++position;
    }
};
