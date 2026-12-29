#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "freecam_actor.hpp"
#include "freecam_fast_generated.hpp"
#include "freecam_route.hpp"
#include "freecam_setup.hpp"

namespace dq9::freecam::fast {

namespace metadata {

template <std::size_t N>
[[nodiscard]] constexpr std::uint16_t ReadU16(
    const std::array<std::uint8_t, N>& bytes,
    const std::size_t offset
) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset])
        | (static_cast<std::uint16_t>(bytes[offset + 1]) << 8)
    );
}

template <std::size_t N>
[[nodiscard]] constexpr std::uint32_t ReadU32(
    const std::array<std::uint8_t, N>& bytes,
    const std::size_t offset
) noexcept {
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8)
        | (static_cast<std::uint32_t>(bytes[offset + 2]) << 16)
        | (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

template <std::size_t N>
[[nodiscard]] constexpr std::uint64_t ReadU64(
    const std::array<std::uint8_t, N>& bytes,
    const std::size_t offset
) noexcept {
    return static_cast<std::uint64_t>(ReadU32(bytes, offset))
        | (static_cast<std::uint64_t>(ReadU32(bytes, offset + 4)) << 32);
}

template <std::size_t N>
[[nodiscard]] constexpr bool MagicIs(
    const std::array<std::uint8_t, N>& bytes,
    const char a,
    const char b,
    const char c,
    const char d
) noexcept {
    return N >= 4
        && bytes[0] == static_cast<std::uint8_t>(a)
        && bytes[1] == static_cast<std::uint8_t>(b)
        && bytes[2] == static_cast<std::uint8_t>(c)
        && bytes[3] == static_cast<std::uint8_t>(d);
}

inline constexpr std::size_t kActionCount = 1024;
inline constexpr std::uint16_t kInvalidActionId = UINT16_C(0xffff);
inline constexpr std::uint32_t kInvalidProfileIndex = UINT32_C(0xffffffff);

static_assert(generated::kCameraMetadataBytes.size() == 7312);
static_assert(MagicIs(generated::kCameraMetadataBytes, 'F', 'C', 'M', '1'));
static_assert(ReadU32(generated::kCameraMetadataBytes, 4) == 5);
static_assert(ReadU32(generated::kCameraMetadataBytes, 8) == kActionCount);

static_assert(generated::kActionMetadataBytes.size() == 6164);
static_assert(MagicIs(generated::kActionMetadataBytes, 'F', 'C', 'M', 'A'));
static_assert(ReadU32(generated::kActionMetadataBytes, 4) == 4);
static_assert(ReadU32(generated::kActionMetadataBytes, 8) == kActionCount);
inline constexpr std::size_t kFormationModeOffset = ReadU32(generated::kActionMetadataBytes, 12);
inline constexpr std::size_t kPresentationTypeOffset = ReadU32(generated::kActionMetadataBytes, 16);
static_assert(kFormationModeOffset == 20 + kActionCount * 2);
static_assert(kPresentationTypeOffset == kFormationModeOffset + kActionCount);

static_assert(generated::kTargetSideCode.size() == kActionCount);
static_assert(generated::kTargetScopeCode.size() == kActionCount);
static_assert(generated::kActionClassificationPresent.size() == kActionCount);
static_assert(generated::kRepeatModeCode.size() == kActionCount);
static_assert(generated::kOperationTypeCode.size() == kActionCount);
static_assert(generated::kResourceCost.size() == kActionCount);
static_assert(generated::kTargetHandlerJudgment1.size() == kActionCount);
static_assert(generated::kTargetHandlerJudgment2.size() == kActionCount);
static_assert(generated::kHasAnyMinedFreeCameraTriggerSource.size() == kActionCount);
static_assert(generated::kCameraBehaviorCode.size() == kActionCount);
static_assert(generated::kFreeCameraMapperAllowed.size() == kActionCount);

static_assert(MagicIs(generated::kMembershipMetadataBytes, 'F', 'C', 'M', 'M'));
static_assert(ReadU32(generated::kMembershipMetadataBytes, 4) == 4);
static_assert(ReadU32(generated::kMembershipMetadataBytes, 8) == kActionCount);
inline constexpr std::size_t kMembershipCellSize = 12;

static_assert(generated::kMonsterPresentationMetadataBytes.size() == 20 + 1024);
static_assert(MagicIs(generated::kMonsterPresentationMetadataBytes, 'F', 'C', 'M', 'P'));
static_assert(ReadU32(generated::kMonsterPresentationMetadataBytes, 4) == 1);
inline constexpr std::size_t kMonsterPresentationCapacity =
    ReadU32(generated::kMonsterPresentationMetadataBytes, 8);
static_assert(kMonsterPresentationCapacity == 1024);
static_assert(generated::kMonsterBattleRadius.size() == 1024);

inline constexpr std::size_t kActorProfileCount =
    ReadU32(generated::kMembershipMetadataBytes, 12);
inline constexpr std::size_t kPlayerProfileCount =
    ReadU32(generated::kMembershipMetadataBytes, 16);
inline constexpr std::size_t kMonsterProfileCount =
    ReadU32(generated::kMembershipMetadataBytes, 20);
inline constexpr std::size_t kSpecialProfileCount =
    ReadU32(generated::kMembershipMetadataBytes, 24);
inline constexpr std::size_t kBodyItemModelCount =
    ReadU16(generated::kMembershipMetadataBytes, 28);
inline constexpr std::size_t kWeaponItemModelCount =
    ReadU16(generated::kMembershipMetadataBytes, 30);

static_assert(kActorProfileCount == 617);
static_assert(kPlayerProfileCount == 13);
static_assert(kMonsterProfileCount == 438);
static_assert(kSpecialProfileCount == 1);
static_assert(kBodyItemModelCount == 183);
static_assert(kWeaponItemModelCount == 268);

struct PlayerProfileMapEntry {
    std::uint16_t firstModelCode{};
    std::uint16_t secondModelCode{};
    std::uint32_t profileIndex{kInvalidProfileIndex};
};

struct ActorProfileMapEntry {
    std::uint16_t actorKey{};
    std::uint32_t profileIndex{kInvalidProfileIndex};
};

struct ItemModelMapEntry {
    std::uint16_t itemId{};
    std::uint8_t modelCode{};
};

[[nodiscard]] constexpr bool HasBact(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return false;
    const std::size_t offset = 16 + (actionId >> 3);
    return ((generated::kCameraMetadataBytes[offset] >> (actionId & 7)) & 1U) != 0;
}

[[nodiscard]] constexpr std::uint32_t SelectorProjection(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    return ReadU32(
        generated::kCameraMetadataBytes,
        16 + 128 + static_cast<std::size_t>(actionId) * 4
    );
}

[[nodiscard]] constexpr std::uint8_t TrackingCameraOneRngCount(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    constexpr std::size_t offset = 16 + 128 + kActionCount * 4;
    return generated::kCameraMetadataBytes[offset + actionId];
}

// ROM-mined BACT opcode 0x0C camera-placement command order, packed as
// four 2-bit entries: 1=action actor (command type 5/0x0D),
// 2=action target (command type 6/0x0E), 0=end/unused.
[[nodiscard]] constexpr std::uint8_t CameraPlacementSequence(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    constexpr std::size_t offset = 16 + 128 + kActionCount * 4 + kActionCount;
    return generated::kCameraMetadataBytes[offset + actionId];
}
static_assert(CameraPlacementSequence(UINT16_C(24)) == UINT8_C(0x09));

// Raw ROM-mined BACT opcode 0x4F mode membership. bit N=mode N occurs in the
// action program. mode0 runs 021695A8 -> 0204AB8C; modes2/3 execute 0216964C.
// Action IDs are never hand-maintained here.
[[nodiscard]] constexpr std::uint8_t BactOpcode4fModeMask(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    constexpr std::size_t offset =
        16 + 128 + kActionCount * 4 + kActionCount + kActionCount;
    return generated::kCameraMetadataBytes[offset + actionId];
}

[[nodiscard]] constexpr std::uint16_t FallbackLookupActionId(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return kInvalidActionId;
    return ReadU16(
        generated::kActionMetadataBytes,
        20 + static_cast<std::size_t>(actionId) * 2
    );
}

[[nodiscard]] constexpr std::uint8_t AttackFormationMode(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    return generated::kActionMetadataBytes[kFormationModeOffset + actionId];
}

[[nodiscard]] constexpr std::uint8_t PresentationType(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    return generated::kActionMetadataBytes[kPresentationTypeOffset + actionId];
}

// Engine-internal presentation actions recovered from overlay code. Their
// fixed action metadata is still read from the ROM-mined constexpr tables;
// only the IDs themselves come from the documented code immediates.
// - 451 / 0x01C3: literal loaded at overlay_d_25:0215A4F8 before
//   FUN_02159C68(..., slot=1) on Magic-Mirror recovery.
// - 944 / 0x03B0: stored at overlay_d_25:0215DB54 by FUN_0215DA50 when
//   actorSnapshot[0x27] (slot-1 child count) is nonzero.
inline constexpr std::uint16_t kMagicMirrorRecoveryPresentationChildActionId = UINT16_C(451);
// Slot-1 message IDs, not battle commands: JPN 0215a858, 0215a8fc, 021edcb0.
inline constexpr std::uint16_t kAttackRecoveryPresentationChildActionId = UINT16_C(0x1ce);
inline constexpr std::uint16_t kDefenseRecoveryPresentationChildActionId = UINT16_C(0x1cf);
inline constexpr std::uint16_t kTensionReleasePresentationChildActionId = UINT16_C(0x1f1);
inline constexpr std::uint16_t kSlot1CleanupPresentationActionId = UINT16_C(944);

static_assert(PresentationType(kMagicMirrorRecoveryPresentationChildActionId) == 2);
static_assert(AttackFormationMode(kMagicMirrorRecoveryPresentationChildActionId) == 3);
static_assert(PresentationType(kSlot1CleanupPresentationActionId) == 0);
static_assert(AttackFormationMode(kSlot1CleanupPresentationActionId) == 0);

[[nodiscard]] constexpr bool HasActionClassification(const std::uint16_t actionId) {
    return actionId < kActionCount && generated::kActionClassificationPresent[actionId] != 0;
}

[[nodiscard]] constexpr std::uint8_t OperationType(const std::uint16_t actionId) {
    return actionId < kActionCount ? generated::kOperationTypeCode[actionId] : 0;
}

[[nodiscard]] constexpr std::uint8_t RepeatMode(const std::uint16_t actionId) {
    return actionId < kActionCount ? generated::kRepeatModeCode[actionId] : 0;
}

[[nodiscard]] constexpr std::uint8_t ResourceCost(const std::uint16_t actionId) {
    return actionId < kActionCount ? generated::kResourceCost[actionId] : 0;
}

[[nodiscard]] constexpr std::uint16_t TargetHandlerJudgment1(const std::uint16_t actionId) {
    return actionId < kActionCount ? generated::kTargetHandlerJudgment1[actionId] : 0;
}

[[nodiscard]] constexpr std::uint16_t TargetHandlerJudgment2(const std::uint16_t actionId) {
    return actionId < kActionCount ? generated::kTargetHandlerJudgment2[actionId] : 0;
}

[[nodiscard]] constexpr std::uint8_t MonsterOccupancyExpansionDepth(
    const std::uint16_t monsterId
) {
    if (monsterId >= kMonsterPresentationCapacity) return UINT8_C(0xff);
    return generated::kMonsterPresentationMetadataBytes[20 + monsterId];
}

[[nodiscard]] constexpr std::uint32_t MonsterBattleRadius(
    const std::uint16_t monsterId
) {
    return monsterId < generated::kMonsterBattleRadius.size()
        ? generated::kMonsterBattleRadius[monsterId]
        : UINT32_C(0);
}

[[nodiscard]] constexpr std::uint64_t ActorMembershipPacked(
    const std::uint32_t profileIndex,
    const std::uint16_t actionId
) {
    if (profileIndex >= kActorProfileCount || actionId >= kActionCount) return 0;
    constexpr std::size_t headerSize = 32;
    const std::size_t cell = static_cast<std::size_t>(profileIndex) * kActionCount + actionId;
    return ReadU64(generated::kMembershipMetadataBytes, headerSize + cell * kMembershipCellSize);
}

[[nodiscard]] constexpr std::uint8_t ActorMembershipBactOpcode4fModeMask(
    const std::uint32_t profileIndex,
    const std::uint16_t actionId
) {
    if (profileIndex >= kActorProfileCount || actionId >= kActionCount) return 0;
    constexpr std::size_t headerSize = 32;
    const std::size_t cell = static_cast<std::size_t>(profileIndex) * kActionCount + actionId;
    return generated::kMembershipMetadataBytes[headerSize + cell * kMembershipCellSize + 8];
}

[[nodiscard]] constexpr std::uint64_t FallbackMembershipPacked(const std::uint16_t actionId) {
    if (actionId >= kActionCount) return 0;
    constexpr std::size_t headerSize = 32;
    constexpr std::size_t actorCellsBytes = kActorProfileCount * kActionCount * kMembershipCellSize;
    return ReadU64(
        generated::kMembershipMetadataBytes,
        headerSize + actorCellsBytes + static_cast<std::size_t>(actionId) * kMembershipCellSize
    );
}

[[nodiscard]] constexpr std::uint8_t FallbackMembershipBactOpcode4fModeMask(
    const std::uint16_t actionId
) {
    if (actionId >= kActionCount) return 0;
    constexpr std::size_t headerSize = 32;
    constexpr std::size_t actorCellsBytes = kActorProfileCount * kActionCount * kMembershipCellSize;
    return generated::kMembershipMetadataBytes[
        headerSize + actorCellsBytes + static_cast<std::size_t>(actionId) * kMembershipCellSize + 8
    ];
}

template <std::uint16_t ActionId>
[[nodiscard]] consteval bool HasAnyMinedFreeCameraTriggerSource() {
    static_assert(ActionId < kActionCount);
    return generated::kHasAnyMinedFreeCameraTriggerSource[ActionId] != 0;
}

template <std::uint16_t ActionId>
[[nodiscard]] consteval bool IsFreeCameraMapperAllowed() {
    static_assert(ActionId < kActionCount);
    return generated::kFreeCameraMapperAllowed[ActionId] != 0;
}






template <std::uint16_t ActionId>
[[nodiscard]] consteval auto BuildActorMembershipColumn() {
    static_assert(ActionId < kActionCount);
    std::array<std::uint64_t, kActorProfileCount> result{};
    for (std::size_t profile = 0; profile < result.size(); ++profile) {
        result[profile] = ActorMembershipPacked(static_cast<std::uint32_t>(profile), ActionId);
    }
    return result;
}

[[nodiscard]] consteval auto BuildPlayerProfiles() {
    std::array<PlayerProfileMapEntry, kPlayerProfileCount> result{};
    constexpr std::size_t offset0 = 32
        + kActorProfileCount * kActionCount * kMembershipCellSize
        + kActionCount * kMembershipCellSize;
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t offset = offset0 + index * 8;
        result[index] = {
            ReadU16(generated::kMembershipMetadataBytes, offset),
            ReadU16(generated::kMembershipMetadataBytes, offset + 2),
            ReadU32(generated::kMembershipMetadataBytes, offset + 4),
        };
    }
    return result;
}

