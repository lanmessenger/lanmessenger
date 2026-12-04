find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Network Xml Sql LinguistTools)
if(UNIX)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Multimedia)
endif()
find_package(OpenSSL REQUIRED)

# Generated runtime files (lmc.rcc, *.qm) land here; the flat release layout
# itself is staged from the install() rules at the bottom.
set(LMC_RUNTIME_DIR ${CMAKE_CURRENT_BINARY_DIR}/runtime)
set(LMC_RES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/resources)

add_library(lmc_core STATIC
    gui/main/aboutdialog.cpp
    gui/chat/broadcastwindow.cpp
    gui/chat/bubbledelegate.cpp
    gui/chat/anchornavigator.cpp
    gui/chat/bubblegeometry.cpp
    gui/chat/chatcomposeredit.cpp
    gui/chat/rowhtmlbuilder.cpp
    gui/chat/rowresolver.cpp
    gui/chat/chathelper.cpp
    gui/chat/chatmessagemodel.cpp
    gui/chat/chattextguard.cpp
    gui/chat/chatmessageview.cpp
    gui/chat/chatroomwindow.cpp
    gui/chat/chatwindow.cpp
    gui/chat/emojipicker.cpp
    gui/chat/emojipickeraction.cpp
    gui/chat/emojihighlighter.cpp
    core/crypto.cpp
    core/disablediconengine.cpp
    core/iconprovider.cpp
    network/datagram.cpp
    messaging/filemessagingproc.cpp
    storage/historystore.cpp
    gui/files/filemodelview.cpp
    gui/main/helpwindow.cpp
    legacy/history.cpp
    legacy/historyparser.cpp
    legacy/legacymigration.cpp
    gui/history/historywindow.cpp
    gui/widgets/imagepicker.cpp
    gui/widgets/imagepickeraction.cpp
    gui/widgets/infobar.cpp
    app/apprunner.cpp
    app/application.cpp
    app/lmc.cpp
    app/singleinstance.cpp
    core/lmcstrings.cpp
    gui/main/mainwindow.cpp
    messaging/message.cpp
    messaging/messaging.cpp
    messaging/messagingproc.cpp
    network/netstreamer.cpp
    network/network.cpp
    core/settings.cpp
    gui/main/settingsdialog.cpp
    core/shared.cpp
    core/soundplayer.cpp
    gui/widgets/sendbutton.cpp
    gui/widgets/subcontrols.cpp
    network/tcpnetwork.cpp
    core/theme.cpp
    core/lmclogging.cpp
    gui/files/transferlistview.cpp
    gui/files/transferwindow.cpp
    network/udpnetwork.cpp
    gui/main/updatewindow.cpp
    gui/contacts/userinfowindow.cpp
    gui/contacts/userselectdialog.cpp
    gui/contacts/usertreewidget.cpp
    network/webnetwork.cpp
    messaging/xmlmessage.cpp
    gui/widgets/actionhelper.h
    gui/main/aboutdialog.h
    gui/chat/broadcastwindow.h
    gui/chat/bubbledelegate.h
    gui/chat/anchornavigator.h
    gui/chat/bubblegeometry.h
    gui/chat/rowhtmlbuilder.h
    gui/chat/rowresolver.h
    gui/chat/chatcomposeredit.h
    gui/chat/chatdefinitions.h
    gui/chat/chattextguard.h
    gui/chat/chatwindow.h
    gui/chat/emojipicker.h
    gui/chat/emojipickeraction.h
    gui/chat/emojihighlighter.h
    gui/chat/chatmessagemodel.h
    gui/chat/chatmessageview.h
    gui/chat/chatroomwindow.h
    core/crypto.h
    core/disablediconengine.h
    core/iconprovider.h
    network/datagram.h
    core/definitions.h
    core/flatpak.h
    storage/historystore.h
    gui/files/filemodelview.h
    gui/main/helpwindow.h
    legacy/history.h
    legacy/historyparser.h
    legacy/legacymigration.h
    gui/history/historytreewidget.h
    gui/history/historywindow.h
    gui/widgets/imagepicker.h
    gui/widgets/imagepickeraction.h
    gui/widgets/infobar.h
    app/apprunner.h
    app/application.h
    app/lmc.h
    app/singleinstance.h
    core/lmcstrings.h
    gui/main/mainwindow.h
    messaging/message.h
    messaging/messaging.h
    network/netstreamer.h
    network/network.h
    app/resource.h
    core/settings.h
    gui/main/settingsdialog.h
    core/shared.h
    core/soundplayer.h
    core/stdlocation.h
    gui/widgets/sendbutton.h
    gui/widgets/subcontrols.h
    network/tcpnetwork.h
    core/theme.h
    core/lmccategories.h
    core/lmclogging.h
    gui/files/transferlistview.h
    gui/files/transferwindow.h
    core/uidefinitions.h
    network/udpnetwork.h
    gui/main/updatewindow.h
    gui/contacts/userinfowindow.h
    gui/contacts/userselectdialog.h
    gui/contacts/usertreewidget.h
    network/webnetwork.h
    messaging/xmlmessage.h
    gui/main/aboutdialog.ui
    gui/chat/broadcastwindow.ui
    gui/chat/chatroomwindow.ui
    gui/chat/chatwindow.ui
    gui/main/helpwindow.ui
    gui/history/historywindow.ui
    gui/main/mainwindow.ui
    gui/main/settingsdialog.ui
    gui/files/transferwindow.ui
    gui/main/updatewindow.ui
    gui/contacts/userinfowindow.ui
    gui/contacts/userselectdialog.ui
)

