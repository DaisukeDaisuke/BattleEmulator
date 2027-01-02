#pragma once
#include <algorithm>
#include <fstream>
#include "freecam-selector-table.hpp"

// Adapter for the reference camera runtime. Keep the same metadata and profile
// indices as the production camera, including the extra event monster mapping.
namespace dq9::freecam {
inline constexpr auto kInvalidMembershipProfile = fast::kInvalidMembershipProfile;
inline constexpr auto kInvalidFreeCameraActionId = fast::metadata::kInvalidActionId;
using FreeCameraMembershipCell = fast::MembershipCell;

struct FreeCameraFixedMetadata {
    std::array<std::uint8_t, fast::metadata::kActionCount / 8> hasBact{};
    std::array<std::uint32_t, fast::metadata::kActionCount> selectorProjection{};
    constexpr bool HasBact(std::uint16_t id) const {
        return id < selectorProjection.size() && (hasBact[id / 8] & (1u << (id % 8)));
    }
    constexpr std::uint32_t SelectorProjection(std::uint16_t id) const {
        return id < selectorProjection.size() ? selectorProjection[id] : 0;
    }
};
struct FreeCameraActionMetadata {
    static constexpr auto FallbackLookupActionId = fast::metadata::FallbackLookupActionId;
};
struct FreeCameraMembershipMetadata {
    static constexpr auto actorProfileCount = fast::metadata::kActorProfileCount;
    static constexpr auto ResolvePlayerProfile = fast::ResolvePlayerProfile;
    static constexpr auto ResolveMonsterProfile = fast::ResolveMonsterProfile;
    static constexpr auto ResolveSpecialActorProfile = fast::ResolveSpecialActorProfile;
    static constexpr auto ActorMembership(std::uint32_t profile, std::uint16_t id) {
        return fast::DecodeMembershipCell(fast::metadata::ActorMembershipPacked(profile, id),
            fast::metadata::ActorMembershipBactOpcode4fModeMask(profile, id));
    }
    static constexpr auto FallbackMembership(std::uint16_t id) {
        return fast::DecodeMembershipCell(fast::metadata::FallbackMembershipPacked(id),
            fast::metadata::FallbackMembershipBactOpcode4fModeMask(id));
    }
};
namespace detail {
// The reference API accepts file paths. Validate the entire file before using
// the compiled view so a stale or different table cannot silently pass.
template<const auto& bytes>
inline bool CheckCameraTable(const char* path) {
    static bool loaded = false;
    if (loaded) return true;
    std::ifstream file(path, std::ios::binary);
    std::array<std::uint8_t, 8192> buf;
    for (std::size_t i = 0; i < bytes.size(); i += buf.size()) {
        const auto n = std::min(buf.size(), bytes.size() - i);
        if (!file.read(reinterpret_cast<char*>(buf.data()), n)
            || !std::equal(buf.begin(), buf.begin() + n, bytes.begin() + i)) return false;
    }
    loaded = file.peek() == std::ifstream::traits_type::eof();
    return loaded;
}
inline bool LoadFreeCameraMetadataOnce(const char* path) {
    return CheckCameraTable<generated::kCameraMetadataBytes>(path);
}
inline bool LoadFreeCameraActionMetadataOnce(const char* path) {
    return CheckCameraTable<generated::kActionMetadataBytes>(path);
}
inline bool LoadFreeCameraMembershipMetadataOnce(const char* path) {
    return CheckCameraTable<generated::kMembershipMetadataBytes>(path);
}
inline const FreeCameraFixedMetadata* FreeCameraMetadata() {
    static constexpr auto data = [] {
        FreeCameraFixedMetadata result{};
        result.selectorProjection = generated::kSelectorProjection;
        for (std::uint16_t id=0; id<result.selectorProjection.size(); ++id)
            if (fast::metadata::HasBact(id)) result.hasBact[id / 8] |= 1u << (id % 8);
        return result;
    }();
    return &data;
}
inline const FreeCameraActionMetadata* LoadedFreeCameraActionMetadata() {
    static constexpr FreeCameraActionMetadata data{};
    return &data;
}
inline const FreeCameraMembershipMetadata* LoadedFreeCameraMembershipMetadata() {
    static constexpr FreeCameraMembershipMetadata data{};
    return &data;
}
}
}
