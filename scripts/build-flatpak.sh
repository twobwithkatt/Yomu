#!/usr/bin/env bash
# Builds the Flatpak (KDE 6.10 runtime + Qt WebEngine BaseApp), runs the unit
# tests inside the sandbox and exports dist/yomu.flatpak.
# Needs: flatpak + flathub remote. Installs org.flatpak.Builder and the SDK for the user if missing.
set -euo pipefail
cd "$(dirname "$0")/.."

APP_ID=io.github.yomu_reader.Yomu
MANIFEST=packaging/flatpak/$APP_ID.yml

flatpak install --user -y --noninteractive flathub \
    org.flatpak.Builder org.kde.Sdk//6.10 org.kde.Platform//6.10 io.qt.qtwebengine.BaseApp//6.10 >/dev/null

flatpak run --user org.flatpak.Builder --force-clean --repo=repo --state-dir=.flatpak-builder \
    build-flatpak "$MANIFEST"

mkdir -p dist
flatpak build-bundle --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo repo dist/yomu.flatpak "$APP_ID"
echo "Bundle: dist/yomu.flatpak"
echo "Install with: flatpak install --user dist/yomu.flatpak"
