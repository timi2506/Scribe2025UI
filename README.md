# Scribe2025UI

## Disclaimer
This project was fully made with AI due to me having no experience in the depths of KindleOS prior to this, I tested this on my own Kindle Scribe 2022 with 5.20.2 and 5.20.3, I am NOT responsible for any issues caused by this

## Description
`kppmods` extension (`scribe-2025-features`) that unlocks 2025 Kindle Scribe (3rd Gen / GPC) features on 2022/2024 Kindle Scribe (`bo6`/`po5`) on **Kindle OS 5.20.2 and 5.20.3**, including:

- **Cloud Drive & Workspace**: Google Drive, Microsoft OneDrive, OneNote, Outlook, and Add to Workspace.
- **2025 Navigation & Task Switcher**: Carafe / UX Refresh left sidebar, GPC Template Picker, Launchpad, swipe-up from bottom edge to close, and swipe-up-and-hold Task Switcher (5.20.3 `quickstepd`).
- **Scribe AI & Auto-refine Handwriting**: Scribe AI writing/summarization, Notebook Insights Q&A, AI templates, and real-time Auto-refine handwriting (5.20.3 `RealtimeRefine`, including non-US marketplace bypass; requires `hw_fonts*.f32bin` in `/app/refine/`).
- **Active Canvas, PDF & Reader Enhancements**: On-image writing, margin expansion, handwritten sticky notes, PDF Blank Page swipe-back fix (`pdfBlankPageFixes`), Auto-neaten PDF annotations, PDF Smart Zoom, large Scribe font tiers, link preview snippets, and open dictionary from infocards.
- **Search & Alexa Share**: CogniSearch, Sherpa in-book search, Handwriting Search Backport (`HwrSearchBackport`), Pinned Content, and Send/Share to Alexa (Assistant).

> **Note:** Offline microphone dictation on 5.20.3 is not supported on 2022/2024 Scribes because those devices lack the built-in microphone and EdgeAI NPU hardware.

## Repository Layout