[[nodiscard]] consteval auto BuildMonsterProfiles() {
    std::array<ActorProfileMapEntry, kMonsterProfileCount> result{};
    constexpr std::size_t offset0 = 32
        + kActorProfileCount * kActionCount * kMembershipCellSize
        + kActionCount * kMembershipCellSize
        + kPlayerProfileCount * 8;
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t offset = offset0 + index * 8;
        result[index] = {
            ReadU16(generated::kMembershipMetadataBytes, offset),
            ReadU32(generated::kMembershipMetadataBytes, offset + 4),
        };
    }
    return result;
}

[[nodiscard]] consteval auto BuildSpecialProfiles() {
    std::array<ActorProfileMapEntry, kSpecialProfileCount> result{};
    constexpr std::size_t offset0 = 32
        + kActorProfileCount * kActionCount * kMembershipCellSize
        + kActionCount * kMembershipCellSize
        + kPlayerProfileCount * 8
        + kMonsterProfileCount * 8;
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t offset = offset0 + index * 8;
        result[index] = {
            ReadU16(generated::kMembershipMetadataBytes, offset),
            ReadU32(generated::kMembershipMetadataBytes, offset + 4),
        };
    }
    return result;
}

[[nodiscard]] consteval auto BuildBodyItemModels() {
    std::array<ItemModelMapEntry, kBodyItemModelCount> result{};
    constexpr std::size_t offset0 = 32
        + kActorProfileCount * kActionCount * kMembershipCellSize
        + kActionCount * kMembershipCellSize
        + kPlayerProfileCount * 8
        + kMonsterProfileCount * 8
        + kSpecialProfileCount * 8;
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t offset = offset0 + index * 4;
        result[index] = {
            ReadU16(generated::kMembershipMetadataBytes, offset),
            generated::kMembershipMetadataBytes[offset + 2],
        };
    }
    return result;
}

[[nodiscard]] consteval auto BuildWeaponItemModels() {
    std::array<ItemModelMapEntry, kWeaponItemModelCount> result{};
    constexpr std::size_t offset0 = 32
        + kActorProfileCount * kActionCount * kMembershipCellSize
        + kActionCount * kMembershipCellSize
        + kPlayerProfileCount * 8
        + kMonsterProfileCount * 8
        + kSpecialProfileCount * 8
        + kBodyItemModelCount * 4;
    for (std::size_t index = 0; index < result.size(); ++index) {
        const std::size_t offset = offset0 + index * 4;
        result[index] = {
            ReadU16(generated::kMembershipMetadataBytes, offset),
            generated::kMembershipMetadataBytes[offset + 2],
        };
    }
    return result;
}

inline constexpr auto kPlayerProfiles = BuildPlayerProfiles();
inline constexpr auto kMonsterProfiles = BuildMonsterProfiles();
inline constexpr auto kSpecialProfiles = BuildSpecialProfiles();
inline constexpr auto kBodyItemModels = BuildBodyItemModels();
inline constexpr auto kWeaponItemModels = BuildWeaponItemModels();

} // namespace metadata

inline constexpr std::uint32_t kInvalidMembershipProfile = metadata::kInvalidProfileIndex;
inline constexpr std::uint16_t kNoEquipmentItemId = UINT16_C(0xffff);
inline constexpr std::uint16_t kInvalidPlayerModelCode = UINT16_C(0xffff);

struct MembershipCell {
    std::uint32_t selectorProjection{};
    std::uint16_t count{};
    std::uint16_t trackingCameraOneRngCount{};
    std::uint8_t bactOpcode4fModeMask{};

    [[nodiscard]] constexpr bool Present() const noexcept {
        return count != 0;
    }
};

enum class TargetSide : std::uint8_t {
    none_or_context = 0,
    opponent = 1,
    ally = 2,
};

enum class TargetScope : std::uint8_t {
    none_or_context = 0,
    self = 1,
    single = 2,
    all_on_side = 3,
    group = 4,
    single_formation = 5,
    force_special = 6,
    field_context = 7,
    actor_specific = 8,
};

[[nodiscard]] constexpr MembershipCell DecodeMembershipCell(
    const std::uint64_t packed,
    const std::uint8_t bactOpcode4fModeMask = 0
) noexcept {
    return {
        static_cast<std::uint32_t>(packed),
        static_cast<std::uint16_t>((packed >> 32) & UINT64_C(0xffff)),
        static_cast<std::uint16_t>((packed >> 48) & UINT64_C(0xffff)),
        bactOpcode4fModeMask,
    };
}

// Compile-time action binding. DQ9 action ID and BattleEmulator common ID are
// both template arguments, so no runtime common-ID -> DQ9-ID mapping table is
// needed. The full ROM table is read only during constant evaluation; each
// instantiated action retains only its own actor-membership column plus fixed
// action/fallback values.
template <std::uint16_t Dq9ActionId, int BattleEmulatorCommonId = -1>
struct FreeCamera {
    static_assert(Dq9ActionId < metadata::kActionCount);
    static_assert(BattleEmulatorCommonId >= -1);

    static inline constexpr std::uint16_t dq9ActionId = Dq9ActionId;
    static inline constexpr int commonActionId = BattleEmulatorCommonId;
    static inline constexpr TargetSide targetSide =
        static_cast<TargetSide>(generated::kTargetSideCode[Dq9ActionId]);
    static inline constexpr TargetScope targetScope =
        static_cast<TargetScope>(generated::kTargetScopeCode[Dq9ActionId]);
    static inline constexpr bool actionHasBact = metadata::HasBact(Dq9ActionId);
    static inline constexpr std::uint32_t actionSelectorProjection =
        metadata::SelectorProjection(Dq9ActionId);
    static inline constexpr std::uint16_t fallbackLookupActionId =
        metadata::FallbackLookupActionId(Dq9ActionId);
    static inline constexpr std::uint8_t attackFormationMode =
        metadata::AttackFormationMode(Dq9ActionId);
    static inline constexpr std::uint8_t presentationType =
        metadata::PresentationType(Dq9ActionId);
    static inline constexpr std::uint64_t fallbackMembershipPacked =
        fallbackLookupActionId == metadata::kInvalidActionId
            ? UINT64_C(0)
            : metadata::FallbackMembershipPacked(fallbackLookupActionId);
    static inline constexpr auto actorMembershipPacked =
        metadata::BuildActorMembershipColumn<Dq9ActionId>();

    [[nodiscard]] static constexpr MembershipCell ActorMembership(
        const std::uint32_t profileIndex
    ) noexcept {
        return profileIndex < actorMembershipPacked.size()
            ? DecodeMembershipCell(
                actorMembershipPacked[profileIndex],
                metadata::ActorMembershipBactOpcode4fModeMask(profileIndex, Dq9ActionId)
            )
            : MembershipCell{};
    }

    [[nodiscard]] static constexpr MembershipCell FallbackMembership() noexcept {
        return DecodeMembershipCell(
            fallbackMembershipPacked,
            fallbackLookupActionId == metadata::kInvalidActionId
                ? 0
                : metadata::FallbackMembershipBactOpcode4fModeMask(fallbackLookupActionId)
        );
    }
};

[[nodiscard]] constexpr std::uint32_t ResolvePlayerProfile(
    const std::uint16_t firstModelCode,
    const std::uint16_t secondModelCode
) noexcept {
    const std::uint32_t wanted =
        (static_cast<std::uint32_t>(firstModelCode) << 16) | secondModelCode;
    std::size_t first = 0;
    std::size_t last = metadata::kPlayerProfiles.size();
    while (first < last) {
        const std::size_t middle = first + (last - first) / 2;
        const auto& entry = metadata::kPlayerProfiles[middle];
        const std::uint32_t candidate =
            (static_cast<std::uint32_t>(entry.firstModelCode) << 16) | entry.secondModelCode;
        if (candidate < wanted) first = middle + 1;
        else last = middle;
    }
    if (first >= metadata::kPlayerProfiles.size()) return kInvalidMembershipProfile;
    const auto& entry = metadata::kPlayerProfiles[first];
    return entry.firstModelCode == firstModelCode && entry.secondModelCode == secondModelCode
        ? entry.profileIndex
        : kInvalidMembershipProfile;
}

