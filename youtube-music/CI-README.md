# YouTube Music Windows CI

This repository currently contains a **Spotify Radio** implementation at the root. The independent YouTube Music alpha.21/alpha.22 source is **not** in that root project. This workflow intentionally refuses to compile or relabel the Spotify build as YouTube Music.

## Source layout needed

Put the real YouTube Music alpha source at `youtube-music/`, including its `build.cmd`, `installer/build.cmd`, native C++ code, .NET desktop helper, artwork, configuration, and installer sources. Do not overwrite the Spotify project's `build.cmd`.

From **Actions → YouTube Music Radio Windows installer → Run workflow**, build a Windows EXE. Successful runs will have a downloadable artifact containing `YTMusicRadioSetup.exe` and SHA-256 checksums. The workflow intentionally does **not** automatically publish a release, because alpha.22's native in-game glyph rendering and new radio artwork still require implementation and in-game validation.

Build errors are surfaced as failures, not replaced with older executables. It is necessary to confirm a compatible Windows SDK and .NET Framework environment on the runner and adjust dependencies if the project requires additional components.

Before publicly releasing, verify previous/next trigger bindings, native prompt rendering, update from older versions, uninstall/rollback, and settings preservation using Windows plus the game.
