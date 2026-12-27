# 2.1.0-alpha.9 — More Better 0.9.1 Native-VI radio lock compatibility

On the 0.9.1 Native-VI runner, the WKTT replacement was refused by Alpha.8 because the radio lock entry now uses the baked five-byte jump, rather than the hosted TTAS jump plus seven INT3 bytes. The first five bytes are replaced and the remaining eleven bytes are identical to the supported retail prologue. The 0.9.1 Cut 10 manifest specifies the same recursive lock ABI and the HAL export `cut10_hooks_critical_lock_hook_4b40`.

Alpha.9 recognizes this documented path only when the entry's complete untouched suffix, main mapped AMD64 image, known text extent, initialized Cut 10c boot cells, read-only executable .nvi adapter, .nvid IAT slot and actual address of the named export in the loaded HAL image all agree. It does not undo or bypass the runner's lock, load new code, accept arbitrary jumps, or relax the game build, station/receiver and native checks. Hosted 0.8.0/0.8.1 and stock runner checks are unchanged.

Verified Native-VI hosts also qualify for the More Better map-only Sony swipe policy. Legacy runners still require explicit map mode. Native title/artist hooks remain unchanged: the separate ViceHook text-label registry warning is not by itself evidence of a metadata failure.

## Install and test

Close the title and radio helper, run the new Windows installer, choose LARP More Better and ViceHook, and Update the existing install. No launcher setting changes are needed. Check:

- `[radio-build] ... version=2.1.0-alpha.9` and `[RadioCompatibility] Accepted verified More Better Native-VI lock (Cut 10 HAL export).`
- `[RadioTrial] Replaced WKTT at runtime ...`, custom station label, current title and artist, and playback.
- `[SpotifyControls] Sony swipe path enabled (verified More Better Native-VI (Cut 10); map-only host routing).` Swipe left/right while the custom station is selected. Test other stations, non-playing states and the map too.
- If any compatibility check fails, send the new ViceHook.log. Do not disable compatibility checks.

The portable lock tests include the precisely observed 0.9.1 entry, invalid suffixes, self-jumps, IAT alignment, signed displacement bounds and the old checks. The Windows build runs the project's standard installer self-tests. Actual in-game Native-VI behavior, metadata and controller input must be validated on a running title.

The Windows installer is bundled with a ZIP of the complete tracked source at the exact build commit, source commit ID, build identity and SHA-256 checksums.

Source references:
- https://github.com/larp-more-better/larp-more-better/blob/v0.9.1/tools/scarlett-gut/manifests/cut10_runtime_entry_detours.json
- https://github.com/larp-more-better/larp-more-better/blob/v0.9.1/apps/larp/src/baked_v2.rs
- https://github.com/larp-more-better/larp-more-better/blob/v0.9.1/crates/larp-hle/src/hal_bridge.rs
- https://github.com/larp-more-better/larp-more-better/blob/v0.9.1/crates/larp-hle/src/modules/gameinput.rs