template <std::size_t N>
[[nodiscard]] constexpr std::uint16_t ResolveItemModelCode(
    const std::array<metadata::ItemModelMapEntry, N>& entries,
    const std::uint16_t itemId
) noexcept {
    std::size_t first = 0;
    std::size_t last = N;
    while (first < last) {
        const std::size_t middle = first + (last - first) / 2;
        if (entries[middle].itemId < itemId) first = middle + 1;
        else last = middle;
    }
    return first < N && entries[first].itemId == itemId
        ? entries[first].modelCode
        : kInvalidPlayerModelCode;
}

[[nodiscard]] constexpr std::uint16_t ResolveBodyModelCode(const std::uint16_t itemId) noexcept {
    return ResolveItemModelCode(metadata::kBodyItemModels, itemId);
}

[[nodiscard]] constexpr std::uint16_t ResolveWeaponModelCode(const std::uint16_t itemId) noexcept {
    return ResolveItemModelCode(metadata::kWeaponItemModels, itemId);
}

[[nodiscard]] constexpr std::uint32_t ResolvePlayerProfileFromEquipment(
    const std::uint16_t bodyItemId,
    const std::uint16_t primaryWeaponItemId
) noexcept {
    const std::uint16_t firstModelCode = ResolveBodyModelCode(bodyItemId);
    if (firstModelCode == kInvalidPlayerModelCode) return kInvalidMembershipProfile;
    const std::uint16_t secondModelCode = primaryWeaponItemId == kNoEquipmentItemId
        ? UINT16_C(0)
        : ResolveWeaponModelCode(primaryWeaponItemId);
    if (secondModelCode == kInvalidPlayerModelCode) return kInvalidMembershipProfile;
    return ResolvePlayerProfile(firstModelCode, secondModelCode);
}

template <std::size_t N>
[[nodiscard]] constexpr std::uint32_t ResolveActorProfile(
    const std::array<metadata::ActorProfileMapEntry, N>& entries,
    const std::uint16_t actorKey
) noexcept {
    std::size_t first = 0;
    std::size_t last = N;
    while (first < last) {
        const std::size_t middle = first + (last - first) / 2;
        if (entries[middle].actorKey < actorKey) first = middle + 1;
        else last = middle;
    }
    return first < N && entries[first].actorKey == actorKey
        ? entries[first].profileIndex
        : kInvalidMembershipProfile;
}

[[nodiscard]] constexpr std::uint32_t ResolveMonsterProfile(const std::uint16_t monsterId) noexcept {
    return ResolveActorProfile(metadata::kMonsterProfiles, monsterId);
}

[[nodiscard]] constexpr std::uint32_t ResolveSpecialActorProfile(const std::uint16_t resourceId) noexcept {
    return ResolveActorProfile(metadata::kSpecialProfiles, resourceId);
}

enum class TriggerSource : std::uint8_t {
    none,
    actor_membership,
    action_bact,
    fallback_membership,
    reset_only,
};

struct TrackingCameraDecision {
    TriggerSource source{TriggerSource::none};
    std::uint16_t rngCount{};
    std::uint8_t bactOpcode4fModeMask{};
};

struct TriggerDecision {
    TriggerSource source{TriggerSource::none};
    bool callFreeCamera{};
    bool param5{};
    bool resetOnly{};
};

[[nodiscard]] constexpr bool ComputeSelectorSuppression(
    const std::uint32_t projection
) noexcept {
    const bool has0c = (projection & 1) != 0;
    if (has0c && (projection & 2) != 0) return false;
    if (has0c && static_cast<std::uint16_t>(projection >> 16) != 10) return true;
    return (projection & (4 | 8)) != 0;
}

struct ActionState {
    std::uint16_t dq9ActionId{};
    std::uint16_t actorId{kInvalidBattleActor};
    std::uint16_t targetId{kInvalidBattleActor};

    [[nodiscard]] constexpr bool operator==(const ActionState&) const = default;
};

struct ActionRuntimeInput {
    std::uint16_t actorId{kInvalidBattleActor};
    std::uint16_t targetId{kInvalidBattleActor};
    std::uint16_t turnActionIndex{};
    // ROM path: current action record (0216268C) -> target ID -> 0200FCC4(actor)
    // -> actor+0x13C presentation pointer -> FUN_0204A20C/0204A214 -> presentation+0x1E.
    // PresentationActorState::auxiliaryNode mirrors that +0x1E byte. This is not
    // a party/enemy index or the presentationActors[] array index.
    std::uint8_t targetAuxiliaryNode{0xff};
    bool actorAndTargetHaveGeometry{};
    std::int32_t actorTargetDistance{};
    std::int32_t actorRadius{};
    std::int32_t targetRadius{};
};

struct RuntimeState {
    bool battleActive{};
    bool currentTurnValid{};
    bool hasPreviousAction{};
    std::uint8_t retryCounter{};
    int previousCommonActionId{};
    int previousActionIndex{-1};
    // ROM controller+0x57C8 indexes the 0x28-byte presentation action-record
    // array, which includes synthetic records such as 944. Keep that index
    // separate from previousActionIndex, which validates the real
    // BattleEmulator action array used by the route planner.
    int presentationActionRecordIndex{-1};
    int currentTurnActionCount{};
    ActionState previousAction{};
    // Exact semantic name is intentionally not guessed. This remains the raw
    // actor ID returned by overlay_d_00:02161720 for the current target record.
    std::uint16_t targetRecord02161720ActorId{kInvalidBattleActor};

    std::array<detail::PresentationActorState, detail::kMaxPresentationActors> presentationActors{};
    std::array<std::uint32_t, detail::kMaxPresentationActors> presentationMembershipProfiles{};
    struct NearestNodeCache {
        std::int32_t worldX{};
        std::int32_t worldZ{};
        std::uint8_t node{};
        detail::PresentationNodeSearchMode mode{detail::PresentationNodeSearchMode::optimized};
        bool valid{};

        [[nodiscard]] constexpr bool operator==(const NearestNodeCache&) const = default;
    };
    std::array<NearestNodeCache, detail::kMaxPresentationActors> nearestNodeCache{};
    std::uint8_t presentationActorCount{};
    std::array<std::uint16_t, detail::kMaxPresentationActions> turnActionActors{};
    // overlay_d_25:021E1958 leaves roster row+4 uninitialized. 021E08BC later
    // consumes only its zero/nonzero state. Keep that compiler-stack artifact
    // explicit instead of inventing an actor/action semantic for it.
    std::array<bool, detail::kMaxPresentationActors> rosterField4Nonzero{};
    // Knowledge is per physical row. A live-confirmed four-row encounter must
    // not invent residue for rows 4..11 in a larger encounter.
    std::array<bool, detail::kMaxPresentationActors> rosterField4Known{};
    std::array<bool, detail::kMaxPresentationActors> rosterField4Assumed{};
    bool rosterField4CompatibilityValid{};
    // The battle-entry renderer runs before the first 021E08BC setup and
    // leaves a distinct compiler-stack footprint for that first setup only.
    // Keep this as a lifecycle event; do not leak it across normal turn
    // boundaries as if row+4 were persistent battle state.
    bool battleEntryRendererResiduePending{};
    detail::PresentationOccupancyMap presentationOccupancy{};
    bool presentationGoalSetupActive{};
    detail::PresentationTurnRoutes currentRoutes{};
    int plannedActionIndex{-1};

    [[nodiscard]] constexpr bool operator==(const RuntimeState&) const = default;
};

inline thread_local RuntimeState gRuntimeState{};
inline thread_local RuntimeState* gRuntimeStateOverride = nullptr;

[[nodiscard]] inline RuntimeState& ThreadContext() noexcept {
    return gRuntimeStateOverride != nullptr ? *gRuntimeStateOverride : gRuntimeState;
}

inline void BindThreadContext(RuntimeState* state) noexcept {
    gRuntimeStateOverride = state;
}

inline void UnbindThreadContext() noexcept {
    gRuntimeStateOverride = nullptr;
}

inline void InvalidateCurrentRoutes(RuntimeState& state) noexcept {
    state.currentRoutes = {};
    state.plannedActionIndex = -1;
}

inline void ResetBattle() noexcept {
    auto& state = ThreadContext();
    state = {};
    state.battleActive = true;
    state.turnActionActors.fill(detail::kInvalidPresentationActor);
    state.presentationMembershipProfiles.fill(kInvalidMembershipProfile);
    state.rosterField4Nonzero.fill(false);
    state.rosterField4Known.fill(false);
    state.rosterField4Assumed.fill(false);
    state.battleEntryRendererResiduePending = true;
}

[[nodiscard]] inline bool BeginTurn(const std::span<const BattleActorRef> actionOrder) noexcept {
    auto& state = ThreadContext();
    if (actionOrder.size() > detail::kMaxPresentationActions) {
        state.currentTurnActionCount = 0;
        state.currentTurnValid = false;
        return false;
    }
    state.battleActive = true;
    state.previousActionIndex = -1;
    state.presentationActionRecordIndex = -1;
    state.currentTurnActionCount = static_cast<int>(actionOrder.size());
    state.currentTurnValid = true;
    state.turnActionActors.fill(detail::kInvalidPresentationActor);
    state.targetRecord02161720ActorId = kInvalidBattleActor;
    state.rosterField4CompatibilityValid = false;
    state.rosterField4Known.fill(false);
    // The 021E08BC turn-setup stack frame recreates the measured physical-row
    // scratch prefix before the first presentation setup of every turn. Fresh
    // multi-turn ROM capture repeats [nonzero, nonzero, zero, zero] at a later
    // turn's action-0 build, so arm the existing turn-setup residue injection
    // each turn rather than leaving the just-cleared compatibility unknown.
    state.battleEntryRendererResiduePending = true;
    state.presentationGoalSetupActive = false;
    InvalidateCurrentRoutes(state);
    for (std::size_t index = 0; index < actionOrder.size(); ++index) {
        state.turnActionActors[index] = Dq9ActorId(actionOrder[index]);
    }
    return true;
}

inline void InvalidateRosterField4Compatibility() noexcept {
    auto& state = ThreadContext();
    state.rosterField4CompatibilityValid = false;
    state.rosterField4Known.fill(false);
    state.rosterField4Assumed.fill(false);
}

[[nodiscard]] inline bool SetRosterField4Compatibility(
    const std::span<const bool> nonzero
) noexcept {
    auto& state = ThreadContext();
    if (nonzero.size() != state.presentationActorCount) return false;
    state.rosterField4Nonzero.fill(false);
    state.rosterField4Known.fill(false);
    state.rosterField4Assumed.fill(false);
    for (std::size_t index = 0; index < nonzero.size(); ++index) {
        state.rosterField4Nonzero[index] = nonzero[index];
        state.rosterField4Known[index] = true;
    }
    state.rosterField4CompatibilityValid = true;
    return true;
}

