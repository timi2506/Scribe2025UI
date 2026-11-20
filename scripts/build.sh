#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
EXT_SRC="$ROOT_DIR/extensions/scribe-2025-features"
OUT_ROOT="$ROOT_DIR/scribe-2025-mod-ready"
OUT_EXT="$OUT_ROOT/scribe-2025-features"
DIST_DIR="$ROOT_DIR/dist"

VERSION_OVERRIDE=""
WITH_REFINE=0
USE_KPPMODS_BUNDLER=0
CLEAN=0

usage() {
  cat << 'EOF'
Usage: ./scripts/build.sh [options]

Build libkppmods-scribe-2025-features.so (ARMv7hf) and main.js from source,
update scribe-2025-mod-ready/, and package a clean release archive in dist/.

Options:
  --version <ver>         Override release archive version label (default: v<manifest.version>)
  --with-refine           Also build local scribe-2025-mod-ready.zip including refine/*.f32bin
  --use-kppmods-bundler   Require kppmods Node/esbuild bundler for main.js
  --clean                 Clean dist/ and generated files in scribe-2025-mod-ready/ first
  -h, --help              Show this help message
EOF
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --version)
      [ "$#" -ge 2 ] || { echo "ERROR: --version requires an argument" >&2; exit 1; }
      VERSION_OVERRIDE="$2"
      shift 2
      ;;
    --with-refine)
      WITH_REFINE=1
      shift
      ;;
    --use-kppmods-bundler)
      USE_KPPMODS_BUNDLER=1
      shift
      ;;
    --clean)
      CLEAN=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "ERROR: Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

export PATH="/opt/homebrew/opt/llvm/bin:/usr/local/opt/llvm/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"

find_clangxx() {
  if [ -n "${CLANGXX:-}" ] && [ -x "$CLANGXX" ]; then
    echo "$CLANGXX"
    return 0
  fi
  for cand in \
    /opt/homebrew/opt/llvm/bin/clang++ \
    /usr/local/opt/llvm/bin/clang++ \
    "$(command -v clang++ 2>/dev/null || true)"; do
    if [ -n "$cand" ] && [ -x "$cand" ]; then
      echo "$cand"
      return 0
    fi
  done
  return 1
}

CLANGXX_BIN="$(find_clangxx || true)"
if [ -z "$CLANGXX_BIN" ]; then
  echo "ERROR: clang++ with ARM cross-compilation support was not found." >&2
  echo "  macOS: brew install llvm lld" >&2
  echo "  Linux: sudo apt-get install clang lld" >&2
  exit 1
fi

CLANG_DIR="$(dirname "$CLANGXX_BIN")"
export PATH="$CLANG_DIR:$PATH"

if ! command -v ld.lld >/dev/null 2>&1; then
  echo "ERROR: ld.lld was not found (required by -fuse-ld=lld)." >&2
  echo "  macOS: brew install lld" >&2
  echo "  Linux: sudo apt-get install lld" >&2
  exit 1
fi

if ! command -v python3 >/dev/null 2>&1; then
  echo "ERROR: python3 is required." >&2
  exit 1
fi

if [ ! -f "$ROOT_DIR/kppmods/include/kppmods/kppmods.h" ]; then
  echo "ERROR: kppmods submodule is not initialized (missing kppmods/include/kppmods/kppmods.h)." >&2
  echo "Run: git submodule update --init kppmods" >&2
  exit 1
fi

if [ "$CLEAN" -eq 1 ]; then
  echo "=== Cleaning generated build outputs ==="
  rm -rf "$DIST_DIR" "$OUT_EXT"
fi

MANIFEST_VERSION="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["version"])' "$EXT_SRC/manifest.json")"
if [ -n "$VERSION_OVERRIDE" ]; then
  VERSION_LABEL="$VERSION_OVERRIDE"
else
  VERSION_LABEL="v${MANIFEST_VERSION}"
fi

mkdir -p "$OUT_EXT/lib" "$DIST_DIR"

echo "=== 1. Compiling native ARMv7hf module (libkppmods-scribe-2025-features.so) ==="
"$CLANGXX_BIN" \
  --target=armv7a-linux-gnueabihf \
  -mfloat-abi=hard \
  -mthumb \
  -O2 \
  -std=c++17 \
  -fPIC \
  -shared \
  -nostdlib \
  -fno-exceptions \
  -fno-rtti \
  -fno-threadsafe-statics \
  -fvisibility=hidden \
  -DSCRIBE2025_STANDALONE=1 \
  -I"$ROOT_DIR/kppmods/include" \
  -fuse-ld=lld \
  -Wl,-soname,libkppmods-scribe-2025-features.so \
  -Wl,--hash-style=gnu \
  "$EXT_SRC/native/scribe2025.cpp" \
  -o "$OUT_EXT/lib/libkppmods-scribe-2025-features.so"

chmod 755 "$OUT_EXT/lib/libkppmods-scribe-2025-features.so"

READELF_BIN=""
for cand in "$(command -v llvm-readelf 2>/dev/null || true)" "$(command -v readelf 2>/dev/null || true)"; do
  if [ -n "$cand" ] && [ -x "$cand" ]; then
    READELF_BIN="$cand"
    break
  fi
done

if [ -n "$READELF_BIN" ]; then
  python3 - "$READELF_BIN" "$OUT_EXT/lib/libkppmods-scribe-2025-features.so" << 'PY'
import subprocess, sys

readelf_bin, so_path = sys.argv[1], sys.argv[2]
hdr = subprocess.check_output([readelf_bin, "-h", so_path], text=True)
dyn = subprocess.check_output([readelf_bin, "-d", so_path], text=True)
syms = subprocess.check_output([readelf_bin, "--dyn-syms", "-W", so_path], text=True)

assert "Machine:                           ARM" in hdr or "Machine:                           ARM\n" in hdr or "ARM" in hdr, "Not an ARM ELF"
assert "0x5000400" in hdr, f"Expected hard-float ARM EABI5 flags (0x5000400) in header:\n{hdr}"
assert "libstdc++" not in dyn, f"Unexpected libstdc++ dependency in DT_NEEDED:\n{dyn}"
assert "kppmod_init_v2" in syms, "Missing exported kppmod_init_v2 symbol"
for bad in ("__cxa_", "_Znwj", "_ZdlPv", "__gxx_personality"):
    assert bad not in syms, f"Unexpected C++ runtime symbol {bad} in .dynsym"
print("  ELF check passed: ARM hard-float (0x5000400), kppmod_init_v2 exported, zero libstdc++/C++ ABI deps")
PY
else
  echo "  Warning: llvm-readelf/readelf not found; skipping ELF inspection"
fi

echo "=== 2. Building UI bundle (main.js) ==="
if [ "$USE_KPPMODS_BUNDLER" -eq 1 ] || (command -v node >/dev/null 2>&1 && [ -d "$ROOT_DIR/kppmods/node_modules/esbuild" ]); then
  if ! command -v node >/dev/null 2>&1; then
    echo "ERROR: --use-kppmods-bundler requested, but node was not found." >&2
    exit 1
  fi
  if [ ! -d "$ROOT_DIR/kppmods/node_modules/esbuild" ]; then
    echo "ERROR: kppmods/node_modules/esbuild missing. Run: (cd kppmods && npm ci)" >&2
    exit 1
  fi
  node "$ROOT_DIR/kppmods/tools/build/build-extension.cjs" \
    "$EXT_SRC/main.js" "scribe-2025-features" "$OUT_EXT/main.js" "$EXT_SRC"
else
  python3 - "$EXT_SRC/main.js" "$OUT_EXT/main.js" << 'PY'
import re, sys
from pathlib import Path

src_path, dst_path = Path(sys.argv[1]), Path(sys.argv[2])
src = src_path.read_text(encoding="utf-8")

# Ensure source stays ES5 + React.createElement compatible when bundling without Node/Babel
if re.search(r"<[A-Z][A-Za-z0-9_]*\b", src):
    raise SystemExit("ERROR: main.js contains JSX tags; use React.createElement or run with --use-kppmods-bundler")
if not re.search(r"\bexport\s+function\s+activate\s*\(", src):
    raise SystemExit("ERROR: main.js must contain 'export function activate(extension)'")

body_lines = []
for line in src.splitlines():
    stripped = line.strip()
    if stripped.startswith("//"):
        continue
    if re.match(r"^import\s+React\s+from\s+['\"]react['\"]\s*;?$", stripped):
        body_lines.append('  var React = KPPMods.stock("react");')
        continue
    if re.match(r"^import\s+", stripped):
        raise SystemExit(f"ERROR: Unsupported import for standalone bundler: {stripped} (use --use-kppmods-bundler)")
    line = re.sub(r"^export\s+function\s+activate\b", "function activate", line)
    body_lines.append(("  " + line) if line else "")

wrapped = (
    'KPPMods.define("scribe-2025-features", function (__kppmods_api__) {\n'
    + "\n".join(body_lines).strip("\n")
    + "\n\n  return activate(__kppmods_api__);\n});\n"
)
dst_path.write_text(wrapped, encoding="utf-8")
print("  Bundled main.js using standalone ES5 wrapper")
PY
fi

if command -v node >/dev/null 2>&1; then
  node --check "$OUT_EXT/main.js"
  echo "  JS syntax check passed (node --check)"
elif command -v deno >/dev/null 2>&1; then
  deno eval --ext=js "new Function(Deno.readTextFileSync('$OUT_EXT/main.js'))"
  echo "  JS syntax check passed (deno parse)"
fi

echo "=== 3. Validating and staging manifest.json ==="
python3 -m json.tool "$EXT_SRC/manifest.json" >/dev/null
cp -f "$EXT_SRC/manifest.json" "$OUT_EXT/manifest.json"
chmod 644 "$OUT_EXT/main.js" "$OUT_EXT/manifest.json"
chmod 755 "$OUT_ROOT/install-on-kindle.sh"

echo "=== 4. Packaging clean release archive ==="
RELEASE_ZIP="$DIST_DIR/scribe-2025-features-${VERSION_LABEL}.zip"
SHA_FILE="$DIST_DIR/SHA256SUMS.txt"

python3 - "$OUT_ROOT" "$RELEASE_ZIP" "$SHA_FILE" << 'PY'
import hashlib, sys, zipfile
from pathlib import Path

out_root = Path(sys.argv[1])
zip_path = Path(sys.argv[2])
sha_path = Path(sys.argv[3])

files = [
    (out_root / "install-on-kindle.sh", "scribe-2025-mod-ready/install-on-kindle.sh", 0o755),
    (out_root / "scribe-2025-features/manifest.json", "scribe-2025-mod-ready/scribe-2025-features/manifest.json", 0o644),
    (out_root / "scribe-2025-features/main.js", "scribe-2025-mod-ready/scribe-2025-features/main.js", 0o644),
    (out_root / "scribe-2025-features/lib/libkppmods-scribe-2025-features.so", "scribe-2025-mod-ready/scribe-2025-features/lib/libkppmods-scribe-2025-features.so", 0o755),
]

zip_path.parent.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for src, arcname, mode in files:
        if not src.is_file():
            raise SystemExit(f"Missing required build output: {src}")
        zi = zipfile.ZipInfo(arcname, date_time=(2026, 1, 1, 0, 0, 0))
        zi.create_system = 3  # Unix permissions
        zi.external_attr = (0o100000 | mode) << 16
        zf.writestr(zi, src.read_bytes())

digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
sha_path.write_text(f"{digest}  {zip_path.name}\n", encoding="utf-8")
print(f"  Created {zip_path} ({zip_path.stat().st_size:,} bytes)")
print(f"  SHA256: {digest}")
PY

if [ "$WITH_REFINE" -eq 1 ]; then
  echo "=== 5. Packaging local full archive with refine/*.f32bin ==="
  REFINE_DIR="$OUT_ROOT/refine"
  EXTRA_REFINE="$ROOT_DIR/scribe-2025-extra-files/app/refine"
  mkdir -p "$REFINE_DIR"
  for fname in hw_fonts.f32bin hw_fonts_print.f32bin; do
    if [ ! -f "$REFINE_DIR/$fname" ] && [ -f "$EXTRA_REFINE/$fname" ]; then
      cp -f "$EXTRA_REFINE/$fname" "$REFINE_DIR/$fname"
    fi
    if [ ! -f "$REFINE_DIR/$fname" ]; then
      echo "ERROR: Missing $fname. Run ./scripts/extract-firmware.py first." >&2
      exit 1
    fi
  done

  LOCAL_ZIP="$ROOT_DIR/scribe-2025-mod-ready.zip"
  python3 - "$OUT_ROOT" "$LOCAL_ZIP" << 'PY'
import sys, zipfile
from pathlib import Path

out_root = Path(sys.argv[1])
zip_path = Path(sys.argv[2])

files = [
    (out_root / "install-on-kindle.sh", "scribe-2025-mod-ready/install-on-kindle.sh", 0o755),
    (out_root / "scribe-2025-features/manifest.json", "scribe-2025-mod-ready/scribe-2025-features/manifest.json", 0o644),
    (out_root / "scribe-2025-features/main.js", "scribe-2025-mod-ready/scribe-2025-features/main.js", 0o644),
    (out_root / "scribe-2025-features/lib/libkppmods-scribe-2025-features.so", "scribe-2025-mod-ready/scribe-2025-features/lib/libkppmods-scribe-2025-features.so", 0o755),
    (out_root / "refine/hw_fonts.f32bin", "scribe-2025-mod-ready/refine/hw_fonts.f32bin", 0o644),
    (out_root / "refine/hw_fonts_print.f32bin", "scribe-2025-mod-ready/refine/hw_fonts_print.f32bin", 0o644),
]

with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for src, arcname, mode in files:
        zi = zipfile.ZipInfo(arcname, date_time=(2026, 1, 1, 0, 0, 0))
        zi.create_system = 3
        zi.external_attr = (0o100000 | mode) << 16
        zf.writestr(zi, src.read_bytes())

print(f"  Created {zip_path} ({zip_path.stat().st_size:,} bytes)")
PY
fi

echo "=== Build complete ==="
