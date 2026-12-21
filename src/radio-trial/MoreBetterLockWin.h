#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <vector>
#include <string>
#include "MoreBetterLock.h"

#pragma comment(lib, "bcrypt.lib")

namespace more_better_lock {
// Exact host identity for the LMB lock and touchpad routing checks. Cache the
// result for this module instance; do not read the executable on every poll.
inline const Release* identifyHost() {
    static const Release* result = []() -> const Release* {
        std::wstring path(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!length || length >= path.size()) return nullptr;
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file == INVALID_HANDLE_VALUE) return nullptr;
        LARGE_INTEGER lengthOnDisk{};
        bool sizeMatches = false;
        if (GetFileSizeEx(file, &lengthOnDisk) && lengthOnDisk.QuadPart > 0)
            for (const auto& release : releases)
                if (static_cast<uint64_t>(lengthOnDisk.QuadPart) == release.bytes) sizeMatches = true;
        if (!sizeMatches) { CloseHandle(file); return nullptr; }

        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        std::array<UCHAR, 32> digest{};
        bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0;
        // Windows 10/11 support provider-managed hash object storage.
        if (ok) ok = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
        std::vector<UCHAR> buffer(64 * 1024);
        uint64_t readTotal = 0;
        while (ok) {
            DWORD count = 0;
            ok = ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) != FALSE;
            if (!ok || count == 0) break;
            readTotal += count;
            ok = readTotal <= static_cast<uint64_t>(lengthOnDisk.QuadPart) &&
                 BCryptHashData(hash, buffer.data(), count, 0) >= 0;
        }
        if (ok) ok = readTotal == static_cast<uint64_t>(lengthOnDisk.QuadPart) &&
                     BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0;
        if (hash) BCryptDestroyHash(hash);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        CloseHandle(file);
        if (!ok) return nullptr;
        constexpr char hex[] = "0123456789abcdef";
        char text[65]{};
        for (size_t i = 0; i < digest.size(); ++i) {
            text[i * 2] = hex[digest[i] >> 4];
            text[i * 2 + 1] = hex[digest[i] & 15];
        }
        return knownRelease(readTotal, text);
    }();
    return result;
}

inline bool executableRegion(uintptr_t address, size_t length, MEMORY_BASIC_INFORMATION& info) {
    if (!address || !length || VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) != sizeof(info) ||
        info.State != MEM_COMMIT || (info.Protect != PAGE_EXECUTE_READ && info.Protect != PAGE_EXECUTE)) return false;
    const auto start = reinterpret_cast<uintptr_t>(info.BaseAddress);
    return address >= start && address - start < info.RegionSize && length <= info.RegionSize - (address - start);
}

inline bool hostCode(uintptr_t target) {
    MEMORY_BASIC_INFORMATION info{};
    return executableRegion(target, 1, info) && info.Type == MEM_IMAGE &&
           info.AllocationBase == reinterpret_cast<void*>(GetModuleHandleW(nullptr));
}

inline bool checkedHostTarget(uintptr_t target) {
    if (hostCode(target)) return true;
    // LMB may reach its hook through one read-only executable private relay.
    // Do not accept arbitrary jump chains or writable executable pages.
    MEMORY_BASIC_INFORMATION info{};
    Relay relay{};
    SIZE_T got = 0;
    uintptr_t destination = 0;
    return executableRegion(target, relay.size(), info) && info.Type == MEM_PRIVATE &&
           info.Protect == PAGE_EXECUTE_READ &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(target), relay.data(), relay.size(), &got) &&
           got == relay.size() && relayTarget(relay, target, destination) && hostCode(destination);
}

enum class Status { UnrecognizedEntry, UnknownHost, InvalidTarget, Verified };
inline Status verify(uintptr_t site) {
    Entry entry{};
    SIZE_T got = 0;
    uintptr_t target = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(site), entry.data(), entry.size(), &got) ||
        got != entry.size() || !entryTarget(entry, site, target)) return Status::UnrecognizedEntry;
    if (!identifyHost()) return Status::UnknownHost;
    if (!checkedHostTarget(target)) return Status::InvalidTarget;
    return Status::Verified;
}
}