[[nodiscard]] inline bool SetRosterField4CompatibilityPrefix(
    const std::span<const bool> nonzero
) noexcept {
    auto& state = ThreadContext();
    if (nonzero.empty() || state.presentationActorCount == 0) return false;
    state.rosterField4Nonzero.fill(false);
    state.rosterField4Known.fill(false);
    const std::size_t count = nonzero.size() < state.presentationActorCount
        ? nonzero.size()
        : state.presentationActorCount;
    state.rosterField4Assumed.fill(false);
    for (std::size_t index = 0; index < count; ++index) {
        state.rosterField4Nonzero[index] = nonzero[index];
        state.rosterField4Known[index] = true;
    }
    state.rosterField4CompatibilityValid = true;
    return true;
}

[[nodiscard]] inline bool HasRosterField4Compatibility() noexcept {
    return ThreadContext().rosterField4CompatibilityValid;
}

[[nodiscard]] inline bool RosterField4IsKnown(const std::size_t index) noexcept {
    const auto& state = ThreadContext();
    return index < state.presentationActorCount && state.rosterField4Known[index];
}

[[nodiscard]] inline bool RosterField4IsZero(const std::size_t index) noexcept {
    const auto& state = ThreadContext();
    return index < state.presentationActorCount
        && state.rosterField4Known[index]
        && !state.rosterField4Nonzero[index];
}

[[nodiscard]] inline bool SetRosterField4SlotNonzero(
    const std::size_t index,
    const bool nonzero
) noexcept {
    auto& state = ThreadContext();
    if (index >= state.presentationActorCount) return false;
    state.rosterField4Nonzero[index] = nonzero;
    state.rosterField4Known[index] = true;
    state.rosterField4Assumed[index] = false;
    state.rosterField4CompatibilityValid = true;
    return true;
}

// Stack compatibility for the battle HUD page-counter renderer:
//   020515EC -> 02051880 -> 02050678 -> 02050BD0 -> 0204F284/0204F2F8.
// The stale 021E1958 row+4 words are an ABI side effect of that renderer, not
// a presentation-type property.  The mask itself is ROM-mined from the ARM9
// call immediates plus font_lv5.gp2 metrics by build_freecam_renderer_metadata.mjs.
[[nodiscard]] inline bool ApplyBattleHudRendererResidueCompatibility() noexcept {
    std::array<bool, 4> prefix{};
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        prefix[index] =
            ((generated::kBattleHudRendererResiduePrefixMask >> index) & UINT8_C(1)) != 0;
    }
    return SetRosterField4CompatibilityPrefix(prefix);
}

// Stack compatibility present at the first 021E1958 roster build of a turn.
// Fresh multi-turn ROM captures show the physical prefix 1100. This is not an
// actor/monster/action mask: these are physical stack-overlap rows, and only
// the zero/nonzero state consumed by 021E08BC is represented here.
[[nodiscard]] inline bool ApplyBattleEntryRendererResidueCompatibility() noexcept {
    // Fresh multi-turn ROM captures show the physical row+4 scratch prefix
    // is recreated as 1100 at the first 021E1958 build of each turn. This is
    // the turn-entry stack footprint, distinct from the later HUD/text
    // renderer footprint [ptr, ptr, 8, 15] (1111).
    constexpr std::array<bool, 4> prefix{true, true, false, false};
    return SetRosterField4CompatibilityPrefix(prefix);
}

// The physical E08BC row+4 words live at
//   027E3340, 027E334C, 027E3358, 027E3364
// in the measured battle stack. The generic HUD/text renderer enters
// FUN_0204F2F8 with SP=027E3358; its frame overlaps those exact four words and
// leaves [02392920,02392920,8,15], i.e. 1111. Model the compiler-stack
// collision by the measured producer SP instead of attaching that footprint
// to a DQ9 action or presentation type.
inline constexpr std::uint32_t kBattleHudRendererProducerSp = UINT32_C(0x027e3358);

[[nodiscard]] inline bool ApplyMeasuredRosterField4StackProducer(
    const std::uint32_t producerSp
) noexcept {
    switch (producerSp) {
        case kBattleHudRendererProducerSp:
            return ApplyBattleHudRendererResidueCompatibility();
        default:
            return false;
    }
}

[[nodiscard]] inline bool ApplyKnownRosterField4PostActionCompatibility(
    const std::uint8_t presentationType
) noexcept {
    auto& state = ThreadContext();
    std::array<bool, detail::kMaxPresentationActors> pattern{};
    switch (presentationType) {
        case 1:
            // Live seed-8 evidence after both Bagima and Merami. These are
            // physical work-row slots, not actor identities.
            for (const std::size_t index : {0u, 1u, 2u, 5u, 6u, 7u, 8u, 9u}) {
                if (index < pattern.size()) pattern[index] = true;
            }
            break;
        case 17:
            // Live seed-8 evidence after Zaki.
            for (const std::size_t index : {0u, 1u, 4u, 5u, 6u, 7u, 8u, 9u}) {
                if (index < pattern.size()) pattern[index] = true;
            }
            break;
        case 22: {
            // Fresh live-ROM seed 0x2D7A91 evidence after DQ9 0x009B
            // (presentation type 22): the next 021E1958 roster build sees the
            // first four physical work-row +4 words all nonzero. This is a
            // measured stack-residue prefix, not an actor mask; rows beyond
            // the observed four deliberately remain unknown.
            constexpr std::array<bool, 4> prefix{true, true, true, true};
            return SetRosterField4CompatibilityPrefix(prefix);
        }
        case generated::kTensionGainPresentationType: {
            // This presentation path is one known trigger of the independent
            // FUN_020515EC battle-HUD renderer lifecycle.
            return ApplyBattleHudRendererResidueCompatibility();
        }
        default:
            // An unmodelled producer is not a write. 021E1958 reuses stale
            // stack words, so failing to recognize the just-finished
            // presentation path must not erase the compatibility state that
            // the previous setup/producer left behind. Known producers above
            // replace the state; 021E2904 mutates individual slots during a
            // setup. Preserve the existing scratch image otherwise.
            return state.rosterField4CompatibilityValid;
    }
    return SetRosterField4Compatibility(
        std::span<const bool>(pattern.data(), state.presentationActorCount)
    );
}

[[nodiscard]] inline bool ApplyKnownRosterField4PostActionCompatibility(
    const std::uint16_t dq9ActionId,
    const std::uint8_t presentationType
) noexcept {
    if (dq9ActionId == UINT16_C(1)) {
        // Natural naitoritti captures prove ordinary attacks do not replace
        // the stale row+4 image in this path. In turn 2 it remains TTTT across
        // all three enemy attacks even though DQ9 1 shares presentation type 1
        // with DQ9 71, whose observed post-action image is TTTF.
        return ThreadContext().rosterField4CompatibilityValid;
    }
    if (dq9ActionId == UINT16_C(24)) {
        // Natural naitoritti capture proves Zaki does not replace the stale
        // row+4 image in this path: the next 021E1958 build remains TTTT.
        // Preserve the existing scratch state instead of applying the older
        // presentation-type-17 TTFF approximation globally to DQ9 24.
        return ThreadContext().rosterField4CompatibilityValid;
    }
    if (dq9ActionId == UINT16_C(55) || dq9ActionId == UINT16_C(137)) {
        // Live ROM evidence now covers both measured presentation-type-31
        // actions used here. After DQ9 137 (seed 0x3EBB94) and DQ9 55
        // (seed 0x31A7C5), the next 021E1958 roster build sees all four
        // physical row +4 words nonzero. Keep this scoped to the measured
        // action IDs rather than promoting every type-31 action by inference.
        return ApplyBattleHudRendererResidueCompatibility();
    }
    return ApplyKnownRosterField4PostActionCompatibility(presentationType);
}

[[nodiscard]] inline bool SetPresentationActor(
    const std::size_t index,
    const detail::PresentationActorState actor
) noexcept {
    auto& state = ThreadContext();
    if (index >= state.presentationActors.size()
        || actor.actorId == detail::kInvalidPresentationActor) return false;
    const auto& previous = state.presentationActors[index];
    if (previous.actorId != actor.actorId) {
        state.presentationMembershipProfiles[index] = kInvalidMembershipProfile;
    }
    if (previous.actorId != actor.actorId
        || previous.worldX != actor.worldX
        || previous.worldZ != actor.worldZ
        || previous.battleWorldKnown != actor.battleWorldKnown
        || previous.battleWorldX != actor.battleWorldX
        || previous.battleWorldZ != actor.battleWorldZ) {
        state.nearestNodeCache[index] = {};
    }
    const bool routeInputChanged = previous.actorId != actor.actorId
        || previous.startNode != actor.startNode
        || previous.goalNode != actor.goalNode;
    state.presentationActors[index] = actor;
    state.presentationGoalSetupActive = false;
    if (state.presentationActorCount <= index) {
        state.presentationActorCount = static_cast<std::uint8_t>(index + 1);
    }
    if (routeInputChanged) InvalidateCurrentRoutes(state);
    return true;
}

[[nodiscard]] inline std::size_t FindPresentationActorIndex(const std::uint16_t actorId) noexcept {
    const auto& state = ThreadContext();
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        if (state.presentationActors[index].actorId == actorId) return index;
    }
    return state.presentationActors.size();
}

[[nodiscard]] inline std::uint32_t PresentationMembershipProfileForActor(
    const std::uint16_t actorId
) noexcept {
    const auto& state = ThreadContext();
    const std::size_t index = FindPresentationActorIndex(actorId);
    return index < state.presentationActorCount
        ? state.presentationMembershipProfiles[index]
        : kInvalidMembershipProfile;
}

[[nodiscard]] inline TrackingCameraDecision TrackingCameraFor(
    const std::uint16_t dq9ActionId,
    const std::uint16_t actorId
) noexcept {
    if (dq9ActionId >= metadata::kActionCount) return {};

    const std::uint32_t profile = PresentationMembershipProfileForActor(actorId);
    const MembershipCell actorMembership = DecodeMembershipCell(
        metadata::ActorMembershipPacked(profile, dq9ActionId),
        metadata::ActorMembershipBactOpcode4fModeMask(profile, dq9ActionId)
    );
    if (actorMembership.Present()) {
        return {
            TriggerSource::actor_membership,
            actorMembership.trackingCameraOneRngCount,
            actorMembership.bactOpcode4fModeMask,
        };
    }

    if (metadata::HasBact(dq9ActionId)) {
        return {
            TriggerSource::action_bact,
            metadata::TrackingCameraOneRngCount(dq9ActionId),
            metadata::BactOpcode4fModeMask(dq9ActionId),
        };
    }

    const std::uint16_t fallbackActionId = metadata::FallbackLookupActionId(dq9ActionId);
    if (fallbackActionId != metadata::kInvalidActionId) {
        const MembershipCell fallbackMembership = DecodeMembershipCell(
            metadata::FallbackMembershipPacked(fallbackActionId),
            metadata::FallbackMembershipBactOpcode4fModeMask(fallbackActionId)
        );
        if (fallbackMembership.Present()) {
            return {
                TriggerSource::fallback_membership,
                fallbackMembership.trackingCameraOneRngCount,
                fallbackMembership.bactOpcode4fModeMask,
            };
        }
    }
    return {};
}

[[nodiscard]] inline bool SetPlayerMembershipProfileFromEquipment(
    const std::size_t actorIndex,
    const std::uint16_t bodyItemId,
    const std::uint16_t primaryWeaponItemId
) noexcept {
    auto& state = ThreadContext();
    if (actorIndex >= state.presentationActorCount) return false;
    const std::uint32_t profile = ResolvePlayerProfileFromEquipment(bodyItemId, primaryWeaponItemId);
    if (profile == kInvalidMembershipProfile) return false;
    state.presentationMembershipProfiles[actorIndex] = profile;
    return true;
}

