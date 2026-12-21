#include "../src/radio-trial/MoreBetterLock.h"
#include "../src/radio-trial/SonyTouch.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace more_better_lock;
    const Entry good{0xe9, 0x20, 0, 0, 0, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0x8b, 0x69, 0x1c, 0x48};
    uintptr_t target = 0;
    assert(entryTarget(good, 0x1000, target) && target == 0x1025);
    auto bad = good;
    bad[0] = 0x90; assert(!entryTarget(bad, 0x1000, target));
    bad = good; bad[6] = 0x90; assert(!entryTarget(bad, 0x1000, target));
    bad = good; bad[15] = 0; assert(!entryTarget(bad, 0x1000, target));
    bad = good; bad[1] = 0xfb; bad[2] = bad[3] = bad[4] = 0xff;
    assert(!entryTarget(bad, 0x1000, target)); // self-loop
    assert(relativeTarget(0x1000, -0x10, target) && target == 0xff5);
    assert(!relativeTarget(0x10, -0x20, target));
    assert(!relativeTarget(UINTPTR_MAX - 4, 0, target));
    assert(!relativeTarget(UINTPTR_MAX - 5, 1, target));
    Relay relay{0xff, 0x25, 0, 0, 0, 0, 0x78, 0x56, 0x34, 0x12, 0, 0, 0, 0};
    assert(relayTarget(relay, 0x1000, target) && target == 0x12345678);
    assert(!relayTarget(relay, 0x12345678, target));
    relay[2] = 1; assert(!relayTarget(relay, 0x1000, target));
    for (const auto& release : releases) {
        assert(knownRelease(release.bytes, release.sha256) == &release);
        assert(!knownRelease(release.bytes + 1, release.sha256));
        assert(!knownRelease(release.bytes, "unverified"));
    }
    using controller_track::sonySwipeMode;
    using Mode=controller_track::SonySwipeMode;
    // Legacy runner still requires explicit map mode. No unknown-host bypass.
    for (bool map : {false,true}) {
        assert(sonySwipeMode(false,false,map)==Mode::Disabled);
        assert(sonySwipeMode(false,true,map)==Mode::Disabled);
        assert(sonySwipeMode(true,false,map)==(map?Mode::LegacyMap:Mode::RequiresMap));
        assert(sonySwipeMode(true,true,map)==Mode::MoreBetter);
    }
    // All four verified releases qualify; invalid size/hash never does.
    for (const auto& release : releases) {
        assert(sonySwipeMode(true,knownRelease(release.bytes,release.sha256)!=nullptr,false)==Mode::MoreBetter);
        assert(sonySwipeMode(true,knownRelease(release.bytes,"unverified")!=nullptr,false)==Mode::RequiresMap);
    }
    std::puts("More Better lock signature, relay, release identity and Sony swipe routing checks passed.");
}
