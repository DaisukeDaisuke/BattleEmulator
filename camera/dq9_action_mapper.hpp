#pragma once

#include <array>
#include <cstdint>

#include "freecam_fast_runtime.hpp"

namespace dq9::freecam::actions {

// Common-action -> DQ9-action crosswalk for actions that BattleEmulator
// already models and whose DQ9 ID is confirmed by ROM mining / live records.
// This is NOT a free-camera whitelist. Free-camera eligibility belongs only in
// freecam_action_mapper.hpp.
//
// Every DQ9 ID below must exist in camera/dq9-action-target-classification.csv.
// All other fixed action fields are pulled automatically from
// freecam_fast_generated.hpp through fast::metadata constexpr accessors.
struct ActionMetadata {
    std::uint16_t dq9ActionId{fast::metadata::kInvalidActionId};
    fast::TargetSide targetSide{fast::TargetSide::none_or_context};
    fast::TargetScope targetScope{fast::TargetScope::none_or_context};
    std::uint8_t attackFormationMode{};
    std::uint8_t presentationType{};
    std::uint8_t operationType{};
    std::uint8_t repeatMode{};
    std::uint8_t resourceCost{};
    std::uint16_t targetHandlerJudgment1{};
    std::uint16_t targetHandlerJudgment2{};

    [[nodiscard]] constexpr bool mapped() const noexcept {
        return dq9ActionId != fast::metadata::kInvalidActionId;
    }
};

template <std::uint16_t Dq9ActionId>
[[nodiscard]] constexpr ActionMetadata Describe() noexcept {
    static_assert(Dq9ActionId < fast::metadata::kActionCount);
    static_assert(
        fast::metadata::HasActionClassification(Dq9ActionId),
        "DQ9 action ID is absent from camera/dq9-action-target-classification.csv"
    );
    return {
        Dq9ActionId,
        static_cast<fast::TargetSide>(generated::kTargetSideCode[Dq9ActionId]),
        static_cast<fast::TargetScope>(generated::kTargetScopeCode[Dq9ActionId]),
        fast::metadata::AttackFormationMode(Dq9ActionId),
        fast::metadata::PresentationType(Dq9ActionId),
        fast::metadata::OperationType(Dq9ActionId),
        fast::metadata::RepeatMode(Dq9ActionId),
        fast::metadata::ResourceCost(Dq9ActionId),
        fast::metadata::TargetHandlerJudgment1(Dq9ActionId),
        fast::metadata::TargetHandlerJudgment2(Dq9ActionId),
    };
}

inline constexpr auto kActions = [] {
    std::array<ActionMetadata, BattleEmulator::FUBAAHA + 1> actions{};

    actions[BattleEmulator::ATTACK_ENEMY] = Describe<1>();
    actions[BattleEmulator::CRITICAL_ATTACK] = Describe<244>();
    actions[BattleEmulator::TIDAL_WAVE] = Describe<549>();
    actions[BattleEmulator::MASSIVE_SWIPE] = Describe<94>();

    actions[BattleEmulator::ATTACK_ALLY] = Describe<1>();
    actions[BattleEmulator::DEFENCE] = Describe<3>();
    actions[BattleEmulator::MERCURIAL_THRUST] = Describe<69>();
    actions[BattleEmulator::THUNDER_THRUST] = Describe<72>();
    actions[BattleEmulator::MULTITHRUST] = Describe<73>();
    actions[BattleEmulator::DOUBLE_UP] = Describe<173>();
    actions[BattleEmulator::DEFENDING_CHAMPION] = Describe<135>();
    actions[BattleEmulator::MAGIC_MIRROR] = Describe<137>();
    actions[BattleEmulator::PSYCHE_UP_ALLY] = Describe<generated::kPsycheUpActionId>();
    actions[BattleEmulator::GOSPEL_SONG] = Describe<506>();
    actions[BattleEmulator::HEAL] = Describe<30>();
    actions[BattleEmulator::MIDHEAL] = Describe<31>();
    actions[BattleEmulator::MORE_HEAL] = Describe<32>();
    actions[BattleEmulator::FULLHEAL] = Describe<33>();
    actions[BattleEmulator::BUFF] = Describe<41>();
    actions[BattleEmulator::INSULATE] = Describe<60>();
    actions[BattleEmulator::FUBAAHA] = Describe<61>();
    actions[BattleEmulator::MEDICINAL_HERBS] = Describe<255>();
    actions[BattleEmulator::SPECIAL_MEDICINE] = Describe<398>();
    actions[BattleEmulator::MAGIC_WATER] = Describe<409>();
    actions[BattleEmulator::SAGE_ELIXIR] = Describe<410>();
    actions[BattleEmulator::ELFIN_ELIXIR] = Describe<411>();
    actions[BattleEmulator::SLEEPING] = Describe<503>();
    actions[BattleEmulator::CURE_SLEEPING] = Describe<901>();
    actions[BattleEmulator::INACTIVE_ALLY] = Describe<503>();
    actions[BattleEmulator::INACTIVE_ENEMY] = Describe<503>();
    return actions;
}();

[[nodiscard]] constexpr const ActionMetadata* Find(const int commonActionId) noexcept {
    return commonActionId >= 0 && commonActionId < static_cast<int>(kActions.size())
        ? &kActions[static_cast<std::size_t>(commonActionId)]
        : nullptr;
}

template <int CommonActionId>
[[nodiscard]] consteval std::uint16_t Dq9ActionId() {
    static_assert(CommonActionId >= 0 && CommonActionId < static_cast<int>(kActions.size()));
    constexpr std::uint16_t actionId = kActions[static_cast<std::size_t>(CommonActionId)].dq9ActionId;
    static_assert(actionId != fast::metadata::kInvalidActionId, "common action has no confirmed DQ9 mapping");
    return actionId;
}

static_assert(kActions[BattleEmulator::INSULATE].dq9ActionId == 60);
static_assert(kActions[BattleEmulator::FUBAAHA].dq9ActionId == 61);
static_assert(kActions[BattleEmulator::BUFF].dq9ActionId == 41);
static_assert(kActions[BattleEmulator::PSYCHE_UP_ALLY].dq9ActionId == generated::kPsycheUpActionId);
static_assert(kActions[BattleEmulator::MULTITHRUST].dq9ActionId == 73);
static_assert(
    kActions[BattleEmulator::PSYCHE_UP_ALLY].presentationType == generated::kTensionGainPresentationType
);

} // namespace dq9::freecam::actions