[[nodiscard]] inline bool SetMonsterMembershipProfile(
    const std::size_t actorIndex,
    const std::uint16_t monsterId
) noexcept {
    auto& state = ThreadContext();
    if (actorIndex >= state.presentationActorCount) return false;
    const std::uint32_t profile = ResolveMonsterProfile(monsterId);
    if (profile == kInvalidMembershipProfile) return false;
    state.presentationMembershipProfiles[actorIndex] = profile;
    return true;
}

[[nodiscard]] inline bool SetMonsterPresentationMetadata(
    const std::size_t actorIndex,
    const std::uint16_t monsterId
) noexcept {
    auto& state = ThreadContext();
    if (actorIndex >= state.presentationActorCount) return false;
    constexpr std::uint8_t invalidDepth = UINT8_C(0xff);
    const std::uint8_t depth = metadata::MonsterOccupancyExpansionDepth(monsterId);
    if (depth == invalidDepth) return false;
    const std::uint32_t radius = metadata::MonsterBattleRadius(monsterId);
    if (radius == 0 || radius > static_cast<std::uint32_t>(INT32_MAX)) return false;
    auto& actor = state.presentationActors[actorIndex];
    actor.battleRadius = static_cast<std::int32_t>(radius);
    if (actor.occupancyExpansionDepth != depth) {
        actor.occupancyExpansionDepth = depth;
        state.presentationGoalSetupActive = false;
        InvalidateCurrentRoutes(state);
    }
    return true;
}

[[nodiscard]] inline bool SetSpecialActorMembershipProfile(
    const std::size_t actorIndex,
    const std::uint16_t resourceId
) noexcept {
    auto& state = ThreadContext();
    if (actorIndex >= state.presentationActorCount) return false;
    const std::uint32_t profile = ResolveSpecialActorProfile(resourceId);
    if (profile == kInvalidMembershipProfile) return false;
    state.presentationMembershipProfiles[actorIndex] = profile;
    return true;
}

[[nodiscard]] inline bool ResetPresentationGoalsToStart() noexcept {
    auto& state = ThreadContext();
    if (state.presentationActorCount > state.presentationActors.size()) return false;
    bool changed = false;
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        auto& actor = state.presentationActors[index];
        changed = changed || actor.goalNode != actor.startNode;
        actor.goalNode = actor.startNode;
        actor.targetNode = detail::kInvalidPresentationNode;
        actor.conflictInvalidated = false;
    }
    state.presentationGoalSetupActive = false;
    if (changed) InvalidateCurrentRoutes(state);
    return true;
}

[[nodiscard]] inline bool RefreshPresentationStartNode(
    const std::size_t index,
    const detail::PresentationNodeSearchMode mode = detail::PresentationNodeSearchMode::optimized
) noexcept {
    auto& state = ThreadContext();
    if (index >= state.presentationActorCount) return false;
    auto& actor = state.presentationActors[index];
    if (actor.startNode != actor.auxiliaryNode) return true;
    const std::int32_t battleWorldX = detail::BattleWorldX(actor);
    const std::int32_t battleWorldZ = detail::BattleWorldZ(actor);
    auto& cache = state.nearestNodeCache[index];
    if (!cache.valid
        || cache.worldX != battleWorldX
        || cache.worldZ != battleWorldZ
        || cache.mode != mode) {
        cache.worldX = battleWorldX;
        cache.worldZ = battleWorldZ;
        cache.node = mode == detail::PresentationNodeSearchMode::optimized
            ? detail::NearestPresentationNodeFast(battleWorldX, battleWorldZ)
            : detail::NearestPresentationNodeSimple(battleWorldX, battleWorldZ);
        cache.mode = mode;
        cache.valid = true;
    }
    if (actor.startNode != cache.node) {
        actor.startNode = cache.node;
        state.presentationGoalSetupActive = false;
        InvalidateCurrentRoutes(state);
    }
    return true;
}

[[nodiscard]] inline bool BeginPresentationGoalSetup(
    const detail::PresentationNodeSearchMode mode = detail::PresentationNodeSearchMode::optimized
) noexcept {
    auto& state = ThreadContext();
    if (!ResetPresentationGoalsToStart()) return false;
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        if (!RefreshPresentationStartNode(index, mode)) return false;
    }
    state.presentationOccupancy = detail::BuildPresentationOccupancy(
        std::span<const detail::PresentationActorState>(
            state.presentationActors.data(),
            state.presentationActorCount
        )
    );
    state.presentationGoalSetupActive = true;
    return true;
}

[[nodiscard]] inline std::uint16_t ResolveActorPresentationTarget(
    const std::size_t index,
    const std::uint16_t primaryTargetId
) noexcept {
    const auto& state = ThreadContext();
    if (index >= state.presentationActorCount) return kInvalidBattleActor;
    return detail::ResolvePresentationTarget(state.presentationActors[index], primaryTargetId);
}

[[nodiscard]] inline bool IsActorPresentationMovementEligible(
    const std::size_t index,
    const std::uint16_t targetActorId
) noexcept {
    const auto& state = ThreadContext();
    return index < state.presentationActorCount
        && detail::IsPresentationMovementEligible(state.presentationActors[index], targetActorId);
}

[[nodiscard]] inline bool InvalidateCurrentActionPresentationProximity(
    const std::uint16_t actorId,
    const std::uint16_t targetId,
    const std::uint16_t dq9ActionId
) noexcept {
    auto& state = ThreadContext();
    if (!state.presentationGoalSetupActive) return false;
    // Exact 021E0B78..021E0B80 gate. 021E08BC performs this conflict pass
    // only for current DQ9 actions 9, 10, and 11, and only when 020499F0
    // reports flag 0x80 on the current actor. It runs before 021E2850, so an
    // actor rejected by normal movement eligibility can still write 0xFFs.
    if (dq9ActionId < 9 || dq9ActionId > 11) return true;
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    const std::size_t targetIndex = FindPresentationActorIndex(targetId);
    if (actorIndex >= state.presentationActorCount || targetIndex >= state.presentationActorCount) return false;
    const auto& actor = state.presentationActors[actorIndex];
    if ((actor.presentationFlags & detail::kPresentationFlag80) == 0) return true;

    detail::InvalidatePresentationBattleWorldSegmentConflicts(
        actor,
        state.presentationActors[targetIndex],
        state.presentationOccupancy,
        std::span<detail::PresentationActorState>(
            state.presentationActors.data(),
            state.presentationActorCount
        ),
        state.rosterField4CompatibilityValid
            ? std::span<bool>(state.rosterField4Nonzero.data(), state.presentationActorCount)
            : std::span<bool>{},
        state.rosterField4CompatibilityValid
            ? std::span<bool>(state.rosterField4Known.data(), state.presentationActorCount)
            : std::span<bool>{}
    );
    return true;
}

[[nodiscard]] inline bool AssignActorPresentationGoal(
    const std::uint16_t actorId,
    const std::uint16_t targetId,
    const std::span<const std::uint16_t> actionActorIds,
    const std::uint8_t attackFormationMode,
    const detail::PresentationNodeSearchMode mode = detail::PresentationNodeSearchMode::optimized
) noexcept {
    auto& state = ThreadContext();
    if (!state.presentationGoalSetupActive) return false;
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    const std::size_t targetIndex = FindPresentationActorIndex(targetId);
    if (actorIndex >= state.presentationActorCount || targetIndex >= state.presentationActorCount) return false;
    const detail::PresentationGoalDecision decision = detail::AssignPresentationGoal(
        std::span<detail::PresentationActorState>(
            state.presentationActors.data(),
            state.presentationActorCount
        ),
        actorIndex,
        targetIndex,
        state.presentationOccupancy,
        actionActorIds,
        attackFormationMode,
        mode,
        state.rosterField4CompatibilityValid
            ? std::span<bool>(state.rosterField4Nonzero.data(), state.presentationActorCount)
            : std::span<bool>{},
        state.rosterField4CompatibilityValid
            ? std::span<bool>(state.rosterField4Known.data(), state.presentationActorCount)
            : std::span<bool>{}
    );
    if (!decision.valid) return false;
    if (decision.goalChanged) InvalidateCurrentRoutes(state);
    return true;
}

[[nodiscard]] inline bool AssignActorFallbackPresentationGoal(
    const std::uint16_t actorId,
    const bool rosterField4Nonzero = false
) noexcept {
    auto& state = ThreadContext();
    if (!state.presentationGoalSetupActive) return false;
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;
    auto& actor = state.presentationActors[actorIndex];
    const detail::PresentationGoalDecision decision = detail::ChooseFallbackPresentationGoal(
        actor,
        state.presentationOccupancy,
        rosterField4Nonzero
    );
    if (!decision.valid) return false;
    actor.goalNode = decision.goalNode;
    if (decision.goalChanged) InvalidateCurrentRoutes(state);
    return true;
}

[[nodiscard]] inline bool RebuildPresentationOccupancy() noexcept {
    auto& state = ThreadContext();
    if (!state.presentationGoalSetupActive
        || state.presentationActorCount > state.presentationActors.size()) return false;
    detail::RebuildPresentationOccupancyMap(
        std::span<const detail::PresentationActorState>(
            state.presentationActors.data(),
            state.presentationActorCount
        ),
        state.presentationOccupancy
    );
    return true;
}

// Exact previous-action participant cleanup from overlay_d_25:021E0D74..
// 021E0F20. For participants belonging to actions earlier than the current
// presentation record, 021E08BC first tries to reuse presentation+0x1E as the
// goal when that node is compatible with the actor class, otherwise it runs
// the ordinary fallback-goal chooser. It then unconditionally clears +0x1E
// through 0204A1FC(actor, 0xFF), and refreshes +0x1F from the participant's
// resolved target goal. This is battle-engine state maintenance, not an
// action- or monster-specific camera rule.
[[nodiscard]] inline bool PreparePreviousActionPresentationParticipant(
    const std::uint16_t actorId,
    const std::uint16_t primaryTargetId,
    const bool rosterField4Nonzero = false
) noexcept {
    auto& state = ThreadContext();
    if (!state.presentationGoalSetupActive) return false;
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;

    auto& actor = state.presentationActors[actorIndex];
    const std::uint8_t auxiliary = actor.auxiliaryNode;
    const std::uint8_t actorClass = detail::PresentationClassForActor(actor.actorId);
    const bool canReuseAuxiliary = auxiliary < state.presentationOccupancy.size()
        && (state.presentationOccupancy[auxiliary] < UINT8_C(0xf2)
            || state.presentationOccupancy[auxiliary] == actorClass);
    if (canReuseAuxiliary) {
        actor.goalNode = auxiliary;
    } else {
        const detail::PresentationGoalDecision decision = detail::ChooseFallbackPresentationGoal(
            actor,
            state.presentationOccupancy,
            rosterField4Nonzero
        );
        if (!decision.valid) return false;
        actor.goalNode = decision.goalNode;
    }

    actor.auxiliaryNode = detail::kInvalidPresentationNode;

    const std::uint16_t resolvedTargetId = detail::ResolvePresentationTarget(actor, primaryTargetId);
    const std::size_t targetIndex = FindPresentationActorIndex(resolvedTargetId);
    if (targetIndex < state.presentationActorCount) {
        actor.targetNode = state.presentationActors[targetIndex].goalNode;
    }
    return true;
}

