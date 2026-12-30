#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dq9::freecam::detail {

inline constexpr std::uint8_t kInvalidPresentationNode = 0xff;
inline constexpr std::uint16_t kInvalidPresentationActor = 0xffff;
inline constexpr std::size_t kMaxPresentationActors = 12;
inline constexpr std::size_t kMaxPresentationActions = 60;
inline constexpr std::size_t kMaxPresentationRoute = 16;

#if defined(_MSC_VER)
#define DQ9_FREECAM_ROUTE_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define DQ9_FREECAM_ROUTE_FORCE_INLINE inline __attribute__((always_inline))
#else
#define DQ9_FREECAM_ROUTE_FORCE_INLINE inline
#endif

[[nodiscard]] DQ9_FREECAM_ROUTE_FORCE_INLINE constexpr bool IsPresentationNode(
    const int row,
    const int column
) noexcept {
    return row >= 0 && row < 9 && column >= 0 && column < 9 && !(row % 2 != 0 && column == 8);
}

[[nodiscard]] DQ9_FREECAM_ROUTE_FORCE_INLINE constexpr std::uint8_t PresentationNode(
    const int row,
    const int column
) noexcept {
    return IsPresentationNode(row, column)
        ? static_cast<std::uint8_t>(row * 9 + column)
        : kInvalidPresentationNode;
}

// Exact neighbor order from overlay_d_00:02170F58.
[[nodiscard]] constexpr std::array<std::uint8_t, 6> ComputePresentationNeighbors(
    const std::uint8_t node
) noexcept {
    if (node >= 81) {
        return {kInvalidPresentationNode, kInvalidPresentationNode, kInvalidPresentationNode,
                kInvalidPresentationNode, kInvalidPresentationNode, kInvalidPresentationNode};
    }
    const int row = node / 9;
    const int column = node % 9;
    if (!IsPresentationNode(row, column)) {
        return {kInvalidPresentationNode, kInvalidPresentationNode, kInvalidPresentationNode,
                kInvalidPresentationNode, kInvalidPresentationNode, kInvalidPresentationNode};
    }
    if ((row & 1) == 0) {
        return {
            PresentationNode(row + 1, column - 1),
            PresentationNode(row + 1, column),
            PresentationNode(row, column - 1),
            PresentationNode(row, column + 1),
            PresentationNode(row - 1, column - 1),
            PresentationNode(row - 1, column),
        };
    }
    return {
        PresentationNode(row + 1, column),
        PresentationNode(row + 1, column + 1),
        PresentationNode(row, column - 1),
        PresentationNode(row, column + 1),
        PresentationNode(row - 1, column),
        PresentationNode(row - 1, column + 1),
    };
}

// The grid is static. Include an invalid entry for every out-of-grid byte,
// including 0xff, so all callers see the same six slots in ROM order.
inline constexpr auto kPresentationNeighbors = [] {
    std::array<std::array<std::uint8_t, 6>, 256> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
        table[i] = ComputePresentationNeighbors(static_cast<std::uint8_t>(i));
    return table;
}();

[[nodiscard]] constexpr const auto& PresentationNeighbors(const std::uint8_t node) noexcept {
    return kPresentationNeighbors[node];
}

#undef DQ9_FREECAM_ROUTE_FORCE_INLINE

struct PresentationPath {
    // 02171498 writes goal -> ... -> start. The caller consumes nodes[count - 2]
    // as the next step from the start side.
    std::array<std::uint8_t, kMaxPresentationRoute> nodes{};
    std::uint8_t count{};
};

