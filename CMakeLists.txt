cmake_minimum_required(VERSION 3.21)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(STRINGS "VERSION" MZ_RELEASE LIMIT_COUNT 1)
project(MZOffice VERSION ${MZ_RELEASE} LANGUAGES CXX)

find_package(LibArchive REQUIRED)

find_package(Qt6 6.9 REQUIRED COMPONENTS Quick QuickControls2)
qt_standard_project_setup()
find_path(LOK_INCLUDE_DIR LibreOfficeKit/LibreOfficeKit.hxx
    HINTS "${LO_ROOT}/usr/include" NO_CACHE REQUIRED)

add_library(office_engine OBJECT editor/EngineMain.cpp editor/OfficePage.cpp editor/OfficePage.h
    editor/FileStore.cpp editor/Outline.cpp editor/PdfActions.cpp editor/Sheet.cpp editor/PageView.cpp)
if(APPLE)
    enable_language(OBJCXX)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    find_package(ZLIB REQUIRED)
    target_sources(office_engine PRIVATE editor/MacPdf.mm editor/MacTextServices.mm)
    set_source_files_properties(editor/MacPdf.mm editor/MacTextServices.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(office_engine PROPERTIES OBJCXX_STANDARD 17 OBJCXX_STANDARD_REQUIRED YES)
    target_link_libraries(office_engine PUBLIC "-framework PDFKit" "-framework AppKit"
        "-framework CoreGraphics" ZLIB::ZLIB)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-qt6)
    qt_add_executable(pdf-edit editor/PdfEdit.cpp)
    target_link_libraries(pdf-edit PRIVATE Qt6::Core)
    add_dependencies(office_engine pdf-edit)
    target_sources(office_engine PRIVATE editor/PdfDocument.cpp)
    target_link_libraries(office_engine PUBLIC PkgConfig::POPPLER)
endif()
target_compile_features(office_engine PUBLIC cxx_std_17)
target_compile_options(office_engine PRIVATE -Wall -Wextra)
target_include_directories(office_engine PUBLIC editor)
target_include_directories(office_engine SYSTEM PRIVATE "${LOK_INCLUDE_DIR}")
target_link_libraries(office_engine PUBLIC Qt6::Quick Qt6::QuickControls2 LibArchive::LibArchive ${CMAKE_DL_LIBS})
qt_add_resources(office_engine assets PREFIX "/" FILES
    editor/StudioSidebar.qml editor/ShortcutHelp.qml
    editor/Main.qml editor/Studio.js editor/WindowFrame.qml editor/SlashMenu.qml editor/Home.qml editor/CellBar.qml editor/SheetName.qml
    editor/SheetHeaders.qml editor/FormatBar.qml editor/PdfTools.qml editor/FindBar.qml editor/ActionButton.qml editor/plan.fodt editor/blank.fodt
    editor/blank.fods editor/budget.fods prototype/sample.fods assets/icon.svg)

qt_add_executable(mz-office editor/main.cpp)
target_link_libraries(mz-office PRIVATE office_engine)
target_compile_definitions(mz-office PRIVATE MZ_VERSION="${PROJECT_VERSION}")

option(BUILD_TESTING "Build the Qt editor tests" OFF)
if(APPLE)
    target_sources(mz-office PRIVATE editor/MacPicker.cpp editor/MacPicker.h)
    target_link_libraries(mz-office PRIVATE Qt6::Widgets)
    set_target_properties(mz-office PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "MZ Office"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
        INSTALL_RPATH "@executable_path/../Frameworks")
    if(BUILD_TESTING)
        find_package(Qt6 REQUIRED COMPONENTS Test)
        target_sources(mz-office PRIVATE tests/mac.cpp)
        target_compile_definitions(mz-office PRIVATE MZ_MAC_SMOKE_TEST)
        target_link_libraries(mz-office PRIVATE Qt6::Test)
    endif()
elseif(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(editor-test tests/editor.cpp)
    target_link_libraries(editor-test PRIVATE office_engine Qt6::Test)
    # Do not embed the packager's absolute build directory in QTEST_MAIN.
    target_compile_options(editor-test PRIVATE -UQT_TESTCASE_BUILDDIR)
    qt_add_executable(editor-bench tests/benchmark.cpp)
    target_link_libraries(editor-bench PRIVATE office_engine Qt6::Test)
endif()
