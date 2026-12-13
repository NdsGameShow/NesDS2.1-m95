# nesDS (Mapper 95 Support Fork)

A custom fork of **NesDS 2.1** (`DS-Homebrew/NesDS`) adding **iNES Mapper 95 (NAMCOT-3425)** support (*Dragon Buster*, etc.), **Namco 163 (Mapper 19)** expansion audio & nametable fixes, **iNES Mapper 185 / 89** support, FDS safety guards & differential `.sav` persistence, improved configuration/BIOS search paths, enhanced cheat management, and various stability and performance fixes.

---

## Key Features & Improvements

### 1. Mapper 95 Support (*Dragon Buster*, etc.)
* **iNES Mapper 95 (NAMCOT-3425 / MMC3 variant)**: Implemented CHR banking and CHR A15-controlled nametable mirroring, allowing Mapper 95 games such as *Dragon Buster* to run properly.
* **Clean Rendering Defaults**: Optimized default rendering settings on first boot so split-screen map views and scrolling render accurately without glitches.
* **Split-Screen & Scaling Artifact Fix**: Eliminated the 1-line raster split glitch and Sprite 0 marker artifact in *Dragon Buster* across all display modes, including scaled modes like **Pocket NES Full**.

### 2. Additional Mappers & Expansion Audio
* **Namco 163 (Mapper 19) Expansion Audio & Nametable Fix**: Added fixed-point 8-channel Namco 163 wavetable audio on ARM7 (`s_n163.c`) with precomputed reciprocal optimization and fixed CHR-ROM nametable mapping (`$C000-$DFFF`), restoring full BGM and graphics in *PAC-MAN Championship Edition*, *Digital Devil Story: Megami Tensei II*, *Erika to Satoru no Yume Bouken*, etc.
  * *Rolling Thunder (J) (Mapper 19)*: Fixed IRQ overflow enable-bit clearing and scanline pre-advance timing to prevent random black-screen hangs at game start/game over and eliminate status-bar text clipping, alongside automatic `SP-Pertile` (`SPLINE`) rendering.
  * *Known Technical Limitation (Mapper 19 / PAC-MAN Championship Edition)*: On real Nintendo DS hardware (ARM9 67MHz), brief audio and video micro-stutters (1–2 frames) may occur immediately after the `READY?` prompt or during the miss animation due to heavy single-frame register/bank updates exceeding the 16.6ms VBlank window.
* **iNES Mapper 185 & Mapper 89**: Added support for copy-protected CNROM titles (*Mighty Bomb Jack (J)*, *Ninja JaJaMaru-kun (J)*, *Portopia Renzoku Satsujin Jiken (J)*) and Sunsoft-2 (*Tenka no Goikenban: Mito Koumon (J)*).
* **VRC7 (Mapper 85) & Expansion Audio Support**: Added support for VRC7 6-channel FM audio (*Lagrange Point*), Sunsoft 5B, MMC5, VRC6 (with reciprocal phase-advance optimization), and FDS expansion audio.
  * *General Expansion Audio Note*: Overall expansion audio mixing and timbre tuning across all supported expansion chips are not 100% cycle-accurate or perfectly tuned for every title; if needed, adjust `APU (Std)` / `ExSound` balance per game via `Menu > Settings > Sound` and `Save rom.ini`.
  * *Known Issue (Mapper 85 / Lagrange Point Audio on Real Hardware)*: Due to ARM7 real-time synthesis constraints on actual DS/DSi hardware, a faint periodic fluttering/patter noise may still be audible in *Lagrange Point* BGM.
* **Standard / Expansion Audio Balance (`Menu > Settings > Sound`)**: Independently adjust `APU (Std)` and `ExSound` volume from `0%` to `100%` in `10%` steps (default `100%` = optimal mapper baseline). Lowering one side (e.g., `APU 70%` / `ExSound 100%`) cleanly shifts the mix balance without digital clipping.
  * *Important Note (APU-only Titles)*: Standard APU-only games have no expansion audio, so lowering `APU (Std)` below `100%` simply reduces the overall game volume. Keep `nesDS.ini` at the default `100%` and use this adjustment primarily via per-game `Save rom.ini` for expansion-audio mappers (such as Mapper 85, 19, 69, 5, 24/26, 20) where balancing standard and expansion channels is needed.
* **Per-Game `.ini` Configuration (`Save rom.ini`)**: Added `Save rom.ini` in `Menu > Settings` to save all current settings (display, controls, shortcuts, and audio balance) to `<romname>.ini` in the same directory as `.sav`. On ROM load, `nesDS.ini` (or defaults) is loaded first and automatically overridden by `<romname>.ini` if present.
  * *Known Issue (Mapper 85 / Lagrange Point Save States)*: Loading save states (`Load State`) across different rooms or scenes in *Lagrange Point* may cause NPC sprites to disappear or background/sprite alignment to desync (which in the worst case can lead to a hang). Standard battery-backed SRAM saves (`.sav`) work normally, so using save states in *Lagrange Point* is **not recommended**.