[[nodiscard]] inline bool PlanCurrentActionRoutes(const int actionIndex) noexcept {
    auto& state = ThreadContext();
    if (!state.currentTurnValid
        || actionIndex < 0
        || actionIndex >= state.currentTurnActionCount
        || state.presentationActorCount > state.presentationActors.size()) return false;
    if (state.currentRoutes.valid && state.plannedActionIndex == actionIndex) return true;
    std::array<detail::PresentationActorInput, detail::kMaxPresentationActors> routeActors{};
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        routeActors[index] = detail::PresentationRouteInput(state.presentationActors[index]);
    }
    state.currentRoutes = detail::PlanPresentationRoutes(
        std::span<const detail::PresentationActorInput>(routeActors.data(), state.presentationActorCount),
        std::span<const std::uint16_t>(
            state.turnActionActors.data(),
            static_cast<std::size_t>(state.currentTurnActionCount)
        ),
        static_cast<std::size_t>(actionIndex)
    );
    state.plannedActionIndex = state.currentRoutes.valid ? actionIndex : -1;
    return state.currentRoutes.valid;
}

inline void SetTargetRecord02161720ActorId(const std::uint16_t actorId) noexcept {
    ThreadContext().targetRecord02161720ActorId = actorId;
}

[[nodiscard]] inline const detail::PresentationActorRoute* FindCurrentRoute(
    const std::uint16_t actorId
) noexcept {
    return detail::FindPresentationRoute(ThreadContext().currentRoutes, actorId);
}

[[nodiscard]] inline bool CommitCurrentRouteEnd(const std::uint16_t actorId) noexcept {
    auto& state = ThreadContext();
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;
    const detail::PresentationActorRoute* route = FindCurrentRoute(actorId);
    if (route == nullptr || route->count == 0) return true;
    const std::uint8_t node = route->nodes[route->count - 1];
    if (node >= detail::kPresentationNodePositions.size()) return false;
    const auto position = detail::kPresentationNodePositions[node];
    if (!position.valid) return false;
    auto& actor = state.presentationActors[actorIndex];
    actor.startNode = node;
    actor.goalNode = node;
    actor.worldX = position.x;
    actor.worldZ = position.z;
    // Presentation/node world and battle actor physical world have separate
    // lifecycles in the ROM. A completed presentation route advances only the
    // presentation object here; it does not rewrite actor+0x44/+0x4c.
    state.nearestNodeCache[actorIndex] = {};
    InvalidateCurrentRoutes(state);
    return true;
}

// PlanPresentationRoutes returns coordinated routes for every presentation
// participant, not just the actor whose battle action is currently executing.
// The ROM likewise writes/moves non-acting participants during formation
// changes.  Commit the whole planned formation atomically; invalidating after
// the first actor would discard the remaining routes.
[[nodiscard]] inline bool CommitAllCurrentRouteEnds() noexcept {
    auto& state = ThreadContext();
    if (!state.currentRoutes.valid) return false;

    bool changed = false;
    for (std::size_t routeIndex = 0; routeIndex < state.currentRoutes.actorCount; ++routeIndex) {
        const auto& route = state.currentRoutes.actors[routeIndex];
        if (route.actorId == detail::kInvalidPresentationActor || route.count == 0) continue;
        const std::size_t actorIndex = FindPresentationActorIndex(route.actorId);
        if (actorIndex >= state.presentationActorCount) return false;
        const std::uint8_t node = route.nodes[route.count - 1];
        if (node >= detail::kPresentationNodePositions.size()) return false;
        const auto position = detail::kPresentationNodePositions[node];
        if (!position.valid) return false;

        auto& actor = state.presentationActors[actorIndex];
        actor.startNode = node;
        actor.goalNode = node;
        actor.worldX = position.x;
        actor.worldZ = position.z;
        actor.battleWorldKnown = true;
        actor.battleWorldX = position.x;
        actor.battleWorldZ = position.z;
        state.nearestNodeCache[actorIndex] = {};
        changed = true;
    }
    if (changed) InvalidateCurrentRoutes(state);
    return true;
}

// Exact turn-end global presentation recenter from overlay26:021D9434.
// Live ROM call stack proves this runs from the battle turn-end state machine
// (main:02161D9C, state +0xE24 == 7) rather than from an individual action.
//
// The ROM classifies each participant's current presentation start node on a
// 9x9 grid. If the whole formation is biased toward only one outer side of an
// axis, it applies one common shift to every participant:
//   columns: right-only -> -1, left-only -> +1
//   rows:    bottom-only -> -2, top-only  -> +2
// The shift is committed only if every resulting node remains in [0, 80].
// 0204A1B0 updates the presentation start node and 0204A9F4 updates only the
// presentation/node world. The battle-actor world and base battle-world are
// separate coordinate timelines and must not be changed here.
[[nodiscard]] inline bool ApplyTurnEndGlobalPresentationRecenter() noexcept {
    auto& state = ThreadContext();
    if (state.presentationActorCount > state.presentationActors.size()) return false;

    bool hasLeftOuter = false;
    bool hasRightOuter = false;
    bool hasTopOuter = false;
    bool hasBottomOuter = false;
    std::size_t participantCount = 0;

    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        const auto& actor = state.presentationActors[index];
        if (actor.actorId == detail::kInvalidPresentationActor
            || actor.startNode >= detail::kPresentationNodePositions.size()) {
            continue;
        }
        ++participantCount;
        const int column = actor.startNode % 9;
        const int row = actor.startNode / 9;
        if (column < 3) hasLeftOuter = true;
        if (column > 5) hasRightOuter = true;
        if (row < 3) hasTopOuter = true;
        if (row > 5) hasBottomOuter = true;
    }

    if (participantCount == 0) return true;

    int columnShift = 0;
    int rowShift = 0;
    if (hasRightOuter && !hasLeftOuter) columnShift = -1;
    if (!hasRightOuter && hasLeftOuter) columnShift = 1;
    if (!hasTopOuter && hasBottomOuter) rowShift = -2;
    if (hasTopOuter && !hasBottomOuter) rowShift = 2;
    if (columnShift == 0 && rowShift == 0) return true;

    std::array<std::uint8_t, detail::kMaxPresentationActors> newNodes{};
    newNodes.fill(detail::kInvalidPresentationNode);
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        const auto& actor = state.presentationActors[index];
        if (actor.actorId == detail::kInvalidPresentationActor
            || actor.startNode >= detail::kPresentationNodePositions.size()) {
            continue;
        }
        const int column = actor.startNode % 9;
        const int row = actor.startNode / 9;
        const int newNode = (column + columnShift) + (row + rowShift) * 9;
        if (newNode < 0 || newNode > 80) return true; // ROM aborts the whole recenter.
        newNodes[index] = static_cast<std::uint8_t>(newNode);
    }

    bool changed = false;
    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        const std::uint8_t node = newNodes[index];
        if (node == detail::kInvalidPresentationNode) continue;
        const auto position = detail::kPresentationNodePositions[node];
        if (!position.valid) return false;
        auto& actor = state.presentationActors[index];
        changed = changed || actor.startNode != node;
        actor.startNode = node;
        actor.worldX = position.x;
        actor.worldZ = position.z;
        // Deliberately do not modify goal/aux, battleWorld*, or baseBattleWorld*.
    }

    if (changed) {
        InvalidateCurrentRoutes(state);
        state.presentationOccupancy = detail::BuildPresentationOccupancy(
            std::span<const detail::PresentationActorState>(
                state.presentationActors.data(),
                state.presentationActorCount
            )
        );
    }
    return true;
}

// Exact presentation-state side effect of main:0216964C -> 0204ACA8 /
// 0204A904. 0204ACA8 first clears flag bits 0..1 and sets 0x20, then
// 02049B10(actor, 0) chooses the new start node with the priority
// auxiliary -> goal -> existing start, clears goal and auxiliary, and moves
// the actor to the chosen presentation node. 0204A904 subsequently clears
// flag bit 2. This reset is shared by multiple camera/presentation paths; it
// is not an action-specific rule.
[[nodiscard]] inline bool ResetAllPresentationActorsForCameraPlacement() noexcept {
    auto& state = ThreadContext();
    if (state.presentationActorCount > state.presentationActors.size()) return false;

    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        auto& actor = state.presentationActors[index];
        actor.presentationFlags = (actor.presentationFlags & ~UINT32_C(0x7)) | UINT32_C(0x20);

        std::uint8_t newStart = actor.startNode;
        if (actor.auxiliaryNode != detail::kInvalidPresentationNode) {
            newStart = actor.auxiliaryNode;
        } else if (actor.goalNode != detail::kInvalidPresentationNode) {
            newStart = actor.goalNode;
        }
        if (newStart != detail::kInvalidPresentationNode) {
            if (newStart >= detail::kPresentationNodePositions.size()) return false;
            const auto position = detail::kPresentationNodePositions[newStart];
            if (!position.valid) return false;
            actor.startNode = newStart;
            actor.worldX = position.x;
            actor.worldZ = position.z;
            // 02049B10 writes presentation+0x10/+0x18 through 0204A9F4;
            // 0216964C has set flag 0x20, so it also copies that position to
            // battle actor +0x44/+0x4C.
            actor.battleWorldKnown = true;
            actor.battleWorldX = position.x;
            actor.battleWorldZ = position.z;
        }

        actor.goalNode = detail::kInvalidPresentationNode;
        actor.auxiliaryNode = detail::kInvalidPresentationNode;
        state.nearestNodeCache[index] = {};
    }

    state.presentationGoalSetupActive = false;
    InvalidateCurrentRoutes(state);
    return true;
}

// Exact persistent state relevant to BACT opcode 0x4F mode0:
//   021E71A4 -> 021695A8 -> 0204AB8C -> 02049B10 -> 0204A904.
// 02049B10 first resolves aux -> goal -> start and clears transient route
// state. 0204AB8C then restores the battle actor +0x44/+0x48/+0x4C from the
// persistent encounter/base battle transform tracked independently from the
// presentation object.
[[nodiscard]] inline bool RestoreAllPresentationActorsToBaseBattleWorld() noexcept {
    auto& state = ThreadContext();
    if (state.presentationActorCount > state.presentationActors.size()) return false;

    for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
        auto& actor = state.presentationActors[index];
        const std::uint32_t originalFlags = actor.presentationFlags;

        std::uint8_t newStart = actor.startNode;
        if (actor.auxiliaryNode != detail::kInvalidPresentationNode) {
            newStart = actor.auxiliaryNode;
        } else if (actor.goalNode != detail::kInvalidPresentationNode) {
            newStart = actor.goalNode;
        }
        if (newStart != detail::kInvalidPresentationNode) {
            if (newStart >= detail::kPresentationNodePositions.size()) return false;
            const auto position = detail::kPresentationNodePositions[newStart];
            if (!position.valid) return false;
            actor.startNode = newStart;
            actor.worldX = position.x;
            actor.worldZ = position.z;
        }

        actor.goalNode = detail::kInvalidPresentationNode;
        actor.auxiliaryNode = detail::kInvalidPresentationNode;
        // 02049AB0 clears route-state flags 0x10/0x40. 0204AB8C then clears
        // 0x01/0x20 and sets 0x02; 0204A904 clears 0x04.
        actor.presentationFlags = (originalFlags & ~UINT32_C(0x75)) | UINT32_C(0x02);

        if (actor.baseBattleWorldKnown) {
            actor.battleWorldKnown = true;
            actor.battleWorldX = actor.baseBattleWorldX;
            actor.battleWorldY = actor.baseBattleWorldY;
            actor.battleWorldZ = actor.baseBattleWorldZ;
        }
        state.nearestNodeCache[index] = {};
    }

    state.presentationGoalSetupActive = false;
    InvalidateCurrentRoutes(state);
    return true;
}

