//
// Created by Owner on 2024/02/06.
//

#include <algorithm>
#include <cassert>
#include <array>
#include <span>

#include "camera.h"
#include "BattleEmulator.h"
#include "lcg.h"
#include "debug.h"
#include "camera/dq9_action_mapper.hpp"
#include "camera/freecam_action_mapper.hpp"

namespace {

using dq9::freecam::fast::BattleActorRef;
thread_local bool gUnresolvedCamera = false;
thread_local int gCameraCandidateActor = -1;
thread_local bool gCameraCandidateParam5 = false;
thread_local bool gUsedCameraCandidate = false;
thread_local bool gUncertainCameraAction = false;
static_assert(dq9::freecam::detail::kMaxPresentationActors * 2 <= 32);
thread_local std::uint32_t gEquivalentChoices = 0;

#if defined(gerunikku)
thread_local bool gCameraDebugCapture = false;
thread_local int gCameraDebugTurnSerial = 0;
thread_local std::array<CameraDebugEvent, 1024> gCameraDebugEvents{};
thread_local std::size_t gCameraDebugEventCount = 0;
#endif

enum class CameraRule {
    none,
    free_camera,
};

[[nodiscard]] constexpr CameraRule RuleForAction(const int action) noexcept {
    switch (action) {
        case BattleEmulator::ATTACK_ENEMY:
        case BattleEmulator::ATTACK_ALLY:
        case BattleEmulator::BEAST_THRUST:
        case BattleEmulator::VITAL_POINT_THRUST:
        case BattleEmulator::THUNDER_THRUST:
        case BattleEmulator::SKY_ATTACK:
        case BattleEmulator::MERA_ZOMA:
        case BattleEmulator::MERCURIAL_THRUST:
            return CameraRule::free_camera;
        default:
            return CameraRule::none;
    }
}

inline void AssertCameraMapping(const int action) noexcept {
    const auto* binding = dq9::freecam::bindings::Find(action);
    assert(binding != nullptr && binding->mapped());
    (void)binding;
}

[[nodiscard]] bool FreeCameraBuilt(const uint64_t* NowState) noexcept {
    return (((*NowState) >> 8) & UINT64_C(0xf)) == 0;
}

[[nodiscard]] std::uint16_t PresentationRecordTargetId(
    const int commonActionId,
    const std::uint16_t actorId,
    const BattleActorRef rawTarget
) noexcept {
    const auto* metadata = dq9::freecam::actions::Find(commonActionId);
    if (metadata != nullptr && metadata->mapped()
        && metadata->targetScope == dq9::freecam::fast::TargetScope::self) {
        return actorId;
    }
    if (metadata != nullptr && metadata->mapped()
        && metadata->targetSide == dq9::freecam::fast::TargetSide::ally
        && rawTarget.valid()) {
        const bool actorIsEnemy = actorId >= UINT16_C(0x00c0);
        const bool rawTargetIsEnemy =
            rawTarget.side == dq9::freecam::fast::BattleActorSide::enemy;
        if (actorIsEnemy != rawTargetIsEnemy) {
            // BattleEmulator's one-member ally battle core can carry its
            // default enemy target into an ally-target action record even
            // though the action itself affects the acting ally.  The ROM
            // presentation record never crosses sides in this case.
            return actorId;
        }
    }
    return rawTarget.valid()
        ? dq9::freecam::fast::Dq9ActorId(rawTarget)
        : dq9::freecam::fast::kInvalidBattleActor;
}

[[nodiscard]] dq9::freecam::fast::ActionRuntimeInput BuildActionRuntimeInput(
    const std::uint16_t actorId,
    const std::uint16_t targetId,
    const std::uint16_t turnActionIndex,
    const std::uint8_t targetAuxiliaryNode
) noexcept {
    using namespace dq9::freecam::fast;
    ActionRuntimeInput input{
        .actorId = actorId,
        .targetId = targetId,
        .turnActionIndex = turnActionIndex,
        .targetAuxiliaryNode = targetAuxiliaryNode,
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

[[nodiscard]] bool PreloadPresentationTargetCache(
    const int32_t* actions,
    const BattleActorRef* actors,
    const BattleActorRef* targets,
    const int actionCount
) noexcept {
    using namespace dq9::freecam::fast;
    auto& state = ThreadContext();
    for (int index = 0; index < actionCount; ++index) {
        if (actions[index] < 0) break;
        if (!actors[index].valid()) continue;
        const std::uint16_t actorId = Dq9ActorId(actors[index]);
        const std::uint16_t targetId = PresentationRecordTargetId(
            actions[index], actorId, targets[index]);
        if (targetId == kInvalidBattleActor) continue;
        const std::size_t actorSlot = FindPresentationActorIndex(actorId);
        if (actorSlot >= state.presentationActorCount) continue;
        // Double-Edged Slash is followed by a 0x3ae self record. The
        // preloaded target (021E206C) sees that last record, while the
        // attack's own selector still targets the victim.
        const auto lastTarget = actions[index] == BattleEmulator::DOUBLE_EDGED_SLASH ? actorId : targetId;
        state.presentationActors[actorSlot].cachedTargetId = static_cast<std::uint8_t>(lastTarget);
    }
    return true;
}

[[nodiscard]] bool SetupCurrentAndFuturePresentationGoals(
    const int actionIndex,
    const int actionCount,
    const int32_t* actions,
    const BattleActorRef* actors,
    const BattleActorRef* targets,
    const dq9::freecam::actions::ActionMetadata& currentAction,
    const std::uint16_t currentActorId,
    const std::uint16_t currentTargetId
) noexcept {
    using namespace dq9::freecam::fast;
    // FUN_02163F68 gates 021E08BC goal setup with the ROM-mined
    // actdata +0x14 high nibble: only scope codes 2 and 5 enter it.
    if (currentAction.targetScope == TargetScope::all_on_side) {
        // FUN_02163F68 does not enter 021E08BC for scope 3. The action still
        // owns a presentation record, so lack of single-target goal setup must
        // not suppress CommitActionProgressRaw / slot-1 cleanup later.
        return true;
    }
    if (currentAction.targetScope != TargetScope::single
        && currentAction.targetScope != TargetScope::single_formation) {
        return PlanCurrentActionRoutes(actionIndex);
    }
    if (!BeginPresentationGoalSetup()) return false;

    const std::uint16_t currentPresentationTargetId =
        currentAction.targetScope == TargetScope::self ? currentActorId : currentTargetId;

    // overlay_d_25:021E08BC resolves the current action actor/target rows
    // before entering either the suffix or previous-participant loops.  When
    // both resolve to the same actor it returns success immediately.  The
    // initial goal/start refresh above still happens, but no other participant
    // is repositioned for a self-target action.  Without this gate, live
    // 0x2D7A91 action 1 (DQ9 0x0037, C1 -> C1) incorrectly moved previous
    // Hero and future C0 even though ROM performs no goal/aux setter at all.
    if (currentActorId == currentPresentationTargetId) {
        return PlanCurrentActionRoutes(actionIndex);
    }

    // Rebuild the search constraints per setup, not per turn: a single C2
    // can take both branches on either side of the hero's action.
    if (camera::ScopedRow4Search::enabled()) {
        auto& state = ThreadContext();
        state.rosterField4Known.fill(false);
        state.rosterField4Assumed.fill(false);
#if defined(gerunikku)
        // Solo Gerunikku: panel state 0x64 skips the HUD update (02174C4C)
        // until 021DCF78 changes it to 0x66 at hero action completion. In
        // the measured four-row layout the 3D pass leaves C2 zero before
        // then. Do not infer nonzero afterwards: target menus need not draw
        // a page counter. 021E2904 below can still overwrite this zero.
        constexpr std::size_t c2Row = 3;
        if (state.presentationActorCount == 4 && state.presentationActors[c2Row].actorId == 0xc2) {
            const auto first = state.turnActionActors.begin();
            const auto end = first + state.currentTurnActionCount;
            const auto hero = std::find(first, end, 0);
            if (hero != end && first + actionIndex <= hero) {
                (void)SetRosterField4SlotNonzero(c2Row, false);
            }
        }
#endif
    }

    // overlay_d_25:021E0BB4..021E0C68 performs the current-action 9..11
    // battle-world proximity conflict pass before 021E2850 movement
    // eligibility. In particular, a flag-0x80 actor can deliberately write
    // the shared 0xFF occupancy markers and then be rejected by 021E2850;
    // future participants in the same setup must still see those markers.
    if (!InvalidateCurrentActionPresentationProximity(
            currentActorId,
            currentPresentationTargetId,
            currentAction.dq9ActionId)) return false;

    const std::array<std::uint16_t, 1> currentActionActorIds{currentActorId};
    std::array<bool, dq9::freecam::detail::kMaxPresentationActors> visited{};
    for (int futureIndex = actionIndex; futureIndex < actionCount; ++futureIndex) {
        // overlay_d_25:021E08BC rebuilds the shared occupancy map at the
        // beginning of every suffix action-record iteration (021E0BE4), not
        // just once before the loop. This is observable after a future
        // participant's fallback changes its goal: the next participant sees
        // that new goal rather than the actor's old start node.
        if (!RebuildPresentationOccupancy()) return false;
        if (actions[futureIndex] < 0 || !actors[futureIndex].valid()) continue;
        const std::uint16_t actorId = Dq9ActorId(actors[futureIndex]);
        const std::size_t actorSlot = FindPresentationActorIndex(actorId);
        if (actorSlot >= visited.size() || visited[actorSlot]) continue;
        // overlay_d_25:021E0AA0 marks the suffix actor visited before the
        // movement-eligibility test, so later actions by the same actor do not
        // get a second chance in this setup pass.
        visited[actorSlot] = true;
        if (!IsActorPresentationMovementEligible(actorSlot, currentPresentationTargetId)) continue;

        if (futureIndex == actionIndex) {
            if (!AssignActorPresentationGoal(
                    actorId,
                    currentPresentationTargetId,
                    std::span<const std::uint16_t>(currentActionActorIds.data(), currentActionActorIds.size()),
                    currentAction.attackFormationMode)) return false;
            continue;
        }

        // Only an eligible participant actually consumes the scratch word.
        if (!RosterField4IsKnown(actorSlot)) {
            bool nonzero{};
            if (!camera::ResolveExternalChoice(actionIndex, static_cast<int>(actorSlot), &nonzero)) return false;
            (void)SetRosterField4SlotNonzero(actorSlot, nonzero);
            ThreadContext().rosterField4Assumed[actorSlot] = true;
        }
        if (ThreadContext().rosterField4Assumed[actorSlot]) gUncertainCameraAction = true;
        if (!RosterField4IsZero(actorSlot)) {
            if (!AssignActorFallbackPresentationGoal(actorId, true)) return false;
            continue;
        }
        const std::uint16_t primaryTargetId = PresentationRecordTargetId(
            actions[futureIndex],
            actorId,
            targets[futureIndex]
        );
        if (primaryTargetId == kInvalidBattleActor) continue;
        const std::uint16_t resolvedTargetId = ResolveActorPresentationTarget(actorSlot, primaryTargetId);
        if (resolvedTargetId == kInvalidBattleActor) continue;
        // Live 021E0D34..021E0D5C passes the current action record to
        // 021E1FD8 even when the actor/target came from a future action.
        if (!AssignActorPresentationGoal(
                actorId,
                resolvedTargetId,
                std::span<const std::uint16_t>(currentActionActorIds.data(), currentActionActorIds.size()),
                currentAction.attackFormationMode)) return false;
    }

    // overlay_d_25:021E08BC has a second, distinct loop after the current/future
    // suffix pass. It revisits actor participants from action records strictly
    // before the current action, sharing the same visited set. Each previous
    // action rebuilds the occupancy map before its actor chain is examined.
    // BattleEmulator action records currently expose one acting BattleActorRef
    // per action, which is the head/only member of the ROM +0x10 actor chain.
    for (int previousIndex = 0; previousIndex < actionIndex; ++previousIndex) {
        if (!RebuildPresentationOccupancy()) return false;
        if (actions[previousIndex] < 0
            || !actors[previousIndex].valid()) continue;

        const std::uint16_t actorId = Dq9ActorId(actors[previousIndex]);
        const std::size_t actorSlot = FindPresentationActorIndex(actorId);
        if (actorSlot >= visited.size() || visited[actorSlot]) continue;
        visited[actorSlot] = true;
        if (!IsActorPresentationMovementEligible(actorSlot, currentPresentationTargetId)) continue;

        const std::uint16_t primaryTargetId = PresentationRecordTargetId(
            actions[previousIndex],
            actorId,
            targets[previousIndex]
        );
        if (primaryTargetId == kInvalidBattleActor) continue;
        if (!RosterField4IsKnown(actorSlot)) {
            bool nonzero{};
            if (!camera::ResolveExternalChoice(actionIndex, static_cast<int>(actorSlot), &nonzero)) return false;
            (void)SetRosterField4SlotNonzero(actorSlot, nonzero);
            ThreadContext().rosterField4Assumed[actorSlot] = true;
        }
        if (ThreadContext().rosterField4Assumed[actorSlot]) gUncertainCameraAction = true;
        const bool row4Nonzero = !RosterField4IsZero(actorSlot);
        if (!PreparePreviousActionPresentationParticipant(actorId, primaryTargetId, row4Nonzero)) return false;
    }
    return PlanCurrentActionRoutes(actionIndex);
}

[[nodiscard]] bool ApplyMinedCameraPlacementBounds(
    const std::uint16_t dq9ActionId,
    const std::uint16_t actorId,
    const std::uint16_t targetId
) noexcept {
    using namespace dq9::freecam::fast;
    std::uint8_t sequence = metadata::CameraPlacementSequence(dq9ActionId);
    for (unsigned index = 0; index < 4; ++index) {
        const std::uint8_t placement = sequence & UINT8_C(0x3);
        if (placement == 0) break;
        if (placement > 2) return false;
        const std::uint16_t placedActorId = placement == 1 ? actorId : targetId;
        if (placedActorId == kInvalidBattleActor
            || !SyncCameraPlacementActorWorldFromPresentation(placedActorId)
            || !ApplyCameraActorWorldBounds(placedActorId)) {
            return false;
        }
        sequence >>= 2;
    }
    return true;
}

} // namespace

#if defined(gerunikku)
void camera::SetDebugCapture(const bool enabled) noexcept {
    gCameraDebugCapture = enabled;
}

void camera::ClearDebugEvents() noexcept {
    gCameraDebugEventCount = 0;
    gCameraDebugTurnSerial = 0;
}

std::size_t camera::DebugEventCount() noexcept {
    return gCameraDebugEventCount;
}

CameraDebugEvent camera::DebugEventAt(const std::size_t index) noexcept {
    return index < gCameraDebugEventCount ? gCameraDebugEvents[index] : CameraDebugEvent{};
}
#endif

bool camera::ResetBattle(const CameraPresentationActor *actors, const std::size_t actorCount) {
    using namespace dq9::freecam::fast;
    if (actors == nullptr || actorCount > dq9::freecam::detail::kMaxPresentationActors) return false;
    dq9::freecam::fast::ResetBattle();
    for (std::size_t index = 0; index < actorCount; ++index) {
        const CameraPresentationActor &source = actors[index];
        const std::uint16_t actorId = Dq9ActorId(source.actor);
        if (actorId == kInvalidBattleActor) return false;
        const std::uint8_t node = dq9::freecam::detail::NearestPresentationNodeFast(source.worldX, source.worldZ);
        if (!SetPresentationActor(index, {
                .actorId = actorId,
                .startNode = node,
                .goalNode = node,
                .movementEnabled = source.movementEnabled,
                .occupancyExpansionDepth = source.occupancyExpansionDepth,
                .presentationFlags = source.presentationFlags,
                .worldX = source.worldX,
                .worldY = source.worldY,
                .worldZ = source.worldZ,
                .battleWorldKnown = source.battleWorldKnown,
                .battleWorldX = source.battleWorldX,
                .battleWorldY = source.battleWorldY,
                .battleWorldZ = source.battleWorldZ,
                .battleRadius = source.battleRadius,
                .baseBattleWorldKnown = source.battleWorldKnown,
                .baseBattleWorldX = source.battleWorldX,
                .baseBattleWorldY = source.battleWorldY,
                .baseBattleWorldZ = source.battleWorldZ,
            })) return false;
        switch (source.membershipKind) {
            case CameraMembershipKind::player:
                if (!SetPlayerMembershipProfileFromEquipment(
                        index,
                        source.membershipKeyA,
                        source.membershipKeyB
                    )) return false;
                break;
            case CameraMembershipKind::monster:
                if (!SetMonsterMembershipProfile(index, source.membershipKeyA)) return false;
                if (source.battleMonsterId != 0xffff
                    && !SetMonsterPresentationMetadata(index, source.battleMonsterId)) return false;
                break;
            case CameraMembershipKind::special:
                if (!SetSpecialActorMembershipProfile(index, source.membershipKeyA)) return false;
                break;
            case CameraMembershipKind::none:
                break;
        }
    }
    return true;
}

camera::RuntimeSnapshot camera::CaptureRuntimeState() noexcept {
    return dq9::freecam::fast::ThreadContext();
}

void camera::RestoreRuntimeState(const RuntimeSnapshot& state) noexcept {
    dq9::freecam::fast::ThreadContext() = state;
}

void camera::BindRuntimeState(RuntimeSnapshot* state) noexcept {
    dq9::freecam::fast::BindThreadContext(state);
}

void camera::UnbindRuntimeState() noexcept {
    dq9::freecam::fast::UnbindThreadContext();
}

void camera::SetBranchChoice(const int actorSlot, const bool param5) noexcept {
    gCameraCandidateActor = actorSlot;
    gCameraCandidateParam5 = param5;
    gUsedCameraCandidate = false;
    gUnresolvedCamera = false;
    gEquivalentChoices = UINT32_MAX;
}

bool camera::BranchPending() noexcept {
    return gUnresolvedCamera;
}

bool camera::UsedBranchChoice() noexcept { return gUsedCameraCandidate; }

std::uint32_t camera::EquivalentBranchChoices() noexcept {
#if defined(gerunikku)
    if (gCameraDebugCapture) return 0; // Preserve per-replay diagnostics.
#endif
    return gEquivalentChoices;
}

bool camera::ResolveExternalChoice(const int actionIndex, const int actorSlot, bool* value) noexcept {
    (void)actionIndex;
    if (gCameraCandidateActor < 0) {
        gUnresolvedCamera = true;
        // Manual traces stop at the boundary instead of silently choosing a mask.
        return false;
    }
    // Finite participant/selector hypotheses, not a fixed renderer mask. Known
    // physical rows never enter this path. Each hypothesis keeps its routes.
    *value = actorSlot == gCameraCandidateActor ? gCameraCandidateParam5 : !gCameraCandidateParam5;
    // All actors except this row return !param5 (even bits); this row
    // returns param5. Intersect the answers for every read, not just the
    // first one: later setups can consult different physical rows.
    if (static_cast<unsigned>(actorSlot) < dq9::freecam::detail::kMaxPresentationActors) {
        const auto nonzero = UINT32_C(0x55555555) ^ (UINT32_C(3) << (2 * actorSlot));
        gEquivalentChoices &= *value ? nonzero : ~nonzero;
    } else {
        gEquivalentChoices = 0;
    }
    gUsedCameraCandidate = true;
    gUncertainCameraAction = true;
    return true;
}

void camera::Main(int *position, const int32_t *actions, const BattleActorRef *actors, const BattleActorRef *targets,
                  const std::uint8_t *slot1ChildCounts,
                  const std::uint16_t *slot1LastChildActionIds,
                  const int actionCount, uint64_t *NowState, bool preemptive1, bool bakuti,
                  const bool traceBoundaries) {
    (void)preemptive1;
    gUnresolvedCamera = false;

    using namespace dq9::freecam::fast;
    std::array<BattleActorRef, dq9::freecam::detail::kMaxPresentationActions> actionOrder{};
    if (actionCount < 0 || static_cast<std::size_t>(actionCount) > actionOrder.size()) return;
    for (int i = 0; i < actionCount; ++i) actionOrder[static_cast<std::size_t>(i)] = actors[i];
    const bool runtimeReady = BeginTurn(std::span<const BattleActorRef>(actionOrder.data(), actionCount));
    if (runtimeReady && ThreadContext().battleEntryRendererResiduePending) {
        // The live turn-setup stack frame has already executed before the
        // first action setup. BeginTurn clears generic previous-action
        // compatibility, so inject this independent physical-row footprint
        // immediately afterwards and consume it once for this turn.
        ThreadContext().battleEntryRendererResiduePending = false;
        const bool applied = ApplyBattleEntryRendererResidueCompatibility();
        assert(applied && "battle-entry renderer residue compatibility failed");
    }
    if (runtimeReady) {
        const bool cacheReady = PreloadPresentationTargetCache(actions, actors, targets, actionCount);
        assert(cacheReady && "presentation target-cache preload failed");
    }
#if defined(gerunikku)
    const int debugTurnSerial = gCameraDebugTurnSerial++;
#endif

    bool preemptive = true;
    auto moture = false;
    auto processSlot1CleanupPresentationRecord = [&](const int sourceActionIndex,
                                                     const std::uint16_t actorId) noexcept {
        if (!runtimeReady || actorId == kInvalidBattleActor
            || slot1ChildCounts == nullptr
            || sourceActionIndex < 0 || sourceActionIndex >= actionCount
            || slot1ChildCounts[sourceActionIndex] == 0) {
            return;
        }

        using CleanupAction = FreeCamera<metadata::kSlot1CleanupPresentationActionId>;
        const auto& beforeCleanup = ThreadContext();
        const std::size_t actorSlot = FindPresentationActorIndex(actorId);
        const std::uint8_t actorAuxiliaryNode = actorSlot < beforeCleanup.presentationActorCount
            ? beforeCleanup.presentationActors[actorSlot].auxiliaryNode
            : std::uint8_t{0xff};
        const TriggerDecision cleanupDecision = Decide<CleanupAction>(
            BuildActionRuntimeInput(
                actorId,
                actorId,
                static_cast<std::uint16_t>(beforeCleanup.presentationActionRecordIndex + 1),
                actorAuxiliaryNode
            )
        );

        DEBUG_TRACE_IF(traceBoundaries,
                       std::cout << "TRACE presentation slot1-child sourceActionIndex=" << sourceActionIndex
                                 << " count=" << static_cast<unsigned>(slot1ChildCounts[sourceActionIndex])
                                 << " childAction="
                                 << (slot1LastChildActionIds != nullptr
                                         ? slot1LastChildActionIds[sourceActionIndex]
                                         : UINT16_C(0xffff))
                                 << " syntheticAction="
                                 << metadata::kSlot1CleanupPresentationActionId
                                 << " actor=0x" << std::hex << actorId << std::dec
                                 << " call=" << cleanupDecision.callFreeCamera
                                 << " param5=" << cleanupDecision.param5 << '\n');

        if (cleanupDecision.callFreeCamera) {
            onFreeCameraMove(position,
                             -1,
                             cleanupDecision.param5 ? 1 : 0,
                             NowState,
                             traceBoundaries);
        }
        constexpr std::uint8_t cleanupTrackingRngCount =
            metadata::TrackingCameraOneRngCount(metadata::kSlot1CleanupPresentationActionId);
        for (std::uint8_t trackingIndex = 0; trackingIndex < cleanupTrackingRngCount; ++trackingIndex) {
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216f0e4 max=8 consume=" << *position << '\n');
            (*position)++;
        }

        (void)AppendSlot1CleanupPresentationRecord(actorId);
        (void)ApplyKnownRosterField4PostActionCompatibility(
            metadata::kSlot1CleanupPresentationActionId,
            metadata::PresentationType(metadata::kSlot1CleanupPresentationActionId)
        );

#if defined(gerunikku)
        if (gCameraDebugCapture && gCameraDebugEventCount < gCameraDebugEvents.size()) {
            auto& event = gCameraDebugEvents[gCameraDebugEventCount++];
            event = {
                .turnSerial = debugTurnSerial,
                .actionIndex = sourceActionIndex,
                .commonActionId = -1,
                .dq9ActionId = metadata::kSlot1CleanupPresentationActionId,
                .actorId = actorId,
                .targetId = actorId,
                .triggerSource = static_cast<std::uint8_t>(cleanupDecision.source),
                .mapped = true,
                .runtimeDecisionAvailable = true,
                .runtimeCallFreeCamera = cleanupDecision.callFreeCamera,
                .runtimeParam5 = cleanupDecision.param5,
                .runtimeResetOnly = cleanupDecision.resetOnly,
                .productionCalledFreeCamera = cleanupDecision.callFreeCamera,
                .syntheticPresentationRecord = true,
                .slot1ChildCount = slot1ChildCounts[sourceActionIndex],
                .slot1LastChildActionId = static_cast<std::uint16_t>(
                    slot1LastChildActionIds != nullptr
                        ? slot1LastChildActionIds[sourceActionIndex]
                        : UINT16_C(0xffff)
                ),
            };
            const auto& state = ThreadContext();
            event.presentationActorCount = state.presentationActorCount;
            for (std::size_t index = 0;
                 index < state.presentationActorCount && index < event.startNodesAfter.size(); ++index) {
                event.startNodesBefore[index] = state.presentationActors[index].startNode;
                event.startNodesAfter[index] = state.presentationActors[index].startNode;
            }
        }
#endif
    };
    for (int i = 0; i < actionCount; ++i) {
        gUncertainCameraAction = false;
        const int32_t after = actions[i];
        if (after < 0) break;

        const auto* actionMetadata = dq9::freecam::actions::Find(after);
        const auto* binding = dq9::freecam::bindings::Find(after);
        const bool hasActionMetadata = actionMetadata != nullptr && actionMetadata->mapped();
        TriggerDecision runtimeDecision{};
        bool hasRuntimeDecision = false;
        bool hasPresentationSetup = false;
        std::uint16_t runtimeActorId = actors[i].valid()
            ? Dq9ActorId(actors[i])
            : kInvalidBattleActor;
        std::uint16_t runtimeTargetId = actors[i].valid()
            ? PresentationRecordTargetId(after, runtimeActorId, targets[i])
            : kInvalidBattleActor;
        if (runtimeReady && i > 0) {
            // Live ROM: before each subsequent 021E1958 setup, the generic
            // battle-HUD renderer reuses the same physical stack area.
            // FUN_0204F2F8 was measured at SP=027E3358 and overwrites the
            // row+4 words with the renderer footprint 1111. Apply the actual
            // stack producer before setup; later stack producers may still
            // overwrite it through the existing compatibility lifecycle.
            const bool applied = ApplyMeasuredRosterField4StackProducer(
                kBattleHudRendererProducerSp
            );
            assert(applied && "battle HUD stack producer compatibility failed");
        }
        if (runtimeReady && hasActionMetadata
            && actors[i].valid() && targets[i].valid()) {
            if (SetupCurrentAndFuturePresentationGoals(
                    i,
                    actionCount,
                    actions,
                    actors,
                    targets,
                    *actionMetadata,
                    runtimeActorId,
                    runtimeTargetId)) {
                hasPresentationSetup = true;
                if (binding != nullptr && binding->mapped()) {
                    const std::size_t targetSlot = FindPresentationActorIndex(runtimeTargetId);
                    const auto& presentationState = ThreadContext();
                    const std::uint8_t targetAuxiliaryNode = targetSlot < presentationState.presentationActorCount
                        ? presentationState.presentationActors[targetSlot].auxiliaryNode
                        : std::uint8_t{0xff};
                    runtimeDecision = binding->decide(BuildActionRuntimeInput(
                        runtimeActorId,
                        runtimeTargetId,
                        static_cast<std::uint16_t>(presentationState.presentationActionRecordIndex + 1),
                        targetAuxiliaryNode
                    ));
                    hasRuntimeDecision = true;
                    // Unknown residue exposes two selector outcomes only when
                    // Decide actually calls free-camera; no extra reset/no-call branch.
                    if (gUncertainCameraAction && runtimeDecision.callFreeCamera) {
                        const auto slot = FindPresentationActorIndex(runtimeActorId);
                        const bool defaultParam5 = runtimeDecision.param5;
                        if (slot == static_cast<std::size_t>(gCameraCandidateActor))
                            runtimeDecision.param5 = gCameraCandidateParam5;
                        // The selector is the only other hypothesis read. Exactly
                        // one choice can flip the unmodified selector result.
                        if (slot < presentationState.presentationActorCount) {
                            const auto flip = UINT32_C(1) << (2 * slot + !defaultParam5);
                            gEquivalentChoices &= runtimeDecision.param5 == defaultParam5 ? ~flip : flip;
                        }
                    }
                }
            }
        }
        if (BranchPending()) return;
        const TrackingCameraDecision trackingCameraDecision = hasActionMetadata
            ? TrackingCameraFor(actionMetadata->dq9ActionId, runtimeActorId)
            : TrackingCameraDecision{};

        const CameraRule rule = RuleForAction(after);
#if defined(gerunikku)
        std::size_t debugEventIndex = gCameraDebugEvents.size();
        if (gCameraDebugCapture && gCameraDebugEventCount < gCameraDebugEvents.size()) {
            std::uint8_t actorRouteCount = 0;
            std::uint8_t maxRouteCount = 0;
            if (hasRuntimeDecision) {
                if (const auto* route = FindCurrentRoute(runtimeActorId); route != nullptr) {
                    actorRouteCount = route->count;
                }
                const auto& state = ThreadContext();
                for (std::size_t routeIndex = 0; routeIndex < state.currentRoutes.actorCount; ++routeIndex) {
                    if (state.currentRoutes.actors[routeIndex].count > maxRouteCount) {
                        maxRouteCount = state.currentRoutes.actors[routeIndex].count;
                    }
                }
            }
            const bool manualWouldCall = rule != CameraRule::none;
            const bool productionWouldCall = hasRuntimeDecision
                ? runtimeDecision.callFreeCamera
                : manualWouldCall;
            const std::uint32_t membershipProfile =
                PresentationMembershipProfileForActor(runtimeActorId);
            const std::uint16_t actorMembershipCount = hasActionMetadata
                ? DecodeMembershipCell(metadata::ActorMembershipPacked(
                    membershipProfile,
                    actionMetadata->dq9ActionId
                )).count
                : 0;
            debugEventIndex = gCameraDebugEventCount;
            auto& debugEvent = gCameraDebugEvents[gCameraDebugEventCount++];
            debugEvent = {
                .turnSerial = debugTurnSerial,
                .actionIndex = i,
                .commonActionId = after,
                .dq9ActionId = actionMetadata != nullptr
                    ? actionMetadata->dq9ActionId
                    : metadata::kInvalidActionId,
                .presentationType = actionMetadata != nullptr
                    ? actionMetadata->presentationType
                    : std::uint8_t{0xff},
                .actorId = runtimeActorId,
                .targetId = runtimeTargetId,
                .actorRouteCount = actorRouteCount,
                .maxRouteCount = maxRouteCount,
                .membershipProfile = membershipProfile,
                .actorMembershipCount = actorMembershipCount,
                .triggerSource = static_cast<std::uint8_t>(runtimeDecision.source),
                .mapped = binding != nullptr && binding->mapped(),
                .runtimeDecisionAvailable = hasRuntimeDecision,
                .runtimeCallFreeCamera = runtimeDecision.callFreeCamera,
                .runtimeParam5 = runtimeDecision.param5,
                .runtimeResetOnly = runtimeDecision.resetOnly,
                .manualRuleWouldCall = manualWouldCall,
                .productionCalledFreeCamera = productionWouldCall,
                .syntheticPresentationRecord = false,
                .slot1ChildCount = static_cast<std::uint8_t>(
                    slot1ChildCounts != nullptr ? slot1ChildCounts[i] : UINT8_C(0)
                ),
                .slot1LastChildActionId = static_cast<std::uint16_t>(
                    slot1LastChildActionIds != nullptr
                        ? slot1LastChildActionIds[i]
                        : UINT16_C(0xffff)
                ),
            };
            const auto& state = ThreadContext();
            debugEvent.presentationActorCount = state.presentationActorCount;
            debugEvent.routeActorCount = state.currentRoutes.actorCount;
            for (std::size_t routeIndex = 0;
                 routeIndex < state.currentRoutes.actorCount && routeIndex < debugEvent.routeActorIds.size();
                 ++routeIndex) {
                const auto& route = state.currentRoutes.actors[routeIndex];
                debugEvent.routeActorIds[routeIndex] = route.actorId;
                debugEvent.routeCounts[routeIndex] = route.count;
                for (std::size_t nodeIndex = 0;
                     nodeIndex < route.count && nodeIndex < debugEvent.routeNodes[routeIndex].size();
                     ++nodeIndex) {
                    debugEvent.routeNodes[routeIndex][nodeIndex] = route.nodes[nodeIndex];
                }
            }
            for (std::size_t actorIndex = 0;
                 actorIndex < state.presentationActorCount && actorIndex < debugEvent.startNodesBefore.size();
                 ++actorIndex) {
                debugEvent.startNodesBefore[actorIndex] = state.presentationActors[actorIndex].startNode;
                debugEvent.goalNodes[actorIndex] = state.presentationActors[actorIndex].goalNode;
                debugEvent.targetNodes[actorIndex] = state.presentationActors[actorIndex].targetNode;
                debugEvent.auxiliaryNodes[actorIndex] = state.presentationActors[actorIndex].auxiliaryNode;
                debugEvent.rosterField4Known[actorIndex] = state.rosterField4Known[actorIndex];
                debugEvent.rosterField4Nonzero[actorIndex] = state.rosterField4Nonzero[actorIndex];
            }
            debugEvent.presentationOccupancy = state.presentationOccupancy;
        }
        auto finalizeDebugEvent = [&]() noexcept {
            if (debugEventIndex >= gCameraDebugEventCount) return;
            auto& debugEvent = gCameraDebugEvents[debugEventIndex];
            const auto& state = ThreadContext();
            for (std::size_t actorIndex = 0;
                 actorIndex < state.presentationActorCount && actorIndex < debugEvent.startNodesAfter.size();
                 ++actorIndex) {
                debugEvent.startNodesAfter[actorIndex] = state.presentationActors[actorIndex].startNode;
            }
        };
#endif

        //守備力が高すぎる場合(ダメージ0)true、盾ガードは偽
        if (bakuti && after == BattleEmulator::SKY_ATTACK) {
            moture = true;
        }
        if (moture && after == BattleEmulator::MERA_ZOMA) {
            AssertCameraMapping(after);
            onFreeCameraMove(position, after, 1, NowState, traceBoundaries);
            if (runtimeReady) {
                (void)CommitActionProgressRaw(
                    i,
                    actionCount,
                    after,
                    actionMetadata != nullptr
                        ? actionMetadata->dq9ActionId
                        : metadata::kInvalidActionId,
                    runtimeActorId,
                    runtimeTargetId
                );
            }
#if defined(gerunikku)
            finalizeDebugEvent();
#endif
            continue;
        }

        if (after == BattleEmulator::ZAKI && hasRuntimeDecision) {
            if (runtimeDecision.callFreeCamera) {
                AssertCameraMapping(after);
                onFreeCameraMove(position, after, runtimeDecision.param5 ? 1 : 0, NowState,
                                 traceBoundaries);
            }
            if (runtimeReady) {
                (void)CommitActionProgressRaw(
                    i,
                    actionCount,
                    after,
                    actionMetadata != nullptr
                        ? actionMetadata->dq9ActionId
                        : metadata::kInvalidActionId,
                    runtimeActorId,
                    runtimeTargetId
                );
            }
            if (hasPresentationSetup && actionMetadata != nullptr) {
                (void)ApplyBactOpcode4fPostTrackingEffects(
                    trackingCameraDecision, actionMetadata->targetScope, runtimeTargetId
                );
            }
            (void)CompleteActionPresentation(runtimeActorId, i, runtimeDecision);
            if (hasPresentationSetup && actionMetadata != nullptr) {
                // 021DC1D4 advances the participants before the two Zaki
                // placements. The stationary target also takes its cell
                // transform on a shot. Clamping it in 0216F62C resets the
                // caster's auxiliary node before the next selector.
                if (runtimeDecision.callFreeCamera) {
                    const auto slot = FindPresentationActorIndex(runtimeTargetId);
                    auto& state = ThreadContext();
                    if (slot < state.presentationActorCount) {
                        auto& target = state.presentationActors[slot];
                        target.battleWorldKnown = true;
                        target.battleWorldX = target.worldX;
                        target.battleWorldZ = target.worldZ;
                        state.nearestNodeCache[slot] = {};
                    }
                }
                (void)ApplyMinedCameraPlacementBounds(
                    actionMetadata->dq9ActionId, runtimeActorId, runtimeTargetId);
            }
            processSlot1CleanupPresentationRecord(i, runtimeActorId);
            if (actionMetadata != nullptr) {
                (void)ApplyKnownRosterField4PostActionCompatibility(
                    actionMetadata->dq9ActionId,
                    actionMetadata->presentationType
                );
            }
            if (after != BattleEmulator::ATTACK_ALLY) preemptive = false;
#if defined(gerunikku)
            finalizeDebugEvent();
#endif
            continue;
        }
        if (hasRuntimeDecision) {
            if (runtimeDecision.callFreeCamera) {
                onFreeCameraMove(position, after, runtimeDecision.param5 ? 1 : 0,
                                 NowState, traceBoundaries);
            }
        } else if (rule != CameraRule::none) {
            AssertCameraMapping(after);
            onFreeCameraMove(position, after, preemptive ? 1 : 0, NowState, traceBoundaries);
        }
        if (hasPresentationSetup && actionMetadata != nullptr) {
            (void)ApplyMinedCameraPlacementBounds(
                actionMetadata->dq9ActionId,
                runtimeActorId,
                runtimeTargetId
            );
        }
        // ROM presentation order: optional free-camera selector/retry runs before
        // the action's tracking-camera setup. FUN_0216F038 consumes RandInt(8)
        // at 0x0216F0E0 (return/LR observation 0x0216F0E4).
        for (std::uint16_t trackingIndex = 0;
             trackingIndex < trackingCameraDecision.rngCount;
             ++trackingIndex) {
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216f0e4 max=8 consume=" << *position << '\n');
            (*position)++; // lr: 0x0216f0e4, max: 8
        }
        // A group spell can be the first record with no current route.
        // Its mode-3 placement still runs before the next target lookup.
        if (runtimeReady && hasActionMetadata && (hasPresentationSetup ||
                actionMetadata->targetScope == TargetScope::group)) {
            (void)ApplyBactOpcode4fPostTrackingEffects(
                trackingCameraDecision, actionMetadata->targetScope, runtimeTargetId
            );
        }
        if (after != BattleEmulator::ATTACK_ALLY) {//味方の攻撃→上空だとフリーカメラが特異点の挙動する
            preemptive = false;
        }
        if (runtimeReady) {
            (void)CommitActionProgressRaw(
                i,
                actionCount,
                after,
                actionMetadata != nullptr
                    ? actionMetadata->dq9ActionId
                    : metadata::kInvalidActionId,
                runtimeActorId,
                runtimeTargetId
            );
        }
        if (hasPresentationSetup && actionMetadata != nullptr) {
            if (after == BattleEmulator::WHIPPING_BOY) {
                // DQ9 929 (type 0) runs the HUD renderer but does not move the
                // guard along a provisional route from the preceding action.
                // geru3 T2: B stays at 50 until Helm Splitter resets the formation.
                const bool applied = ApplyBattleHudRendererResidueCompatibility();
                assert(applied && "battle HUD renderer residue compatibility failed");
            } else {
                (void)CompleteActionPresentation(
                    runtimeActorId,
                    i,
                    hasRuntimeDecision ? runtimeDecision : TriggerDecision{}
                );
                (void)ApplyKnownRosterField4PostActionCompatibility(
                    actionMetadata->dq9ActionId,
                    actionMetadata->presentationType
                );
            }
            processSlot1CleanupPresentationRecord(i, runtimeActorId);
        }
#if defined(gerunikku)
        finalizeDebugEvent();
#endif
    }

    // Turn-end global formation recenter. Live ROM call-stack evidence places
    // overlay26:021D9434 here in the battle turn-end state machine, after the
    // complete action sequence, not inside any one action's presentation. Its
    // state-3 path first calls 021695A8 to restore every actor's base battle
    // world, then performs the global formation recenter.
    if (runtimeReady) {
        const bool restored = RestoreAllPresentationActorsToBaseBattleWorld();
        assert(restored && "turn-end presentation base-world restore failed");
        const bool recentered = ApplyTurnEndGlobalPresentationRecenter();
        assert(recentered && "turn-end presentation recenter failed");
    }
}

void camera::onFreeCameraMove(int *position, const int action, const int param5, uint64_t * NowState,
                              const bool traceBoundaries) {
    auto counter = ((*NowState) >> 8) & 0xf;
    do {
        if (param5 == 0) {
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216fe40 max=100 consume=" << *position << '\n');
            (*position)++;//(void)lcg::getPercent(position, 100);
            if (counter == 0) {
                counter++;
                break;
            }
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216fe68 max=" << (5 - counter)
                                     << " consume=" << *position << '\n');
            auto ret = lcg::getPercent(position, 5 - counter); // lr=0x0216fe68
            if (ret == 0 || counter == 5) {
                counter = 0;
                DEBUG_TRACE_IF(traceBoundaries,
                               std::cout << "TRACE rng lr=0x0216fff8 max=4 consume=" << *position << '\n');
                (*position)++;//lr=0x0216fff8 max=4　(void)lcg::getPercent(position, 4); // 「(void)lcg::」はアホの姿焼きなので、晒しておく
            } else {
                counter++;
            }
        } else {
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216fe40 max=100 consume=" << *position << '\n');
            (*position)++;//lr=0x0216fe40 max=100 (void)lcg::getPercent(position, 100);
            if (counter == 0) {
                DEBUG_TRACE_IF(traceBoundaries,
                               std::cout << "TRACE rng lr=0x0216fff8 max=4 consume=" << *position << '\n');
                (*position)++;//lr=0x0216fff8 max=4 (void)lcg::getPercent(position, 4);//引数5が1なら強制的に実行
                counter = 0;
                break;
            }
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216fe68 max=" << (5 - counter)
                                     << " consume=" << *position << '\n');
            (*position)++;//lr=0x0216fe68 (void)lcg::getPercent(position, 5 - counter);
            counter = 0;
            DEBUG_TRACE_IF(traceBoundaries,
                           std::cout << "TRACE rng lr=0x0216fff8 max=4 consume=" << *position << '\n');
            (*position)++;//lr=0x0216fff8 max=4 (void)lcg::getPercent(position, 4);

        }
    } while (false);
    (*NowState) &= ~0xf00;
    (*NowState) |= (counter << 8);
}
