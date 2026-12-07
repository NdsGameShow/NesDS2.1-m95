# nesDS (Mapper 95 Support Fork)

A custom fork of **NesDS 2.1** (`DS-Homebrew/NesDS`) adding **iNES Mapper 95 (NAMCOT-3425)** support (*Dragon Buster*, etc.), **Namco 163 (Mapper 19)** expansion audio & nametable fixes, **iNES Mapper 185 / 89** support, FDS safety guards, improved configuration/BIOS search paths, enhanced cheat management, and various stability fixes.

ナムコ **Mapper 95**（『ドラゴンバスター』等）および **Mapper 185 / 89** への新規対応、**Namco 163（Mapper 19）拡張音源・描画修正** に加え、FDS（ディスクシステム）の安全性向上、設定ファイルやチート機能の使い勝手、操作性・音声周りの不具合を改善した `nesDS` のカスタムビルドです。

---

## Key Features & Improvements (English)

### 1. Mapper 95 Support (*Dragon Buster*, etc.)
* **iNES Mapper 95 (NAMCOT-3425 / MMC3 variant)**: Implemented CHR banking and CHR A15-controlled nametable mirroring, allowing Mapper 95 games such as *Dragon Buster* to run properly.
* **Clean Rendering Defaults**: Optimized default rendering settings on first boot so split-screen map views and scrolling render accurately without glitches.
* **Split-Screen & Scaling Artifact Fix**: Eliminated the 1-line raster split glitch and Sprite 0 marker artifact in *Dragon Buster* across all display modes, including scaled modes like **Pocket NES Full**.

### 2. Additional Mappers & Expansion Audio
* **Namco 163 (Mapper 19) Expansion Audio & Nametable Fix**: Added fixed-point 8-channel Namco 163 wavetable audio on ARM7 (`s_n163.c`) and fixed CHR-ROM nametable mapping (`$C000-$DFFF`), restoring full BGM and graphics in *PAC-MAN Championship Edition*, *Digital Devil Story: Megami Tensei II*, *Erika to Satoru no Yume Bouken*, etc.
  * *Rolling Thunder (J) (Mapper 19)*: Fixed IRQ counter timing and automatically enabled `SP-Pertile` (`SPLINE`) rendering to prevent black-screen hangs at game start/game over and fix status-bar life icon corruption.
  * *Known Technical Limitation (Mapper 19 / PAC-MAN Championship Edition)*: On real Nintendo DS hardware (ARM9 67MHz), brief audio and video micro-stutters (1–2 frames) may occur immediately after the `READY?` prompt or during the miss animation due to heavy single-frame register/bank updates exceeding the 16.6ms VBlank window.
* **iNES Mapper 185 & Mapper 89**: Added support for copy-protected CNROM titles (*Mighty Bomb Jack (J)*, *Ninja JaJaMaru-kun (J)*, *Ikki (J)*, *Portopia Renzoku Satsujin Jiken (J)*, *Raid on Bungeling Bay (J)*) and Sunsoft-2 (*Tenka no Goikenban: Mito Koumon (J)*).
* **VRC7 (Mapper 85) & Expansion Audio Support**: Added support for VRC7 6-channel FM audio (*Lagrange Point*), Sunsoft 5B, MMC5, VRC6, and FDS expansion audio.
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

### 5. FDS (Famicom Disk System) Safety Guards
* **BIOS Validation**: Blocks `.fds` loading and shows an error message if `disksys.rom` is missing or not exactly 8,192 bytes.
* **`Save FDS` Lock on Cartridge Games**: Prevents accidental `.fds` overwrites while running cartridge ROMs.

### 6. Enhanced Cheat System
* **Per-Cheat ON/OFF Toggle**: Touching a cheat row's text toggles that cheat between ON (white) and OFF (dark gray). Newly added cheats default to OFF for safety.
* **Human-Readable Text `.cht` Format**: Saves and loads cheats in a readable text format (`ADDR:VAL:TYPE:STATE`), while retaining backward compatibility with legacy 1024-byte binary `.cht` files.
* **Bug Fixes**: Fixed index shifting when deleting a cheat from the middle of the list, and ensured active cheats are cleared when switching ROMs.
* **Custom Cheat Labels (up to 15 chars)**: Assign readable 15-character labels (`[0-9]`, `[a-z]`, space) to cheats via the `V/L` (Value/Label) toggle in the edit screen (`E`). Saved in the extended `ADDR:VAL:TYPE:STATE:LABEL` format while maintaining full backward compatibility with older text and binary `.cht` files.
* **Dynamic `Load From File` Button State**: Checks for an existing `.cht` file when opening `Menu > Cheat`. If no `.cht` file exists for the current ROM, `Load From File` is grayed out and touch-disabled, and automatically turns white (enabled) as soon as a cheat file is saved via `Save To File`.

