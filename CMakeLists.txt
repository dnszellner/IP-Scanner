cmake_minimum_required(VERSION 3.16)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

project(OpenIPScanner
    VERSION 0.8.6
    DESCRIPTION "Network scanner for Windows and Linux"
    HOMEPAGE_URL "https://github.com/dnszellner/IP-Scanner"
    LANGUAGES CXX)

set(APP_DISPLAY_VERSION "0.8.6")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Prefer Qt 6, fall back to Qt 5.15
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)
message(STATUS "Building with Qt ${QT_VERSION}")

set(APP_TARGET openipscanner)

set(CORE_SOURCES
    src/core/HostInfo.h            src/core/HostInfo.cpp
    src/core/IpRange.h             src/core/IpRange.cpp
    src/core/NetworkInfo.h         src/core/NetworkInfo.cpp
    src/core/Pinger.h              src/core/Pinger.cpp
    src/core/ArpResolver.h         src/core/ArpResolver.cpp
    src/core/Ipv6Resolver.h        src/core/Ipv6Resolver.cpp
    src/core/NetBios.h             src/core/NetBios.cpp
    src/core/Mdns.h                src/core/Mdns.cpp
    src/core/PortProbe.h           src/core/PortProbe.cpp
    src/core/Shares.h              src/core/Shares.cpp
    src/core/OuiDatabase.h         src/core/OuiDatabase.cpp
    src/core/ScanOptions.h         src/core/ScanOptions.cpp
    src/core/HostProber.h          src/core/HostProber.cpp
    src/core/Scanner.h             src/core/Scanner.cpp
    src/core/WakeOnLan.h           src/core/WakeOnLan.cpp
)

set(UI_SOURCES
    src/ui/AppIcons.h              src/ui/AppIcons.cpp
    src/ui/LanguageManager.h       src/ui/LanguageManager.cpp
    src/ui/translations/TranslationCatalog.h
    src/ui/translations/TranslationDe.cpp
    src/ui/translations/TranslationNl.cpp
    src/ui/ThemeManager.h          src/ui/ThemeManager.cpp
    src/ui/ThemeSupport.h          src/ui/ThemeSupport.cpp
    src/ui/ThemePalettes.cpp
    src/ui/ThemeStyleSheets.cpp
    src/ui/ThemeStyle.cpp
    src/ui/CommentStore.h          src/ui/CommentStore.cpp
    src/ui/DesktopNotifier.h       src/ui/DesktopNotifier.cpp
    src/ui/ResultsModel.h          src/ui/ResultsModel.cpp
    src/ui/ShareButtonsDelegate.h  src/ui/ShareButtonsDelegate.cpp
    src/ui/HostFilterProxy.h       src/ui/HostFilterProxy.cpp
    src/ui/Launcher.h              src/ui/Launcher.cpp
    src/ui/Exporter.h              src/ui/Exporter.cpp
    src/ui/SettingsDialog.h        src/ui/SettingsDialog.cpp
    src/ui/ShutdownDialog.h        src/ui/ShutdownDialog.cpp
    src/ui/MainWindow.h            src/ui/MainWindow.cpp
)

add_library(openipscanner_core STATIC ${CORE_SOURCES})
target_include_directories(openipscanner_core PUBLIC
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/core>)
target_link_libraries(openipscanner_core PUBLIC
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network)
if(MSVC)
    target_compile_options(openipscanner_core PRIVATE /utf-8 /W3 /GS /guard:cf /sdl)
else()
    target_compile_options(openipscanner_core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -fstack-protector-strong -D_FORTIFY_SOURCE=2>)
endif()
if(WIN32)
    target_compile_definitions(openipscanner_core PUBLIC
        WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0601)
    target_link_libraries(openipscanner_core PUBLIC iphlpapi ws2_32 netapi32)
endif()

set(APP_SOURCES
    src/main.cpp
    packaging/resources.qrc
    ${UI_SOURCES}
)

