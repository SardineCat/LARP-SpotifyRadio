// LARP native-loader prototype. New runtime entry; no archive or save writes.
#include <windows.h>
#include <xinput.h>
#include <mmsystem.h>
#include "../spatial-radio/PortablePower.h"
#include "../spatial-radio/VehiclePlayback.h"
#include "../spatial-radio/PortableVolume.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <thread>

extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE, void (*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) BOOL nativeExists(uint64_t);
__declspec(dllimport) void nativeInit(uint64_t);
__declspec(dllimport) void nativePush64(uint64_t);
__declspec(dllimport) uint64_t* nativeCall();
__declspec(dllimport) void logLine(const char*);
__declspec(dllimport) void showNotification(const char*);
}

#include "DesktopBridge.h"
#include "../spatial-radio/VehiclePosition.h"
#include "../spatial-radio/SpatialSettings.h"
#include "../spatial-radio/OnFoot.h"
namespace {
constexpr uint32_t xboxBuild = 1794606036;
constexpr uint32_t ytMusicKey = 0x8aa15692; // WKTT
constexpr uint32_t ytMusicIndex = 20;
uintptr_t replacementStation = 0;
constexpr uint32_t templateKey = 0xc774fde1;
constexpr uint32_t templateCategory = 0x10;
constexpr uint32_t templateTracks = 0;
constexpr size_t templateSize = 80;
constexpr uint32_t noStation = 255;
constexpr uint32_t stockCount = 141;
constexpr uint32_t stockUnlocked = 22;
constexpr uint32_t categoryMask = 0x3c;

constexpr uintptr_t managerGlobal = 0xab5cdf8;
constexpr uintptr_t nativeLock = 0xaad44e0;
constexpr uintptr_t enterLockCode = 0x4b40;
constexpr uintptr_t leaveLockCode = 0x4d9dab0;
constexpr uintptr_t stationAllocator = 0x4f97130;
constexpr uintptr_t stationConstructor = 0x1984410;
constexpr uintptr_t stationInitializer = 0x242ecb0;
constexpr size_t tableOffset = 0x40;
constexpr size_t tableCountOffset = 0x840;
constexpr size_t unlockedOffset = 0x964;
constexpr size_t tableCapacity = (tableCountOffset - tableOffset) / sizeof(uintptr_t);
static_assert(stockCount + 1 <= tableCapacity);
constexpr size_t stationMetadataOffset = 0x360;
constexpr size_t metadataFlagsOffset = 1;
constexpr size_t metadataKeyOffset = 8;
constexpr size_t metadataOrderOffset = 12;
constexpr size_t metadataTrackCountOffset = 0x3c;
constexpr size_t stationSize = 0x660;
constexpr uint64_t countNative = 0xAF1FE2180E9DF134ull;
constexpr uint64_t indexNative = 0x3F95236C1750883Bull;
constexpr uint64_t nameNative = 0xFB9357464D7135EAull;
constexpr uint64_t retuningNative = 0xB5DEB19A5EAE58C6ull;
constexpr uint64_t pedNative = 0x6471F11FF69D8A77ull;
constexpr uint64_t seatedNative = 0x124601077D955A79ull;

template <class T>
bool read(uintptr_t address, T& result) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                                         &result, sizeof(result), &got) && got == sizeof(result);
}

template <size_t N>
bool matches(uintptr_t address, const uint8_t (&wanted)[N]) {
    uint8_t actual[N]{};
    return read(address, actual) && std::memcmp(actual, wanted, N) == 0;
}

#include "MetadataPreview.h"

