#include "camera.h"

#include <cassert>
#include <iostream>
#include <span>
#include <utility>

#include "BattleEmulator.h"
#include "camera/freecam_action_mapper.hpp"
#include "debug.h"
#include "lcg.h"

namespace {
using namespace dq9::freecam::fast;
namespace detail = dq9::freecam::detail;
using B = BattleEmulator;

constexpr BattleActorRef kHero{BattleActorSide::ally, 0};
constexpr BattleActorRef kNusisama{BattleActorSide::enemy, 0};
constexpr std::uint16_t kBattleMonsterId = 347;
constexpr std::uint16_t kBodyItemId = 13329; // 水のはごろも
constexpr std::array<std::uint16_t, 4> kWeapons{kNoEquipmentItemId, 20408, 20513, 20412};
static_assert([] {
    for (const auto weapon : kWeapons) {
        if (ResolvePlayerProfileFromEquipment(kBodyItemId, weapon) == kInvalidMembershipProfile) return false;
    }
    return true;
}());
static_assert(camera::RuntimeSnapshot{}.startNodes[0] == detail::NearestPresentationNodeFast(0, 18432));
static_assert(camera::RuntimeSnapshot{}.startNodes[1] == detail::NearestPresentationNodeFast(0, -18432));
static_assert(ResolveMonsterProfile(kBattleMonsterId) != kInvalidMembershipProfile);
static_assert(metadata::MonsterBattleRadius(kBattleMonsterId) == 31948);
static_assert(metadata::MonsterOccupancyExpansionDepth(kBattleMonsterId) == 1);

struct TurnBinding {
    camera::RuntimeSnapshot* snapshot{};
    int weaponIndex{1};
    bool traceBoundaries{};
};
thread_local TurnBinding nextTurn;

bool InitializeRoster(const camera::RuntimeSnapshot& snapshot, int weaponIndex) noexcept {
    ResetBattle();
    if (static_cast<unsigned>(weaponIndex) >= kWeapons.size()) return false;
    for (std::size_t i = 0; i < snapshot.startNodes.size(); ++i) {
        const auto node = snapshot.startNodes[i];
        if (node >= detail::kPresentationNodePositions.size()) return false;
        const auto world = detail::kPresentationNodePositions[node];
        if (!world.valid) return false;
        const bool hero = i == 0;
        // The battle transform is independent of the presentation cell, even
        // after turn-end recentering. 021E2850 excludes the stationary boss
        // from approach routes, but not from the global recenter.
        const int baseZ = hero ? 10240 : -10240;
        if (!SetPresentationActor(i, {
                .actorId = Dq9ActorId(hero ? kHero : kNusisama),
                .startNode = node,
                .movementEnabled = true,
                .presentationFlags = 2u | (hero ? 0u : detail::kPresentationFlag80),
                .worldX = world.x, .worldY = hero ? 12868 : 0, .worldZ = world.z,
                .battleWorldKnown = true, .battleWorldY = 204, .battleWorldZ = baseZ,
                .battleRadius = hero ? 4096 : 0,
                .baseBattleWorldKnown = true, .baseBattleWorldY = 204, .baseBattleWorldZ = baseZ,
            })) return false;
    }
    return SetPlayerMembershipProfileFromEquipment(0, kBodyItemId, kWeapons[weaponIndex])
        && SetMonsterMembershipProfile(1, kBattleMonsterId)
        && SetMonsterPresentationMetadata(1, kBattleMonsterId);
}

constexpr bool EnemyAction(int action) noexcept {
    return action == B::ATTACK_ENEMY || action == B::CRITICAL_ATTACK
        || action == B::TIDAL_WAVE || action == B::MASSIVE_SWIPE || action == B::INACTIVE_ENEMY;
}

bool SetupPresentationGoals(int index, const dq9::freecam::actions::ActionMetadata& action,
                            std::uint16_t actorId, std::uint16_t targetId) noexcept {
    if (action.targetScope != TargetScope::single && action.targetScope != TargetScope::single_formation)
        return false;
    if (!BeginPresentationGoalSetup()) return false;
    // 021E08BC returns immediately on self-target. Otherwise there are only
    // two actors: the current actor is visited once, and 021E2850 excludes
    // the target from both the future and previous participant passes.
    if (actorId != targetId) {
        if (!InvalidateCurrentActionPresentationProximity(actorId, targetId, action.dq9ActionId)
            || !RebuildPresentationOccupancy()) return false;
        if (IsActorPresentationMovementEligible(FindPresentationActorIndex(actorId), targetId)) {
            const std::array acting{actorId};
            if (!AssignActorPresentationGoal(actorId, targetId, acting, action.attackFormationMode)) return false;
        }
    }
    return PlanCurrentActionRoutes(index);
}

[[nodiscard]] ActionRuntimeInput BuildActionRuntimeInput(
    const std::uint16_t actorId,
    const std::uint16_t targetId,
    const std::uint16_t turnActionIndex
) noexcept {
    ActionRuntimeInput input{
        .actorId = actorId,
        .targetId = targetId,
        .turnActionIndex = turnActionIndex,
    };
    const auto& state = ThreadContext();
    const std::size_t actorSlot = FindPresentationActorIndex(actorId);
    const std::size_t targetSlot = FindPresentationActorIndex(targetId);
    if (actorSlot >= state.presentationActorCount
        || targetSlot >= state.presentationActorCount) {
        return input;
    }
    const auto& actor = state.presentationActors[actorSlot];
    const auto& target = state.presentationActors[targetSlot];
    input.targetAuxiliaryNode = target.auxiliaryNode;
    if (!actor.battleWorldKnown || !target.battleWorldKnown
        || actor.battleRadius <= 0 || target.battleRadius <= 0) {
        return input;
    }
    input.actorAndTargetHaveGeometry = true;
    input.actorTargetDistance = static_cast<std::int32_t>(
        dq9::freecam::detail::RoundedBattleWorldDistance(actor, target)
    );
    input.actorRadius = actor.battleRadius;
    input.targetRadius = target.battleRadius;
    return input;
}

[[nodiscard]] bool ApplyMinedCameraPlacementBounds(
    std::uint8_t& sequence,
    const std::uint8_t leavePending,
    const std::uint16_t actorId,
    const std::uint16_t targetId
) noexcept {
    while ((sequence >> (2 * leavePending)) != 0) {
        const std::uint8_t placement = sequence & UINT8_C(0x3);
        if (placement == 0 || placement > 2) return false;
        const std::uint16_t placedActorId = placement == 1 ? actorId : targetId;
        if (placedActorId == kInvalidBattleActor
            || !ApplyCameraActorWorldBounds(placedActorId)) {
            return false;
        }
        sequence >>= 2;
    }
    return true;
}

// JPN 0216FDA4 (func_ov000_0216e678): even a forced shot checks the
// nonzero retry counter. The extra two floats depend on the target height,
// not on the acting weapon. Only ぬしさま exceeds 0x2800 in this encounter.
void OnFreeCameraMove(int* position, uint64_t* nowState, bool forced, std::uint16_t targetId,
                      [[maybe_unused]] bool traceBoundaries) {
    int counter = static_cast<int>((*nowState >> 8) & 0xf);
    DEBUG_TRACE_IF(traceBoundaries, std::cout << "TRACE rng lr=0x0216fe40 max=100 consume=" << *position << '\n');
    ++*position;
    if (counter == 5) {
        forced = true;
    } else if (counter != 0) {
        DEBUG_TRACE_IF(traceBoundaries, std::cout << "TRACE rng lr=0x0216fe68 max=" << 5 - counter
                                                  << " consume=" << *position << '\n');
        if (lcg::getPercent(position, 5 - counter) == 0) forced = true;
    }
    if (forced) {
        DEBUG_TRACE_IF(traceBoundaries, std::cout << "TRACE rng lr=0x0216fff8 max=4 consume=" << *position << '\n');
        ++*position;
        if (targetId == Dq9ActorId(kNusisama)) {
            DEBUG_TRACE_IF(traceBoundaries, std::cout << "TRACE rng lr=0x02170048 consume=" << *position << '\n');
            ++*position;
            DEBUG_TRACE_IF(traceBoundaries, std::cout << "TRACE rng lr=0x02170098 consume=" << *position << '\n');
            ++*position;
        }
        counter = 0;
    } else {
        ++counter;
    }
    *nowState = (*nowState & ~UINT64_C(0xf00)) | (static_cast<uint64_t>(counter) << 8);
}
} // namespace

