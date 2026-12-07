find_package(Qt6 6.8 REQUIRED COMPONENTS Qml Quick QuickControls2 WebEngineQuick WebChannel Widgets)
find_package(Qt6Keychain QUIET)
find_package(KF6Kirigami 6.0 REQUIRED)
find_package(KF6ColorScheme 6.0 REQUIRED)
find_package(KF6IconThemes 6.0 REQUIRED)
find_package(KF6KirigamiAddons 1.0 QUIET) # FormCard / Delegates (QML only, checked at runtime)

qt_add_executable(yomu
    main.cpp
    AppController.cpp AppController.h
    SchemeHandler.cpp SchemeHandler.h
    LanguageManager.cpp LanguageManager.h
    ColorSchemeController.cpp ColorSchemeController.h
)

file(GLOB YOMU_QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
     qml/*.qml qml/components/*.qml)
file(GLOB YOMU_ICON_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/icons/*.svg)
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_policy(SET QTP0004 OLD) # components/ shares the module's qmldir

qt_add_qml_module(yomu
    URI Yomu
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES ${YOMU_QML_FILES}
    RESOURCES ${YOMU_ICON_FILES}
    NO_LINT
    NO_IMPORT_SCAN # shared Qt: plugins are found at runtime
)

qt_add_resources(yomu "yomu_web" PREFIX "/web" BASE web FILES web/reader.js web/reader.css)
qt_add_resources(yomu "yomu_i18n" PREFIX "/i18n" BASE i18n FILES i18n/vi.json i18n/en.json)
set(YOMU_APP_ICON ${PROJECT_SOURCE_DIR}/data/icons/${YOMU_APP_ID}.svg)
set_source_files_properties(${YOMU_APP_ICON} PROPERTIES QT_RESOURCE_ALIAS app.svg)
qt_add_resources(yomu "yomu_icons" PREFIX "/icons" FILES ${YOMU_APP_ICON})
qt_add_resources(yomu "yomu_colors" PREFIX "/colors" BASE colors FILES colors/YomuLight.colors colors/YomuDark.colors)

target_link_libraries(yomu PRIVATE
    yomucore
    Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::WebEngineQuick Qt6::WebChannel Qt6::Widgets
    KF6::ColorScheme KF6::IconThemes)

target_compile_definitions(yomu PRIVATE
    YOMU_VERSION="${PROJECT_VERSION}"
    YOMU_APP_ID="${YOMU_APP_ID}"
    YOMU_GOOGLE_CLIENT_ID="${YOMU_GOOGLE_CLIENT_ID}"
    YOMU_GOOGLE_CLIENT_SECRET="${YOMU_GOOGLE_CLIENT_SECRET}")

if(Qt6Keychain_FOUND)
    target_sources(yomu PRIVATE KeychainTokenStore.cpp KeychainTokenStore.h)
    target_link_libraries(yomu PRIVATE Qt6Keychain::Qt6Keychain)
    target_compile_definitions(yomu PRIVATE YOMU_HAVE_KEYCHAIN)
    message(STATUS "Yomu: storing Google tokens in the system keychain (QtKeychain)")
else()
    message(STATUS "Yomu: QtKeychain not found, Google tokens are kept in the settings file")
endif()

set_target_properties(yomu PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON)

install(TARGETS yomu RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
