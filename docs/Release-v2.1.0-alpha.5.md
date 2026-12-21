# 2.1.0-alpha.5 — Unified runner compatibility candidate

Based on 2.1.0-alpha.4. One installer and one audio pipeline.

- Game runner dropdown: Automatic detection, LARP City / VODKA, or LARP More Better.
- More Better v0.8.1 uses its native root/bin mods loader; the same ViceHook adapter is installed with an ASI extension. Managed Alpha 4 DLL installations migrate without retaining a second adapter.
- Both `larp.exe` and `larp-znver5.exe` are recognized. More Better's VISE core under mods and plugins under mods/plugins are recognized; in-game VISE support is unverified.
- More Better launcher files are left unchanged. Existing owned launcher receipts remain available for uninstall; configure controller touchpad map mode through the runner if available.
- Native station registration still requires the exact supported title signatures and idle radio registry. The More Better ViceHook adapter retries readiness checks for up to 30 seconds. New compatibility logs distinguish missing signatures, registry wait, slot mismatch, and registration refusal. No new native addresses, station keys, or game archive hashes were assumed.
- Setup/build identity is 2.1.0-alpha.5; existing build ID generation remains in place.

## Install or upgrade

Close the runner and radio helpers. Build the unified installer with `Build Installer.cmd` on Windows as usual. In setup, choose **LARP More Better** and the runner root that contains `larp-launcher.exe`, select ViceHook, and choose Update (or Install). Select the game resources directory if prompted. Do not manually copy a second adapter over an installed one.

After entering the game, power off the radio and leave the vehicle briefly, then retune to the custom logo. The log should contain `[RadioTrial] Replaced WKTT at runtime`. If it does not, export Diagnostics and share the More Better `ViceHook.log`, runner play log and radio logs after reproducing. The logo alone does not prove that the native station was replaced.

Standard LARP City/VODKA users can select the standard runner profile or leave automatic detection enabled.

## Validation

Node installer fixtures cover existing Alpha 4 migration, adapter collision rejection, same-binary ASI deployment, switching profiles, both loader layouts, settings and resource preservation, uninstall, and the existing recovery/ownership tests. Windows compilation, native plugin execution and actual in-game station replacement on More Better remain to be confirmed. No new compatibility claim for unrelated title builds is made.

Fork references: https://git.gtahub.st/larp-more-better/larp-more-better/releases/tag/v0.8.1 and its apps/larp/src/mods.rs at release commit 82a3657.