### 7. Display, Transition & Audio Stability
* **Clean First-Boot Defaults**: Properly initializes `Blend: None` and `Render Type: SP-Perframe` even without an existing `nesDS.ini`.
* **Smooth ROM Loading Transition**: Blanks screen brightness during `FILE > Load ROM` to eliminate visual artifacts.
* **Audio Sync During File I/O**: Cleanly pauses and resumes ARM7 audio during save state, cheat, and `.ini` file operations to prevent crackling or dropouts.
* **melonDS Compatibility & ROM Browser Fixes**: Added `IRQ_VBLANK` support, optimized directory scanning (`d_type` & macOS dotfile filtering) for **melonDS** ROM browser stability, and updated `clearconsole()` to clear lower screen artifacts.
* **Save State Slot Status & Compatibility Guard**: Displays whether the selected save state slot (`Slot: xx`) is **`in used`**, **`empty`**, or **`invalid`** in `Menu > FILE`, and embeds a signature (`M95_SS01`) in `.ss0`–`.ss9` files. **Note: Save states (`.ss0`–`.ss9`) are not compatible with earlier versions (`v2.1-m95j` and older, or original NesDS 2.1)**; legacy save files will be shown as `invalid` and safely blocked from loading to prevent screen corruption or hangs. (Standard battery-backed `.sav` files remain 100% compatible.)
* **Auto SRAM Enabled by Default & Safe Diff-Cached Writing**: Enabled `Auto SRAM` by default on initial boot (`AutoSRAM=0` in `nesDS.ini` or switching to `Manual` remains supported). Removed VBlank/audio pauses from `save_sram()` and added a `memcmp` diff cache with menu-open flushing, eliminating screen glitches and audio stutters on real DS hardware while ensuring reliable `.sav` saves (also fixed `Pure-Soft` mode inadvertently disabling `Auto SRAM`).
* **Fixed Pure-Soft & Show All Pixel Color Palette Offset (Issue #59)**: Restored the `+192` (`0xC0`) palette offset in `RP2C02.s`, fixing the 3-color corruption in `Pure-Soft` rendering and `Show All Pixel` (`ALL: YES`) dual-screen mode.
* **Cleaner Menu Rendering**: Reordered `Menu > File` breadcrumb and save-slot status drawing so header items and slot statuses render together without intermediate flicker.
* **Clean Save State Load Transition**: Blanks screen brightness (`REG_MASTER_BRIGHT`) and synchronizes one emulation frame during `Load State` so palette and tilemap changes never flash as a mosaic artifact.
* **Complete Save State Restoration (`M95_SS02`)**: Included `nesChrMap`, `paletteMem`, and dynamic nametable mirroring sync in `loadstate`, eliminating background tile and mirroring corruption when loading states across different stages (e.g., *Dragon Buster*).


---

## Installation & Setup

1. Download the latest `nesDS.nds` from the **[Releases](../../releases)** page.
2. Place `nesDS.nds` anywhere on your SD card (e.g., `/_nds/TWiLightMenu/emulators/nesDS.nds` for TWiLight Menu++, or `/roms/nesDS.nds`).
3. *(Optional for FDS)* Place a valid 8,192-byte FDS BIOS named `disksys.rom` in the same folder as `nesDS.nds`, your `StartIn` ROM folder, or the SD card root (`/disksys.rom`).
4. Launch `nesDS.nds` via TWiLight Menu++, flashcart kernel, or HBMenu.

---

## 主な変更点・改善点 (日本語)

### 1. Mapper 95 対応（『ドラゴンバスター』等）
* **Mapper 95（NAMCOT-3425 / MMC3 派生）を新規実装**: CHR バンク切り替えおよび CHR アドレス（A15）に連動したネームテーブルミラーリング制御を実装し、『ドラゴンバスター』などの Mapper 95 ソフトが正常に動作します。
* **描画設定との相性改善**: 初回起動時のデフォルト描画設定を最適化し、ダンジョン地図画面などの分割描画・スクロールが崩れず正常に表示されます。
* **画面分割境界・スケール表示時のゴミ除去**: 『ドラゴンバスター』の画面分割境界に出ていた1ラインの異常表示およびスプライト0判定用マーカーのゴミを解消し、等倍表示だけでなく **Pocket NES Full などのスケール（拡大縮小）表示時** も上下のゴミなく正常に描画されます。

### 2. 追加マッパー・拡張音源対応
* **Namco 163（Mapper 19）拡張音源＆ネームテーブル描画修正**: ARM7 固定小数点方式の Namco 163 波形メモリ音源（最大8ch）を新規実装し、CHR-ROM ネームテーブルマッピング（`$C000-$DFFF`）の不具合を修正しました（『パックマン チャンピオンシップ エディション』『デジタル・デビル物語 女神転生II』『えりかとさとるの夢冒険』等の BGM・描画を改善）。
  * *ローリングサンダー (J)（Mapper 19）対応*: ゲーム開始時・ゲームオーバー時の暗転ハングを防ぐ IRQ カウンタ制御の修正と、下段ステータスバーの残機アイコン表示崩れを防ぐ `SP-Pertile`（`SPLINE`）描画の自動有効化に対応しました。
  * *既知の技術的制限（Mapper 19 / パックマン チャンピオンシップ エディション）*: DS実機（ARM9 67MHz）では、`READY?` 表示終了直後やミス演出時に1フレーム内のレジスタ・バンク更新が集中して16.6ms（VBlank周期）をわずかに超過するため、描画とBGMが一瞬（1〜2フレーム分）停止する現象が発生します。
* **iNES Mapper 185・Mapper 89 対応**: コピーガード付き CNROM タイトル（『マイティボンジャック (J)』『忍者じゃじゃ丸くん (J)』『いっき (J)』『ポートピア連続殺人事件 (J)』『バンゲリングベイ (J)』）および Sunsoft-2（『天下のご意見番 水戸黄門 (J)』）に対応しました。
* **VRC7（Mapper 85）等の拡張音源対応**: VRC7 6ch FM音源（『ラグランジュポイント』）、Sunsoft 5B、MMC5、VRC6、FDS の各拡張音源に対応しました。
  * *拡張音源全般に関する注記*: 本プロジェクトで追加した各拡張音源（VRC7 / Sunsoft 5B / MMC5 / VRC6 / FDS / Namco 163）は実機完全再現のチューニングには至っておらず、タイトルや再生環境によっては音色やバランスが完璧でない場合があります。必要に応じて `Menu > Settings > Sound` と `Save rom.ini` でゲームごとに調整してください。
  * *既知の不具合・制限事項（Mapper 85 / ラグランジュポイントの音声ノイズ）*: DS / DSi 実機の ARM7 処理制約により、『ラグランジュポイント』の BGM 再生中に微細な周期的ノイズ（パタパタ音）が残る場合があります。
* **標準音源・拡張音源バランス調整（`Menu > Settings > Sound`）**: 標準音源（`APU (Std)`）と拡張音源（`ExSound`）の音量をそれぞれ `0%`〜`100%`（`10%` 刻み、デフォルト `100%`＝各マッパー最適基準値）で個別調整できます。片方を `100%` のままもう片方を下げることで、デジタル音割れを起こさずに相対バランスを自由に調整できます。
  * *使用上の注意（標準 APU のみのソフトについて）*: 拡張音源を使わない通常のファミコンソフトでは `APU (Std)` を `100%` 未満にすると単に全体の音量が小さくなるだけのため、グローバル設定（`nesDS.ini`）はデフォルトの `100%` のまま維持してください。本機能は、**拡張音源搭載マッパー（Mapper 85 / 19 / 69 / 5 / 24・26 / 20 等）のゲームに対して `Save rom.ini` で個別設定を保存する用途**での使用を前提としています。
* **ゲーム個別 `.ini` 設定（`Save rom.ini`）**: `Menu > Settings` に `Save rom.ini` を追加しました。現在の設定（描画モード・キー割り当て・ショートカット・音量バランス）を `.sav` と同じ階層の `ゲーム名.ini` に保存でき、ROM 起動時や切り替え時に `nesDS.ini`（またはデフォルト設定）をベースとして自動的に上書き読み込みされます。
  * *既知の不具合・制限事項（Mapper 85 / ラグランジュポイントのステートセーブ・ロード）*: 『ラグランジュポイント』で異なる部屋・場面同士でステートロード（`Load State`）を行うと、NPC などのスプライトが表示されなくなったり背景・座標がずれる不具合があります（最悪の場合、進行不能・ハングにつながる可能性があります）。通常のバッテリーバックアップ（`.sav`）によるセーブ・ロードは正常に動作するため、本タイトルでのステートセーブ／ロードの使用は**非推奨**とします。

### 3. 操作性・ボタン配置の改善
* **デフォルトのボタン割り当てを修正 (`BASwap=0`)**: 初期状態で **A / B ボタンが通常の単発・長押し入力**、**X / Y ボタンが連射入力** になります。`nesDS.ini` で `BASwap=1` に設定すると、斜め押し配置（B / A が通常、Y / X が連射）に切り替わります。
* **NES Zapper（光線銃）の当たり判定修正と操作性改善**: スキャンライン座標計算（`DMAline`）および走査線同期の光センサ判定（`$4017`）を修正し、標的のヒット判定を正常化しました。光線銃モード解除（`sc_lightgunoff`）のデフォルトショートカットに **`L + R`** を割り当てて上画面・下画面どちらのプレイ中からでも即座に `Menu > Game > Extra` 画面へ戻れるようにしたほか、空き画面側への解除キー案内（`nesDS.ini` 連動）の常時表示および通常タップ時の `"Gesture Motions:"` 一瞬表示の抑制を行いました。

### 4. 設定ファイル (`nesDS.ini`) と FDS BIOS (`disksys.rom`) の検索・保存優先順位
* **アプリディレクトリ優先の検索・保存**: `nesDS.ini` を SD カードのルート直下ではなく、**`nesDS.nds` と同じフォルダ** から最優先で読み込み・新規作成します。
* **`disksys.rom` の検索順序**:
  1. `nesDS.nds` と同じフォルダ
  2. `nesDS.ini` の `StartIn` で指定された ROM フォルダ
  3. TWiLight Menu++ / `_nds` 標準フォルダ（`/_nds/twilightmenu/emulators/disksys.rom`、`/_nds/disksys.rom`）
  4. ルート直下 (`/disksys.rom`)
* **`Load ROM` 時および `rom.ini` での `StartIn` 保持**: `StartIn` は起動時の初期値（`nesDS.nds` の階層）または `nesDS.ini` の読み込み値のみを保持し、`Load ROM` での切り替え時や個別 `Save rom.ini` の保存・読み込みでは変更・書き出しを行いません。
* **空の `StartIn` ディレクトリ維持**: ROM が入っていない空フォルダ（`<..>` のみ）を `StartIn` に指定した場合に親ディレクトリへ戻ってしまう不具合を修正しました。

### 5. FDS（ディスクシステム）の安全性強化
* **BIOS 未ロード時の起動ブロック**: `disksys.rom` が見つからない、またはサイズが不正（8,192バイト以外）の場合は `.fds` の起動をブロックし、エラーメッセージを表示します。
* **カートリッジ動作中の誤保存防止**: カートリッジ（`.nes` 等）のプレイ中に `Save FDS` が誤動作してファイルを破損する不具合を防止しました。

### 6. チート機能の強化とバグ修正
* **チートコードの個別 ON / OFF 切り替え**: チート一覧画面でコード文字列をタッチすると、個別に ON（白文字）と OFF（ダークグレー文字）を切り替えられます。新規追加時は無効状態（OFF）で追加されます。
* **テキスト形式の `.cht` 対応**: テキストエディタ等で編集しやすい形式（`ADDR:VAL:TYPE:STATE`）での保存・読み込みに対応しました（従来の1024バイトバイナリ `.cht` の読み込み互換性も維持）。
* **バグ修正**: リスト途中削除時のインデックスずれ修正、および別 ROM 読み込み時のチート自動クリアに対応しました。
* **チートコードのカスタムラベル表記（最大15文字）**: 編集画面（`E`）の `V/L`（Value / Label）切り替えから、各チートに最大15文字のラベル（`[0-9]`, `[a-z]`, スペース）を設定できます。拡張形式（`ADDR:VAL:TYPE:STATE:LABEL`）で保存され、従来のテキスト形式およびバイナリ形式の `.cht` ファイルとの後方互換性も維持しています。
* **`Load From File` ボタンの動的有効化・グレーアウト表示**: `Menu > Cheat` を開いた際に現在の ROM に対応する `.cht` ファイルの有無を確認し、存在しない場合は `Load From File` の枠と文字を灰色にしてタッチ操作を無効化します。`Save To File` でチートファイルを保存した直後に自動的に白色（タッチ有効）へ切り替わります。

### 7. 描画・画面遷移・音声の安定化
* **初回起動時の描画設定初期化**: `nesDS.ini` が存在しない初回起動時でも `Blend: None` や `Render Type: SP-Perframe` が正しく適用されます。
* **ROM 切り替え時の画面遷移改善**: `FILE > Load ROM` 実行時に画面の輝度遮光を行い、切り替え時の残像や乱れを抑えました。
* **ファイルアクセス時の音割れ防止**: ステート・チート・`.ini` の保存／読み込み時に ARM7 音声を一時停止・同期再開することでノイズや音割れを防止しました。
* **melonDS 対応・ROM ブラウザと下画面表示の改善**: `IRQ_VBLANK` の有効化とディレクトリ走査の最適化（`d_type` 活用および macOS 隠しファイルの除外）により、**melonDS** 上でもファイルリストがハングせず正常に動作するようになりました。あわせて `clearconsole()` のクリア範囲修正により、ROM ロード後の下画面のゴミ表示も解消しています。
* **ステートスロット使用状況表示と非互換ステート保護**: `Menu > FILE` の `Slot: xx` の横に現在のスロット状態（**`in used`** / **`empty`** / **`invalid`**）を表示し、ステートファイル（`.ss0`〜`.ss9`）に識別シグネチャ（`M95_SS01`）を付与しました。**※以前のバージョン（`v2.1-m95j` 以前やオリジナル版 NesDS 2.1）で作成したステートセーブ（`.ss0`〜`.ss9`）とは互換性がありません。** 旧バージョンのステートファイルは `invalid` と表示され、画面崩れやハングを防ぐためロードがブロックされます（通常のバッテリーバックアップ `.sav` ファイルは引き続き100%互換性があります）。
* **SRAM（`.sav`）自動保存のデフォルト有効化と安全な差分キャッシュ書き込み**: 初回起動時の `Auto SRAM` をデフォルトで ON に変更しました（メニューでの `Manual` 切り替え、または `nesDS.ini` の `AutoSRAM=0` 指定も引き続き利用可能）。`save_sram()` から VBlank 停止・音声停止を除去し、`memcmp` 差分キャッシュとメニュー表示時の自動保存を導入したことで、DS実機での画面ノイズや音切れを解消しつつ確実に `.sav` を保存できます（`Pure-Soft` 描画時に `Auto SRAM` が解除される不具合も修正）。
* **`Pure-Soft` および `Show All Pixel` 描画モードの色化け修正（Issue #59）**: `RP2C02.s` のパレットオフセット（`0xC0`）処理を修正し、`Pure-Soft` モードおよび `Show All Pixel`（`ALL: YES`）上下2画面表示モードでフルカラー表示が正常に機能するようになりました。
* **メニュー描画順序の改善**: `Menu > File` を開く際のパンくずリスト（`Menu > File`）およびセーブスロット状態の描画順序を整理し、表示のちらつきを解消しました。
* **ステートロード時の画面切り替え改善**: `Load State` 実行時に一時的な輝度遮光と1フレーム同期を行うことで、パレットが大きく異なる場面をロードした際の1フレームのモザイク表示を解消しました。
* **ステートセーブ完全復元修正（`M95_SS02`）**: `savelst` に `nesChrMap` と `paletteMem` を追加し、`loadstate` 実行時に `bg0Cnt` からミラーリング配置を再同期するようにしたことで、異なる面や場面同士でステートロードした際の背景タイル・ミラーリング崩れ（『ドラゴンバスター』等）を解消しました。


---

## 導入方法

1. **[Releases](../../releases)** ページから最新の `nesDS.nds` をダウンロードします。
2. SD カードの任意のフォルダに配置します（例：TWiLight Menu++ で使用する場合は `/_nds/TWiLightMenu/emulators/nesDS.nds`、単体起動の場合は `/roms/nesDS.nds` など）。
3. *(FDS を遊ぶ場合)* 正規の 8,192バイトの FDS BIOS を `disksys.rom` にリネームし、`nesDS.nds` と同じフォルダ、`StartIn` フォルダ、または SD カードのルート直下 (`/disksys.rom`) に配置します。
4. TWiLight Menu++ や各種マジコンのカーネル等から `nesDS.nds` を起動します。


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
