//
// Created by Owner on 2024/02/06.
//

#ifndef NEWDIRECTORY_CAMERA_H
#define NEWDIRECTORY_CAMERA_H


#include <cstdint>
#include <cstddef>
#include <array>
#include "camera/freecam_actor.hpp"
#include "camera/freecam_fast_runtime.hpp"

enum class CameraMembershipKind : std::uint8_t {
    none,
    player,
    monster,
    special,
};

struct CameraPresentationActor {
    dq9::freecam::fast::BattleActorRef actor{};
    std::int32_t worldX{};
    std::int32_t worldY{};
    std::int32_t worldZ{};
    std::uint32_t presentationFlags{};
    std::uint8_t occupancyExpansionDepth{};
    bool movementEnabled{true};
    CameraMembershipKind membershipKind{CameraMembershipKind::none};
    std::uint16_t membershipKeyA{};
    std::uint16_t membershipKeyB{};
    std::uint16_t battleMonsterId{0xffff};
    // Battle actor transform (actor object +0x44/+0x48/+0x4C). This is a
    // different coordinate source from presentation+0x10/+0x14/+0x18.
    // overlay_d_25:021E1E50 and overlay_d_00:0216F62C read this transform.
    bool battleWorldKnown{};
    std::int32_t battleWorldX{};
    std::int32_t battleWorldY{};
    std::int32_t battleWorldZ{};
    std::int32_t battleRadius{};
};

#if defined(gerunikku)
struct CameraDebugEvent {
    static constexpr std::size_t kMaxPresentationActors = 12;
    static constexpr std::size_t kMaxRouteNodes = 16;
    int turnSerial{};
    int actionIndex{};
    int commonActionId{};
    std::uint16_t dq9ActionId{0xffff};
    std::uint8_t presentationType{};
    std::uint16_t actorId{0xffff};
    std::uint16_t targetId{0xffff};
    std::uint8_t actorRouteCount{};
    std::uint8_t maxRouteCount{};
    std::uint8_t routeActorCount{};
    std::array<std::uint16_t, kMaxPresentationActors> routeActorIds{};
    std::array<std::uint8_t, kMaxPresentationActors> routeCounts{};
    std::array<std::array<std::uint8_t, kMaxRouteNodes>, kMaxPresentationActors> routeNodes{};
    std::uint32_t membershipProfile{dq9::freecam::fast::kInvalidMembershipProfile};
    std::uint16_t actorMembershipCount{};
    std::uint8_t triggerSource{};
    bool mapped{};
    bool runtimeDecisionAvailable{};
    bool runtimeCallFreeCamera{};
    bool runtimeParam5{};
    bool runtimeResetOnly{};
    bool manualRuleWouldCall{};
    bool productionCalledFreeCamera{};
    bool syntheticPresentationRecord{};
    std::uint8_t slot1ChildCount{};
    std::uint16_t slot1LastChildActionId{0xffff};
    std::uint8_t presentationActorCount{};
    std::array<std::uint8_t, kMaxPresentationActors> startNodesBefore{};
    std::array<std::uint8_t, kMaxPresentationActors> startNodesAfter{};
    std::array<std::uint8_t, kMaxPresentationActors> goalNodes{};
    std::array<std::uint8_t, kMaxPresentationActors> targetNodes{};
    std::array<std::uint8_t, kMaxPresentationActors> auxiliaryNodes{};
    std::array<bool, kMaxPresentationActors> rosterField4Known{};
    std::array<bool, kMaxPresentationActors> rosterField4Nonzero{};
    std::array<std::uint8_t, 81> presentationOccupancy{};
};
#endif

class camera {
public:
    using RuntimeSnapshot = dq9::freecam::fast::RuntimeState;

    // Search, observation matching and their replays must use the same policy.
    // Ordinary battle traces keep the renderer compatibility defaults.
    class ScopedRow4Search {
        inline static thread_local bool active = false;
        const bool previous = active;
    public:
        ScopedRow4Search() noexcept { active = true; }
        ~ScopedRow4Search() { active = previous; }
        ScopedRow4Search(const ScopedRow4Search&) = delete;
        ScopedRow4Search& operator=(const ScopedRow4Search&) = delete;
        static bool enabled() noexcept { return active; }
    };

    static void SetBranchChoice(int actorSlot, bool param5) noexcept;
    static bool BranchPending() noexcept;
    static bool UsedBranchChoice() noexcept;
    // Bit (2 * actor + param5): same answers to every hypothesis read on
    // the completed path. Only valid for the exact same camera input.
    static std::uint32_t EquivalentBranchChoices() noexcept;
    static bool ResolveExternalChoice(int actionIndex, int actorSlot, bool* value) noexcept;

    static bool ResetBattle(const CameraPresentationActor *actors, std::size_t actorCount);
    static RuntimeSnapshot CaptureRuntimeState() noexcept;
    static void RestoreRuntimeState(const RuntimeSnapshot& state) noexcept;
    static void BindRuntimeState(RuntimeSnapshot* state) noexcept;
    static void UnbindRuntimeState() noexcept;
    // One free-camera selector per action and at most one per cleanup.
    // Geometry is seed-independent; selector retries and flags are not.
    struct DrawPlan {
        struct Move { int skip; bool param5; };
        std::array<Move, 2 * dq9::freecam::detail::kMaxPresentationActions> moves;
        int count = 0, trailing = 0;
        void replay(int& position, uint64_t& flags) const;
    };
    static void Main(int *position, const int32_t *actions,
                     const dq9::freecam::fast::BattleActorRef *actors,
                     const dq9::freecam::fast::BattleActorRef *targets,
                     const std::uint8_t *slot1ChildCounts,
                     const std::uint16_t *slot1LastChildActionIds,
                     int actionCount, uint64_t *NowState, bool preemptive, bool bakuti,
                     bool traceBoundaries = false, bool trackingOnlyOpener = false, DrawPlan* plan = nullptr);

#if defined(gerunikku)
    static void SetDebugCapture(bool enabled) noexcept;
    static void ClearDebugEvents() noexcept;
    static std::size_t DebugEventCount() noexcept;
    static CameraDebugEvent DebugEventAt(std::size_t index) noexcept;
#endif

private:
    static void onFreeCameraMove(int *position, int action, int param5, uint64_t *NowState,
                                 bool traceBoundaries);
};


#endif //NEWDIRECTORY_CAMERA_H
