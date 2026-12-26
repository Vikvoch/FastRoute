cmake_minimum_required(VERSION 3.24)

project(FastRoute VERSION 0.3.0 DESCRIPTION "Route analysis for orienteering" LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(FASTROUTE_BUILD_TESTS "Build unit tests" ON)

# Make vcpkg manifest packages (installed by tools/vcpkg-install.cmd) discoverable.
# The triplet follows the compiler: MSVC -> x64-windows, MinGW -> x64-mingw-dynamic.
if(MINGW)
    set(_fr_default_triplet x64-mingw-dynamic)
else()
    set(_fr_default_triplet x64-windows)
endif()
set(FR_VCPKG_TRIPLET "${_fr_default_triplet}" CACHE STRING "vcpkg triplet under vcpkg_installed/")
set(FR_VCPKG_DIR "${CMAKE_SOURCE_DIR}/vcpkg_installed/${FR_VCPKG_TRIPLET}")
if(EXISTS "${FR_VCPKG_DIR}")
    list(APPEND CMAKE_PREFIX_PATH "${FR_VCPKG_DIR}")
endif()

# Windows installs are flat (FastRoute.exe at the top of the install dir, as installers expect).
# Set before find_package(Qt6), which writes Qt's deploy support file with this value, and as a normal
# variable so that it also wins over the "bin" that GNUInstallDirs caches.
if(WIN32)
    set(CMAKE_INSTALL_BINDIR ".")
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent Pdf Svg)
qt_standard_project_setup()

find_package(libheif CONFIG QUIET)
find_package(miniz CONFIG QUIET)

if(MSVC)
    add_compile_options(/W3 /utf-8 /permissive- /Zc:__cplusplus /MP /bigobj)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall)
    if(MINGW)
        add_compile_options(-Wa,-mbig-obj)
    endif()