// 021DC628 -> 02169514 -> 0204AC20 switches every participant to
// presentation space, even a stationary target. No cells or routes change.
inline void SyncFreeCameraBattleWorlds() noexcept {
    auto& state = ThreadContext();
    for (std::size_t i = 0; i < state.presentationActorCount; ++i) {
        auto& actor = state.presentationActors[i];
        actor.presentationFlags = (actor.presentationFlags & ~UINT32_C(0x22)) | UINT32_C(1);
        actor.battleWorldKnown = true;
        actor.battleWorldX = actor.worldX;
        actor.battleWorldZ = actor.worldZ;
        state.nearestNodeCache[i] = {};
    }
}

inline constexpr std::int32_t kCameraActorWorldBound = INT32_C(0x6000);

// Before overlay_d_00:0216F62C checks the camera-placement bounds, a
// presentation-synchronized actor may have copied its presentation transform
// into the battle actor through __Vector3_Operator_= (02013920). Live seed
// 0x1FA72D / turn 2 shows Iron Man B entering action 0x0018 with
// presentation/battle X,Z = 31925,0 immediately before the bounds clamp,
// despite its base battle transform being 9009,-10240 at the end of turn 1.
[[nodiscard]] inline bool SyncCameraPlacementActorWorldFromPresentation(
    const std::uint16_t actorId
) noexcept {
    auto& state = ThreadContext();
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;
    const auto* route = FindCurrentRoute(actorId);
    if (route == nullptr || route->count < 2) {
        return true;
    }
    auto& actor = state.presentationActors[actorIndex];
    // 02049BC0..02049BD4 gates the physical copy on flags & 0x21. With
    // neither bit set, 0216F62C must use the existing physical transform:
    // recentering a logical node is not movement. The live flags=2 path
    // retains its base world and auxiliary node instead of clamping the
    // logical node position and incorrectly resetting every actor.
    if ((actor.presentationFlags & UINT32_C(0x21)) == 0) return true;
    actor.battleWorldKnown = true;
    actor.battleWorldX = actor.worldX;
    actor.battleWorldY = actor.worldY;
    actor.battleWorldZ = actor.worldZ;
    state.nearestNodeCache[actorIndex] = {};
    return true;
}

// Exact final bounds branch of overlay_d_00:0216F62C. The camera-placement
// routine clamps X/Z to +/-0x6000. If either component changes, it runs the
// global 0216964C actor reset first, then restores only the actor currently
// being placed to the clamped world position.
[[nodiscard]] inline bool ApplyCameraActorWorldBounds(const std::uint16_t actorId) noexcept {
    auto& state = ThreadContext();
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;

    const auto clampComponent = [](const std::int32_t value) noexcept {
        if (value > kCameraActorWorldBound) return kCameraActorWorldBound;
        if (value < -kCameraActorWorldBound) return -kCameraActorWorldBound;
        return value;
    };

    const auto& currentActor = state.presentationActors[actorIndex];
    const std::int32_t originalX = detail::BattleWorldX(currentActor);
    const std::int32_t originalZ = detail::BattleWorldZ(currentActor);
    const std::int32_t clampedX = clampComponent(originalX);
    const std::int32_t clampedZ = clampComponent(originalZ);
    if (clampedX == originalX && clampedZ == originalZ) {
        return true;
    }

    if (!ResetAllPresentationActorsForCameraPlacement()) return false;
    auto& actor = state.presentationActors[actorIndex];
    // 0216F62C restores only the battle actor transform after the global
    // presentation reset (02013920(actor+0x44, ...)).
    actor.battleWorldKnown = true;
    actor.battleWorldX = clampedX;
    actor.battleWorldZ = clampedZ;
    state.nearestNodeCache[actorIndex] = {};
    return true;
}

[[nodiscard]] inline bool CompleteActionPresentation(
    const std::uint16_t actorId,
    const int actionIndex,
    const TriggerDecision& triggerDecision
) noexcept {
    auto& state = ThreadContext();

    // overlay_d_25:021DC1D4 has a dedicated actionIndex==0 path. It runs
    // 02049B10 for every presentation participant before later actions are
    // set up. 02049B10 chooses aux -> goal -> start, except that the current
    // action target is passed param_2=1 and therefore keeps its existing
    // start node. The current actor then restores its pre-call aux and, when
    // both old aux and old goal were valid, restores start=old goal without
    // moving the presentation transform again. This is generic turn/action
    // lifecycle behavior, not an action-ID or encounter-specific rule.
    if (actionIndex == 0
        && state.hasPreviousAction
        && state.previousActionIndex == 0
        && triggerDecision.callFreeCamera) {
        const std::uint16_t targetId = state.previousAction.targetId;
        const std::size_t currentActorIndex = FindPresentationActorIndex(actorId);
        if (currentActorIndex >= state.presentationActorCount) return false;

        const std::uint8_t currentOldAux = state.presentationActors[currentActorIndex].auxiliaryNode;
        const std::uint8_t currentOldGoal = state.presentationActors[currentActorIndex].goalNode;

        for (std::size_t index = 0; index < state.presentationActorCount; ++index) {
            auto& participant = state.presentationActors[index];
            const bool isCurrentTarget = participant.actorId == targetId;

            std::uint8_t newStart = participant.startNode;
            if (!isCurrentTarget) {
                if (participant.auxiliaryNode != detail::kInvalidPresentationNode) {
                    newStart = participant.auxiliaryNode;
                } else if (participant.goalNode != detail::kInvalidPresentationNode) {
                    newStart = participant.goalNode;
                }
            }

            if (newStart != detail::kInvalidPresentationNode) {
                if (newStart >= detail::kPresentationNodePositions.size()) return false;
                const auto position = detail::kPresentationNodePositions[newStart];
                if (!position.valid) return false;
                participant.startNode = newStart;
                participant.worldX = position.x;
                participant.worldZ = position.z;
                // 02049B10 copies the presentation transform to the battle
                // actor only when the pre-call presentation flags contain
                // either bit 0x01 or 0x20.
                if ((participant.presentationFlags & UINT32_C(0x21)) != 0) {
                    participant.battleWorldKnown = true;
                    participant.battleWorldX = position.x;
                    participant.battleWorldZ = position.z;
                }
            }

            participant.goalNode = detail::kInvalidPresentationNode;
            if (!isCurrentTarget) {
                participant.auxiliaryNode = detail::kInvalidPresentationNode;
            }
            // 02049AB0 clears the in-flight route state and flags 0x10/0x40.
            participant.presentationFlags &= ~UINT32_C(0x50);
            state.nearestNodeCache[index] = {};
        }

        auto& currentActor = state.presentationActors[currentActorIndex];
        currentActor.auxiliaryNode = currentOldAux;
        if (currentOldAux != detail::kInvalidPresentationNode
            && currentOldGoal != detail::kInvalidPresentationNode) {
            currentActor.startNode = currentOldGoal;
            // The ROM advances actor+0x44/+0x4C to the selected presentation
            // transform only when the current actor actually has an in-flight
            // presentation route. Fresh 0x2D6A91 observations distinguish the
            // two otherwise-identical Zaki action-0 cases: turn 3 has route
            // 22->21 and reaches aux/world node 30 before the next setup,
            // while turn 4 has no Hero route and keeps the battle actor at its
            // prior physical world even though presentation aux/world is 57.
            const detail::PresentationActorRoute* currentRoute = FindCurrentRoute(actorId);
            if (currentRoute != nullptr && currentRoute->count >= 2) {
                currentActor.battleWorldKnown = true;
                currentActor.battleWorldX = currentActor.worldX;
                currentActor.battleWorldZ = currentActor.worldZ;
                state.nearestNodeCache[currentActorIndex] = {};
            }
        }

        state.presentationGoalSetupActive = false;
        InvalidateCurrentRoutes(state);
        return true;
    }

    // Live ROM seed 0x04A678 proves that the action-BACT selector path
    // (021DC5D4) explicitly starts routes for non-acting presentation
    // participants through 02049C4C.  The observed one-hop routes C0 30->21
    // on action 0 and C0 21->20 on action 2 both finish before the next action
    // selector; the latter completion is the missing state transition that
    // otherwise shortens the following C0 route from five nodes to four and
    // loses one 0216FFF8 RNG call.  Direct actor-membership selectors are kept
    // provisional: live DQ9 0x009B is the control case where future goals are
    // assigned but must not be committed at action completion.
    //
    // Only the ROM-confirmed one-hop non-actor case is advanced here.  Longer
    // routes have a frame-timed 02049D84 lifecycle and are deliberately left
    // untouched until that timing is modeled from live evidence.
    const auto* currentActorRoute = FindCurrentRoute(actorId);
    const bool currentActorHasRoute =
        currentActorRoute != nullptr && currentActorRoute->count != 0;
    const bool ordinaryAttackCompletesNonActorRoutes =
        state.hasPreviousAction && state.previousAction.dq9ActionId == UINT16_C(1);
    // 021DC658..021DC6C0 also starts participant routes when the caster
    // stays put: successful goal setup (controller +0x5B41 bit 2), quiet
    // selector and no suppression. 021DC5F0 clears that bit on forced shots.
    const bool startsParticipantRoutes = currentActorHasRoute
        || (state.presentationGoalSetupActive && !triggerDecision.param5);
    const bool completesNonActorOneHopRoutes =
        (triggerDecision.source == TriggerSource::action_bact && startsParticipantRoutes)
        || ordinaryAttackCompletesNonActorRoutes;
    if (triggerDecision.callFreeCamera
        && completesNonActorOneHopRoutes
        && state.currentRoutes.valid) {
        for (std::size_t routeIndex = 0; routeIndex < state.currentRoutes.actorCount; ++routeIndex) {
            const auto& route = state.currentRoutes.actors[routeIndex];
            if (route.actorId == actorId
                || route.actorId == detail::kInvalidPresentationActor
                || route.count < 2
                || (!ordinaryAttackCompletesNonActorRoutes && route.count != 2)) {
                continue;
            }
            const std::size_t participantIndex = FindPresentationActorIndex(route.actorId);
            if (participantIndex >= state.presentationActorCount) return false;
            auto& participant = state.presentationActors[participantIndex];
            if (!participant.movementEnabled || route.nodes[0] != participant.startNode) continue;
            const std::uint8_t node = route.nodes[route.count - 1];
            if (node >= detail::kPresentationNodePositions.size()) return false;
            const auto position = detail::kPresentationNodePositions[node];
            if (!position.valid) return false;
            // 02049C4C starts movement only when the next route-node world
            // differs from the presentation object's current world.
            if (participant.worldX == position.x && participant.worldZ == position.z) continue;
            participant.startNode = node;
            participant.goalNode = node;
            participant.worldX = position.x;
            participant.worldZ = position.z;
            // 02049D84 advances the battle actor +0x44/+0x4C physical world
            // together with the presentation object while this route is in
            // flight.  A completed one-hop route therefore leaves both
            // coordinate timelines at the route endpoint.
            participant.battleWorldKnown = true;
            participant.battleWorldX = position.x;
            participant.battleWorldZ = position.z;
            state.nearestNodeCache[participantIndex] = {};
        }
    }

    // Fresh live-ROM seed 0x2D7A91, turn 3, DQ9 0x009B proves that
    // future participants may receive temporary goals (C0 56->55, C2 68->61)
    // without committing those goals to start nodes when the action completes.
    // Only the executing actor's completed route belongs to this lifecycle;
    // coordinated future-participant goals remain provisional for the next setup.
    return CommitCurrentRouteEnd(actorId);
}