bool supported(uintptr_t base) {
    constexpr uint8_t count[]{0x48,0x8b,0x05,0x61,0x4a,0xf5,0x05,0x8b,0x80,0x64,0x09,0,0,0xc3};
    constexpr uint8_t lookup[]{0x39,0x91,0x40,0x08,0,0,0x76,0x08,0x89,0xd0,0x48,0x8b,0x44,0xc1,0x40,0xc3,0x31,0xc0,0xc3};
    constexpr uint8_t allocate[]{0xba,0x10,0,0,0,0xe9,0x36,0x50,0xe0,0xff};
    constexpr uint8_t construct[]{0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x38,0xc5,0xf8,0x29,0x74,0x24,0x20,0x48,0x89,0xd7,0x48,0x89,0xce,0xe8};
    constexpr uint8_t initialize[]{0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x80,0,0,0,0xc5,0xf9,0x7f,0x7c,0x24,0x70,0xc5};
    constexpr uint8_t append[]{0x48,0x63,0x87,0x40,0x08,0,0,0x8d,0x48,0x01,0x89,0x8f,0x40,0x08,0,0,0x4c,0x89,0x64,0xc7,0x40};
    constexpr uint8_t enter[]{0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xec,0x28,0x8b,0x69,0x1c,0x48};
    constexpr uint8_t leave[]{0x48,0x8b,0x01,0xff,0x49,0x10,0x75,0x2a,0x49,0xb8,0,0,0,0,0xff,0xff};
    return base && getGameVersion() == xboxBuild &&
        matches(base + 0x4c08390, count) && matches(base + 0x5335960, lookup) &&
        matches(base + stationAllocator, allocate) && matches(base + stationConstructor, construct) &&
        matches(base + stationInitializer, initialize) && matches(base + 0x19843c9, append) &&
        matches(base + enterLockCode, enter) && matches(base + leaveLockCode, leave) &&
        nativeExists(countNative) && nativeExists(indexNative) && nativeExists(nameNative) &&
        nativeExists(retuningNative) && nativeExists(pedNative) && nativeExists(seatedNative);
}

#include "PauseSignal.h"

uint32_t call(uint64_t id) {
    nativeInit(id);
    return static_cast<uint32_t>(nativeCall()[0]);
}

uint32_t selectedName(uint32_t index) {
    nativeInit(nameNative);
    nativePush64(index);
    return static_cast<uint32_t>(nativeCall()[0]);
}

using LockRoutine = void (*)(void*);
using Allocate = void* (*)(size_t);
using Construct = void* (*)(void*, const void*);
using Initialize = void (*)(void*);

class RadioLock {
public:
    explicit RadioLock(uintptr_t base)
        : release(reinterpret_cast<LockRoutine>(base + leaveLockCode)),
          object(reinterpret_cast<void*>(base + nativeLock)) {
        reinterpret_cast<LockRoutine>(base + enterLockCode)(object);
    }
    ~RadioLock() { release(object); }
    RadioLock(const RadioLock&) = delete;
    RadioLock& operator=(const RadioLock&) = delete;
private:
    LockRoutine release;
    void* object;
};

struct MetadataHeader {
    uint32_t flags;
    uint32_t key;
    uint32_t order;
};

bool readHeader(uintptr_t station, uintptr_t& address, MetadataHeader& out) {
    uint8_t classId = 0;
    return read(station + stationMetadataOffset, address) && address &&
        read(address, classId) && classId == 0x10 &&
        read(address + metadataFlagsOffset, out.flags) &&
        read(address + metadataKeyOffset, out.key) &&
        read(address + metadataOrderOffset, out.order);
}

template <class T>
void store(void* address, size_t offset, const T& value) {
    std::memcpy(static_cast<uint8_t*>(address) + offset, &value, sizeof(value));
}

