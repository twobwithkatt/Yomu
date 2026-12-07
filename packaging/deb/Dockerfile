# Build + test environment for the native Ubuntu 26.04 LTS .deb (Qt 6.10, KDE Frameworks 6 / Kirigami).
# Xvfb + Mesa are only used for UI screenshots in development.
FROM ubuntu:26.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build pkg-config dpkg-dev file extra-cmake-modules \
        zlib1g-dev libgl-dev libxkbcommon-dev \
        qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
        qt6-webengine-dev qt6-webengine-dev-tools qt6-webchannel-dev qt6-svg-dev qt6-5compat-dev \
        qt6-tools-dev qt6-tools-dev-tools qtkeychain-qt6-dev \
        libkirigami-dev kirigami-addons-dev libkf6colorscheme-dev libkf6iconthemes-dev \
        libqt6sql6-sqlite libqt6svg6 qt6-svg-plugins qt6-image-formats-plugins qt6-qpa-plugins \
        qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
        qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
        qml6-module-qtquick-dialogs qml6-module-qtwebengine qml6-module-qtwebchannel \
        qml6-module-qtcore qml6-module-qt-labs-platform qml6-module-qtquick-shapes \
        qml6-module-qt5compat-graphicaleffects qml6-module-qtquick-effects \
        qml6-module-org-kde-kirigami qml6-module-org-kde-desktop \
        qml6-module-org-kde-kirigamiaddons-formcard qml6-module-org-kde-kirigamiaddons-components \
        qml6-module-org-kde-kirigamiaddons-delegates kf6-breeze-icon-theme-rcc \
        kf6-breeze-icon-theme fonts-dejavu-core fonts-noto-core \
        xvfb xauth libgl1-mesa-dri libegl1 libglx-mesa0 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
