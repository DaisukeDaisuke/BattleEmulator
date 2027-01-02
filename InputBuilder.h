//
// Created by ESv87g9gvea4 on 2025/03/24.
//

#ifndef INPUTBUILDER_H
#define INPUTBUILDER_H


#include <iostream>
#include <vector>

#include "ResultStructure.h"

class InputBuilder {
public:
    static constexpr int TYPE_SPECIAL_MEDICINE = -5;
    static constexpr int TYPE_PRE_SPECIAL_MEDICINE = -4;
    static constexpr int TYPE_PSYCHE_UP_ENEMY = -6;
    static constexpr int TYPE_BUFF_ALLY = -7;
    static constexpr int TYPE_PSYCHE_UP_ALLY = -8;
    static constexpr int TYPE_MULTITHRUST = -9;

    static constexpr char PREFIX_SPECIAL_MEDICINE = 'h';
    static constexpr char PREFIX_PSYCHE_UP_ENEMY = 'p';
    static constexpr char PREFIX_BUFF_ALLY = 'b';
    static constexpr char PREFIX_PSYCHE_UP_ALLY = 'Q';
    static constexpr char PREFIX_MULTITHRUST = 'm';


    void push(int damage, char prefix);
    void pushActionOnly(int action) { inputs.push_back({0, {action}, true}); }
    // Keep the cast in chronological order without consuming a damage value.
    void pushHeal(int action) { inputs.push_back({-action, {action}}); }

    std::vector<ResultStructure> makeStructure();
    void clear();

private:
    std::vector<InputEntry> inputs;

    void generateCombinations(size_t index, ResultStructure current, std::vector<ResultStructure> &results);
};

#endif //INPUTBUILDER_H
