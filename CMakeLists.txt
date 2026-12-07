cmake_minimum_required(VERSION 3.22)

project(yomu
    VERSION 0.1.0
    DESCRIPTION "A beautiful EPUB reader with Google Drive sync"
    HOMEPAGE_URL "https://github.com/twobwithkatt/Yomu"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(YOMU_BUILD_APP "Build the Yomu desktop application" ON)
option(YOMU_BUILD_TESTS "Build unit tests" ON)

set(YOMU_APP_ID "io.github.yomu_reader.Yomu" CACHE STRING "Reverse-DNS application id")
set(YOMU_GOOGLE_CLIENT_ID "" CACHE STRING "Default Google OAuth client id (can be changed in Settings)")
set(YOMU_GOOGLE_CLIENT_SECRET "" CACHE STRING "Default Google OAuth client secret (desktop clients only)")

# The core library builds with Qt >= 6.4; the app (Kirigami UI) needs Qt >= 6.8 and KDE Frameworks 6.
# Targets: Ubuntu 26.04 LTS .deb (Qt 6.10, KF 6.24) and the Flatpak (KDE 6.10 runtime).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Network Sql)
find_package(ZLIB REQUIRED)

qt_standard_project_setup()

include(GNUInstallDirs)

add_subdirectory(src/core)

if(YOMU_BUILD_APP)
    add_subdirectory(src/app)
    add_subdirectory(data)
endif()

if(YOMU_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---- Debian package (cpack -G DEB) -------------------------------------------
set(YOMU_VERSION_SUFFIX "" CACHE STRING "Appended to the package version, e.g. ~git20261207.abc1234 for CI builds")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}${YOMU_VERSION_SUFFIX}")
set(CPACK_PACKAGE_NAME "yomu")
set(CPACK_PACKAGE_VENDOR "Yomu")
set(CPACK_PACKAGE_CONTACT "Yomu maintainers <yomu@localhost>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_DESCRIPTION
"Yomu is a modern EPUB reader for Linux desktops (KDE Plasma and GNOME).
It keeps your library in a Google Drive folder and syncs reading progress,
bookmarks and highlights across devices.")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "yomu")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION "text")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# QML modules are loaded at runtime and not visible to dpkg-shlibdeps.
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript, qml6-module-qtquick-dialogs, qml6-module-qtwebengine, qml6-module-qtwebchannel, qml6-module-qtcore, qml6-module-qtquick-shapes, qml6-module-qtquick-effects, qml6-module-qt5compat-graphicaleffects, qml6-module-org-kde-kirigami, qml6-module-org-kde-desktop, qml6-module-org-kde-kirigamiaddons-formcard, qml6-module-org-kde-kirigamiaddons-components, qml6-module-org-kde-kirigamiaddons-delegates, kf6-breeze-icon-theme, libqt6sql6-sqlite, libqt6svg6, qt6-svg-plugins, qt6-qpa-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "kf6-breeze-icon-theme-rcc, fonts-noto-core")
include(CPack)