### 3. Controls & Button Mapping
* **Fixed Default Button Mapping (`BASwap=0`)**: **A / B** act as standard buttons and **X / Y** act as autofire buttons out of the box. Setting `BASwap=1` in `nesDS.ini` switches to the diagonal layout (**B / A** normal, **Y / X** autofire).
* **Fixed NES Zapper (Light Gun) Hit Detection & Usability**: Fixed signed scanline offset calculation (`DMAline`) and scanline-window (`$4017`) light detection so target hits register accurately. Assigned **`L + R`** (`sc_lightgunoff`) as the default exit shortcut (returning immediately to `Menu > Game > Extra`), added a dynamic on-screen exit key guide on the unused screen during Zapper play, and suppressed accidental `"Gesture Motions:"` flashes on normal taps.

### 4. Search & Save Path Priority (`nesDS.ini` & `disksys.rom`)
* **App-Directory First**: `nesDS.ini` is searched and newly created in the **same directory as `nesDS.nds`** first, keeping the SD card root clean.
* **`disksys.rom` Search Order**:
  1. Directory containing `nesDS.nds`
  2. ROM directory specified by `StartIn` in `nesDS.ini`
  3. Standard TWiLight Menu++ / `_nds` folders (`/_nds/twilightmenu/emulators/disksys.rom`, `/_nds/disksys.rom`)
  4. SD card root (`/disksys.rom`)
* **`StartIn` Persistence Across ROM Loads & `rom.ini`**: `StartIn` is initialized from the `nesDS.nds` directory (or `nesDS.ini` on boot) and preserved when switching ROMs via `Load ROM`; per-game `Save rom.ini` omits `StartIn` so individual game configs never override your browser folder.
* **Empty `StartIn` Directory Fix**: Opening an empty `StartIn` folder (`<..>` only) no longer bounces back to the parent directory.

### 5. FDS (Famicom Disk System) Safety Guards & Save Persistence
* **BIOS Validation**: Blocks `.fds` loading and shows an error message if `disksys.rom` is missing or not exactly 8,192 bytes.
* **`Save FDS` Lock on Cartridge Games**: Prevents accidental `.fds` overwrites while running cartridge ROMs.
* **Non-Destructive Differential `.sav` Persistence**: Automatically saves modified disk bytes in a compact differential format (`FDSDIF01`) to `<romname>.sav` on ROM switch or manual `Save SRAM`, and restores them on boot without ever modifying the original `.fds` image file.

### 6. Enhanced Cheat System
* **Per-Cheat ON/OFF Toggle**: Touching a cheat row's text toggles that cheat between ON (white) and OFF (dark gray). Newly added cheats default to OFF for safety.
* **Human-Readable Text `.cht` Format**: Saves and loads cheats in a readable text format (`ADDR:VAL:TYPE:STATE`), while retaining backward compatibility with legacy 1024-byte binary `.cht` files.
* **Bug Fixes**: Fixed index shifting when deleting a cheat from the middle of the list, and ensured active cheats are cleared when switching ROMs.
* **Custom Cheat Labels (up to 15 chars)**: Assign readable 15-character labels (`[0-9]`, `[a-z]`, space) to cheats via the `V/L` (Value/Label) toggle in the edit screen (`E`). Saved in the extended `ADDR:VAL:TYPE:STATE:LABEL` format while maintaining full backward compatibility with older text and binary `.cht` files.
* **Dynamic `Load From File` Button State**: Checks for an existing `.cht` file when opening `Menu > Cheat`. If no `.cht` file exists for the current ROM, `Load From File` is grayed out and touch-disabled, and automatically turns white (enabled) as soon as a cheat file is saved via `Save To File`.

* **Cheat File `Auto Load` Toggle (`AutoLoadCheat`)**: Added an `Auto Load` toggle button below `Load From File` in `Menu > Cheat` (white when ON and `.cht` exists; grayed out and disabled when `.cht` is missing or OFF) that automatically loads `.cht` files after per-game `.ini` loading on `Load ROM`. **Note**: After toggling `Auto Load`, save your per-game settings (`Menu > Settings > Save rom.ini`) or global settings (`Menu > Settings > Save ini`) to persist the setting.

