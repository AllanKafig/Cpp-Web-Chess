#pragma once

#include <array>
#include <cstdint>
#include <vector>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

#if !defined(CHESS_DISABLE_PEXT) && (defined(__x86_64__) || defined(_M_X64)) && \
    (defined(__GNUC__) || defined(__clang__) || defined(_MSC_VER))
#include <immintrin.h>
#define CHESS_HAS_PEXT_INTRINSIC
#endif

namespace sliding {

struct Step {
    int rank, file;
};

using Directions = std::array<Step, 4>;
inline constexpr Directions orthogonal = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
inline constexpr Directions diagonal = {{{1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

inline bool onBoard(int rank, int file) {
    return rank >= 0 && rank < 8 && file >= 0 && file < 8;
}

// Include the first blocker. Only the destination filter needs to know its color.
inline uint64_t scan(int square, uint64_t occupied, const Directions& directions,
                     bool omitEndpoints = false) {
    uint64_t attacks = 0;
    for (auto [dr, df] : directions) {
        int rank = square / 8 + dr;
        int file = square % 8 + df;
        while (onBoard(rank, file)) {
            if (omitEndpoints && !onBoard(rank + dr, file + df)) break;
            uint64_t bit = 1ULL << (rank * 8 + file);
            attacks |= bit;
            if (occupied & bit) break;
            rank += dr;
            file += df;
        }
    }
    return attacks;
}

#ifdef CHESS_HAS_PEXT_INTRINSIC
inline bool usesPext() {
#if defined(_MSC_VER)
    static const bool available = [] {
        int regs[4];
        __cpuid(regs, 0);
        if (regs[0] < 7) return false;
        __cpuidex(regs, 7, 0);
        return (regs[1] & (1 << 8)) != 0;
    }();
#else
    static const bool available = __builtin_cpu_supports("bmi2");
#endif
    return available;
}

class AttackTable {
    struct Entry {
        uint64_t mask;
        std::size_t offset;
    };
    std::array<Entry, 64> entries;
    std::vector<uint64_t> attacks;

public:
    explicit AttackTable(const Directions& directions) {
        // Total number of blocker subsets over the 64 squares.
        attacks.reserve(&directions == &orthogonal ? 102400 : 5248);
        // A blocker on the final square of a ray cannot change its attack mask.
        for (int square = 0; square < 64; square++) {
            uint64_t mask = scan(square, 0, directions, true);
            entries[square] = {mask, attacks.size()};
            uint64_t blockers = 0;
            do {
                attacks.push_back(scan(square, blockers, directions));
                // Enumerate subsets in the same order as PEXT's dense indices.
                blockers = (blockers - mask) & mask;
            } while (blockers);
        }
    }

    // Keep the BMI2 instruction isolated from the baseline build.
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((target("bmi2")))
#else
    __declspec(noinline)
#endif
    uint64_t lookup(int square, uint64_t occupied) const {
        const auto& entry = entries[square];
        return attacks[entry.offset + _pext_u64(occupied, entry.mask)];
    }
};
#else
inline constexpr bool usesPext() {
    return false;
}
#endif

template<const Directions& directions>
inline uint64_t attacks(int square, uint64_t occupied) {
    if (square < 0 || square >= 64) return 0;
#ifdef CHESS_HAS_PEXT_INTRINSIC
    if (usesPext()) {
        static const AttackTable table(directions);
        return table.lookup(square, occupied);
    }
#endif
    return scan(square, occupied, directions);
}

inline uint64_t rookAttacks(int square, uint64_t occupied) {
    return attacks<orthogonal>(square, occupied);
}

inline uint64_t bishopAttacks(int square, uint64_t occupied) {
    return attacks<diagonal>(square, occupied);
}

inline uint64_t queenAttacks(int square, uint64_t occupied) {
    return rookAttacks(square, occupied) | bishopAttacks(square, occupied);
}

// The caller must pass a nonempty mask.
inline int firstSquare(uint64_t mask) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_ctzll(mask);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
    unsigned long square;
    _BitScanForward64(&square, mask);
    return static_cast<int>(square);
#else
    int square = 0;
    while (!(mask & (1ULL << square))) square++;
    return square;
#endif
}

template<typename Attack>
inline uint64_t fromMask(uint64_t sources, uint64_t occupied, Attack attack) {
    uint64_t targets = 0;
    while (sources) {
        targets |= attack(firstSquare(sources), occupied);
        sources &= sources - 1;
    }
    return targets;
}

} // namespace sliding

#undef CHESS_HAS_PEXT_INTRINSIC