target_compile_definitions(lmc_core PUBLIC
    QT_DISABLE_DEPRECATED_BEFORE=0x060000
    "IDA_VERSION=\"${LMC_VERSION}\""
)

# AUTOUIC puts ui_*.h in <AUTOGEN_BUILD_DIR>/include with single-config
# generators and in <AUTOGEN_BUILD_DIR>/include_<CONFIG> with multi-config
# generators (e.g. Visual Studio); expose both so consumers of lmc_core
# (lmc) find them regardless of the generator.
target_include_directories(lmc_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/lmc_core_autogen/include
    ${CMAKE_CURRENT_BINARY_DIR}/lmc_core_autogen/include_$<CONFIG>
)

# Qt6::Sql backs HistoryStore (SQLite/QSQLITE); see todo/history-sqlite-store.md.
target_link_libraries(lmc_core
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::Xml
        Qt6::Sql
        OpenSSL::Crypto
)

if(UNIX)
    target_link_libraries(lmc_core PUBLIC Qt6::Multimedia)
endif()

# Portal transport for tray bubbles (flatpak only;
# OFF keeps QtDBus out of regular builds).
option(LMC_USE_NOTIFICATION_PORTAL "Send tray bubbles via xdg-desktop-portal" OFF)
if(LMC_USE_NOTIFICATION_PORTAL)
    if(NOT (UNIX AND NOT APPLE))
        message(FATAL_ERROR "LMC_USE_NOTIFICATION_PORTAL is Linux-only")
    endif()
    find_package(Qt6 6.2 REQUIRED COMPONENTS DBus)
    target_link_libraries(lmc_core PRIVATE Qt6::DBus)
    target_compile_definitions(lmc_core PRIVATE LMC_USE_NOTIFICATION_PORTAL)
    target_sources(lmc_core PRIVATE gui/main/trayportal.cpp gui/main/trayportal.h)
endif()

# FHS layout for Linux sandboxes (flatpak): install straight into
# bindir/datadir so packagers need no post-install rearrangement.
# OFF keeps the historical flat staging layout for all existing packagers.
# Note: with ON, package-local stages a bin/share tree instead of the flat
# release/ payload that setup/linux packaging expects.
option(LMC_USE_FHS_LAYOUT "Install into GNUInstallDirs layout (Flatpak)" OFF)
if(LMC_USE_FHS_LAYOUT)
    if(NOT (UNIX AND NOT APPLE))
        message(FATAL_ERROR "LMC_USE_FHS_LAYOUT is Linux-only")
    endif()
    include(GNUInstallDirs)
endif()

if(WIN32)
    # GetUserNameW(...) in Helper::getLogonName (shared.cpp)
    target_link_libraries(lmc_core PUBLIC advapi32)
endif()

# The executable contributes the entry point and the embedded resource bundle
# (AUTORCC over resource.qrc); test binaries link lmc_core and repeat the
# same .qrc so the Qt resource initializers live in an object that is always
# linked (a static lib would drop an unreferenced qrc object).
add_executable(lmc WIN32
    app/main.cpp
    resource.qrc
)
target_link_libraries(lmc PRIVATE lmc_core)