endif()
if(WIN32)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# ---------------------------------------------------------------------------
# Core library: data model, algorithms, importers, exporters, file formats.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE FR_CORE_SOURCES CONFIGURE_DEPENDS
    src/core/*.cpp src/core/*.h
    src/io/*.cpp src/io/*.h)
add_library(fastroute_core STATIC ${FR_CORE_SOURCES})
target_include_directories(fastroute_core PUBLIC src)
# Widgets: some core classes show dialogs exactly like the original (importer session selectors,
# export size selectors in QuickRoute.BusinessEntities.Forms).
target_link_libraries(fastroute_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Concurrent Qt6::Pdf Qt6::Svg)

if(libheif_FOUND)
    target_link_libraries(fastroute_core PRIVATE heif)
    target_compile_definitions(fastroute_core PRIVATE FR_HAVE_LIBHEIF=1)
    message(STATUS "HEIC/HEIF: libheif")
else()
    message(STATUS "HEIC/HEIF: libheif not found - falling back to Windows Imaging Component")
endif()
if(WIN32)
    target_link_libraries(fastroute_core PRIVATE windowscodecs ole32 crypt32)
endif()

if(miniz_FOUND)
    target_link_libraries(fastroute_core PUBLIC miniz::miniz)
    target_compile_definitions(fastroute_core PUBLIC FR_HAVE_MINIZ=1)
else()
    message(WARNING "miniz not found - KMZ import/export disabled. Run tools/vcpkg-install.cmd")
endif()

# ---------------------------------------------------------------------------
# UI library (widgets, dialogs, main window)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE FR_UI_SOURCES CONFIGURE_DEPENDS src/ui/*.cpp src/ui/*.h src/ui/*.ui)
add_library(fastroute_ui STATIC ${FR_UI_SOURCES})
target_link_libraries(fastroute_ui PUBLIC fastroute_core Qt6::Widgets)
if(WIN32)
    target_link_libraries(fastroute_ui PRIVATE dwmapi)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
# The version (project(VERSION) above) goes into version.h and the Windows version resource.
configure_file(src/app/version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/app/version.h" @ONLY)
set(FR_APP_SOURCES src/app/main.cpp resources/fastroute.qrc)
if(WIN32)
    set(FR_RESOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    configure_file(resources/fastroute.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/fastroute.rc" @ONLY)
    list(APPEND FR_APP_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/generated/fastroute.rc")
    # The resource compiler's dependency scan misses the icons: recompile when they change.
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/generated/fastroute.rc" PROPERTIES OBJECT_DEPENDS
        "${FR_RESOURCES_DIR}/FastRoute.ico;${FR_RESOURCES_DIR}/FastRouteDocument.ico")
endif()
qt_add_executable(FastRoute WIN32 ${FR_APP_SOURCES})
target_include_directories(FastRoute PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(FastRoute PRIVATE fastroute_ui)
set_target_properties(FastRoute PROPERTIES OUTPUT_NAME FastRoute)

# Deploy Qt runtime next to the executable after build (Windows).
if(WIN32)
    get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qtbin "${_qmake}" DIRECTORY)
    # MSVC: the VC++ runtime is installed system-wide. MinGW: windeployqt copies libstdc++,
    # libgcc and winpthread next to the exe, or it would not start outside the dev PATH.
    if(MSVC)
        set(_fr_runtime_flag --no-compiler-runtime)
    else()
        set(_fr_runtime_flag --compiler-runtime)
    endif()
    add_custom_command(TARGET FastRoute POST_BUILD
        COMMAND "${_qtbin}/windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw
                ${_fr_runtime_flag} "$<TARGET_FILE:FastRoute>" > NUL 2>&1 || (exit 0)
        COMMENT "Deploying Qt runtime")
    if(libheif_FOUND OR miniz_FOUND)
        add_custom_command(TARGET FastRoute POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_RUNTIME_DLLS:FastRoute>" "$<TARGET_FILE_DIR:FastRoute>"
            COMMAND_EXPAND_LISTS)
    endif()
    # libheif loads its codec DLLs (libde265, x265) indirectly: copy every vcpkg runtime DLL.
    file(GLOB FR_VCPKG_DLLS "${FR_VCPKG_DIR}/bin/*.dll")
    if(FR_VCPKG_DLLS)
        add_custom_command(TARGET FastRoute POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FR_VCPKG_DLLS} "$<TARGET_FILE_DIR:FastRoute>")
    endif()
endif()

# ---------------------------------------------------------------------------
# Install: a clean, self-contained copy of the application for packaging.
#   cmake --install build --prefix dist/FastRoute     (tools/package.cmd does this and builds the installer)
# ---------------------------------------------------------------------------
install(TARGETS FastRoute RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" BUNDLE DESTINATION .)
# Qt libraries and plugins (windeployqt on Windows, macdeployqt on macOS), including the MinGW runtime.
qt_generate_deploy_app_script(TARGET FastRoute OUTPUT_SCRIPT FR_DEPLOY_SCRIPT NO_TRANSLATIONS
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_TOOL_OPTIONS --no-system-d3d-compiler --no-opengl-sw)
install(SCRIPT "${FR_DEPLOY_SCRIPT}")
if(WIN32)
    # vcpkg DLLs (libheif loads its codec DLLs indirectly, so all of them) and the .qrt document icon.
    if(FR_VCPKG_DLLS)
        install(FILES ${FR_VCPKG_DLLS} DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
    install(FILES resources/FastRouteDocument.ico DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
install(DIRECTORY licenses/ DESTINATION licenses)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(FASTROUTE_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    get_target_property(_qmake_t Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_for_tests "${_qmake_t}" DIRECTORY)
    # Every tests/test_<name>.cpp becomes its own QtTest executable "test_<name>".
    # Tests find test data through FR_TESTDATA_DIR (git-ignored testdata/ folder).
    file(GLOB FR_TEST_SOURCES CONFIGURE_DEPENDS tests/test_*.cpp)
    foreach(_src ${FR_TEST_SOURCES})
        get_filename_component(_name "${_src}" NAME_WE)
        add_executable(${_name} "${_src}")
        target_link_libraries(${_name} PRIVATE fastroute_core Qt6::Test)
        # UI tests (test_dialogs, test_ui*) need the UI library and the icon resources.
        if(_name STREQUAL "test_dialogs" OR _name MATCHES "^test_ui")
            target_link_libraries(${_name} PRIVATE fastroute_ui)
            target_sources(${_name} PRIVATE resources/fastroute.qrc)
        endif()
        target_compile_definitions(${_name} PRIVATE FR_TESTDATA_DIR="${CMAKE_SOURCE_DIR}/testdata")
        add_test(NAME ${_name} COMMAND ${_name})
        set_tests_properties(${_name} PROPERTIES ENVIRONMENT
            "PATH=${_qt_bin_for_tests}\;${FR_VCPKG_DIR}/bin\;$ENV{PATH}")
    endforeach()
endif()