void camera::BindRuntimeState(RuntimeSnapshot* state, int weaponIndex, bool traceBoundaries) noexcept {
    nextTurn = {state, weaponIndex, traceBoundaries};
}

void camera::Main(int* position, const int32_t actions[5], uint64_t* NowState, bool, bool) {
    const auto binding = std::exchange(nextTurn, TurnBinding{});
    RuntimeSnapshot initial;
    auto& snapshot = binding.snapshot ? *binding.snapshot : initial;
    if (!InitializeRoster(snapshot, binding.weaponIndex)) {
        assert(false && "invalid camera roster");
        return;
    }

    // Two enemy actions and at most one hero action, in execution order.
    // A blocked FLEE_ALLY has no record; unused slots are -1.
    std::array<BattleActorRef, 3> order{};
    std::array<std::uint16_t, 3> targets{};
    int count = 0;
    auto& state = ThreadContext();
    for (; count < static_cast<int>(order.size()) && actions[count] > 0; ++count) {
        const auto id = actions[count];
        const auto* action = dq9::freecam::actions::Find(id);
        const bool enemy = EnemyAction(id);
        const auto actor = enemy ? kNusisama : kHero;
        order[count] = actor;
        const bool opponent = action && action->targetSide == TargetSide::opponent;
        const auto target = opponent ? (enemy ? kHero : kNusisama) : actor;
        targets[count] = Dq9ActorId(target);
        state.presentationActors[enemy ? 1 : 0].cachedTargetId = static_cast<std::uint8_t>(targets[count]);
    }
    if (!BeginTurn(std::span(order.data(), count))) return;
    state.battleEntryRendererResiduePending = false;
    (void)ApplyBattleEntryRendererResidueCompatibility();
    for (int i = 0; i < count; ++i) {
        if (i > 0) (void)ApplyMeasuredRosterField4StackProducer(kBattleHudRendererProducerSp);
        const auto id = actions[i];
        const auto actorId = Dq9ActorId(order[i]);
        const auto targetId = targets[i];
        const auto* program = dq9::freecam::actions::Find(id);
        if (!program || !program->mapped()) {
            // As in the general adapter, keep the presentation index for
            // unclassified status records without inventing a DQ9 program.
            (void)CommitActionProgressRaw(i, count, id, metadata::kInvalidActionId, actorId, targetId);
            continue;
        }
        const auto& action = *program;
        ClearPresentationPaths();
        if (!SetupPresentationGoals(i, action, actorId, targetId)) ClearPresentationPaths();

        TriggerDecision decision{};
        if (const auto* trigger = dq9::freecam::bindings::Find(id); trigger && trigger->mapped()) {
            decision = trigger->decide(BuildActionRuntimeInput(actorId, targetId, static_cast<std::uint16_t>(i)));
        }
        const auto tracking = TrackingCameraFor(action.dq9ActionId, actorId);
        // 021DC5D4 places forced participants before the selector. The
        // quiet path (021DC624) starts movement only after the selector.
        if (decision.callFreeCamera) {
            if (decision.param5) {
                (void)PlaceForcedCameraParticipants(actorId, targetId);
                SyncFreeCameraBattleWorlds();
            }
            OnFreeCameraMove(position, NowState, decision.param5, targetId, binding.traceBoundaries);
            if (!decision.param5) {
                SyncFreeCameraBattleWorlds();
                (void)AdvanceCameraRoutes(actorId, action.dq9ActionId, decision);
            }
        }
        std::uint8_t placements = 0;
        if (tracking.source == TriggerSource::action_bact) {
            placements = metadata::CameraPlacementSequence(action.dq9ActionId);
            (void)ApplyMinedCameraPlacementBounds(placements, tracking.order.placementsAfter4f, actorId, targetId);
        }
        for (std::uint16_t j = 0; j < tracking.rngCount; ++j) {
            DEBUG_TRACE_IF(binding.traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216f0e4 max=8 consume=" << *position << '\n');
            ++*position;
        }
        if (tracking.bactOpcode4fModeMask != 0)
            (void)ApplyBactOpcode4fPostTrackingEffects(tracking, targetId, actorId);
        if (placements) (void)ApplyMinedCameraPlacementBounds(placements, 0, actorId, targetId);
        (void)CommitActionProgressRaw(i, count, id, action.dq9ActionId, actorId, targetId);
        (void)ApplyKnownRosterField4PostActionCompatibility(action.dq9ActionId, action.presentationType);
    }

    // 021D9434 first restores the base transforms, then recenters the grid.
    if (!RestoreAllPresentationActorsToBaseBattleWorld() || !ApplyTurnEndGlobalPresentationRecenter()) {
        assert(false && "turn-end camera restore failed");
        return;
    }
    for (std::size_t i = 0; i < snapshot.startNodes.size(); ++i)
        snapshot.startNodes[i] = state.presentationActors[i].startNode;
}
