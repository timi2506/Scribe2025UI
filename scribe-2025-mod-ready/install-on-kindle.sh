#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "=== Installing Scribe 2025 Features kppmod ==="

# 1. Activate eink-sdk / opkg env if present
if [ -f /mnt/us/.eink-sdk/control/activate ]; then
    sh /mnt/us/.eink-sdk/control/activate
fi
if [ -f /var/local/kindle-opkg/env ]; then
    . /var/local/kindle-opkg/env
fi

# 2. Locate kppmods extensions directory (works for both eink-sdk and K2 installs)
EXT_DIR=""
for candidate in \
    /mnt/us/.eink-sdk/usr/lib/kppmods/extensions \
    /var/run/eink-sdk/usr/lib/kppmods/extensions \
    /var/local/kppmods/extensions \
    /usr/lib/kppmods/extensions; do
    if [ -d "$candidate" ]; then
        EXT_DIR="$candidate"
        break
    fi
done

if [ -z "$EXT_DIR" ]; then
    # Fallback search for ui-host manifest.json
    FOUND="$(find /mnt/us /var/local /var/run -maxdepth 6 -path "*/kppmods/extensions" 2>/dev/null | head -n 1)"
    if [ -n "$FOUND" ]; then
        EXT_DIR="$FOUND"
    fi
fi

if [ -z "$EXT_DIR" ]; then
    echo "ERROR: Could not find kppmods extensions directory!"
    echo "Make sure kppmods and kppmods-ui-host are installed via K2, then try again."
    exit 1
fi

echo "Found kppmods extensions directory: $EXT_DIR"

# 3. Install scribe-2025-features extension files
rm -rf "$EXT_DIR/scribe-2025-features"
cp -r "$SCRIPT_DIR/scribe-2025-features" "$EXT_DIR/scribe-2025-features"
chmod 755 "$EXT_DIR/scribe-2025-features/lib/libkppmods-scribe-2025-features.so"

# 4. Install optional 2025 Scribe handwriting refinement models
if [ -d "$SCRIPT_DIR/refine" ]; then
    echo "Installing 2025 Scribe handwriting font models to /app/refine/..."
    mntroot rw
    mkdir -p /app/refine
    cp "$SCRIPT_DIR/refine/"*.f32bin /app/refine/
    chmod 644 /app/refine/*.f32bin
    mntroot ro
fi

# 5. Start kppmods if needed and enable scribe-2025-features
KPPMOD_START="$(command -v kppmods-start || true)"
if [ -z "$KPPMOD_START" ] && [ -x /var/run/eink-sdk/usr/bin/kppmods-start ]; then
    KPPMOD_START="/var/run/eink-sdk/usr/bin/kppmods-start"
fi

if [ -n "$KPPMOD_START" ]; then
    "$KPPMOD_START" || true
fi

if command -v kppmod >/dev/null 2>&1; then
    kppmod enable scribe-2025-features
    echo "=== Done! KPPMainApp is restarting with Scribe 2025 features enabled. ==="
else
    echo "Extension copied to $EXT_DIR/scribe-2025-features."
    echo "Open KPP Mods / Settings -> Extensions on your Kindle to enable 'Scribe 2025 Features', then press Apply."
fi

if [ -f /etc/upstart/quickstepd.conf ]; then
    touch /var/local/ENABLE_UX_REFRESH
    restart quickstepd >/dev/null 2>&1 || true
fi
