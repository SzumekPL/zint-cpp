cmake_minimum_required(VERSION 3.24)
project(zint_cpp LANGUAGES C CXX)

include(FetchContent)
# SOURCE_SUBDIR points nowhere on purpose: zint's own CMake adds its getopt (GPL programs use it), searches the
# system for libpng and gs1encoders, and has install rules. Only its backend (BSD-3) is built, below.
FetchContent_Declare(zint
    GIT_REPOSITORY https://github.com/zint/zint.git
    GIT_TAG        2.16.0 # .github/upstream-check.sh reads and bumps this line
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  none
)
FetchContent_MakeAvailable(zint)

# The same files as zint_SRCS in zint's backend/CMakeLists.txt: all but the PNG output and the DLL's version.
file(GLOB zint_sources CONFIGURE_DEPENDS ${zint_SOURCE_DIR}/backend/*.c)
list(REMOVE_ITEM zint_sources ${zint_SOURCE_DIR}/backend/png.c ${zint_SOURCE_DIR}/backend/dllversion.c)
add_library(zint_backend STATIC ${zint_sources})
target_include_directories(zint_backend PUBLIC $<BUILD_INTERFACE:${zint_SOURCE_DIR}/backend>)
# The macros of zint's CMake: ZINT_VERSION is used by no backend file, ZINT_HAVE_GS1SE needs the GS1 library.
target_compile_definitions(zint_backend PRIVATE ZINT_NO_PNG)
if(NOT MSVC)
    target_link_libraries(zint_backend PUBLIC m)
endif()

# C++17 stand-ins for std::expected and std::span (header-only; the header picks std:: when it can).
# SOURCE_SUBDIR points nowhere on purpose: we only need their headers, not their CMake projects.
FetchContent_Declare(tl_expected
    GIT_REPOSITORY https://github.com/TartanLlama/expected.git
    GIT_TAG        v1.3.1
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  none)
FetchContent_Declare(span_lite
    GIT_REPOSITORY https://github.com/martinmoene/span-lite.git
    GIT_TAG        v0.11.0
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  none)
FetchContent_MakeAvailable(tl_expected span_lite)

include(GNUInstallDirs)
add_library(zint_cpp INTERFACE)
add_library(zint_cpp::zint_cpp ALIAS zint_cpp) # same name as after find_package
target_include_directories(zint_cpp INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${tl_expected_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${span_lite_SOURCE_DIR}/include>
    # zint_cpp/ first: our zint.h and stand-ins win over other copies in the same prefix
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/zint_cpp>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(zint_cpp INTERFACE zint_backend)
target_compile_features(zint_cpp INTERFACE cxx_std_17)

# cmake --install, then find_package(zint_cpp CONFIG) + zint_cpp::zint_cpp.
install(FILES include/zint.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
# zint.h, the library and the stand-ins in subdirectories, so they never overwrite another
# package's copy of the same files (a system zint installs zint.h and libzint.a too).
install(FILES ${zint_SOURCE_DIR}/backend/zint.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/zint_cpp)
install(FILES ${tl_expected_SOURCE_DIR}/include/tl/expected.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/zint_cpp/tl)
install(FILES ${span_lite_SOURCE_DIR}/include/nonstd/span.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/zint_cpp/nonstd)
install(TARGETS zint_cpp zint_backend EXPORT zint_cpp-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/zint_cpp)
install(EXPORT zint_cpp-targets NAMESPACE zint_cpp:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zint_cpp)
install(FILES cmake/zint_cpp-config.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zint_cpp)

enable_testing()
add_executable(zint_test test/zint_test.cpp)
target_link_libraries(zint_test PRIVATE zint_cpp)
add_test(NAME zint_test COMMAND zint_test)