// Exact bounded shortest-path policy from overlay_d_00:02171498. Open nodes
// with equal distance are selected newest-first because 02171720 pushes at the
// list head and 02171738 keeps the first minimum it encounters.
[[nodiscard]] constexpr PresentationPath PresentationShortestPath(
    const std::uint8_t start,
    const std::uint8_t goal,
    const std::span<const std::uint8_t> blocked = {},
    const std::uint8_t maxRoute = 16
) noexcept {
    PresentationPath result{};
    if (!IsPresentationNode(start / 9, start % 9)
        || !IsPresentationNode(goal / 9, goal % 9)
        || maxRoute == 0) {
        return result;
    }

    if (start == goal) {
        result.nodes[result.count++] = start;
        return result;
    }
    std::array<bool, 81> unavailable{};
    for (const std::uint8_t node : blocked) {
        if (node < unavailable.size()) unavailable[node] = true;
    }
    if (unavailable[goal]) return result;
    unavailable[start] = true;
    // Unit edges only need two LIFO heads. First discovery fixes the parent
    // even for ties, so there is no need to expand the rest of the goal layer.
    // Only discovered nodes are read, after both links have been written.
    std::array<std::uint8_t, 81> parent, nextInBucket;
    parent[start] = nextInBucket[start] = kInvalidPresentationNode;
    std::uint8_t head = start;
    while (head != kInvalidPresentationNode) {
        std::uint8_t nextHead = kInvalidPresentationNode;
        while (head != kInvalidPresentationNode) {
            const auto current = head;
            head = nextInBucket[current];
            for (const std::uint8_t next : PresentationNeighbors(current)) {
                if (next == kInvalidPresentationNode || unavailable[next]) continue;
                unavailable[next] = true;
                parent[next] = current;
                if (next == goal) {
                    for (auto node = goal; node != kInvalidPresentationNode
                         && result.count < maxRoute && result.count < result.nodes.size(); node = parent[node]) {
                        result.nodes[result.count++] = node;
                    }
                    return result;
                }
                nextInBucket[next] = nextHead;
                nextHead = next;
            }
        }
        head = nextHead;
    }
    return result;
}

// Returns the goal-to-start route length used by 02171498, capped at maxRoute.
// Zero means no route. The start node is allowed even when listed as blocked.
[[nodiscard]] constexpr std::uint8_t PresentationRouteLength(
    const std::uint8_t start,
    const std::uint8_t goal,
    const std::span<const std::uint8_t> blocked = {},
    const std::uint8_t maxRoute = 16
) noexcept {
    return PresentationShortestPath(start, goal, blocked, maxRoute).count;
}

struct PresentationActorInput {
    std::uint16_t actorId{kInvalidPresentationActor};
    std::uint8_t startNode{kInvalidPresentationNode};
    std::uint8_t goalNode{kInvalidPresentationNode};
    bool operator==(const PresentationActorInput&) const = default;
};

struct PresentationActorRoute {
    std::uint16_t actorId{kInvalidPresentationActor};
    std::array<std::uint8_t, kMaxPresentationRoute> nodes{};
    std::uint8_t count{};

    [[nodiscard]] constexpr bool operator==(const PresentationActorRoute&) const = default;
};

struct PresentationTurnRoutes {
    std::array<PresentationActorRoute, kMaxPresentationActors> actors{};
    std::uint8_t actorCount{};
    bool valid{};

    [[nodiscard]] constexpr bool operator==(const PresentationTurnRoutes&) const = default;
};

[[nodiscard]] constexpr const PresentationActorRoute* FindPresentationRoute(
    const PresentationTurnRoutes& routes,
    const std::uint16_t actorId
) noexcept {
    for (std::size_t index = 0; index < routes.actorCount; ++index) {
        if (routes.actors[index].actorId == actorId) return &routes.actors[index];
    }
    return nullptr;
}