// JPN 021E7254..021E7350 (v4 func_ov025_021e6cf4). Sample the direction
// at impact, before 0216964C resolves reserved cells. Round the two signed
// products separately: their results need not be exact opposites.
[[nodiscard]] inline bool PlaceBattlePair(const std::size_t source, const std::size_t target) noexcept {
    auto& state = ThreadContext();
    auto& a = state.presentationActors[source];
    auto& b = state.presentationActors[target];
    const auto* route = FindCurrentRoute(a.actorId);
    const auto from = route && route->count >= 2
        ? detail::kPresentationNodePositions[route->nodes[route->count - 1]]
        : detail::PresentationNodePosition{detail::BattleWorldX(a), detail::BattleWorldZ(a), true};
    const std::int64_t dx = detail::BattleWorldX(b) - from.x;
    const std::int64_t dz = detail::BattleWorldZ(b) - from.z;
    const auto squared = static_cast<std::uint64_t>(dx * dx + dz * dz);
    // Vector3fix_Normalize: NDS integer divider and square-root unit.
    const auto scale = squared == 0 ? INT64_C(0) : static_cast<std::int64_t>(
        ((UINT64_C(1) << 56) / squared) * detail::IntegerSquareRoot(squared * 4));
    const auto ux = (scale * dx + (INT64_C(1) << 44)) >> 45;
    const auto uz = squared == 0 ? 4096 : (scale * dz + (INT64_C(1) << 44)) >> 45;
    const int half = (0x6000 + a.battleRadius / 2 + b.battleRadius / 2) / 2;
    if (!ResetAllPresentationActorsForCameraPlacement()) return false;
    const auto place = [&](auto& actor, int distance) {
        actor.battleWorldKnown = true;
        actor.battleWorldX = static_cast<std::int32_t>((ux * distance + 2048) >> 12);
        actor.battleWorldY = 0xcc;
        actor.battleWorldZ = static_cast<std::int32_t>((uz * distance + 2048) >> 12);
    };
    place(a, -half);
    place(b, half);
    return true;
}

// overlay_d_25:021E71A4 opcode 0x4F mode2 calls 0216964C at 021E732C
// (LR=021E7330); mode3 also calls the same global reset. Live ROM tracing
// shows this BACT instruction runs after the action's 0216F0E4 tracking-camera
// RNG and before the next action's selector. Keep the reset at that lifecycle
// point rather than folding it into CompleteActionPresentation, because
// 0216964C invalidates the in-flight presentation routes.
[[nodiscard]] inline bool ApplyBactOpcode4fPostTrackingEffects(
    const TrackingCameraDecision& tracking,
    const TargetScope targetScope,
    const std::uint16_t targetId,
    const std::uint16_t actorId = kInvalidBattleActor
) noexcept {
    const std::uint8_t modeMask = tracking.bactOpcode4fModeMask;
    // The executed 0x4F instruction belongs to the presentation program that
    // was actually selected for this actor/action occurrence. Direct actor
    // membership, action BACT, and fallback membership can contain different
    // command streams for the same DQ9 action ID. Use the ROM-mined mask from
    // that selected source rather than inferring BACT execution from the
    // selector source name or from spNNN.bact presence alone.
    if ((modeMask & UINT8_C(0x01)) != 0) {
        if (!RestoreAllPresentationActorsToBaseBattleWorld()) return false;
    }
    if (modeMask == UINT8_C(0x04) && targetScope == TargetScope::single) {
        const auto source = FindPresentationActorIndex(actorId);
        const auto target = FindPresentationActorIndex(targetId);
        const auto count = ThreadContext().presentationActorCount;
        if (source >= count || target >= count) return true;
        return PlaceBattlePair(source, target);
    }
    if ((modeMask & UINT8_C(0x0c)) != 0) {
        if (!ResetAllPresentationActorsForCameraPlacement()) return false;
    }

    // Mode 3 is not just a formation reset: 021E7398 -> 021DF874 centers
    // the selected group in battle space. The direct group spell in solo
    // combat selects the party (selectors 1, 0x33). With one member both
    // bounding-box midpoints are the member's own X/Z. Do not move the
    // presentation cell, or infer a selector for membership/mixed programs.
    if (modeMask == UINT8_C(0x08) && tracking.source == TriggerSource::action_bact
        && targetScope == TargetScope::group && targetId < 4) {
        auto& state = ThreadContext();
        for (std::size_t i = 0; i < state.presentationActorCount; ++i) {
            const auto id = state.presentationActors[i].actorId;
            if (id < 4 && id != targetId) return true;
        }
        const auto index = FindPresentationActorIndex(targetId);
        if (index >= state.presentationActorCount) return false;
        auto& target = state.presentationActors[index];
        target.battleWorldX = 0;
        target.battleWorldZ = 0;
        target.battleWorldKnown = true;
        state.nearestNodeCache[index] = {};
    }
    return true;
}

template <typename Action>
[[nodiscard]] inline TriggerDecision Decide(const ActionRuntimeInput input) noexcept {
    static_assert(Action::dq9ActionId < metadata::kActionCount);
    auto& state = ThreadContext();
    const std::uint32_t profile = PresentationMembershipProfileForActor(input.actorId);
    const MembershipCell actorMembership = Action::ActorMembership(profile);
    const MembershipCell fallbackMembership = Action::FallbackMembership();

    TriggerSource source = TriggerSource::none;
    std::uint32_t selectorProjection = 0;
    if (actorMembership.Present()) {
        source = TriggerSource::actor_membership;
        selectorProjection = actorMembership.selectorProjection;
    } else if (Action::actionHasBact) {
        source = TriggerSource::action_bact;
        selectorProjection = Action::actionSelectorProjection;
    } else if (fallbackMembership.Present()) {
        source = TriggerSource::fallback_membership;
        selectorProjection = fallbackMembership.selectorProjection;
    }
    if (source == TriggerSource::none) return {};

    const detail::PresentationActorRoute* actorRoute = FindCurrentRoute(input.actorId);
    const std::uint8_t actorRouteCount = actorRoute == nullptr ? 0 : actorRoute->count;

    bool anyRouteAbove4 = false;
    for (std::size_t index = 0; index < state.currentRoutes.actorCount; ++index) {
        if (state.currentRoutes.actors[index].count > 4) {
            anyRouteAbove4 = true;
            break;
        }
    }

    const std::size_t actorIndex = FindPresentationActorIndex(input.actorId);
    const bool actorPresentationFlag80 = actorIndex < state.presentationActorCount
        && (state.presentationActors[actorIndex].presentationFlags & detail::kPresentationFlag80) != 0;
    const bool hasPriorPresentationRecord = state.presentationActionRecordIndex >= 0;
    const bool consecutiveAttackReset = hasPriorPresentationRecord
        && Action::dq9ActionId == 1
        && state.hasPreviousAction
        && state.previousAction.dq9ActionId == 1
        && input.actorId != kInvalidBattleActor
        && input.actorId == state.previousAction.actorId
        && input.targetId != kInvalidBattleActor
        && input.targetId == state.previousAction.targetId
        && state.targetRecord02161720ActorId == state.previousAction.targetId
        && actorPresentationFlag80
        && actorMembership.count > 1;
    if (consecutiveAttackReset) {
        return {TriggerSource::reset_only, false, false, true};
    }

    if (actorRouteCount == 0 && ComputeSelectorSuppression(selectorProjection)) return {};

    // overlay_d_25:021626CC returns the previous action record when
    // controller+0x57C8 > 0. 021DC394..021DC3C0 then resolves actor[0]
    // from that previous record and compares it with the current target ID.
    // It is not a comparison against the current acting actor.
    const bool targetIsPreviousActionActor = hasPriorPresentationRecord
        && state.hasPreviousAction
        && input.targetAuxiliaryNode != 0xff
        && input.targetId == state.previousAction.actorId;
    const bool actorsOverlap = input.actorAndTargetHaveGeometry
        && input.actorTargetDistance < ((input.actorRadius + input.targetRadius) >> 1);
    const bool forceMode1Exception = anyRouteAbove4 || targetIsPreviousActionActor || actorsOverlap;
    return {
        source,
        true,
        !hasPriorPresentationRecord || forceMode1Exception,
        false,
    };
}

[[nodiscard]] inline bool CommitActionProgressRaw(
    const int actionIndex,
    const int turnActionCount,
    const int commonActionId,
    const std::uint16_t dq9ActionId,
    const std::uint16_t actorId,
    const std::uint16_t targetId
) noexcept {
    auto& state = ThreadContext();
    if (!state.battleActive
        || !state.currentTurnValid
        || turnActionCount != state.currentTurnActionCount
        || actionIndex < 0
        || actionIndex >= turnActionCount
        || (actionIndex == 0 && state.previousActionIndex != -1)
        || (actionIndex > 0 && state.previousActionIndex != actionIndex - 1)) {
        return false;
    }
    state.hasPreviousAction = true;
    state.previousCommonActionId = commonActionId;
    state.previousActionIndex = actionIndex;
    ++state.presentationActionRecordIndex;
    state.previousAction = {dq9ActionId, actorId, targetId};
    state.targetRecord02161720ActorId = kInvalidBattleActor;
    return true;
}

// FUN_0215DA50 creates one DQ9 action 944 self-record for an actor snapshot
// when slot-1 child count (snapshot+0x27) is nonzero, then clears that count.
// This updates only the presentation-record history; the real action index is
// deliberately unchanged so route planning continues to index the original
// BattleEmulator action list.
[[nodiscard]] inline bool AppendSlot1CleanupPresentationRecord(
    const std::uint16_t actorId
) noexcept {
    auto& state = ThreadContext();
    if (!state.battleActive || !state.currentTurnValid) return false;
    const std::size_t actorIndex = FindPresentationActorIndex(actorId);
    if (actorIndex >= state.presentationActorCount) return false;

    auto& actor = state.presentationActors[actorIndex];
    // Live 0x03B0 records leave the return/start node intact and invalidate
    // the transient goal/aux/target presentation bytes before the next real
    // action. These fields correspond to the observed 0xFF values used by
    // FUN_0204A20C and the next 021DC1D4 selector pass.
    actor.goalNode = detail::kInvalidPresentationNode;
    actor.auxiliaryNode = detail::kInvalidPresentationNode;
    actor.targetNode = detail::kInvalidPresentationNode;
    state.nearestNodeCache[actorIndex] = {};
    InvalidateCurrentRoutes(state);

    state.hasPreviousAction = true;
    state.previousCommonActionId = -1;
    ++state.presentationActionRecordIndex;
    state.previousAction = {
        metadata::kSlot1CleanupPresentationActionId,
        actorId,
        actorId,
    };
    state.targetRecord02161720ActorId = kInvalidBattleActor;
    return true;
}

template <typename Action>
[[nodiscard]] inline bool CommitActionProgress(
    const int actionIndex,
    const int turnActionCount,
    const std::uint16_t actorId,
    const std::uint16_t targetId
) noexcept {
    return CommitActionProgressRaw(
        actionIndex,
        turnActionCount,
        Action::commonActionId,
        Action::dq9ActionId,
        actorId,
        targetId
    );
}

static_assert(Dq9ActorId({BattleActorSide::ally, 0}) == 0x0000);
static_assert(Dq9ActorId({BattleActorSide::enemy, 0}) == 0x00c0);
static_assert(!ComputeSelectorSuppression(UINT32_C(0x00050003)));
static_assert(ComputeSelectorSuppression(UINT32_C(0x000a0005)));

} // namespace dq9::freecam::fast