if(WIN32)
    set(RC_INTERNAL_NAME "openipscanner")
    set(RC_ORIGINAL_FILENAME "openipscanner.exe")
    configure_file(packaging/windows/openipscanner.rc.in ${CMAKE_CURRENT_BINARY_DIR}/openipscanner.rc @ONLY)
    set(RC_INTERNAL_NAME "OpenIPScanner-Standalone")
    set(RC_ORIGINAL_FILENAME "OpenIPScanner-Standalone.exe")
    configure_file(packaging/windows/openipscanner.rc.in ${CMAKE_CURRENT_BINARY_DIR}/standalone_stub.rc @ONLY)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/openipscanner.rc PROPERTIES SKIP_AUTOGEN ON)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/standalone_stub.rc PROPERTIES SKIP_AUTOGEN ON)
    add_library(app_win_rc OBJECT ${CMAKE_CURRENT_BINARY_DIR}/openipscanner.rc)
    set_target_properties(app_win_rc PROPERTIES AUTOMOC OFF AUTORCC OFF AUTOUIC OFF)
    list(APPEND APP_SOURCES $<TARGET_OBJECTS:app_win_rc>)
endif()

add_executable(${APP_TARGET} WIN32 ${APP_SOURCES})

target_include_directories(${APP_TARGET} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/core>
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/ui>)
target_compile_definitions(${APP_TARGET} PRIVATE
    APP_VERSION="${APP_DISPLAY_VERSION}"
    APP_HOMEPAGE="${PROJECT_HOMEPAGE_URL}")
target_link_libraries(${APP_TARGET} PRIVATE
    openipscanner_core
    Qt${QT_VERSION_MAJOR}::Widgets)

if(MSVC)
    target_compile_options(${APP_TARGET} PRIVATE /utf-8 /W3 /GS /guard:cf /sdl)
    target_link_options(${APP_TARGET} PRIVATE /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /CETCOMPAT)
else()
    target_compile_options(${APP_TARGET} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -fstack-protector-strong -D_FORTIFY_SOURCE=2>)
    if(MINGW)
        # no --use-temp-file
    elseif(UNIX AND NOT APPLE)
        target_link_options(${APP_TARGET} PRIVATE -Wl,-z,relro,-z,now -Wl,-z,noexecstack)
    endif()
endif()

if(UNIX AND NOT APPLE)
    find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS DBus)
    if(Qt${QT_VERSION_MAJOR}DBus_FOUND)
        target_link_libraries(${APP_TARGET} PRIVATE Qt${QT_VERSION_MAJOR}::DBus)
        target_compile_definitions(${APP_TARGET} PRIVATE OPENIPSCANNER_HAS_QT_DBUS)
        message(STATUS "Qt${QT_VERSION_MAJOR}::DBus enabled for native Linux desktop notifications")
    endif()
endif()

