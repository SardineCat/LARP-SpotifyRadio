# 2.1.0-alpha.6 — More Better TTAS lock compatibility

Alpha.5's in-game log established that the ASI loaded, the expected title build was detected, and station construction was refused before registration because of the radio lock enter signature. The More Better v0.8.0/v0.8.1 source replaces that game's recursive lock entry with its TTAS spin optimization by default. The stock prologue is no longer present, even though the replacement preserves the lock ABI.

Alpha.6 recognizes the documented replacement only when:

- the complete 16-byte observed entry has the exact E9 rel32, seven INT3 bytes and original four-byte suffix;
- the running host executable has one of the published More Better 0.8.0 or 0.8.1 SHA-256 digests, matched with its exact file size (universal or Zen 5);
- the destination is executable code in the main runner image, either directly or through the single documented read-only executable private relay.

The remaining game build, registry, constructor, unlock and receiver checks are unchanged. The mod calls the existing lock entry and leaves the fork's performance hook installed. Unrecognized code or an unverified runner still fails closed. The process-wide radio claim now happens before initialization to prevent duplicate ASI callbacks from running the same initialization concurrently. Both profiles remain in one installer.

## Testing

Build `Build Installer.cmd`, select More Better and ViceHook in the installer and update the existing installation. No need to change the fork's TTAS performance setting.

Look for the following messages in ViceHook.log:
- `[radio-build] ... version=2.1.0-alpha.6`
- `[RadioCompatibility] Accepted verified More Better TTAS lock (...)`
- `[RadioTrial] Replaced WKTT at runtime ...`

If the code still refuses to register WKTT, retain the log. For an unknown executable hash, compare the actual runner file's SHA-256 with the relevant release notes; do not bypass verification.

Pure C++ regression tests exercise the documented jump and suffix, self-jump, arithmetic overflow/underflow, relay decoding and release hash/size recognition. They ran on Linux and are also included in the Windows build. The Windows-specific image and hash validation and in-game station replacement have not yet been exercised in a running title.

References:
- https://git.gtahub.st/larp-more-better/larp-more-better/releases/tag/v0.8.0
- https://git.gtahub.st/larp-more-better/larp-more-better/releases/tag/v0.8.1
- https://github.com/larp-more-better/larp-more-better/blob/v0.8.1/apps/larp/src/hooks.rs
- https://github.com/larp-more-better/larp-more-better/blob/v0.8.1/crates/larp-game/src/hooks.rs
- https://github.com/larp-more-better/larp-more-better/blob/v0.8.1/crates/larp-loader/src/detour.rs
