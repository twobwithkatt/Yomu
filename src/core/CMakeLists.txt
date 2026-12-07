add_library(yomucore STATIC
    util/ZipArchive.cpp util/ZipArchive.h
    util/XmlUtil.cpp util/XmlUtil.h
    util/FileHash.cpp util/FileHash.h
    util/JsonTranslator.cpp util/JsonTranslator.h
    epub/EpubPaths.cpp epub/EpubPaths.h
    epub/EpubBook.cpp epub/EpubBook.h
    epub/TextExtractor.cpp epub/TextExtractor.h
    epub/BookSearch.cpp epub/BookSearch.h
    library/Types.cpp library/Types.h
    library/Database.cpp library/Database.h
    sync/SyncDocument.cpp sync/SyncDocument.h
    drive/DriveApi.cpp drive/DriveApi.h
    drive/DriveClient.cpp drive/DriveClient.h
    reader/ReaderStyle.cpp reader/ReaderStyle.h
    reader/ChapterDocument.cpp reader/ChapterDocument.h
    reader/ContentRegistry.cpp reader/ContentRegistry.h
    app/AppSettings.cpp app/AppSettings.h
    app/LibraryModel.cpp app/LibraryModel.h
    app/LibraryService.cpp app/LibraryService.h
    app/SyncService.cpp app/SyncService.h
    app/ReaderSession.cpp app/ReaderSession.h
    auth/GoogleAuth.cpp auth/GoogleAuth.h
)

target_include_directories(yomucore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(yomucore PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Sql PRIVATE ZLIB::ZLIB)
set_target_properties(yomucore PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(yomucore PUBLIC QT_NO_KEYWORDS)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(yomucore PRIVATE -Wall -Wextra)
endif()
