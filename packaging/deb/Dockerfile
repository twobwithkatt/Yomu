# Build environment for the native Ubuntu 24.04 .deb package (Qt 6.4 from apt).
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build pkg-config dpkg-dev file \
        zlib1g-dev libgl-dev libxkbcommon-dev \
        qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
        qt6-webengine-dev qt6-webengine-dev-tools qt6-webchannel-dev \
        qt6-networkauth-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
        qtkeychain-qt6-dev libqt6sql6-sqlite \
        qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
        qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
        qml6-module-qtquick-dialogs qml6-module-qtwebengine qml6-module-qtwebchannel \
        qml6-module-qtcore qml6-module-qt-labs-platform qml6-module-qtquick-shapes \
        qml6-module-qt5compat-graphicaleffects qt6-5compat-dev \
        qt6-svg-dev libqt6svg6 qt6-image-formats-plugins qt6-qpa-plugins fonts-dejavu-core fonts-noto-core \
        xvfb xauth libgl1-mesa-dri libegl1 libglx-mesa0 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
