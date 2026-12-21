# 2.1.0-alpha.7 — Portable runner location memory

- The single installer remembers the last successfully inspected dropdown selection, plus independent runner and game folders for LARP City / VODKA and LARP More Better.
- Browsing to or typing a verified runner folder saves its location without requiring installation; a verified manually selected game folder is also saved. Existing installation and recovery manifests still determine the registered game location.
- Switching profiles restores its own saved paths. A profile without saved paths starts blank. Automatic detection recalls the last verified profile and the Detect button searches for candidates appropriate to the current selection; manual Browse supports unusual layouts.
- A disconnected portable drive retains its remembered address. Setup does not automatically install, overwrite the path with a default, or switch to another runner. Reconnect and reopen setup, or browse to a new root.
- Preferences are per Windows user in `%LOCALAPPDATA%\SpotifyRadio\installer-runners.json`. The old `installer-paths.json` is left intact and migrated after successful inspection when the old location is available. Because the old format did not store the runner choice, the engine resolves the legacy profile using its manifest or automatic detection.
- Alpha.6's More Better TTAS compatibility logic is unchanged.

## Verification

The installer Windows self-test includes isolated fixtures covering legacy migration, separate paths with spaces/non-ASCII characters, explicit and automatic selection, missing runner and game folders, moving a runner, rejecting invalid roots, and corrupt preferences. These tests execute when building the installer on Windows; the Windows GUI and C# compiler are not available in the Linux development workspace. Existing Node installer regression tests and portable C++ lock-format checks can be run independently.
