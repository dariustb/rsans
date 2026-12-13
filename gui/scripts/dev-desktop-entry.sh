#!/bin/sh
# Gives `npm run tauri dev` the app's icon on Linux.
#
# On Wayland an app can't set its own window icon: the desktop finds it from
# a .desktop file named after the window's app ID, which for RSANS is its
# program name, `rsans`. A packaged build installs one; a dev build doesn't,
# so the window shows the desktop's fallback icon (KDE's is an orange W).
# This installs a hidden one for your user, with the icon, in ~/.local/share.
#
#   sh scripts/dev-desktop-entry.sh            install or update
#   sh scripts/dev-desktop-entry.sh --remove   take it away again
set -eu

here=$(cd "$(dirname "$0")/.." && pwd)
data=${XDG_DATA_HOME:-$HOME/.local/share}
entry=$data/applications/rsans.desktop
icons=$data/icons/hicolor

refresh() {
    command -v update-desktop-database >/dev/null && update-desktop-database "$data/applications" 2>/dev/null || true
    command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "$icons" 2>/dev/null || true
    # KDE reads launchers from its own cache
    for tool in kbuildsycoca6 kbuildsycoca5; do
        command -v "$tool" >/dev/null && { "$tool" --noincremental >/dev/null 2>&1 || true; break; }
    done
}

if [ "${1:-}" = "--remove" ]; then
    rm -f "$entry" "$icons/scalable/apps/rsans.svg"
    for size in 32x32 128x128 256x256; do
        rm -f "$icons/$size/apps/rsans.png"
    done
    refresh
    echo "Removed the dev launcher and icons."
    exit 0
fi

mkdir -p "$data/applications" "$icons/scalable/apps"
cp "$here/app-icon.svg" "$icons/scalable/apps/rsans.svg"
for pair in 32x32:32x32.png 128x128:128x128.png 256x256:128x128@2x.png; do
    size=${pair%%:*}
    mkdir -p "$icons/$size/apps"
    cp "$here/src-tauri/icons/${pair#*:}" "$icons/$size/apps/rsans.png"
done

# Hidden from menus (NoDisplay): it's only there so the dev window finds its icon
cat > "$entry" <<EOF
[Desktop Entry]
Type=Application
Name=RSANS (development)
Comment=Lyric videos with rhyme highlighting
Exec=$here/src-tauri/target/debug/rsans
Icon=rsans
StartupWMClass=rsans
NoDisplay=true
Terminal=false
EOF

refresh
echo "Installed $entry. Restart \`npm run tauri dev\` to see the icon."
