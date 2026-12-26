# Portal 2 64-bit macOS — Feature & Fix Parity Checklist

Tracking checklist derived from [portal2_patchnotes.md](portal2_patchnotes.md) comparing our October 2015 source baseline (`8f052273`) against:

1. **Last 32-bit macOS build (`2022-01-31`, Depot `623`, Steam Build `8114571`)** — 22 updates ahead of baseline.
2. **Current Steam release (`2026-12-07`, Steam Build `27196539`)** — +22 additional post-macOS updates.

---

## Part 1 — Parity with Last macOS Build (`2017-01-24` – `2022-01-31`)

### 1.1 Engine, Stability & Crash Fixes

- [x] **Support >32 threads on multi-core/multi-CPU systems** *(2018-03-05)*
  - `MAX_THREADS_SUPPORTED` bumped to `128` (`src/public/tier0/threadtools.h`), `MAX_THREAD_IDS` synced (`src/tier0/threadtools.cpp`), `CResourceAccessControl::MAX_THREADS` raised (`src/datacache/resourceaccesscontrol.cpp`), `IterRangeParallel` raised to `TP_MAX_POOL_THREADS` (`src/public/vstdlib/jobthread.h`), and thread-pool clamping/affinity shift hardened (`src/vstdlib/jobthread.cpp`).
- [x] **Guard against maps with corrupt mark surfaces** *(2022-01-31)*
  - Added runtime bounds checks on `pLeaf[i].firstmarksurface + j` and `outCount < realCount` with cleanup before `Host_Error` in `Mod_LoadMarksurfaces` (`src/engine/modelloader.cpp`).
- [x] **Fix crash when loading invalid/corrupt VPKs** *(2021-03-01)*
  - Validated VPK header fields, version, `m_nDirectorySize`, file bounds, directory entries/strings/part descriptors, and chunk handle bounds in `src/vpklib/packedstore.cpp`.
- [x] **Fix crash when playing a demo without the corresponding map** *(2021-03-01)*
  - Validated demo map availability in `CDemoPlayer::StartPlayback` (`src/engine/cl_demo.cpp`) and `CBaseClientState::ProcessServerInfo` (`src/engine/baseclientstate.cpp`), fixed missing `return false` on netchannel creation failure, and fixed `s_nMapLoadRecursion` leak on `CMapLoadHelper::Init` error (`src/engine/modelloader.cpp`).
- [x] **Fix demo playback for Workshop maps** *(2021-05-17)*
  - Preserved `maps/`-relative path in demo header when recording (`src/engine/cl_demo.cpp`) and added Workshop map path normalization/resolution (`CL_ResolveWorkshopMapName`) during demo playback (`src/engine/baseclientstate.cpp`, `src/engine/cl_demo.cpp`).
- [x] **Show an error dialog when launched without Steam running** *(2017-07-28)*
  - Implemented native macOS `CFUserNotificationDisplayAlert` in `Sys_MessageBox` (`src/engine/sys_dll.cpp`), fixed `CFStringCreateWithCString` encoding in `src/launcher/launcher.cpp`, tracked `SteamAPI_InitSafe()` result in `src/engine/cl_steamauth.cpp`, and showed an error dialog and aborted startup in `CEngineAPI::SetStartupInfo` (`src/engine/sys_dll2.cpp`) when Steam is not running (bypassable with `-nosteam` / `-textmode`).
- [ ] **Fix memory leak on level transitions** *(2021-02-18)*
  - Audit per-level allocations that are not freed across `LevelShutdown` / `LevelInit`.

### 1.2 Security & Exploit Fixes (2017–2022)

- [ ] **Fix potential RCE when processing voice data** *(2019-12-16)*
  - Bounds/length validation in `CGameClient::ProcessVoiceData` (`src/engine/sv_client.cpp`) and `CClientState::ProcessVoiceData` (`src/engine/servermsghandler.cpp`).
- [ ] **Fix potential buffer overflow in closed captions** *(2018-10-31)*
  - Bounds checks for tag parsing and string copies in `src/game/client/hud_closecaption.cpp`.
- [ ] **Fix Squirrel VScript engine exploits (HackerOne)** *(2022-01-31)*
  - Audit and harden `src/vscript/languages/squirrel/` (VM bounds checks, sandbox escapes, memory corruption).
