#pragma once

#include <charconv>
#include <istream>
#include <string>
#include <string_view>

// One source per damage (including zero). Parse once, not in the seed loop.
// Keep each source on its own amount through marker expansion, copying and
// branching. Untagged amounts and all negative legacy markers stay unchanged.
namespace damage_source {
constexpr int ally = 8192, enemy = 8193;
constexpr int limit = 349;

inline bool matches(int observed, int amount, int action, bool isEnemy) {
    if (observed < 0 || (observed & 0xffff) != amount) return false;
    const int id = observed >> 16;
    return !id || id == action || id == (isEnemy ? enemy : ally);
}

struct Sources {
    int ids[limit]{};
    int count = 0;

    bool parse(std::string_view tail) {
        count = 0;
        if (tail.empty()) return true;
        if (tail.back() == '-') tail.remove_suffix(1);
        if (tail.empty()) return false;
        const bool sides = tail.front() == 'A' || tail.front() == 'E';
        while (!tail.empty()) {
            if (count == limit) return false;
            if (sides) {
                if (tail.front() != 'A' && tail.front() != 'E') return false;
                ids[count++] = tail.front() == 'A' ? ally : enemy;
                tail.remove_prefix(1);
            } else {
                int id = 0;
                const auto end = tail.data() + tail.size();
                const auto result = std::from_chars(tail.data(), end, id);
                if (result.ec != std::errc{} || id <= 0 || id >= ally) return false;
                ids[count++] = id;
                if (result.ptr == end) break;
                if (*result.ptr != ' ') return false;
                tail.remove_prefix(result.ptr - tail.data());
                while (!tail.empty() && tail.front() == ' ') tail.remove_prefix(1);
            }
        }
        return true;
    }

    bool split(std::string &input, int separators) {
        count = 0;
        auto pos = input.find('-');
        for (int i = 1; i < separators && pos != input.npos; ++i)
            pos = input.find('-', pos + 1);
        if (pos == input.npos) return true;
        if (!parse(std::string_view(input).substr(pos + 1))) return false;
        input.resize(pos);
        return true;
    }

    template<class IsRecovery>
    bool bind(int *values, int length, IsRecovery recovery) const {
        if (!count) return true;
        if (length < 0 || length > limit) return false;
        int n = 0;
        for (int i = 0; i < length; ++i) {
            if (values[i] < 0 || (i && recovery(values[i-1]))) continue;
            if (n >= count || values[i] > 65535) return false;
            values[i] |= ids[n++] << 16;
        }
        return n == count;
    }
    bool bind(int *values, int length) const {
        return bind(values, length, [](int) { return false; });
    }
};

inline bool read(std::istream &input, int values[350]) {
    std::string tail;
    std::getline(input, tail);
    if (tail.empty()) return true;
    Sources sources;
    int length = 0;
    while (length <= limit && values[length] != -1) ++length;
    return sources.parse(tail) && sources.bind(values, length);
}
}
