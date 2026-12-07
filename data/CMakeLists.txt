configure_file(yomu.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/${YOMU_APP_ID}.desktop @ONLY)
configure_file(yomu.metainfo.xml.in ${CMAKE_CURRENT_BINARY_DIR}/${YOMU_APP_ID}.metainfo.xml @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${YOMU_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${YOMU_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES icons/${YOMU_APP_ID}.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