- [`extensions/scribe-2025-features/`](extensions/scribe-2025-features/) — Authoritative extension source (`manifest.json`, `main.js`, and native C++ `LD_PRELOAD` / binary-patch module in `native/scribe2025.cpp`).
- [`scribe-2025-mod-ready/`](scribe-2025-mod-ready/) — Ready-to-install extension bundle (`main.js`, `manifest.json`, `lib/libkppmods-scribe-2025-features.so`) and [`install-on-kindle.sh`](scribe-2025-mod-ready/install-on-kindle.sh).
- [`scripts/build.sh`](scripts/build.sh) — Builds `libkppmods-scribe-2025-features.so` (ARMv7hf hard-float) and `main.js` from source, verifies the ELF/JS outputs, and packages a clean release zip in `dist/`.
- [`scripts/extract-firmware.py`](scripts/extract-firmware.py) — Unpacks Amazon `.bin` firmware packages into `scribe 2022/` / `scribe 2025/` and extracts `hw_fonts*.f32bin`, Alexa SVG assets, and optional inspection binaries from `rootfs.img.gz`.
- [`scripts/release.sh`](scripts/release.sh) — Builds from scratch, tags, pushes, and creates/updates a GitHub Release with the packaged zip and `SHA256SUMS.txt`.
- [`kppmods/`](kppmods/) — Git submodule pointing to [`katadelos/kppmods`](https://github.com/katadelos/kppmods) (provides `kppmods.h`, the optional `build-extension.cjs` bundler, and `vendor/hermes-dec`).

> **Note:** Downloaded `.bin` packages (`firmware-bins/`), unpacked firmware dumps (`scribe 2022/`, `scribe 2025/`, `extracted-rootfs/`), proprietary resources (`scribe-2025-extra-files/`, `scribe-2025-mod-ready/refine/`, `*.f32bin`), `scribe-2025-mod-ready.zip`, and `dist/` are `.gitignore`d and never committed.

## Reference Firmware `.bin` Files

The firmware comparison, reverse engineering, and optional handwriting refinement models support Amazon Kindle OS **5.20.2** (`048-juno_2002`) and **5.20.3**:

- **Kindle Scribe (2022 / `bellatrix3_barolo`, `4935780048`)**:  
  [update-J2002-bellatrix3_barolo-048-fwo_4935780048.bin](https://d1s31zyz7dcc2d.cloudfront.net/2026/10/27/14c585b5-5751-44e8-9634-392786e6dabb/update-J2002-bellatrix3_barolo-048-fwo_4935780048.bin)
- **Kindle Scribe (2025 / `platpa6_paloma`, `4935770048`)**:  
  [update-J2002-platpa6_paloma-048-fwo_4935770048.bin](https://d1s31zyz7dcc2d.cloudfront.net/2026/10/27/5483caa6-495e-48cf-9726-e1198dc362d9/update-J2002-platpa6_paloma-048-fwo_4935770048.bin)

## Extracting Firmware & Handwriting Assets

`scripts/extract-firmware.py` works with `kindletool` if installed, or automatically falls back to a built-in pure-Python `SP01` / `FB03` / `OTA2` unpacker and ext2 `rootfs.img.gz` reader (no `sudo` or loop mounts required):

```sh
# Download both official .bin files above into firmware-bins/, unpack them to
# 'scribe 2022/' and 'scribe 2025/', and extract hw_fonts*.f32bin + Alexa SVGs:
./scripts/extract-firmware.py --download

# Or unpack local .bin files you already downloaded:
./scripts/extract-firmware.py \
  --scribe-2022 /path/to/update-J2002-bellatrix3_barolo-048-fwo_4935780048.bin \
  --scribe-2025 /path/to/update-J2002-platpa6_paloma-048-fwo_4935770048.bin

# Re-extract assets from already-unpacked 'scribe 2025/rootfs.img.gz':
./scripts/extract-firmware.py --from-existing

# Also extract KPPMainAppV2, KPPMainApp.js.hbc, and decrypted deviceConfig.ini for inspection:
./scripts/extract-firmware.py --from-existing --inspect
```

## Building from Scratch

### Prerequisites

- `git submodule update --init kppmods` (and optionally `git -C kppmods submodule update --init vendor/hermes-dec` for Hermes inspection)
- LLVM `clang++` + `lld` (`llvm-readelf` optional for verification):
  - **macOS**: `brew install llvm lld`
  - **Ubuntu / Debian**: `sudo apt-get install clang lld llvm python3`
- **Python 3** (no extra packages needed; optionally `node` + `npm ci` inside `kppmods/` if using `--use-kppmods-bundler`)

### Build Commands

```sh
# Build native .so + main.js from source and create clean dist/scribe-2025-features-v2.0.0-r26.zip:
./scripts/build.sh --clean

# Also package local scribe-2025-mod-ready.zip including extracted refine/*.f32bin:
./scripts/build.sh --clean --with-refine
```

<details>
<summary>Alternative: Full kppmods CMake build (Linux / Docker)</summary>

1. Copy or symlink `extensions/scribe-2025-features` into `kppmods/extensions/scribe-2025-features`.
2. Add `"scribe-2025-features"` to `"extensions"` in `kppmods/release.json`.
3. Configure and build for `kindlehf`:
   ```sh
   cd kppmods
   cmake -B build/kindlehf -DKPPMODS_ARCH=kindlehf -DCMAKE_BUILD_TYPE=Release
   cmake --build build/kindlehf
   ```

</details>

## Publishing Releases

- **From your machine** (works immediately with a standard `repo`-scoped GitHub token or `gh` CLI):
  ```sh
  ./scripts/release.sh v2.0.0-r26 --notes "Release description"
  ```
- **Via GitHub Actions**: A ready-to-use workflow template is included at [`scripts/github-release-workflow.yml`](scripts/github-release-workflow.yml). Move or copy it to `.github/workflows/release.yml` (via the GitHub web UI or a token with `workflow` scope) to build and publish GitHub Releases automatically on every `v*` tag push.

## Installing on Kindle Scribe

Extract the release archive (or copy `scribe-2025-mod-ready/`) to your jailbroken Kindle (with `kppmods` + `kppmods-ui-host` installed) and run:

```sh
sh install-on-kindle.sh
```

> **After a Kindle firmware update (e.g. 5.20.2 → 5.20.3):** OTA updates reflash the root filesystem and remove `/app/refine/hw_fonts*.f32bin` and `/app/KPPMainApp/res/KPPUISetting/Alexa_*.svg`. Re-run `sh install-on-kindle.sh` (or re-copy those assets) to restore Auto-refine handwriting and Alexa icons.
