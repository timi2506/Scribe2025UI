# Scribe2025UI

`kppmods` extension (`scribe-2025-features`) that unlocks 2025 Kindle Scribe (3rd Gen / GPC) features on 2022/2024 Kindle Scribe (`bo6`/`po5`), including Google Drive / Microsoft OneDrive / OneNote / Outlook integration, Add to Workspace, Carafe Sidebar & Navigation, Scribe AI, Notebook Insights, and Send/Share to Alexa.

## Repository Layout

- [`extensions/scribe-2025-features/`](extensions/scribe-2025-features/) — Extension source (`manifest.json`, `main.js`, and native C++ `LD_PRELOAD` / binary-patch module in `native/scribe2025.cpp`).
- [`scribe-2025-mod-ready/`](scribe-2025-mod-ready/) — Ready-to-install extension bundle (`main.js`, `manifest.json`, `lib/libkppmods-scribe-2025-features.so`) and [`install-on-kindle.sh`](scribe-2025-mod-ready/install-on-kindle.sh).
- [`kppmods/`](kppmods/) — Git submodule pointing to [`katadelos/kppmods`](https://github.com/katadelos/kppmods) (used as the SDK/build framework and for Hermes bytecode tooling in `vendor/hermes-dec`).

> **Note:** Local Amazon firmware images (`scribe 2022/`, `scribe 2025/`), extracted proprietary resources (`scribe-2025-extra-files/`, `scribe-2025-mod-ready/refine/`, `*.f32bin`), and `scribe-2025-mod-ready.zip` are `.gitignore`d and kept locally only.

## Building from Source

```sh
git submodule update --init
git -C kppmods submodule update --init vendor/hermes-dec
```

To build `scribe-2025-features` inside `kppmods` (on Linux or Docker with the `kindlehf` cross-toolchain):
1. Copy or symlink `extensions/scribe-2025-features` into `kppmods/extensions/scribe-2025-features`.
2. Add `"scribe-2025-features"` to `"extensions"` in `kppmods/release.json`.
3. Configure and build for `kindlehf`:
   ```sh
   cd kppmods
   cmake -B build/kindlehf -DKPPMODS_ARCH=kindlehf -DCMAKE_BUILD_TYPE=Release
   cmake --build build/kindlehf
   ```

## Installing on Kindle Scribe

Copy `scribe-2025-mod-ready/` to your jailbroken Kindle (with `kppmods` + `kppmods-ui-host` installed) and run:

```sh
sh install-on-kindle.sh
```
