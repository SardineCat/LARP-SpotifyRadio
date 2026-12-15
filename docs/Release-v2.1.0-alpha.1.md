# 2.1.0-alpha.1 — development candidate

Based on beta commit 0f95af2b933a853eb26891811e661fdd2da1d237. No modifications to the beta branch or either main branch.

## Implemented source changes
- Experimental Windows Store Apple Music adapter, restricted to the expected executable/package identity and media-session family; no protected-audio bypass. Separate confirmed output settings and native station label.
- Common 0–200% Volume Booster, per-source master volume, optional first tune-in play and track popups; legacy YTMDesktop keys and Spatial.RadioVolume remain readable.
- Local playback defaults to start on first confirmed tune-in; headphone equip requests explicit play, confirmed removal follows the existing stable pause path.
- Reuse native controller/metadata/spatial paths and transaction-managed source artwork; matching Apple Music artwork generated from the existing YT Music tile during the Windows installer build.
- Version 2.1.0-alpha.1 in UI/diagnostics and numeric assembly 2.1.0.0.

## Build and validation
Double-click Build Installer.cmd. Apple Music artwork is generated automatically; the EXE embeds the private verified Node runtime. Windows build, artwork rendering, session matching, WASAPI capture, each source and receiver combination, control and route isolation, and source settings migrations still require testing. Apple Music may not expose protected content through loopback. Do not publish until validated. No FPS or compatibility guarantee.
