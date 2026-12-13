# Expansion Audio Implementation License Audit

This document summarizes the code provenance, lookup tables, and licensing status of all expansion audio implementations under `arm7/source/` in **NesDS-m95**.

## Overview

* **No GPL or MAME Code Contamination**: None of the expansion audio modules reuse source code, logarithmic attenuation tables, or waveform synthesis logic from GPL-licensed emulators (such as Nestopia) or MAME.
* **Public Domain Sound Core (`PDS`)**: The base ARM7 NSF/NES audio framework (`audiosys.c`, `handler.c`, `s_apu.c`, `s_fds*.c`, `s_vrc6.c`) originates from the *Portable HES/KSS/NSF/GBR/GBS/AY Player library* written by **Mamiya**, which is explicitly dedicated to the Public Domain (`License: PDS` in `arm7/source/license.txt`).
* **Clean-Room Custom Implementations**: Newly added synthesizers (`s_vrc7.c`, `s_n163.c`, `s_s5b.c`, `s_mmc5.c`) are written from scratch based on public hardware specifications (NesDev Wiki) and optimized specifically for the Nintendo DS ARM7 (33.51 MHz, cacheless) using fixed-point integer arithmetic.

## Module-by-Module Audit

| Source File | Sound Chip / Example Titles | Implementation & Lookup Table Provenance | License Status |
| :--- | :--- | :--- | :--- |
| **`arm7/source/s_vrc7.c`** | **Konami VRC7** (YM2413 derivative)<br>*Lagrange Point (J)* | • **Written from scratch** as a fixed-point integer LUT FM synthesizer tuned for Nintendo DS ARM7.<br>• Uses original 128-entry linear-interpolated tables (`gain128` exponential gain table and `q128` quarter-sine table), completely distinct from Nestopia or Mitsutaka Okazaki's `emu2413` 1024-entry log-sin/attenuation tables.<br>• `vrc7_rom_patches` contains only public hardware register constants dumped from the VRC7 internal ROM (non-copyrightable hardware specifications documented on NesDev Wiki). | **Original Clean-Room Implementation** (Unrestricted / Public Domain equivalent; no GPL or `emu2413` code) |
| **`arm7/source/s_n163.c`** | **Namco 163** (N106)<br>*Megami Tensei II*, *Erika to Satoru no Yume Bouken* | • Built on Mamiya's `PDS` audio handler framework (`audiosys` / `NESResetHandlerInstall`).<br>• Wavetable playback, 24-bit reciprocal modulo (`inv_len`), and ARM7 IPC synchronization (`N163SyncFromIPC`) are original implementations derived from hardware specifications. | **PDS (Public Domain Software) + Original Implementation** (Unrestricted) |
| **`arm7/source/s_s5b.c`** | **Sunsoft 5B** (AY-3-8910 compatible)<br>*Gimmick!* | • Built on Mamiya's `PDS` framework.<br>• 17-bit LFSR noise generator, 4-bit logarithmic DAC table (`s5b_vol_tbl`), and hardware envelope state machine are original implementations based on AY-3-8910 hardware specifications. | **PDS (Public Domain Software) + Original Implementation** (Unrestricted) |
| **`arm7/source/s_vrc6.c`** | **Konami VRC6**<br>*Akumajou Densetsu*, *Mouryou Senki MADARA* | • Based on Mamiya's original `PDS` source included in upstream NesDS, with custom ARM7 reciprocal division optimizations (`vrc6_calc_advance`). | **PDS (Public Domain Software)** (Unrestricted) |
| **`arm7/source/s_mmc5.c`** | **Nintendo MMC5**<br>*Just Breed*, *Daikoukai Jidai* | • Built on Mamiya's `PDS` framework (`DivFix` timing structure) and 2A03-compatible pulse/PCM hardware specifications (`mmc5_duty_table`, `mmc5_length_table`). | **PDS (Public Domain Software) + Original Implementation** (Unrestricted) |
| **`arm7/source/s_fds.c`**<br>**`arm7/source/s_fds1.c`–`3.c`** | **Famicom Disk System** | • Based on Mamiya's original `PDS` source included in upstream NesDS (with output volume scaling adjustments in `s_fds2.c`). | **PDS (Public Domain Software)** (Unrestricted) |