if(WIN32)
    # Numeric FILEVERSION/PRODUCTVERSION derive from LMC_VERSION:
    # 1.3.21 -> 1,3,21,0, 1.3.22~nightly.N -> 1,3,22,N.
    # setup.ps1 reads the numeric stamp back from the built exe for NSIS.
    set(_lmc_rc_source "${LMC_VERSION}")
    string(REPLACE "." ";" _lmc_rc_parts "${_lmc_rc_source}")
    # Keep only the leading numeric prefix of each part; empty/non-numeric -> 0.
    set(_lmc_rc_nums "")
    foreach(_lmc_rc_part IN LISTS _lmc_rc_parts)
        if(_lmc_rc_part MATCHES "^[0-9]+")
            string(REGEX MATCH "^[0-9]+" _lmc_rc_num "${_lmc_rc_part}")
        else()
            set(_lmc_rc_num "0")
        endif()
        # VERSIONINFO fields are 16-bit; clamp locally, fail in CI where
        # the number is release identity, not convenience.
        if(_lmc_rc_num GREATER 65535)
            if(DEFINED ENV{CI})
                message(FATAL_ERROR "Version component '${_lmc_rc_num}' exceeds 16-bit VERSIONINFO range")
            endif()
            set(_lmc_rc_num "65535")
        endif()
        list(APPEND _lmc_rc_nums "${_lmc_rc_num}")
    endforeach()
    list(LENGTH _lmc_rc_nums _lmc_rc_count)
    while(_lmc_rc_count LESS 4)
        list(APPEND _lmc_rc_nums "0")
        list(LENGTH _lmc_rc_nums _lmc_rc_count)
    endwhile()
    if(_lmc_rc_count GREATER 4)
        list(SUBLIST _lmc_rc_nums 0 4 _lmc_rc_tmp)
        set(_lmc_rc_nums "${_lmc_rc_tmp}")
    endif()
    list(JOIN _lmc_rc_nums "," LMC_RC_NUMERIC)
    set(LMC_RC_VERSION_STR "${LMC_VERSION}")
    # Generated .rc lives in binary dir, so the icon path must be absolute.
    set(LMC_RC_ICO_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/lmc.ico")
    message(STATUS "LMC Windows VERSIONINFO: ${LMC_RC_NUMERIC} (${LMC_RC_VERSION_STR})")
    configure_file(app/lmcwin32.rc.in ${CMAKE_CURRENT_BINARY_DIR}/lmcwin32.rc @ONLY)
    target_sources(lmc PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/lmcwin32.rc)
    set_target_properties(lmc PROPERTIES OUTPUT_NAME lmc)
elseif(APPLE)
    target_sources(lmc PRIVATE app/lmc.icns)
    set_source_files_properties(app/lmc.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources
    )
    set(LMC_MACOS_SHORT_VERSION "${LMC_VERSION}")
    string(REGEX REPLACE "[~+-].*$" "" LMC_MACOS_SHORT_VERSION
        "${LMC_MACOS_SHORT_VERSION}")
    string(REPLACE "." ";" LMC_MACOS_VERSION_PARTS "${LMC_MACOS_SHORT_VERSION}")
    list(LENGTH LMC_MACOS_VERSION_PARTS LMC_MACOS_VERSION_COUNT)
    if(LMC_MACOS_VERSION_COUNT GREATER 3)
        list(SUBLIST LMC_MACOS_VERSION_PARTS 0 3 LMC_MACOS_VERSION_TMP)
        set(LMC_MACOS_VERSION_PARTS "${LMC_MACOS_VERSION_TMP}")
        list(JOIN LMC_MACOS_VERSION_PARTS "." LMC_MACOS_SHORT_VERSION)
    elseif(LMC_MACOS_VERSION_COUNT LESS 3)
        # Manual versions like 1.2 or 1 must still yield X.Y.Z for Apple.
        while(LMC_MACOS_VERSION_COUNT LESS 3)
            list(APPEND LMC_MACOS_VERSION_PARTS "0")
            list(LENGTH LMC_MACOS_VERSION_PARTS LMC_MACOS_VERSION_COUNT)
        endwhile()
        list(JOIN LMC_MACOS_VERSION_PARTS "." LMC_MACOS_SHORT_VERSION)
    endif()
    # NOTE: CMake MATCHES does not support the {2} repetition quantifier,
    # so spell the three numeric components out explicitly (grep -E in
    # build.yml / verify-dmg.yml keeps the compact {2} form).
    if(NOT LMC_MACOS_SHORT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
        message(FATAL_ERROR
            "LMC_VERSION '${LMC_VERSION}' does not map to X.Y.Z "
            "(got '${LMC_MACOS_SHORT_VERSION}')")
    endif()
    set(LMC_MACOS_BUNDLE_VERSION "${LMC_VERSION}")
    string(REPLACE "~nightly." "." LMC_MACOS_BUNDLE_VERSION
        "${LMC_MACOS_BUNDLE_VERSION}")
    if(NOT LMC_MACOS_BUNDLE_VERSION MATCHES "^[0-9]+(\\.[0-9]+)*$")
        set(LMC_MACOS_BUNDLE_VERSION "${LMC_MACOS_SHORT_VERSION}")
    endif()
    # Bundle dir, executable, CFBundleName and CFBundleDisplayName are all
    # "LAN Messenger" (see setup/mac/Info.plist.in). Machine ids stay
    # lowercase: the lmc target and the lan-messenger-test helper binary.
    set(LMC_MACOS_DISPLAY_NAME "LAN Messenger")
    set_target_properties(lmc PROPERTIES
        OUTPUT_NAME "LAN Messenger"
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_ICON_FILE lmc.icns
        MACOSX_BUNDLE_BUNDLE_NAME "LAN Messenger"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/../setup/mac/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.lanmessenger.lmc"
        MACOSX_BUNDLE_BUNDLE_VERSION "${LMC_MACOS_BUNDLE_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${LMC_MACOS_SHORT_VERSION}"
    )
else()
    set_target_properties(lmc PROPERTIES OUTPUT_NAME lmc)
endif()

# External resource bundle (2nd role of resource.qrc): looked up at runtime as
# <appdir>/lmc.rcc, <appdir>/../share/lmc/lmc.rcc (Unix-only) or <datadir>/lmc/lmc.rcc
# (StdLocation::resourceFile()) and registered via QResource::registerResource.
# The 1st role — embedding into the binary — is done by AUTORCC (resource.qrc in the sources).
# Themes override embedded resources, so track content changes.
file(GLOB_RECURSE LMC_RCC_INPUTS CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/resources/*)
add_custom_command(
    OUTPUT ${LMC_RUNTIME_DIR}/lmc.rcc
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LMC_RUNTIME_DIR}
    COMMAND Qt6::rcc -binary ${CMAKE_CURRENT_SOURCE_DIR}/resource.qrc
            -o ${LMC_RUNTIME_DIR}/lmc.rcc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resource.qrc ${LMC_RCC_INPUTS}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Building external resource bundle lmc.rcc"
    VERBATIM
)

# Translations: sources live in <repo>/translations/lmc_<locale>.ts (Qt Linguist
# format, target-prefixed names; adding a file there is enough, this glob picks
# it up (on the Visual Studio generator, re-run configure after add/remove).
# The lrelease output keeps the runtime layout: lang/*.qm
# (sysLangDir candidates, stdlocation.h).
file(GLOB LMC_TS_FILES CONFIGURE_DEPENDS
     ${CMAKE_SOURCE_DIR}/translations/lmc_*.ts)
list(SORT LMC_TS_FILES)

set(LMC_QM_OUTPUTS "")
foreach(ts IN LISTS LMC_TS_FILES)
    get_filename_component(ts_name ${ts} NAME_WE)
    string(REGEX REPLACE "^lmc_" "" qm_name ${ts_name})
    set(qm_out ${LMC_RUNTIME_DIR}/lang/${qm_name}.qm)
    add_custom_command(
        OUTPUT ${qm_out}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${LMC_RUNTIME_DIR}/lang
        COMMAND Qt6::lrelease ${ts} -qm ${qm_out}
        DEPENDS ${ts}
        COMMENT "lrelease ${qm_name}.ts"
        VERBATIM
    )
    list(APPEND LMC_QM_OUTPUTS ${qm_out})
endforeach()

# Qt's own translations for the standard dialogs (QMessageBox buttons and the
# like): taken from the Qt used for the build and placed into lang/system next
# to the app's own lang/*.qm. The files keep Qt's qtbase_<lang>[_<COUNTRY>].qm
# naming (no renaming, nothing stored in the sources) and are matched to lmc's
# xx_YY locales at runtime (src/app/application.cpp).
# Override with -DLMC_QT_TRANSLATIONS_DIR=<abs path> for Qt builds whose
# translations live elsewhere.
if(NOT DEFINED LMC_QT_TRANSLATIONS_DIR)
    set(LMC_QT_TRANSLATIONS_DIR ${QT6_INSTALL_PREFIX}/${QT6_INSTALL_TRANSLATIONS})
endif()
if(NOT EXISTS ${LMC_QT_TRANSLATIONS_DIR}/qtbase_de.qm)
    message(FATAL_ERROR
            "Qt's own translations (qtbase_*.qm) were not found at "
            "${LMC_QT_TRANSLATIONS_DIR} (Qt ${Qt6_VERSION}). They ship with "
            "the Qt translations package (Debian/Ubuntu: "
            "qt6-translations-l10n) and with the translations component of "
            "the Qt installer / vcpkg. If your Qt build has no translations, "
            "point CMake at one that has via "
            "-DLMC_QT_TRANSLATIONS_DIR=<abs path>.")
endif()

set(LMC_QT_SYSTEM_QMS "")
# Drop stale copies (another Qt's set) so nothing stale is ever staged;
# repopulated at build time by the commands below.
file(REMOVE_RECURSE ${LMC_RUNTIME_DIR}/lang/system)
set(LMC_QT_SYSTEM_SKIPPED "")
foreach(ts IN LISTS LMC_TS_FILES)
    get_filename_component(ts_name ${ts} NAME_WE)
    string(REGEX REPLACE "^lmc_" "" locale ${ts_name})
    # en_US is the source language; Qt's qtbase_en.qm is an identity file.
    if(locale STREQUAL "en_US")
        continue()
    endif()
    # Qt ships qtbase_<lang>.qm for most languages and
    # qtbase_<lang>_<COUNTRY>.qm for country specific ones (pt_BR).
    string(REGEX REPLACE "_.*" "" qt_lang ${locale})
    set(qt_file "")
    foreach(name IN ITEMS qtbase_${locale}.qm qtbase_${qt_lang}.qm)
        if(EXISTS ${LMC_QT_TRANSLATIONS_DIR}/${name})
            set(qt_file ${name})
            break()
        endif()
    endforeach()
    if(NOT qt_file)
        list(APPEND LMC_QT_SYSTEM_SKIPPED ${locale})
        continue()
    endif()
    set(qm_dst ${LMC_RUNTIME_DIR}/lang/system/${qt_file})
    # Build-time copy (not configure_file): the outputs join lmc_runtime_files
    # below, so a deleted staging dir is repopulated without reconfiguring.
    add_custom_command(
        OUTPUT ${qm_dst}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${LMC_RUNTIME_DIR}/lang/system
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${LMC_QT_TRANSLATIONS_DIR}/${qt_file} ${qm_dst}
        DEPENDS ${LMC_QT_TRANSLATIONS_DIR}/${qt_file}
        COMMENT "Bundling ${qt_file}"
        VERBATIM
    )
    list(APPEND LMC_QT_SYSTEM_QMS ${qm_dst})
endforeach()
list(LENGTH LMC_QT_SYSTEM_QMS qt_qm_count)
message(STATUS "Bundling Qt translations from ${LMC_QT_TRANSLATIONS_DIR}: "
        "${qt_qm_count} locales into ${LMC_RUNTIME_DIR}/lang/system")
if(LMC_QT_SYSTEM_SKIPPED)
    string(REPLACE ";" " " skipped_str "${LMC_QT_SYSTEM_SKIPPED}")
    message(STATUS "Qt has no translations for: ${skipped_str} "
            "(standard dialogs stay in English for these)")
endif()

add_custom_target(lmc_runtime_files ALL
    DEPENDS
        ${LMC_RUNTIME_DIR}/lmc.rcc
        ${LMC_QM_OUTPUTS}
        ${LMC_QT_SYSTEM_QMS}
)
add_dependencies(lmc lmc_runtime_files)

# ---------------------------------------------------------------------------
# Release payload staging: install() rules + package-local target. Lives here
# (not in a separate module) because install(TARGETS lmc) belongs to the
# directory that defines the lmc target.
#
# Result of `cmake --build <build-dir> --target package-local` in
# LMC_RELEASE_DIR (defaults to <build>/release): binary, lmc.rcc, lang,
# sounds. On macOS this is the .app bundle, on Windows the exe layout
# (plus the OpenSSL DLLs below); the Qt runtime beside them is deployed
# by the packagers (macdeployqt in setup/mac, windeployqt in CI),
# on Linux it comes from the distro packages (see setup/linux/nfpm.yaml).
# ---------------------------------------------------------------------------
if(APPLE)
    # macOS: everything goes into LAN Messenger.app/Contents/MacOS.
    set(LMC_LAYOUT_BIN_DIR "LAN Messenger.app/Contents/MacOS")
    set(LMC_LAYOUT_LICENSE COPYING)
elseif(WIN32)
    # Windows: the license file is named COPYING.txt.
    set(LMC_LAYOUT_BIN_DIR .)
    set(LMC_LAYOUT_LICENSE COPYING.txt)
else()
    set(LMC_LAYOUT_BIN_DIR .)
    set(LMC_LAYOUT_LICENSE COPYING)
endif()

# Overrides the Linux branch above (other platforms reject the flag);
# otherwise data sits beside the binary, exactly as before.
if(LMC_USE_FHS_LAYOUT)
    set(LMC_LAYOUT_BIN_DIR "${CMAKE_INSTALL_BINDIR}")
    set(LMC_LAYOUT_DATA_DIR "${CMAKE_INSTALL_DATADIR}/lmc")
else()
    set(LMC_LAYOUT_DATA_DIR "${LMC_LAYOUT_BIN_DIR}")
endif()

if(APPLE)
    install(TARGETS lmc BUNDLE DESTINATION .)
else()
    install(TARGETS lmc RUNTIME DESTINATION "${LMC_LAYOUT_BIN_DIR}")
endif()

install(FILES ${LMC_RUNTIME_DIR}/lmc.rcc DESTINATION "${LMC_LAYOUT_DATA_DIR}")
# The app's own lang/*.qm (lrelease) plus Qt's lang/system/*.qm (copied at
# configure time from the Qt used for the build).
install(DIRECTORY ${LMC_RUNTIME_DIR}/lang/ DESTINATION "${LMC_LAYOUT_DATA_DIR}/lang"
        FILES_MATCHING PATTERN "*.qm")
# Notification sounds. Chat themes ship embedded (:/themes) + user dir,
# not staged here.
install(DIRECTORY ${LMC_RES_DIR}/sounds DESTINATION "${LMC_LAYOUT_DATA_DIR}")
install(FILES ${LMC_RES_DIR}/text/license.txt DESTINATION "${LMC_LAYOUT_DATA_DIR}"
        RENAME ${LMC_LAYOUT_LICENSE})

if(LMC_USE_FHS_LAYOUT)
    # App metadata straight into datadir: packagers need no post-install step.
    set(_lmc_app_id "io.github.lanmessenger.lmc")
    install(FILES "${CMAKE_SOURCE_DIR}/setup/linux/package/usr/share/applications/${_lmc_app_id}.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES "${CMAKE_SOURCE_DIR}/setup/linux/package/usr/share/metainfo/${_lmc_app_id}.metainfo.xml"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    foreach(_lmc_icon_size IN ITEMS 16 22 24 32 36 48 256)
        install(FILES "${CMAKE_SOURCE_DIR}/setup/linux/package/usr/share/icons/hicolor/${_lmc_icon_size}x${_lmc_icon_size}/apps/${_lmc_app_id}.png"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${_lmc_icon_size}x${_lmc_icon_size}/apps")
    endforeach()
    install(FILES "${CMAKE_SOURCE_DIR}/setup/linux/package/usr/share/pixmaps/${_lmc_app_id}.xpm"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/pixmaps")
    unset(_lmc_app_id)
    unset(_lmc_icon_size)
endif()

if(WIN32)
    # OpenSSL DLLs from the openssl/bin redistributable.
    file(GLOB _lmc_openssl_dlls
        ${CMAKE_SOURCE_DIR}/openssl/bin/libcrypto*.dll
        ${CMAKE_SOURCE_DIR}/openssl/bin/libssl*.dll)
    if(_lmc_openssl_dlls)
        install(FILES ${_lmc_openssl_dlls} DESTINATION .)
    endif()
endif()

# package-local: stage the layout in one command. LMC_RELEASE_DIR
# defaults to <build>/release; CI points it at release where setup/**
# expects the layout.
set(LMC_RELEASE_DIR "${CMAKE_BINARY_DIR}/release" CACHE PATH
    "Release layout staging directory for the package-local target")
add_custom_target(package-local
    COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR}
            --config $<CONFIG> --prefix ${LMC_RELEASE_DIR}
    COMMENT "Staging release layout into ${LMC_RELEASE_DIR}"
    VERBATIM
)
add_dependencies(package-local lmc lmc_runtime_files)