bool replaceWktt(uintptr_t base, uintptr_t manager) {
    RadioLock guard(base);
    uintptr_t currentManager = 0;
    uint32_t total = 0, unlocked = 0;
    std::array<uintptr_t, stockCount> stations{};
    if (!read(base + managerGlobal, currentManager) || currentManager != manager) {
        logLine("[RadioTrial] Radio manager changed while entering the native lock.");
        return false;
    }
    if (!read(manager + tableCountOffset, total) || total != stockCount ||
        !read(manager + unlockedOffset, unlocked) || unlocked != stockUnlocked) {
        logLine("[RadioTrial] Station counts changed while entering the native lock.");
        return false;
    }
    if (!read(manager + tableOffset, stations)) {
        logLine("[RadioTrial] Could not read the active station pointers.");
        return false;
    }

    std::array<uint8_t, templateSize> descriptor{};
    uintptr_t templateAddress = 0;
    uint32_t order = 0;
    for (uint32_t i = 0; i < total; ++i) {
        uintptr_t data = 0;
        MetadataHeader header{};
        if (!stations[i] || !readHeader(stations[i], data, header) || (header.key == ytMusicKey) != (i == ytMusicIndex) ||
            (i < unlocked && (header.flags & categoryMask) != 0)) {
            char detail[160]{};
            std::snprintf(detail, sizeof(detail),
                "[RadioTrial] Registry identity/category check failed: index=%u key=%08x flags=%08x.",
                i, header.key, header.flags);
            logLine(detail);
            return false;
        }
        if (i == ytMusicIndex) order = header.order;
        if (header.key == templateKey && (header.flags & categoryMask) == templateCategory) {
            uint32_t tracks = UINT32_MAX;
            if (read(data + metadataTrackCountOffset, tracks) && tracks == templateTracks &&
                read(data, descriptor)) {
                templateAddress = data;
            }
        }
    }
    if (!templateAddress || order != 22000) return false;

    // Keep our descriptor alive until process exit, including after script reload.
    void* metadata = VirtualAlloc(nullptr, descriptor.size(), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!metadata) return false;
    std::memcpy(metadata, descriptor.data(), descriptor.size());
    uint32_t flags = 0;
    std::memcpy(&flags, descriptor.data() + metadataFlagsOffset, sizeof(flags));
    flags &= ~categoryMask; // use the same broadcast category as the 22 originals
    store(metadata, metadataFlagsOffset, flags);
    store(metadata, metadataKeyOffset, ytMusicKey);
    store(metadata, metadataOrderOffset, order);

    void* station = reinterpret_cast<Allocate>(base + stationAllocator)(stationSize);
    if (!station) {
        VirtualFree(metadata, 0, MEM_RELEASE);
        return false;
    }
    reinterpret_cast<Construct>(base + stationConstructor)(station, metadata);
    reinterpret_cast<Initialize>(base + stationInitializer)(station);

    auto* table = reinterpret_cast<uintptr_t*>(manager + tableOffset);
    replacementStation = reinterpret_cast<uintptr_t>(station);
    table[ytMusicIndex] = replacementStation;
    return true;
}

[[maybe_unused]] bool isSeated() {
    nativeInit(pedNative);
    const auto* cells = nativeCall();
    const auto first = cells[0], second = cells[1];
    if (!first && !second) return false;
    nativeInit(seatedNative);
    nativePush64(first);
    nativePush64(second);
    return (nativeCall()[0] & 0xff) != 0;
}

constexpr uintptr_t resolveRadioEntity = 0x350170;
constexpr uintptr_t resolveEntityReceiver = 0x1be5130;
constexpr uintptr_t vehicleRadioCanPlay = 0x51235f0;
constexpr uintptr_t vehicleEngineAudioBit = 0x260400;

struct EntryRadioSample {
    int engineAudio = -1;
    int receiverEnabled = -1;
    int powerRequest = -1;
    int stockCanPlay = -1;
    uint32_t stationKey = 0;
    bool ytMusicReceiver = false;
    bool receiverAllowed = false;
};

bool receiverSupported(uintptr_t base) {
    constexpr uint8_t entity[]{0x56,0x48,0x83,0xec,0x20,0xe8,0x56,0x71,0x0e,0x00};
    constexpr uint8_t receiver[]{0x0f,0xb6,0x41,0x30,0x49,0x89,0xc8,0x83,0xf8,0x02,0x75,0x08};
    constexpr uint8_t enabled[]{0x8a,0x80,0xd7,0x03,0,0};
    constexpr uint8_t station[]{0x48,0x8b,0x80,0xc0,0x01,0,0,0x48,0x85,0xc0};
    return matches(base + resolveRadioEntity, entity) && matches(base + resolveEntityReceiver, receiver) &&
           matches(base + 0x4c083d2, enabled) && matches(base + 0x4c087fe, station);
}

bool vehicleRadioPowerSupported(uintptr_t base) {
    constexpr uint8_t stockCall[]{0xe8,0x6b,0xe0,0x0c,0x05,0x84,0xc0,0x74,0x38};
    constexpr uint8_t predicate[]{0x56,0x57,0x48,0x83,0xec,0x28,0x48,0x85,0xc9,0x74,0x3f};
    constexpr uint8_t powerPath[]{0x8b,0x80,0x00,0x02,0x00,0x00,0x85,0xc0,0x0f,0x45,0xf8};
    return matches(base + 0x55580, stockCall) && matches(base + vehicleRadioCanPlay, predicate) &&
           matches(base + 0x5123651, powerPath);
}

