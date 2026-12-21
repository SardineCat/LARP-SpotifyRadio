# 2.1.0-alpha.8 — More Better Sony touchpad compatibility

The Alpha.6 runtime log confirms the More Better station replacement and native title/artist refresh succeeded, but the Sony gesture path was disabled because the older `LARP_DS_TOUCHPAD=map` environment flag was missing.

More Better 0.8.0 and 0.8.1 route capacitive touch motion only to the active map, independent of mechanical touchpad clicks. Their optional `LARP_DS_TOUCHPAD_MAP` toggle governs map gestures, not radio gestures. They do not use the legacy swipe-to-D-pad map-mode switch. On the four already-verified release executables (universal and Zen 5), the radio now enables its own Sony swipe reader without requiring this obsolete flag. The existing master `[Controls] TouchpadSwipes=1` setting, gesture thresholds, focus/playback/selected-station gates and duplicate-input suppression are unchanged. Unknown/modified hosts continue to require the original explicit map mode. No edits to More Better launcher settings or `lmb.toml` are made.

## Install and validate

Close the game and helpers. Build the Windows installer, select LARP More Better and ViceHook, then Update. This preserves Alpha.7's separate remembered runner paths and Alpha.6's verified TTAS checks, and does not modify the native metadata path.

With the custom radio actively playing, swipe left for next track and right for previous track, using a single finger without clicking. Verify the log contains `[SpotifyControls] Sony swipe path enabled (verified More Better ...; map-only host routing)` and the corresponding Sony swipe direction. Verify other stations, paused playback and map pan/pinch do not trigger radio track changes. Confirm LARP City still requires legacy map mode. Export the new ViceHook log if the gestures cannot be detected.

Source checked: More Better [0.8.0](https://github.com/larp-more-better/larp-more-better/blob/v0.8.0/crates/larp-hle/src/modules/gameinput.rs) and [0.8.1](https://github.com/larp-more-better/larp-more-better/blob/v0.8.1/crates/larp-hle/src/modules/gameinput.rs), plus [touchpad routing](https://github.com/larp-more-better/larp-more-better/blob/v0.8.1/crates/larp-hle/src/modules/gameinput/touchpad.rs). The portable identity and swipe-policy tests cover both known and unknown hosts and the master toggle. Actual Windows controller/game testing is pending.