if(WIN32)
    target_link_libraries(${APP_TARGET} PRIVATE dwmapi shell32 advapi32 ole32)
    if(MSVC)
        target_link_libraries(${APP_TARGET} PRIVATE runtimeobject)
    endif()

    option(BUILD_WINDOWS_INSTALLER "Automatically build Windows NSIS installer during compilation" ON)

    if(BUILD_WINDOWS_INSTALLER)
        set(_pf86_env "ProgramFiles(x86)")
        find_program(MAKENSIS_EXECUTABLE NAMES makensis
            HINTS
                "$ENV{${_pf86_env}}/NSIS"
                "$ENV{ProgramFiles}/NSIS"
                "$ENV{LOCALAPPDATA}/Programs/NSIS"
                "$ENV{ChocolateyInstall}/bin"
            PATHS
                "C:/Program Files (x86)/NSIS"
                "C:/Program Files/NSIS"
        )
        if(MAKENSIS_EXECUTABLE)
            message(STATUS "Found makensis: ${MAKENSIS_EXECUTABLE}")
            file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" WIN_SOURCE_DIR)
            set(NSIS_INSTALLER_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/installer.nsi")
            configure_file(packaging/windows/installer.nsi.in "${NSIS_INSTALLER_SCRIPT}" @ONLY)
        else()
            message(WARNING "makensis (NSIS 3) not found; OpenIPScanner-Setup.exe will not be built.")
        endif()
    endif()

    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    include(InstallRequiredSystemLibraries)

    # Helper targets for producing the single-file standalone Windows executable
    add_executable(standalone_stub WIN32
        packaging/windows/standalone_stub.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/standalone_stub.rc)
    set_target_properties(standalone_stub PROPERTIES AUTOMOC OFF AUTORCC OFF)
    target_compile_definitions(standalone_stub PRIVATE
        WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0602)
    target_link_libraries(standalone_stub PRIVATE cabinet shell32 user32)
    if(MSVC)
        set_property(TARGET standalone_stub PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(standalone_stub PRIVATE /utf-8 /W3 /GS /guard:cf /sdl)
        target_link_options(standalone_stub PRIVATE /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /CETCOMPAT)
    elseif(MINGW)
        target_compile_options(standalone_stub PRIVATE -municode)
        target_link_options(standalone_stub PRIVATE -municode -static)
    endif()

    add_executable(standalone_packer
        packaging/windows/standalone_packer.cpp)
    set_target_properties(standalone_packer PROPERTIES AUTOMOC OFF AUTORCC OFF)
    target_compile_definitions(standalone_packer PRIVATE
        WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0602)
    target_link_libraries(standalone_packer PRIVATE cabinet)
    if(MSVC)
        set_property(TARGET standalone_packer PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(standalone_packer PRIVATE /utf-8 /W3 /GS /guard:cf /sdl)
        target_link_options(standalone_packer PRIVATE /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /CETCOMPAT)
    elseif(MINGW)
        target_compile_options(standalone_packer PRIVATE -municode)
        target_link_options(standalone_packer PRIVATE -municode -static)
    endif()

    add_dependencies(${APP_TARGET} standalone_stub standalone_packer)

    # Automatically locate windeployqt from the resolved Qt installation
    if(TARGET Qt6::windeployqt)
        get_target_property(WINDEPLOYQT_EXECUTABLE Qt6::windeployqt LOCATION)
    else()
        get_target_property(_qmake_loc Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
        if(_qmake_loc)
            get_filename_component(_qt_bin_dir "${_qmake_loc}" DIRECTORY)
        endif()
        find_program(WINDEPLOYQT_EXECUTABLE NAMES windeployqt
            HINTS "${_qt_bin_dir}" "${Qt${QT_VERSION_MAJOR}_DIR}/../../../bin")
    endif()

    if(WINDEPLOYQT_EXECUTABLE)
        message(STATUS "Found windeployqt: ${WINDEPLOYQT_EXECUTABLE}")
        set(STANDALONE_STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/standalone_stage/$<CONFIG>")

        set(_copy_msvc_runtime_cmds "")
        if(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
            set(_copy_msvc_runtime_cmds
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                        ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
                        "$<TARGET_FILE_DIR:${APP_TARGET}>/"
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                        ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
                        "${STANDALONE_STAGE_DIR}/"
            )
        endif()

        set(_windeployqt_compiler_flag "--no-compiler-runtime")
        if(MINGW)
            set(_windeployqt_compiler_flag "--compiler-runtime")
        endif()

        set(_nsis_installer_cmds "")
        set(_nsis_comment_suffix "")
        if(BUILD_WINDOWS_INSTALLER AND MAKENSIS_EXECUTABLE)
            set(NSIS_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/nsis_gen/$<CONFIG>")
            file(TO_NATIVE_PATH "${NSIS_GEN_DIR}" _nsis_gen_dir_native)
            file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/release/OpenIPScanner-Setup.exe" _nsis_out_file_native)
            file(TO_NATIVE_PATH "${NSIS_INSTALLER_SCRIPT}" _nsis_script_native)
            set(_nsis_installer_cmds
                COMMAND "${CMAKE_COMMAND}"
                        "-DSTAGE_DIR=${STANDALONE_STAGE_DIR}"
                        "-DOUT_DIR=${NSIS_GEN_DIR}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/generate_nsis_file_lists.cmake"
                COMMAND "${MAKENSIS_EXECUTABLE}"
                        /V2
                        /INPUTCHARSET UTF8
                        "/DNSIS_GEN_DIR=${_nsis_gen_dir_native}"
                        "/DOUT_FILE=${_nsis_out_file_native}"
                        "${_nsis_script_native}"
            )
            set(_nsis_comment_suffix " and Windows installer (OpenIPScanner-Setup.exe)")
        endif()

        add_custom_command(TARGET ${APP_TARGET} POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    ${_windeployqt_compiler_flag}
                    --no-opengl-sw
                    --no-system-d3d-compiler
                    --no-system-dxc-compiler
                    "$<TARGET_FILE:${APP_TARGET}>"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
                    "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
                    "$<TARGET_FILE_DIR:${APP_TARGET}>/"
            COMMAND "${CMAKE_COMMAND}" -E remove_directory "${STANDALONE_STAGE_DIR}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${STANDALONE_STAGE_DIR}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "$<TARGET_FILE:${APP_TARGET}>"
                    "${STANDALONE_STAGE_DIR}/openipscanner.exe"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
                    "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
                    "${STANDALONE_STAGE_DIR}/"
            ${_copy_msvc_runtime_cmds}
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    ${_windeployqt_compiler_flag}
                    --no-opengl-sw
                    --no-system-d3d-compiler
                    --no-system-dxc-compiler
                    --dir "${STANDALONE_STAGE_DIR}"
                    "${STANDALONE_STAGE_DIR}/openipscanner.exe"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/release"
            COMMAND "${CMAKE_COMMAND}" -E remove -f
                    "${CMAKE_CURRENT_SOURCE_DIR}/release/openipscanner.exe"
            COMMAND "$<TARGET_FILE:standalone_packer>"
                    "$<TARGET_FILE:standalone_stub>"
                    "${STANDALONE_STAGE_DIR}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/release/OpenIPScanner-Standalone.exe"
            ${_nsis_installer_cmds}
            COMMAND "${CMAKE_COMMAND}" -E remove -f
                    "${CMAKE_CURRENT_SOURCE_DIR}/OpenIPScanner-Standalone.exe"
            COMMENT "Bundling Qt runtime, standalone executable${_nsis_comment_suffix} into release/..."
        )
    else()
        message(WARNING "windeployqt not found; Windows release packages (OpenIPScanner-Setup.exe and OpenIPScanner-Standalone.exe) will not be created.")
    endif()
elseif(UNIX AND NOT APPLE)
    option(BUILD_STANDALONE_APPIMAGE "Automatically build standalone .AppImage during compilation" ON)
    option(BUILD_STANDALONE_FLATPAK "Automatically build standalone .flatpak bundle during compilation" ON)

    set(_linux_post_build_cmds
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/release"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:${APP_TARGET}>"
                "${CMAKE_CURRENT_SOURCE_DIR}/release/openipscanner"
    )
    if(BUILD_STANDALONE_APPIMAGE)
        list(APPEND _linux_post_build_cmds
            COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/build-appimage.sh"
                    "$<TARGET_FILE:${APP_TARGET}>"
                    "${CMAKE_CURRENT_SOURCE_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}"
        )
    endif()
    if(BUILD_STANDALONE_FLATPAK)
        list(APPEND _linux_post_build_cmds
            COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/build-flatpak.sh"
                    "$<TARGET_FILE:${APP_TARGET}>"
                    "${CMAKE_CURRENT_SOURCE_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}"
        )
    endif()

    add_custom_command(TARGET ${APP_TARGET} POST_BUILD
        ${_linux_post_build_cmds}
        COMMENT "Packaging Linux release artifacts (binary, AppImage, Flatpak) into release/..."
    )
endif()

# ---------------------------------------------------------------------------
# Tests (CTest / QtTest)
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS Test)
    if(Qt${QT_VERSION_MAJOR}Test_FOUND)
        set(TEST_UI_SOURCES
            src/ui/AppIcons.h              src/ui/AppIcons.cpp
            src/ui/CommentStore.h          src/ui/CommentStore.cpp
            src/ui/DesktopNotifier.h       src/ui/DesktopNotifier.cpp
            src/ui/Exporter.h              src/ui/Exporter.cpp
            src/ui/HostFilterProxy.h       src/ui/HostFilterProxy.cpp
            src/ui/LanguageManager.h       src/ui/LanguageManager.cpp
            src/ui/Launcher.h              src/ui/Launcher.cpp
            src/ui/ResultsModel.h          src/ui/ResultsModel.cpp
            src/ui/translations/TranslationCatalog.h
            src/ui/translations/TranslationDe.cpp
            src/ui/translations/TranslationNl.cpp
        )
        add_executable(openipscanner_tests
            tests/TestOpenIPScanner.cpp
            packaging/resources.qrc
            ${TEST_UI_SOURCES}
        )
        target_include_directories(openipscanner_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/src/core
            ${CMAKE_CURRENT_SOURCE_DIR}/src/ui)
        target_compile_definitions(openipscanner_tests PRIVATE
            APP_VERSION="${APP_DISPLAY_VERSION}"
            APP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        target_link_libraries(openipscanner_tests PRIVATE
            openipscanner_core
            Qt${QT_VERSION_MAJOR}::Widgets
            Qt${QT_VERSION_MAJOR}::Test)
        if(MSVC)
            target_compile_options(openipscanner_tests PRIVATE /utf-8 /W3)
        else()
            target_compile_options(openipscanner_tests PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
        endif()
        if(UNIX AND NOT APPLE AND Qt${QT_VERSION_MAJOR}DBus_FOUND)
            target_link_libraries(openipscanner_tests PRIVATE Qt${QT_VERSION_MAJOR}::DBus)
            target_compile_definitions(openipscanner_tests PRIVATE OPENIPSCANNER_HAS_QT_DBUS)
        endif()
        if(WIN32)
            target_link_libraries(openipscanner_tests PRIVATE advapi32 ole32)
            if(MSVC)
                target_link_libraries(openipscanner_tests PRIVATE runtimeobject)
            endif()
        endif()
        add_test(NAME OpenIPScannerTests COMMAND openipscanner_tests)
        if(WIN32)
            set_tests_properties(OpenIPScannerTests PROPERTIES ENVIRONMENT "QT_ASSUME_STDERR_HAS_CONSOLE=1")
            add_custom_command(TARGET openipscanner_tests POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                        "$<TARGET_FILE:Qt${QT_VERSION_MAJOR}::Test>"
                        "$<TARGET_FILE:Qt${QT_VERSION_MAJOR}::Core>"
                        "$<TARGET_FILE:Qt${QT_VERSION_MAJOR}::Gui>"
                        "$<TARGET_FILE:Qt${QT_VERSION_MAJOR}::Widgets>"
                        "$<TARGET_FILE:Qt${QT_VERSION_MAJOR}::Network>"
                        "$<TARGET_FILE_DIR:openipscanner_tests>/"
                COMMENT "Copying Qt runtime DLLs for openipscanner_tests..."
            )
        elseif(UNIX AND NOT APPLE)
            set_tests_properties(OpenIPScannerTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        endif()
        message(STATUS "Unit tests enabled: OpenIPScannerTests")
    else()
        message(STATUS "Qt${QT_VERSION_MAJOR}::Test not found; skipping unit tests")
    endif()
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
include(GNUInstallDirs)

if(WIN32)
    install(TARGETS ${APP_TARGET} RUNTIME DESTINATION .)
    install(FILES LICENSE THIRD_PARTY_NOTICES.md readme.md DESTINATION .)
else()
    install(TARGETS ${APP_TARGET} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES packaging/linux/org.openipscanner.OpenIPScanner.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/org.openipscanner.OpenIPScanner.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES packaging/linux/openipscanner.notifyrc
            DESTINATION ${CMAKE_INSTALL_DATADIR}/knotifications6)
    install(FILES packaging/icons/openipscanner.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
            RENAME org.openipscanner.OpenIPScanner.svg)
    install(FILES packaging/icons/openipscanner.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME org.openipscanner.OpenIPScanner.png)
    install(FILES LICENSE THIRD_PARTY_NOTICES.md readme.md
            DESTINATION ${CMAKE_INSTALL_DOCDIR})
    install(FILES LICENSE THIRD_PARTY_NOTICES.md
            DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/openipscanner)
endif()

# ---------------------------------------------------------------------------
# Packaging (cpack)
# ---------------------------------------------------------------------------
set(CPACK_PACKAGE_NAME "openipscanner")
set(CPACK_PACKAGE_VENDOR "Open IP Scanner Contributors")
set(CPACK_PACKAGE_CONTACT "Open IP Scanner Contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "OpenIPScanner")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_EXECUTABLES "openipscanner" "OpenIPScanner")

if(WIN32)
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_NSIS_DISPLAY_NAME "OpenIPScanner")
    set(CPACK_NSIS_PACKAGE_NAME "OpenIPScanner")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_INSTALLED_ICON_NAME "openipscanner.exe")
    set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/openipscanner.ico")
    set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/openipscanner.ico")
    set(CPACK_NSIS_URL_INFO_ABOUT "${PROJECT_HOMEPAGE_URL}")
else()
    set(CPACK_GENERATOR "TGZ;DEB")
    set(CPACK_DEBIAN_PACKAGE_SECTION "net")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_SUGGESTS "smbclient, traceroute, freerdp3-x11 | freerdp2-x11, ieee-data")
endif()

include(CPack)