- [ ] **Backport general Source engine security/RCE patches** *(2017-01-24, 2017-06-30 One Up Security, 2017-11-30 sigsegv/PistonMiner, 2018-10-31, 2019-09-30)*
  - Harden netchannel / `SVC_*` / `CLC_*` / `UserMessage` parsing, BSP/MDL/VTF/VMT/demo loaders, and file-transfer / concommand restrictions.

### 1.3 Workshop, UGC & Steamworks SDK

- [x] **Update Steamworks SDK headers & interfaces** *(2017-09-08, 2022-01-31)*
  - Updated from 1.35 to [1.53a](https://github.com/rlabrecque/SteamworksSDK/tree/37e939ea0d938b43a0466d0aa6ed4619c300a7c7) with `SteamController008`, `SteamInput006`, `SteamUGC016` and 64-bit Steam Cloud quotas. Existing Workshop transfers still use `ISteamRemoteStorage`.
- [ ] **Remove 100 MB Workshop level file size limit** *(2021-05-17)*
  - Currently constrained by `k_unMaxCloudFileChunkSize = 100 * 1024 * 1024` (`src/public/steam/isteamremotestorage.h`) and `UGCRead` (`src/game/shared/ugc_utils.cpp`); migrate to `ISteamUGC` or remove chunk limit.
- [ ] **Fix >32-bit Workshop IDs in voting & quick queue + fix missing thumbnails in map voting dialog** *(2020-07-09)*
  - Audit `PublishedFileId_t` handling and preview loading in `src/game/client/portal2/gameui/portal2/vratemapdialog.cpp`, `vcommunitymapdialog.cpp`, and `basemodpanel.cpp`.
- [ ] **Remove subscribed map download limits + raise history queue limit to 500 with `cm_max_history_chambers` convar** *(2020-07-09)*
  - Add `cm_max_history_chambers` (default `500`) and remove legacy queue/download caps.
- [ ] **Support per-map particle manifests (`particles/map_manifest.txt`) for Workshop levels** *(2021-02-18)*
  - `src/particles/particles.cpp` currently loads only `particles/particles_manifest.txt`.
- [ ] **Fix Cave Johnson voice lines not progressing in queued Workshop levels** *(2021-02-18)*

### 1.4 Gameplay & Rendering

- [x] **Fix unlit custom maps leaving `mat_fullbright 1` stuck for the rest of the session** *(2021-05-17)*
  - Tracked auto-forced fullbright (`s_bForcedFullbright`) in `src/engine/gl_rmisc.cpp` and reset `mat_fullbright` to `0` on subsequent lit maps (`R_LevelInit`) and level shutdown (`R_LevelShutdown`).
- [x] **Fix `OnFiredPortal2` entity output never firing** *(2021-02-18)*
  - Fired `m_OnFiredPortal2.FireOutput( pPlayer, this )` in `CWeaponPortalgun::SecondaryAttack` (`src/game/shared/portal/weapon_portalgun_shared.cpp`).
- [ ] **Make portalgun viewmodel receive dynamic lights (projected textures)** *(2021-02-18)*
  - Enable projected texture / flashlight rendering on the viewmodel (`src/game/client/c_baseviewmodel.cpp`, `viewrender.cpp`, `clientshadowmgr.cpp`).
- [ ] **Improve client-side prediction for co-op play** *(2021-02-18)*
- [ ] **Investigate & fix macOS/Linux material rendering issue + misc. rendering/in-game optimizations** *(2019-09-30, 2021-02-18, 2021-05-17, 2022-01-31)*

### 1.5 Controllers, Steam Input & Split-Screen

- [ ] **Add local co-op support for 1 controller + 1 mouse/keyboard player** *(2019-11-20)*
- [ ] **Add local co-op support from the community co-op map queue** *(2019-11-20)*
- [ ] **Implement 360° Spin action** *(2021-02-18)*
  - Currently only 180° `in_lookspin` exists in `src/game/client/in_joystick.cpp`.
- [ ] **Add digital controller navigation to Community Test Chambers browser & Workshop voting + fix stuck UI state transitions** *(2019-09-30)*
- [ ] **Allow inviting friends to co-op with a controller** *(2021-02-18)*
- [ ] **Fix mouse/keyboard ping & taunt breaking after using a controller** *(2021-02-18)*
- [ ] **Fix ping radial menu showing during controller quick-ping** *(2021-02-18)* (`src/game/client/portal2/radialmenu.cpp`)
- [ ] **Respect per-player input types in Game Instructor & per-player rumble in split-screen** *(2021-02-18)* (`src/game/client/c_rumble.cpp`, `c_gameinstructor.cpp`)
- [ ] **Make intro video skippable by any button on a Steam Controller** *(2021-03-01)* (`src/game/client/portal2/gameui/portal2/vattractscreen.cpp`)
- [ ] **Fix missing Challenge Mode footer buttons under Steam Input** *(2019-11-20)* (`src/game/client/portal2/gameui/portal2/vchallengemodedialog.cpp`)
- [ ] **Fix XInput options hidden when using a Steam Input controller in Gamepad config** *(2019-11-20)* (`src/game/client/portal2/gameui/portal2/vcontrolleroptions.cpp`)
- [ ] **Migrate from `ISteamController` (`SteamController008`) to `ISteamInput` (`SteamInput006`)** *(2018-05-21, 2019-09-30, 2021-03-01, 2021-06-02)*
  - [ ] Move initialization, shutdown, action sets and input polling to `ISteamInput` in `src/inputsystem/steamcontroller.cpp` and `src/game/client/in_steamcontroller.cpp`.
  - [ ] Show the active controller’s button glyphs in HUD hints and the main menu. Keep the macOS font fallback when Steam has no glyph.
  - [ ] Use each player’s Steam Input handle for vibration, haptics and the controller binding panel.
  - [ ] Test reconnects, radial menus and two-player split-screen on macOS with Steam Input enabled and disabled. Check for duplicate input from `GameController.framework`.

### 1.6 UI, Menus & Localization Code

- [ ] **Remove obsolete "Trading Coming Soon" button** *(2021-02-18)* (`src/game/client/portal2/portal2_econ_ui.cpp`)
- [ ] **Use higher-resolution player avatars throughout the game** *(2021-02-18)*
  - Change default from `CGameUiAvatarImage::MEDIUM` to `LARGE` (`src/game/client/portal2/gameui/portal2/uigamedata.h`) and upgrade `GetSmallFriendAvatar` usages.
- [ ] **Fix wrong avatar shown in co-op after playing a Workshop level** *(2021-02-18)*
- [ ] **Smarter default video settings** *(2021-02-18)* + **fix Advanced Video Settings text color in dark panel UI variant** *(2021-03-01)* (`src/game/client/portal2/gameui/portal2/vadvancedvideo.cpp`)
- [ ] **Fix Challenge Mode timer being cut off** *(2021-03-01)* (`src/game/client/portal2/gameui/portal2/vchallengemodedialog.cpp`)
- [ ] **Fix text being duplicated on screen multiple times** *(2021-02-18)*
- [ ] **Improve controller button text contrast/padding & Steam Deck UI layout polish** *(2021-02-18, 2022-01-31)*
- [ ] **Verify non-English audio settings & RU/FR/ES/DE voice-over loading** *(2021-03-02)* (`src/game/client/portal2/gameui/portal2/vaudio.cpp`, `src/engine/sys_dll2.cpp`)

### 1.7 Benchmark CLI Tools

- [ ] **Add `+bench_demo [name]`** (run demo and quit on completion) *(2021-05-17)*
- [ ] **Add `-bench_settings [name]`** (load `cfg/video_bench_{name}.txt`) *(2021-05-17)*

### 1.8 Already Addressed on 64-bit macOS

- [x] **Hi-DPI / Retina display awareness, scaling & window centering** *(2021-02-18)* — commits `f671cf9c`, `d5dfa0f0`.
- [x] **PlayStation / Switch / Xbox controller glyphs, XInput parity & Steam Input coexistence** *(2019-09-30, 2019-11-20)* — commits `1ac4f929`, `d5043320` (active slot tracking, single-player handoff, camera sensitivity, poll deduplication).
- [x] **Controller polling performance on macOS** *(2022-01-31)* — commits `8358d596` (HID notifications replacing periodic scans), `d5043320`.
- [x] **Workshop browsing & play enabled without PuzzleMaker** — commits `20a2b90a`, `3a59fac4`.

---

## Part 2 — Post-macOS Updates Worth Adopting (`2022-02-01` – `2026-12-07`)

Changes shipped for Windows/Linux after macOS support ended that are still relevant to our 64-bit macOS port:

- [ ] **Fix online co-op between 64-bit macOS and the official Windows build**
  - Steam P2P connected, but the game disconnected with `Server uses different class tables` regardless of which player hosted (macOS build `10272`, Windows build `10256`).
  - [ ] Compare the network class tables and resolve the SendTable CRC mismatch while keeping validation enabled (`src/engine/dt_send_eng.cpp`, `src/engine/sv_client.cpp`).
  - [ ] Test Steam invites with each build hosting. Verify both players can complete a chamber and load the next map in sync.
- [ ] **Co-op & remote-player security / RCE / OOM / crash fixes** *(2023-03-14, 2023-03-25, 2023-04-26, 2024-01-05, 2024-02-02, 2024-06-03, 2024-06-24, 2025-01-20, 2026-06-26, 2026-09-29, 2026-12-07)*
- [ ] **Disable "Find a Partner Online" public matchmaking** *(2026-12-07)* — evaluate whether to match Valve's removal in `src/game/client/portal2/gameui/portal2/vstartcoopgame.cpp` / `vcoopmode.cpp`.
- [ ] **Fix crash in sound mixer** *(2022-02-24)* (`src/engine/audio/private/snd_mix.cpp`)
- [ ] **Fix stale material pointer crash** *(2022-02-24)*
- [ ] **Fix crash in controller vibration** *(2022-02-24)* (`src/game/client/c_rumble.cpp` / Steam Input vibration)
- [ ] **Verify/fix end credits subtitles and returning to main menu when credits finish** *(2026-06-26)*
- [ ] **Fix UI element scaling issue** *(2022-02-01)* and **menu visual bug with external controller** *(2022-07-21)*
- [ ] **Fix controller LED color on supported controllers** *(2022-12-15)* + **controller input bug fixes** *(2022-02-24, 2022-11-19)*

---

## Part 3 — Major Blocked Parity Gap: PuzzleMaker (PeTI)

- [ ] **PuzzleMaker (`PORTAL2_PUZZLEMAKER`) on 64-bit macOS** *(blocked: `puzzlemaker_lib` source is absent from `portal2_src`; currently disabled for `OSX64` in `src/game/client/client_portal2.vpc`)*
  - Encompasses PeTI fixes from `2020-05-01`, `2021-02-18`, `2021-03-02`, and `2022-01-31` (faster compiles, controller input, light strip + laser catcher + fizzler crash, fizzler retract animation, uncopyable item copy bug, boundary expand portalability, missing avatar crash, PeTI map selection text, game ↔ PuzzleMaker action set switching).

---

## Out of Scope / Not Applicable (N/A)

- **Vulkan / DXVK Native (`-vulkan`, DXVK 1.9.2a / 2.0)** *(2021-02-18, 2021-03-01, 2022-01-31, 2022-11-19)* — Last 32-bit macOS build used OpenGL/ToGL; Vulkan was Linux/Windows only.
- **Miles audio misaligned stack pointer crash** *(2022-01-31)* — 64-bit macOS uses native CoreAudio/AudioQueue + `minimp3` (`69938feb`, `32dfa109`), not Miles.
- **Windows / Linux-only fixes** — DX10 graphics bug, Windows caption language, Linux startup/BEEMod/credits/UTF-8/networking/launch crashes, Linux icon & `linux32`, Sixense MotionPack DLC.
- **Portal 2 Authoring Tools** — Hammer, Model Viewer, Face Poser, Publishing Tool (Windows-only).
- **Shipped content / VPK / localization updates** — Cavern full-bright material (`2017-01-24`), `a3_crazy_box` cubemaps (`2021-03-02`), Super 8 teaser obsolete URL (`2026-09-29`), localization strings (provided by the user's Steam game files).
- **Intermediate regressions absent from our 2015 baseline** — Falling turrets (`2021-05-19`), 32-bit OSX launch regression (`2021-06-02`), 2024 ping tool / split-screen regressions (`2024-01-05`, `2024-02-02`, `2024-02-05`).