// External form of overlay_d_25:021E0F48 through its 0204A230 writes.
// actionActorIds is the whole turn in execution order. The game visits it from
// currentActionIndex to the end and then wraps to the beginning.
[[nodiscard]] constexpr PresentationTurnRoutes PlanPresentationRoutes(
    const std::span<const PresentationActorInput> actors,
    const std::span<const std::uint16_t> actionActorIds,
    const std::size_t currentActionIndex
) noexcept {
    PresentationTurnRoutes result{};
    if (actors.size() > kMaxPresentationActors
        || actionActorIds.size() > kMaxPresentationActions
        || currentActionIndex > actionActorIds.size()) {
        return result;
    }

    std::array<std::uint8_t, kMaxPresentationActors> positions{};
    std::array<std::array<std::uint8_t, kMaxPresentationRoute>, kMaxPresentationActors> rawRoutes{};
    std::array<std::array<bool, kMaxPresentationRoute>, kMaxPresentationActors> skip{};
    std::array<std::uint8_t, kMaxPresentationActors> rawCounts{};
    std::array<std::uint16_t, kMaxPresentationActions> orderedActions{};
    std::size_t orderedCount = 0;

    for (std::size_t index = 0; index < actors.size(); ++index) {
        if (!IsPresentationNode(actors[index].startNode / 9, actors[index].startNode % 9)
            || !IsPresentationNode(actors[index].goalNode / 9, actors[index].goalNode % 9)) {
            return result;
        }
        for (std::size_t prior = 0; prior < index; ++prior) {
            if (actors[prior].actorId == actors[index].actorId) return result;
        }
        result.actors[index].actorId = actors[index].actorId;
        positions[index] = actors[index].startNode;
    }
    result.actorCount = static_cast<std::uint8_t>(actors.size());

    for (std::size_t index = currentActionIndex; index < actionActorIds.size(); ++index) {
        if (actionActorIds[index] != kInvalidPresentationActor) orderedActions[orderedCount++] = actionActorIds[index];
    }
    for (std::size_t index = 0; index < currentActionIndex; ++index) {
        if (actionActorIds[index] != kInvalidPresentationActor) orderedActions[orderedCount++] = actionActorIds[index];
    }

    std::size_t pass = 0;
    bool changed = true;
    while (changed && pass <= kMaxPresentationRoute) {
        // 021E1458..021E14A8 copies the previous pass endpoint into a new
        // mutable list node. Skip checks keep reading the node that represents
        // this pass's start, even after the active node advances actors.
        const auto passStartPositions = positions;
        changed = false;
        for (std::size_t actionSequenceIndex = 0; actionSequenceIndex < orderedCount; ++actionSequenceIndex) {
            std::size_t actorIndex = actors.size();
            for (std::size_t candidate = 0; candidate < actors.size(); ++candidate) {
                if (actors[candidate].actorId == orderedActions[actionSequenceIndex]) {
                    actorIndex = candidate;
                    break;
                }
            }
            if (actorIndex == actors.size() || rawCounts[actorIndex] >= kMaxPresentationRoute) continue;

            const std::uint8_t current = rawCounts[actorIndex] == 0
                ? actors[actorIndex].startNode
                : rawRoutes[actorIndex][rawCounts[actorIndex] - 1];
            const std::uint8_t goal = actors[actorIndex].goalNode;
            if (current == goal) continue;

            std::array<std::uint8_t, kMaxPresentationActors> blocked{};
            std::size_t blockedCount = 0;
            for (std::size_t index = 0; index < actors.size(); ++index) {
                if (positions[index] != goal) blocked[blockedCount++] = positions[index];
            }
            const PresentationPath path = PresentationShortestPath(
                current,
                goal,
                std::span<const std::uint8_t>(blocked.data(), blockedCount),
                static_cast<std::uint8_t>(kMaxPresentationRoute)
            );
            if (path.count < 2) continue;

            if (rawCounts[actorIndex] == 0) {
                rawRoutes[actorIndex][0] = positions[actorIndex];
                rawCounts[actorIndex] = 1;
            }
            if (rawCounts[actorIndex] >= kMaxPresentationRoute) continue;
            const std::uint8_t next = path.nodes[path.count - 2];
            rawRoutes[actorIndex][rawCounts[actorIndex]++] = next;
            positions[actorIndex] = next;

            if (rawCounts[actorIndex] > 2 && pass > 0) {
                const std::uint8_t before = rawRoutes[actorIndex][rawCounts[actorIndex] - 3];
                const std::uint8_t after = rawRoutes[actorIndex][rawCounts[actorIndex] - 1];
                const auto beforeNeighbors = PresentationNeighbors(before);
                const auto afterNeighbors = PresentationNeighbors(after);
                const auto& comparison = passStartPositions;
                bool foundCommon = false;
                bool allCommonUnoccupied = true;
                for (const std::uint8_t left : beforeNeighbors) {
                    if (left == kInvalidPresentationNode) continue;
                    for (const std::uint8_t right : afterNeighbors) {
                        if (right == kInvalidPresentationNode || left != right) continue;
                        foundCommon = true;
                        for (std::size_t index = 0; index < actors.size(); ++index) {
                            // This is intentionally the action-sequence index, matching 021E13C8.
                            if (index != actionSequenceIndex && comparison[index] == left) {
                                allCommonUnoccupied = false;
                                break;
                            }
                        }
                        if (!allCommonUnoccupied) break;
                    }
                    if (!allCommonUnoccupied) break;
                }
                if (foundCommon && allCommonUnoccupied) {
                    skip[actorIndex][rawCounts[actorIndex] - 2] = true;
                }
            }
            changed = true;
        }
        ++pass;
    }

    for (std::size_t actorIndex = 0; actorIndex < actors.size(); ++actorIndex) {
        for (std::size_t routeIndex = 0; routeIndex < rawCounts[actorIndex]; ++routeIndex) {
            if (skip[actorIndex][routeIndex]) continue;
            auto& output = result.actors[actorIndex];
            output.nodes[output.count++] = rawRoutes[actorIndex][routeIndex];
        }
    }
    result.valid = true;
    return result;
}

