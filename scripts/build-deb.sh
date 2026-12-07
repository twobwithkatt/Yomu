#!/usr/bin/env bash
# Builds the native Ubuntu 26.04 LTS package (Qt 6.10 + KDE Frameworks 6) (dist/yomu_<version>_amd64.deb) inside Docker,
# runs the unit tests first. Usage: scripts/build-deb.sh [extra cmake args...]
#   e.g. scripts/build-deb.sh -DYOMU_GOOGLE_CLIENT_ID=... -DYOMU_GOOGLE_CLIENT_SECRET=...
set -euo pipefail
cd "$(dirname "$0")/.."

IMAGE=yomu-deb-build:26.04
docker build -q -t "$IMAGE" packaging/deb >/dev/null

docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/src" "$IMAGE" bash -euo pipefail -c "
  cmake -S . -B build-deb -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr $*
  ninja -C build-deb
  (cd build-deb && ctest --output-on-failure)
  rm -f build-deb/yomu_*_amd64.deb
  (cd build-deb && cpack -G DEB)
"

mkdir -p dist
rm -f dist/yomu_*_amd64.deb
cp build-deb/yomu_*_amd64.deb dist/
echo "Package: $(ls dist/yomu_*_amd64.deb)"
echo "Install with: sudo apt install ./$(ls dist/yomu_*_amd64.deb)"
