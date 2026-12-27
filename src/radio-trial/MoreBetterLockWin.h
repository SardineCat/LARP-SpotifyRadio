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

// Native-VI 0.9.1 generates its own main executable from the user's title.
// It cannot be identified by the hosted runner's published file hash.
// Validate the mapped Cut 10 layout and the *named* HAL export instead.
template<class T>
inline bool readValue(uintptr_t address, T& value) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                             &value, sizeof(value), &got) && got == sizeof(value);
}

inline bool imageRegion(uintptr_t base, uintptr_t address, size_t length, bool code) {
    MEMORY_BASIC_INFORMATION info{};
    if (!length || !VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) ||
        info.State != MEM_COMMIT || info.Type != MEM_IMAGE ||
        info.AllocationBase != reinterpret_cast<const void*>(base)) return false;
    if (code ? info.Protect != PAGE_EXECUTE_READ :
               (info.Protect != PAGE_READONLY && info.Protect != PAGE_READWRITE &&
                info.Protect != PAGE_WRITECOPY)) return false;
    const auto start = reinterpret_cast<uintptr_t>(info.BaseAddress);
    return address >= start && address - start < info.RegionSize &&
           length <= info.RegionSize - (address - start);
}

struct NativeViImage {
    uintptr_t base = 0;
    uint32_t size = 0;
    std::vector<IMAGE_SECTION_HEADER> sections;

    bool load(uintptr_t image) {
        base = image;
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 nt{};
        if (!image || !imageRegion(image, image, sizeof(dos), false) || !readValue(image, dos) ||
            dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < static_cast<LONG>(sizeof(dos)) ||
            dos.e_lfanew > 0x100000 || image > (std::numeric_limits<uintptr_t>::max)() - 0x200000u) return false;
        const auto ntAddress = image + static_cast<uintptr_t>(dos.e_lfanew);
        if (!imageRegion(image, ntAddress, sizeof(nt), false) || !readValue(ntAddress, nt) ||
            nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64) ||
            !nt.FileHeader.NumberOfSections || nt.FileHeader.NumberOfSections > 96) return false;
        size = nt.OptionalHeader.SizeOfImage;
        const auto end = static_cast<uint64_t>(dos.e_lfanew) + sizeof(nt) +
                         static_cast<uint64_t>(nt.FileHeader.NumberOfSections) * sizeof(IMAGE_SECTION_HEADER);
        if (!size || size > (std::numeric_limits<uintptr_t>::max)() - image ||
            end > nt.OptionalHeader.SizeOfHeaders || nt.OptionalHeader.SizeOfHeaders > size) return false;
        sections.resize(nt.FileHeader.NumberOfSections);
        const auto sectionAddress = ntAddress + sizeof(nt);
        SIZE_T got = 0;
        const auto bytes = sections.size() * sizeof(IMAGE_SECTION_HEADER);
        return imageRegion(image, sectionAddress, bytes, false) &&
               ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(sectionAddress),
                                 sections.data(), bytes, &got) && got == bytes;
    }

    const IMAGE_SECTION_HEADER* section(const char* name, uint32_t flags) const {
        const auto length = std::strlen(name);
        if (length > IMAGE_SIZEOF_SHORT_NAME) return nullptr;
        const IMAGE_SECTION_HEADER* found = nullptr;
        for (const auto& s : sections) {
            if (std::memcmp(s.Name, name, length) != 0 ||
                (length < IMAGE_SIZEOF_SHORT_NAME && s.Name[length] != 0)) continue;
            if (found || s.Characteristics != flags || !s.VirtualAddress || (s.VirtualAddress & 0xfffu) ||
                !s.Misc.VirtualSize || s.VirtualAddress >= size ||
                s.Misc.VirtualSize > size - s.VirtualAddress) return nullptr;
            found = &s;
        }
        return found;
    }

    bool contains(const IMAGE_SECTION_HEADER* s, uintptr_t address, size_t length) const {
        if (!s || !length || address < base || address - base < s->VirtualAddress) return false;
        const auto offset = address - base - s->VirtualAddress;
        return offset < s->Misc.VirtualSize && length <= s->Misc.VirtualSize - offset;
    }
};

inline bool verifiedNativeViTarget(uintptr_t site, uintptr_t target) {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (!base || site < base || site - base != 0x4b40) return false;
    NativeViImage image;
    if (!image.load(base)) return false;
    const auto* text = image.section(".text", 0x60000020);
    const auto* nvi = image.section(".nvi", 0x60000020);
    const auto* iats = image.section(".nvid", 0xc0000040);
    const auto* boot = image.section(".nvbc", 0xc0000040);
    // Exact retail text extent and Cut 10c boot cells, as verified by baked_v2.rs.
    constexpr uint32_t bootLength = 1216 + 65535 * 8;
    if (!text || text->VirtualAddress != 0x1000 || text->Misc.VirtualSize != 0x5f3f966 ||
        !boot || boot->Misc.VirtualSize != bootLength || !image.contains(text, site, Entry{}.size()) ||
        !imageRegion(base, site, Entry{}.size(), true)) return false;
    std::array<uint8_t, 44> bootHeader{};
    constexpr uint32_t expectedBoot[]{1,bootLength,64,32,35,1216,65535,8,1};
    const auto bootAddress = base + boot->VirtualAddress;
    if (!imageRegion(base, bootAddress, bootHeader.size(), false) ||
        !readValue(bootAddress, bootHeader) || std::memcmp(bootHeader.data(), "NVIBC001", 8) != 0 ||
        std::memcmp(bootHeader.data() + 8, expectedBoot, sizeof(expectedBoot)) != 0) return false;
    NativeStub stub{};
    uintptr_t slot = 0, resolved = 0;
    if (!image.contains(nvi, target, stub.size()) || !imageRegion(base, target, stub.size(), true) ||
        !readValue(target, stub) || !nativeIatTarget(stub, target, slot) ||
        !image.contains(iats, slot, sizeof(resolved)) || !imageRegion(base, slot, sizeof(resolved), false) ||
        !readValue(slot, resolved) || !resolved) return false;
    // No arbitrary second hop: the resolved import must be the exact lock
    // export in an already loaded HAL image (no library is loaded or modified).
    for (const auto* name : {L"larp_hal.dll", L"native_vi_hal.dll"}) {
        const auto hal = GetModuleHandleW(name);
        if (!hal) continue;
        const auto fn = GetProcAddress(hal, "cut10_hooks_critical_lock_hook_4b40");
        MEMORY_BASIC_INFORMATION info{};
        if (fn && resolved == reinterpret_cast<uintptr_t>(fn) &&
            executableRegion(resolved, 1, info) && info.Type == MEM_IMAGE &&
            info.AllocationBase == reinterpret_cast<void*>(hal)) return true;
    }
    return false;
}

enum class Status { UnrecognizedEntry, UnknownHost, InvalidTarget, Verified, InvalidNativeViTarget, VerifiedNativeVi };
inline Status verify(uintptr_t site) {
    Entry entry{};
    SIZE_T got = 0;
    uintptr_t target = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(site), entry.data(), entry.size(), &got) ||
        got != entry.size()) return Status::UnrecognizedEntry;
    if (nativeEntryTarget(entry, site, target))
        return verifiedNativeViTarget(site, target) ? Status::VerifiedNativeVi : Status::InvalidNativeViTarget;
    if (!entryTarget(entry, site, target)) return Status::UnrecognizedEntry;
    if (!identifyHost()) return Status::UnknownHost;
    if (!checkedHostTarget(target)) return Status::InvalidTarget;
    return Status::Verified;
}
}
