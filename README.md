<p align="center">
  <img src="wsup/assets/icon.png" alt="WSUP Logo" width="112" />
</p>

<h1 align="center">WSUP — Wii Save U Pokémon</h1>

<p align="center">
  <strong>A native Pokémon Save Utility for Nintendo Wii U (Aroma), powered by <a href="https://github.com/FlagBrew/PKSM">PKSM-Core</a>.</strong><br/>
  Manage Gen 1–7 saves across Virtual Console, DS injects, and <code>3Dii U</code> directly from your Wii U GamePad.
</p>

<p align="center">
  <a href="https://github.com/AtomicRacer08/WSUP/releases"><img src="https://img.shields.io/github/v/release/AtomicRacer08/WSUP?include_prereleases&style=flat-square&color=009AC7" alt="Release"></a>
  <a href="https://github.com/AtomicRacer08/WSUP/blob/main/LICENSE"><img src="https://img.shields.io/github/license/AtomicRacer08/WSUP?style=flat-square&color=36A569" alt="License"></a>
  <a href="https://discord.gg/9cPxaMr2CS"><img src="https://img.shields.io/badge/Discord-Join%20Server-5865F2?style=flat-square&logo=discord&logoColor=white" alt="Discord"></a>
</p>

---

## Features (`v0.2-alpha`)
* **Automatic Save Scanning (NAND & USB):** Detects Gen 1–7 Pokémon saves across `storage_mlc01` and `storage_usb01`, automatically unwrapping `m2engage` (GBA VC), Jagoomba Color (`LZO1X` GB/GBC), DS (`hachihachi`), and `3Dii U` containers.
* **Atomic Pre-Edit Backups & Restore:** One-tap manual backups (`[Y]`) and automatic pre-save snapshots stored safely in `sd:/wiiu/apps/wsup/backups/`, plus in-app backup restore (`[X]`).
* **PC Box & Party Storage:** Pick up, move, and swap Pokémon between PC Boxes and your Party using GamePad buttons or touchscreen controls.
* **Solo Trade Evolutions:** Evolve trade-evolution Pokémon (both classic and item-held) directly on your console—preserving or updating species names across English, German, French, Italian, Spanish, Japanese, and Korean saves.
* **Built-In Sandbox Utilities (`[X]` Menu):**
  * **Rename Pokémon:** Full GamePad + touch On-Screen Keyboard (with 1-click Reset to Default Species Name).
  * **Heal HP & PP**, **Toggle Shiny** (`Expert`/`Force` modes), **Clone to Origin**, **Release** (with confirmation), and **Create Pokémon** with auto-filled legal moves (`Expert`/`Force` modes).
* **Custom PokéAPI External Sprites:** Drop standard PokéAPI PNG sprites into `sd:/wiiu/apps/wsup/sprites/<dex_id>.png` for full sprite rendering alongside a built-in type-tinted Pokéball fallback and shiny sparkle overlay.

---

## Installation & SD Card Layout
1. Download `WSUP-v0.2-alpha.zip` from the [Releases](https://github.com/AtomicRacer08/WSUP/releases) page.
2. Extract `wiiu/apps/wsup/wsup.wuhb` onto the root of your Wii U SD card.
3. *(Optional)* To display Pokémon sprites instead of type-tinted Pokéballs, place PokéAPI PNGs (`1.png`–`807.png`) inside `sd:/wiiu/apps/wsup/sprites/`:

```text
sd:/wiiu/apps/wsup/
├── wsup.wuhb
├── backups/          # Created automatically on backup/save
└── sprites/          # Optional PokéAPI PNG sprites (no leading zeros)
    ├── 1.png
    ├── 25.png
    └── 721.png
```

> **Tip for External Saves:** Launch your Virtual Console or `3Dii U` title at least once on Wii U so the console initializes its `00050000` save directory before editing or restoring saves.

---

## Controls (GamePad Buttons & Touch)

### Save Select Screen

| Input | Action |
| :--- | :--- |
| **D-Pad / Touch Card** | Highlight save slot (`Select` -> `Open`) |
| **`[A]` / Tap `OPEN`** | Load selected save into RAM |
| **`[Y]` / Tap `BACKUP`** | Create immediate timestamped `.bak` snapshot on SD |
| **`[X]` / Tap `RESTORE`** | Open backup restore list for highlighted game |
| **`[-]` (Minus) / Tap `RESCAN`** | Rescan NAND & USB save directories |

### Storage & Sandbox Screen

| Input | Action |
| :--- | :--- |
| **D-Pad / Touch Slot** | Move cursor across PC Box & Party |
| **`[A]` / Tap `PICK UP` / `PLACE`** | Pick up Pokémon into Held Sandbox or place/swap into slot |
| **`[X]` / Tap `ACTIONS` / `CREATE`** | Open Held Sandbox actions (`Trade Evolve`, `Rename`, `Heal`, `Shiny`, `Clone`, `Release`) or `Create` (in `Expert`/`Force` mode) |
| **`[Y]` / Tap `SAVE`** | Auto-backup original save and write RAM edits to disk |
| **`[L]` / `[R]` / Tap Arrows** | Switch previous / next PC Box |
| **`[-]` (Minus) / Tap `MODE:` Badge** | Cycle Safety Mode (`Normal` -> `Expert` -> `Force`) |
| **`[B]` / Tap `BACK`** | Return held Pokémon to original slot, or exit to Save Select |
| **`[+]` (Start)** | Exit WSUP |

---

## Roadmap
## Roadmap
* **Cross-Generation Local Bank:** Store, organize, and transfer Pokémon across Gen 1–7 saves locally on your SD card.
* **Expanded Pokémon & Bag Editor:** Inspect and edit moves, natures, abilities, stats, held items, and trainer inventory.
* **Built-In Sprite Downloader & Localization:** Download external sprite packs directly on Wii U and display species/move names in your save's native language.
* **Persistent Settings Menu:** Customize default safety modes, backup behavior, and UI preferences.


---

## Building from Source
Requires [devkitPro](https://devkitpro.org) with `wut`, `wiiu-sdl2`, `wiiu-sdl2_image`, `wiiu-sdl2_ttf`, and `wiiu-sdl2_mixer`:

```bash
git clone --recursive https://github.com/AtomicRacer08/WSUP.git
cd WSUP/wsup
cmake -B build -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/WiiU.cmake
cmake --build build -j$(nproc)
```

---

## Credits & License
* **[FlagBrew / PKSM-Core](https://github.com/FlagBrew/PKSM)** — Core Pokémon save parsing and manipulation engine.
* **[devkitPro / wut](https://github.com/devkitPro/wut)** — Wii U toolchain and Aroma `.wuhb` packaging.
* **[PokéAPI](https://github.com/PokeAPI/sprites)** — Optional external sprite compatibility.

Licensed under the **GNU General Public License v3.0 (`GPL-3.0`)**.