bool ytMusicReceiverOn(uintptr_t base, const vehicle_position::Entity& handle, bool& off,
                       bool seated, bool canCheckVehiclePower, bool canReadEngineAudio,
                       bool& powerSuppressed, EntryRadioSample& sample) {
    // These are the same read-only lookups used by the title's per-entity radio query.
    RadioLock guard(base);
    uintptr_t manager = 0;
    if (!read(base + managerGlobal, manager) || !manager) return false;
    using ResolveEntity = uintptr_t (*)(const vehicle_position::Entity*);
    using ResolveReceiver = uintptr_t (*)(uintptr_t);
    const auto entity = reinterpret_cast<ResolveEntity>(base + resolveRadioEntity)(&handle);
    if (!entity) return false;
    using Query = uint8_t (*)(uintptr_t);
    if (seated && canReadEngineAudio) {
        sample.engineAudio = reinterpret_cast<Query>(base + vehicleEngineAudioBit)(entity) != 0;
    }
    if (seated && canCheckVehiclePower) {
        sample.stockCanPlay = reinterpret_cast<Query>(base + vehicleRadioCanPlay)(entity) != 0;
    }
    const auto receiver = reinterpret_cast<ResolveReceiver>(base + resolveEntityReceiver)(entity);
    uint8_t enabled = 0;
    if (!receiver || !read(receiver + 0x3d7, enabled)) return false;
    sample.receiverEnabled = enabled;
    uint32_t powerRequest = 0;
    if (seated && read(receiver + 0x200, powerRequest) && powerRequest <= 2) {
        sample.powerRequest = static_cast<int>(powerRequest);
    }
    off = enabled != 1;
    uintptr_t station = 0, descriptor = 0;
    uint32_t key = 0;
    const bool hasStation = read(receiver + 0x1c0, station) && station &&
        read(station + stationMetadataOffset, descriptor) && descriptor &&
        read(descriptor + metadataKeyOffset, key);
    if (hasStation) sample.stationKey = key;
    sample.ytMusicReceiver = hasStation && station == replacementStation && key == ytMusicKey;
    if (off || !sample.ytMusicReceiver) return false;
    if (seated) {
        // The station and enabled flag can be retained while the stock
        // receiver is unable to emit. Require a definite positive sample.
        powerSuppressed = sample.stockCanPlay != 1;
    } else if (canCheckVehiclePower) {
        powerSuppressed = !reinterpret_cast<Query>(base + vehicleRadioCanPlay)(entity);
    }
    sample.receiverAllowed = !powerSuppressed;
    return sample.receiverAllowed;
}

SpatialBridge* startSpatial() {
    const auto pid = std::to_wstring(GetCurrentProcessId());
    const auto name = L"Local\\LarpYTMusicSpatial-" + pid;
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                        sizeof(SpatialBridge), name.c_str());
    if (!mapping) return nullptr;
    if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(mapping); return nullptr; }
    auto* bridge = static_cast<SpatialBridge*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(SpatialBridge)));
    wchar_t modulePath[MAX_PATH]{};
    const auto length = GetModuleFileNameW(radioModule, modulePath, MAX_PATH);
    if (bridge && length && length < MAX_PATH) {
        const std::wstring full(modulePath, length);
        const auto slash = full.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            const auto executable = full.substr(0, slash) + L"\\YTMusicSpatialAudio.exe";
            auto command = L"\"" + executable + L"\" " + pid;
            STARTUPINFOW startup{sizeof(STARTUPINFOW)};
            PROCESS_INFORMATION process{};
            if (CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                               nullptr, nullptr, &startup, &process)) {
                CloseHandle(process.hThread);
                CloseHandle(process.hProcess);
                return bridge;
            }
        }
    }
    if (bridge) UnmapViewOfFile(bridge);
    CloseHandle(mapping);
    return nullptr;
}

ytmusic_radio::FootMode footShortcut() {
    using ytmusic_radio::FootMode;
    static FootMode previous=FootMode::Off;
    DWORD owner=0;
    const auto window=GetForegroundWindow();
    if (window) GetWindowThreadProcessId(window,&owner);
    FootMode down=FootMode::Off;
    if (owner==GetCurrentProcessId() && (GetAsyncKeyState(VK_CONTROL)&0x8000) &&
        (GetAsyncKeyState(VK_SHIFT)&0x8000)) {
        if (GetAsyncKeyState('H')&0x8000) down=FootMode::Headgear;
        else if (GetAsyncKeyState('P')&0x8000) down=FootMode::Portable;
    }
    const auto command=previous==FootMode::Off?down:FootMode::Off;
    previous=down;
    return command;
}

