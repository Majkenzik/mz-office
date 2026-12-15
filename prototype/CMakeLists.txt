cmake_minimum_required(VERSION 3.21)
project(MZRoundtrip LANGUAGES CXX)

# Standalone probe, independent of Qt Quick, Wayland and the PDF backend.
find_package(Qt6 6.9 REQUIRED COMPONENTS Gui)
find_path(LOK_INCLUDE_DIR LibreOfficeKit/LibreOfficeKit.hxx
    HINTS "${LO_ROOT}/usr/include" REQUIRED)
add_executable(roundtrip roundtrip.cpp)
target_compile_features(roundtrip PRIVATE cxx_std_17)
target_compile_options(roundtrip PRIVATE -Wall -Wextra)
target_include_directories(roundtrip SYSTEM PRIVATE "${LOK_INCLUDE_DIR}")
target_link_libraries(roundtrip PRIVATE Qt6::Gui ${CMAKE_DL_LIBS})
