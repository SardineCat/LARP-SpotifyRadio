#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>

namespace more_better_lock {
// LMB releases 0.8.0 (b72e757) and 0.8.1 (82a3657):
// crates/larp-game/src/hooks.rs validates the 12-byte lock prologue;
// crates/larp-loader/src/detour.rs replaces it with E9 rel32 + seven INT3s.
// The original four following bytes must remain intact.
using Entry = std::array<uint8_t, 16>;
using Relay = std::array<uint8_t, 14>;
using NativeStub = std::array<uint8_t, 6>;

inline bool relativeTarget(uintptr_t site, int32_t offset, uintptr_t& target) {
    constexpr auto max = (std::numeric_limits<uintptr_t>::max)();
    if (site > max - 5) return false;
    const auto next = site + 5;
    if (offset < 0) {
        const auto delta = static_cast<uintptr_t>(-static_cast<int64_t>(offset));
        if (delta >= next) return false;
        target = next - delta;
    } else {
        const auto delta = static_cast<uintptr_t>(offset);
        if (delta > max - next) return false;
        target = next + delta;
    }
    return target != site && target != 0;
}

inline bool entryTarget(const Entry& bytes, uintptr_t site, uintptr_t& target) {
    if (bytes[0] != 0xe9) return false;
    for (size_t i = 5; i < 12; ++i) if (bytes[i] != 0xcc) return false;
    constexpr uint8_t suffix[]{0x8b, 0x69, 0x1c, 0x48};
    if (std::memcmp(bytes.data() + 12, suffix, sizeof(suffix)) != 0) return false;
    int32_t offset = 0;
    std::memcpy(&offset, bytes.data() + 1, sizeof(offset));
    return relativeTarget(site, offset, target);
}

// Native-VI 0.9.1 Cut 10: exactly the first five bytes are replaced.
// The eleven untouched prologue bytes differentiate this from hosted TTAS.
// See cut10_runtime_entry_detours.json, RVA 0x4b40.
inline bool nativeEntryTarget(const Entry& bytes, uintptr_t site, uintptr_t& target) {
    constexpr uint8_t suffix[]{0x57,0x55,0x53,0x48,0x83,0xec,0x28,0x8b,0x69,0x1c,0x48};
    if (bytes[0] != 0xe9 || std::memcmp(bytes.data() + 5, suffix, sizeof(suffix)) != 0) return false;
    int32_t offset = 0;
    std::memcpy(&offset, bytes.data() + 1, sizeof(offset));
    return relativeTarget(site, offset, target);
}

// The documented .nvi adapter is a single RIP-relative indirect tail jump.
// Resolve the address of its IAT slot, not the pointer stored in that slot.
inline bool nativeIatTarget(const NativeStub& bytes, uintptr_t site, uintptr_t& slot) {
    if (bytes[0] != 0xff || bytes[1] != 0x25 ||
        site == (std::numeric_limits<uintptr_t>::max)()) return false;
    int32_t offset = 0;
    std::memcpy(&offset, bytes.data() + 2, sizeof(offset));
    return relativeTarget(site + 1, offset, slot) && slot != site && (slot & 7u) == 0;
}

inline bool relayTarget(const Relay& bytes, uintptr_t relay, uintptr_t& target) {
    constexpr uint8_t jump[]{0xff, 0x25, 0, 0, 0, 0};
    if (std::memcmp(bytes.data(), jump, sizeof(jump)) != 0) return false;
    uint64_t address = 0;
    std::memcpy(&address, bytes.data() + sizeof(jump), sizeof(address));
    if (!address || address == relay || address > (std::numeric_limits<uintptr_t>::max)()) return false;
    target = static_cast<uintptr_t>(address);
    return true;
}

struct Release {
    uint64_t bytes;
    const char* sha256;
    const char* label;
};

// Exact release executable hashes from GTAHub's published checksums, not a name
// or folder test. Both universal and Zen 5 variants use the documented hook.
inline constexpr Release releases[]{
    {37985792, "b5c223483973cadf346830588501bda7d236e008aa8fbc70b55db7ea39efda3d", "0.8.1 universal"},
    {38136320, "cde07a26fa27976267251d26699509898adb6dcdcd6ea228aff314637f8909b7", "0.8.1 Zen 5"},
    {37841920, "12c17dc434baf0dc7b891d3336075752ce72767dcef81ea2d850ec0432a64ed9", "0.8.0 universal"},
    {37838848, "032ca7aa7d118c8392d05cdcaa59ed08389288f4f6a6790c42bce768465b6ac7", "0.8.0 Zen 5"},
};
inline const Release* knownRelease(uint64_t size, const char* sha) {
    if (!sha) return nullptr;
    for (const auto& release : releases)
        if (size == release.bytes && std::strcmp(sha, release.sha256) == 0) return &release;
    return nullptr;
}
}