// XInput south button or the native PlayStation HID Cross mapping.
// Poll only during a portable selection and never send controller events.
int portableButton() {
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if (pid!=GetCurrentProcessId()) return 0;
    static DWORD pad=4;
    static UINT sony=UINT_MAX;
    static ULONGLONG scan=0;
    const auto now=GetTickCount64();
    XINPUT_STATE state{};
    if (now>=scan) {
        scan=now+3000; pad=4; sony=UINT_MAX;
        for(DWORD i=0;i<4;++i)
            if(XInputGetState(i,&state)==ERROR_SUCCESS){pad=i;break;}
        if(pad==4) for(UINT i=0;i<joyGetNumDevs();++i) {
            JOYCAPSW caps{};
            if(joyGetDevCapsW(i,&caps,sizeof(caps))==JOYERR_NOERROR &&
               (caps.wMid==0x054c || wcsstr(caps.szPname,L"Wireless Controller") ||
                wcsstr(caps.szPname,L"DualSense"))) {sony=i;break;}
        }
    }
    if(pad<4 && XInputGetState(pad,&state)==ERROR_SUCCESS)
        return (state.Gamepad.wButtons & XINPUT_GAMEPAD_A)?11:10;
    JOYINFOEX info{};info.dwSize=sizeof(info);info.dwFlags=JOY_RETURNBUTTONS;
    if(sony!=UINT_MAX && joyGetPosEx(sony,&info)==JOYERR_NOERROR)
        return (info.dwButtons & JOY_BUTTON2)?21:20;
    return 0;
}