// Different row+4 and combat histories frequently request the same routes.
// Cache only the pure planner, never decisions, selector draws or state updates.
[[nodiscard]] inline PresentationTurnRoutes CachedPresentationRoutes(
    const std::span<const PresentationActorInput> actors,
    const std::span<const std::uint16_t> order,
    const std::size_t actionIndex
) noexcept {
    if (actors.size() > kMaxPresentationActors || order.size() > kMaxPresentationActions)
        return PlanPresentationRoutes(actors, order, actionIndex);
    struct Entry {
        std::array<PresentationActorInput, kMaxPresentationActors> actors;
        std::array<std::uint16_t, kMaxPresentationActions> order;
        std::size_t count, actions, index;
        PresentationTurnRoutes routes;
    };
    // Lazy initialization also keeps the invalid-node sentinels out of the
    // binary's initialized data segment.
    static thread_local std::array<std::optional<Entry>, 256> cache{};
    std::uint32_t hash = static_cast<std::uint32_t>(actionIndex);
    for (auto a : actors) hash = hash * 16777619u ^ (a.startNode * 83u + a.goalNode);
    for (auto id : order) hash = hash * 16777619u ^ id;
    auto& entry = cache[(hash ^ (hash >> 16)) % cache.size()];
    auto& slot = entry ? *entry : entry.emplace();
    if (slot.routes.valid && slot.index == actionIndex && slot.count == actors.size()
        && slot.actions == order.size() && std::equal(order.begin(), order.end(), slot.order.begin())
        && std::equal(actors.begin(), actors.end(), slot.actors.begin())) return slot.routes;
    slot.index = actionIndex;
    slot.count = actors.size();
    slot.actions = order.size();
    std::copy(actors.begin(), actors.end(), slot.actors.begin());
    std::copy(order.begin(), order.end(), slot.order.begin());
    slot.routes = PlanPresentationRoutes(actors, order, actionIndex);
    return slot.routes;
}

static_assert(PresentationNeighbors(0)[1] == 9);
static_assert(PresentationNeighbors(0)[3] == 1);
static_assert(PresentationNeighbors(8)[0] == 16);
static_assert(PresentationNeighbors(8)[1] == kInvalidPresentationNode);
static_assert(PresentationRouteLength(0, 0) == 1);
static_assert(PresentationRouteLength(0, 1) == 2);
static_assert(PresentationShortestPath(0, 1).nodes[0] == 1);
static_assert(PresentationShortestPath(0, 1).nodes[1] == 0);

} // namespace dq9::freecam::detail