### 7. Display, Transition & Audio Stability
* **Clean First-Boot Defaults**: Properly initializes `Blend: None` and `Render Type: SP-Perframe` even without an existing `nesDS.ini`.
* **Smooth ROM Loading Transition**: Blanks screen brightness during `FILE > Load ROM` to eliminate visual artifacts.
* **Audio Sync & Cache Coherency**: Cleanly pauses and resumes ARM7 audio during save state, cheat, and `.ini` file operations, flushes raw PCM (`$4011`) shared memory per frame, and verifies I/O completion on `.sav` and save state writes.
* **melonDS Compatibility & ROM Browser Fixes**: Added `IRQ_VBLANK` support, optimized directory scanning (`d_type` & macOS dotfile filtering) for **melonDS** ROM browser stability, and updated `clearconsole()` to clear lower screen artifacts.
* **Save State Slot Status & Compatibility Guard**: Displays whether the selected save state slot (`Slot: xx`) is **`YYYYMMDD-HHMMSS`** (save timestamp), **`empty`**, or **`invalid`** in `Menu > FILE`, and embeds a signature (`M95_SS04`) in `.ss0`–`.ss9` files. **Note: Save states (`.ss0`–`.ss9`) are not compatible with earlier versions (`v2.1-m95o` and older, or original NesDS 2.1)**; legacy save files will be shown as `invalid` and safely blocked from loading to prevent screen corruption or hangs. (Standard battery-backed `.sav` files remain 100% compatible.)
* **Auto SRAM Enabled by Default & Safe Diff-Cached Writing**: Enabled `Auto SRAM` by default on initial boot (`AutoSRAM=0` in `nesDS.ini` or switching to `Manual` remains supported). Removed VBlank/audio pauses from `save_sram()` and added a `memcmp` diff cache with menu-open flushing, eliminating screen glitches and audio stutters on real DS hardware while ensuring reliable `.sav` saves (also fixed `Pure-Soft` mode inadvertently disabling `Auto SRAM`).
* **Fixed Pure-Soft & Show All Pixel Color Palette Offset (Issue #59)**: Restored the `+192` (`0xC0`) palette offset in `RP2C02.s`, fixing the 3-color corruption in `Pure-Soft` rendering and `Show All Pixel` (`ALL: YES`) dual-screen mode.
* **Cleaner Menu Rendering**: Reordered `Menu > File` breadcrumb and save-slot status drawing so header items and slot statuses render together without intermediate flicker.
* **Clean Save State Load Transition**: Blanks screen brightness (`REG_MASTER_BRIGHT`) and synchronizes one emulation frame during `Load State` so palette and tilemap changes never flash as a mosaic artifact.
* **Complete Save State Restoration (`M95_SS02`)**: Included `nesChrMap`, `paletteMem`, and dynamic nametable mirroring sync in `loadstate`, eliminating background tile and mirroring corruption when loading states across different stages (e.g., *Dragon Buster*).
* **Save State 10-Slot Cache & Dynamic `Load State` Disable (`M95_SS04`)**: Caches all 10 save state slots on `Load ROM` and updates the slot timestamp (`YYYYMMDD-HHMMSS`) immediately on `Save State` for stutter-free slot switching, while graying out and disabling touch input on `Load State` when an `empty` or `invalid` slot is selected.
* **Cross-Build & Session Save State Load Fix**: Fixed screen corruption and crashes when loading save states across different builds or boot sessions by preserving runtime `vmemBase`/`vmemMask` and `m6502ZeroPage` (`NES_RAM`), rebuilding `vram_map[0..7]` from `nesChrMap`, and protecting loop registers across `writeBG` in `loadstate`.
* **INI File Detection & Save Status Display (`Menu > Settings`)**: Displays `found` or `not found` directly below `Save nesDS.ini` and `Save rom.ini` (hidden below `Save rom.ini` when no ROM is loaded), and updates to `saved` or `save failed` immediately after saving.

---

## Installation & Setup

1. Download the latest `nesDS.nds` from the **[Releases](../../releases)** page.
2. Place `nesDS.nds` anywhere on your SD card (e.g., `/_nds/TWiLightMenu/emulators/nesDS.nds` for TWiLight Menu++, or `/roms/nesDS.nds`).
3. *(Optional for FDS)* Place a valid 8,192-byte FDS BIOS named `disksys.rom` in the same folder as `nesDS.nds`, your `StartIn` ROM folder, or the SD card root (`/disksys.rom`).
4. Launch `nesDS.nds` via TWiLight Menu++, flashcart kernel, or HBMenu.

---

## Building from Source

Requires **devkitPro** (`devkitARM` + `libnds`).

```bash
make clean
make
```

## Credits & License
* Based on **NesDS** by **DS-Homebrew** and original authors (huiminghao, Loopy, FluBBa, etc.).
* Distributed under the original project license.
* See [AUDIO_LICENSE.md](AUDIO_LICENSE.md) for the code provenance and licensing audit of all expansion audio implementations.