void trial() {
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!supported(base)) {
        logLine("[RadioTrial] Build/signature check failed. Registry unchanged.");
        return;
    }
    if (!vehicle_position::available() || !receiverSupported(base)) {
        logLine("[RadioSpatial] Camera, vehicle or receiver check failed.");
        return;
    }
    auto* spatial = startSpatial();
    if (!spatial) {
        logLine("[RadioSpatial] Could not launch spatial audio helper.");
        return;
    }
    vehicle_position::Emitter emitter;
    using ytmusic_radio::FootMode;
    ytmusic_radio::OnFoot foot;
    ytmusic_radio::PortableSelector portable;
    PortablePower power;
    VehiclePlayback vehiclePlayback;
    int previousPad=-1;
    int appliedVolume=-1;
    const bool padFallback=GetFileAttributesW((moduleDirectory(radioModule)+L"YTMusicRadio.pad.disabled").c_str())==INVALID_FILE_ATTRIBUTES;
    ytmusic_radio::Position portableAnchor{};
    const bool allowFoot=GetFileAttributesW((moduleDirectory(radioModule)+L"YTMusicRadio.onfoot.disabled").c_str())==INVALID_FILE_ATTRIBUTES;
    constexpr uint64_t onFootNative=0x4C80A64DFE011982ull;
    const bool hasOnFoot=allowFoot && nativeExists(onFootNative);
    std::array<int64_t,12> lastFoot{{-1}};
    bool stoppedPortable=false;
    constexpr uint8_t cameraFrameSignature[]{
        0xc5,0xf9,0x6f,0x15,0xd8,0x11,0xe2,0x04,0xc5,0xfc,0x10,0x05,0xb0,0x11,0xe2,0x04,
        0xc5,0xfc,0x10,0x1d,0x98,0x11,0xe2,0x04
    };
    const bool hasCameraFrame = matches(base + vehicle_position::cameraFrameCode, cameraFrameSignature);
    if (!hasCameraFrame) logLine("[RadioSpatial] Camera transform unavailable. Exterior pan is centered.");
    const auto readCamera = [base, hasCameraFrame] {
        vehicle_position::CameraFrame frame{};
        if (hasCameraFrame) {
            // Match the game's camera native, which holds this lock around the accessor.
            RadioLock guard(base);
            using GetFrame = void (*)(vehicle_position::CameraFrame*);
            reinterpret_cast<GetFrame>(base + vehicle_position::cameraFrameCode)(&frame);
        }
        return frame;
    };
    bool lastReceiverOff = false;
    bool lastPowerSuppressed = false;
    const bool canCheckVehiclePower = vehicleRadioPowerSupported(base);
    constexpr uint8_t engineBitSignature[]{
        0x8a,0x40,0x10,0x24,0x04,0xc0,0xe8,0x02
    };
    const bool canReadEngineAudio = matches(base + 0x260419, engineBitSignature);
    if (!canCheckVehiclePower) logLine("[RadioSpatial] Vehicle radio power predicate unavailable.");
    const float radioRange = ytmusic_radio::SpatialSettings::load(radioModule).range;
    constexpr uint64_t dialogueNative = 0x0FE6A1905D353621ull;
    constexpr uint64_t cinematicNative = 0xCE552407408387F8ull;
    const bool canReadDialogue = nativeExists(dialogueNative) != FALSE;
    const bool canReadCinematic = nativeExists(cinematicNative) != FALSE;
    logLine(canReadDialogue && canReadCinematic ? "[RadioSpatial] Dialogue and cinematic signals available."
                                               : "[RadioSpatial] A dialogue or cinematic signal is unavailable.");

    logLine("[RadioTrial] Armed. Waiting for the original registry and no active station.");
    for (;;) {
        uintptr_t manager = 0;
        uint32_t total = 0;
        if (read(base + managerGlobal, manager) && manager &&
            read(manager + tableCountOffset, total) && total == stockCount &&
            call(countNative) == stockUnlocked && call(indexNative) == noStation) {
            if (selectedName(ytMusicIndex) != ytMusicKey || !replaceWktt(base, manager)) {
                logLine("[RadioTrial] Registration refused; no entry published.");
                return;
            }
            break;
        }
        scriptWait(250);
    }

    char message[128]{};
    std::snprintf(message, sizeof(message), "[RadioTrial] Replaced WKTT at runtime (0x%08x), index %u, native unlocked=%u.",
                  ytMusicKey, ytMusicIndex, call(countNative));
    logLine(message);
    if (!metadata_preview::install(base)) {
        logLine("[YTMusicMetadataPreview] Native UI verification failed.");
    } else if (!metadata_preview::installUiPass(base)) {
        logLine("[YTMusicMetadataPreview] Live refresh unavailable on this executable.");
    }
    auto* bridge = startDesktop();
    metadata_preview::desktop.store(bridge, std::memory_order_release);
    if (!bridge) logLine("[RadioTrial] YTMusic desktop audio is unavailable.");
    if (bridge && pause_signal::supported(base)) {
        try {
            std::thread(pause_signal::run, base, bridge).detach();
        } catch (...) {
            logLine("[RadioTrial] Could not start pause synchronization.");
        }
    }
    LONG displayedSequence = 0;
    bool wasSelected = false;
    bool wasSeated = false;
    uint32_t lastStationIndex = noStation;
    std::array<int64_t, 11> previousEntryState{};
    for (;;) {
        const uint32_t index = call(indexNative);
        const bool selected = index == ytMusicIndex && selectedName(index) == ytMusicKey;
        const bool seated = isSeated();
        bool receiverOff = false;
        bool powerSuppressed = false;
        EntryRadioSample sample;
        const bool retuning = (call(retuningNative) & 0xff) != 0;
        auto gain = emitter.update(seated, selected, retuning, radioRange, receiverOff,
            [&](const auto& vehicle, bool& off) {
                return ytMusicReceiverOn(base, vehicle, off, seated, canCheckVehiclePower, canReadEngineAudio,
                    powerSuppressed, sample);
            }, readCamera);
        const auto shortcut=allowFoot?footShortcut():FootMode::Off;
        const auto oldMode=foot.current();
        const bool wasPortable=portable.active();
        int veto=metadata_preview::portableVeto.load();
        bool eligible=false;
        ytmusic_radio::Position here{};
        if (allowFoot && !seated) {
            const auto ped=vehicle_position::call<vehicle_position::Entity>(vehicle_position::player);
            eligible=ped && (!hasOnFoot || (vehicle_position::call<uint32_t>(onFootNative,ped.a,ped.b)&0xff));
            const bool label=metadata_preview::previewSlot.load()!=UINT32_MAX;
            const bool candidate=hasOnFoot && eligible && index==noStation && label && veto!=1 && oldMode==FootMode::Off;
            const auto now=GetTickCount64();
            const auto layout=metadata_preview::radioLayoutTime.load();
            const auto age=layout && now>=layout?now-layout:999999ull;
            const int pad=candidate && padFallback && (!bridge || bridge->pauseStatus!=2)?portableButton():0;
            const int prompt=metadata_preview::powerPrompt.load();
            const bool restoring=candidate && power.off && power.lastPrompt==1 && prompt==2 && stoppedPortable;
            const bool blocked=power.sample(candidate,wasPortable,prompt,pad%10==1,age);
            if (candidate && (pad!=previousPad || (blocked && wasPortable))) {
                char msg[180]{};
                std::snprintf(msg,sizeof(msg),"[YTMusicPower] t=%llu pad=%d layoutAge=%llu prompt=%d blocked=%d",
                    (unsigned long long)now,pad,(unsigned long long)age,prompt,blocked);
                logLine(msg);
            }
            previousPad=candidate?pad:-1;
            if(blocked) veto=3;
            const bool preview=label && !veto;
            const bool placing=portable.update(GetTickCount64(),
                hasOnFoot && eligible && index==noStation && !retuning && oldMode==FootMode::Off,
                preview,shortcut!=FootMode::Off || (bridge && bridge->pauseStatus==2 && !portable.active()),restoring);
            if(placing && restoring)logLine("[YTMusicPower] fast resume: confirmed Turn On");
            if (eligible && (shortcut==FootMode::Portable || oldMode==FootMode::Portable || portable.active())) {
                here=vehicle_position::call<vehicle_position::Vector>(vehicle_position::coords,ped.a,ped.b,1ull).xyz();
                if (placing && !restoring) portableAnchor=here;
            }
        } else {
            power={};
            portable.update(0,false,metadata_preview::previewSlot.load()!=UINT32_MAX,true);
        }
        const bool paused=bridge && bridge->pauseStatus==2;
        if (!paused || seated) {
            // Only explicit shortcuts are allowed without the on-foot predicate.
            const auto command=portable.active() || (shortcut==FootMode::Portable && wasPortable)
                ? FootMode::Off : shortcut;
            foot.step(eligible,selected,retuning || !hasOnFoot,command,here);
        }
        const bool personal=foot.current()!=FootMode::Off || portable.active();
        const bool carPlaying=seated && selected && !retuning && !receiverOff && (gain.left>0 || gain.right>0);
        const int vehicleFlags=vehiclePlayback.step(seated,personal,carPlaying,
            receiverOff && !retuning, !retuning && index!=noStation && !selected && !sample.ytMusicReceiver);
        const bool exitMute=!seated && !personal && vehiclePlayback.suppressExterior;
        if(exitMute) gain={};
        if (wasPortable && !portable.active()) stoppedPortable=true;
        if (personal || seated || selected || gain.left>0 || gain.right>0) stoppedPortable=false;
        const bool stereo=foot.current()==FootMode::Headgear;
        if (personal) {
            const auto camera=stereo ? vehicle_position::CameraFrame{} : readCamera();
            gain=portable.active()
                ? ytmusic_radio::spatialGain(portableAnchor,here,camera.position.xyz(),camera.right.xyz(),false,true,radioRange)
                : foot.mix(here,camera.position.xyz(),camera.right.xyz(),radioRange);
            if(portable.active()){
                const int observed=metadata_preview::portableVolume.load();
                const float level=observed?observed/100.f:1.f;
                gain.left*=level; gain.right*=level;
                if(appliedVolume!=observed){
                    char msg[100]{};
                    std::snprintf(msg,sizeof(msg),"[YTMusicVolume] observed=%d applied=%d",observed,observed?observed:100);
                    logLine(msg);appliedVolume=observed;
                }
            }
            // The last car's power state does not describe this source.
            receiverOff=false;
            powerSuppressed=false;
        }
        if (allowFoot && (!seated || wasSeated!=seated)) {
            const std::array<int64_t,12> state{seated,eligible,index,selected,retuning,
                static_cast<int>(foot.current()),foot.isManual(),metadata_preview::previewSlot.load()!=UINT32_MAX,
                portable.active(),portable.waiting(),veto,stoppedPortable};
            if (state!=lastFoot || shortcut!=FootMode::Off) {
                char line[260]{};
                std::snprintf(line,sizeof(line),"[YTMusicFoot] t=%llu seat=%d foot=%d native=%d index=%u selected=%d retune=%d previewSeen=%d mode=%s manual=%d audible=%d",
                    static_cast<unsigned long long>(GetTickCount64()),seated,eligible,hasOnFoot,index,selected,retuning,
                    int(state[7]),stereo?"headgear":personal?"portable":portable.waiting()?"pending":"vehicle-only",foot.isManual(),gain.left>0||gain.right>0);
                const auto used=std::strlen(line);
                std::snprintf(line+used,sizeof(line)-used," veto=%s hardMute=%d",
                    veto==3?"portable-off":veto==2?"power-off":veto==1?"other-station":"none",stoppedPortable);
                logLine(line);lastFoot=state;
            }
        }
        if (powerSuppressed && !lastPowerSuppressed) {
            logLine(seated ? "[RadioSpatial] Stock vehicle radio predicate blocked cabin playback."
                           : "[RadioSpatial] Stock vehicle radio predicate blocked exterior playback.");
        }
        lastPowerSuppressed = powerSuppressed;
        metadata_preview::receiverOff.store(receiverOff, std::memory_order_relaxed);
        if (receiverOff != lastReceiverOff) {
            logLine(receiverOff ? "[RadioSpatial] Native receiver off; YTMusic output muted."
                                : "[RadioSpatial] Native receiver mute cleared.");
            lastReceiverOff = receiverOff;
        }
        const bool audible = gain.left > 0 || gain.right > 0;
        if (seated) {
            const std::array<int64_t, 11> state{sample.engineAudio, sample.receiverEnabled,
                sample.powerRequest, sample.stockCanPlay, sample.stationKey, index, selected,
                sample.ytMusicReceiver, sample.receiverAllowed, retuning, audible};
            if (!wasSeated || state != previousEntryState) {
                char entryLog[480]{};
                std::snprintf(entryLog, sizeof(entryLog),
                    "[RadioEntryDiag] %s lastIndex=%u engineAudio=%d receiverEnabled=%d powerRequest=%d "
                    "stockCanPlay=%d receiverKey=%08x nativeIndex=%u selected=%d ytMusicReceiver=%d allowed=%d "
                    "retuning=%d spatial=%d bridgeActive=%d Emitter::update=%s",
                    wasSeated ? "state" : "entry", lastStationIndex, sample.engineAudio, sample.receiverEnabled,
                    sample.powerRequest, sample.stockCanPlay, sample.stationKey, index, selected,
                    sample.ytMusicReceiver, sample.receiverAllowed, retuning, audible, bridge && audible,
                    audible ? "cabin_gain_1: receiverAllowed+selected+notRetuning" : "silent");
                logLine(entryLog);
                previousEntryState = state;
            }
        }
        if (index != noStation) lastStationIndex = index;
        wasSeated = seated;
        const bool dialogue = audible && canReadDialogue &&
            (vehicle_position::call<uint32_t>(dialogueNative, 0ull) & 0xff) != 0;
        const bool cinematic = audible && canReadCinematic && (call(cinematicNative) & 0xff) != 0;
        publishSpatial(*spatial, gain, seated || stereo, dialogue, cinematic, receiverOff || stoppedPortable || exitMute,
            (portable.active() && audible) || carPlaying);
        if (bridge) {
            metadata_preview::diagnosticSelected.store(selected, std::memory_order_relaxed);
            metadata_preview::queueTrackChange(*bridge, (portable.active() || (selected && (seated || personal))) && !receiverOff);
            const bool active = gain.left > 0 || gain.right > 0;
            // Bit 1 requests Play for a deliberate tune-in, not a passing car.
            const bool tuned = active && (personal || (selected && seated && !retuning && !receiverOff));
            InterlockedExchange(&bridge->active, (active ? 1 : 0) | (tuned ? 2 : 0) |
                (portable.active()?4:0) | (stoppedPortable?8:0) | vehicleFlags);
            InterlockedExchange64(&bridge->tick, static_cast<LONG64>(GetTickCount64()));
            if (active && showRadioPopups) showNowPlaying(*bridge, displayedSequence);
            else if (!selected) displayedSequence = 0;
        }
        if (selected && !wasSelected) {
            logLine("[RadioTrial] Confirmed selection: ytmusic_radio.");
            if (showRadioPopups) showNotification("YouTube Music");
        } else if (!selected && wasSelected) {
            logLine("[RadioTrial] Left ytmusic_radio.");
        }
        wasSelected = selected;
        scriptWait(50);
    }
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        radioModule = module;
        scriptRegister(module, trial);
    }
    return TRUE;
}
