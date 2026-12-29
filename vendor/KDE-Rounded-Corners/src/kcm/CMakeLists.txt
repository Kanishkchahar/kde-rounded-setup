set(kcm_SRCS
        KCM.h
        KCM.cpp
        plugin.cpp
)

kconfig_add_kcfg_files(kcm_SRCS Config.kcfgc)

ki18n_wrap_ui(kcm_SRCS KCM.ui)
qt_add_dbus_interface(kcm_SRCS ${KWIN_EFFECTS_INTERFACE} kwineffects_interface)
kcoreaddons_add_plugin(kwin_shapecorners_config INSTALL_NAMESPACE "${KWIN_NAMESPACE_PREFIX}/effects/configs" SOURCES ${kcm_SRCS})

# KI18N Translation Domain for this library
target_compile_definitions(kwin_shapecorners_config PRIVATE TRANSLATION_DOMAIN=\"kcmcorners\")
if(NOT KWIN_X11 AND KWIN_VERSION VERSION_GREATER_EQUAL 6.8)
    target_compile_definitions(kwin_shapecorners_config PRIVATE ROUNDED_OVERVIEW)
endif()
if(ROUNDED_PLASMA_BLUR)
    target_compile_definitions(kwin_shapecorners_config PRIVATE ROUNDED_PLASMA_BLUR)
endif()
if(ROUNDED_SETUP_ROOT)
    qt_add_resources(kwin_shapecorners_config settings_icons PREFIX "/rounded/settings" FILES down.svg up.svg)
    target_sources(kwin_shapecorners_config PRIVATE SetupPage.cpp SetupPage.h Preview.cpp Preview.h EasyControls.cpp EasyControls.h SurfacePage.cpp SurfacePage.h SettingsStyle.cpp SettingsStyle.h)
    target_compile_definitions(kwin_shapecorners_config PRIVATE ROUNDED_SETUP_ROOT)
endif()

target_link_libraries(kwin_shapecorners_config
    Qt${QT_MAJOR_VERSION}::CorePrivate
    KF${QT_MAJOR_VERSION}::KCMUtils
    Qt${QT_MAJOR_VERSION}::DBus
    KF${QT_MAJOR_VERSION}::ConfigWidgets
    KF${QT_MAJOR_VERSION}::I18n
    KF${QT_MAJOR_VERSION}::I18nLocaleData
)

if(ROUNDED_SETUP_ROOT AND ROUNDED_SETUP_TESTS)
    add_executable(test_setup "${ROUNDED_SETUP_ROOT}/tests/test_setup.cpp")
    target_compile_definitions(test_setup PRIVATE ROUNDED_SETUP_ROOT="${ROUNDED_SETUP_ROOT}")
    target_link_libraries(test_setup PRIVATE Qt6::Widgets KF6::KCMUtils)
    if(ROUNDED_PLASMA_BLUR)
        target_compile_definitions(test_setup PRIVATE ROUNDED_PLASMA_BLUR)
    endif()
    add_dependencies(test_setup kwin_shapecorners_config)
    add_executable(test_surfaces "${ROUNDED_SETUP_ROOT}/tests/test_surfaces.cpp" SurfacePage.cpp SurfacePage.h SettingsStyle.cpp SettingsStyle.h Preview.cpp)
    qt_add_resources(test_surfaces settings_icons PREFIX "/rounded/settings" FILES down.svg up.svg)
    target_include_directories(test_surfaces PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(test_surfaces PRIVATE ROUNDED_SETUP_ROOT="${ROUNDED_SETUP_ROOT}")
    target_link_libraries(test_surfaces PRIVATE Qt6::Widgets KF6::I18n)
    add_executable(test_preview "${ROUNDED_SETUP_ROOT}/tests/test_preview.cpp" Preview.cpp)
    target_include_directories(test_preview PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(test_preview PRIVATE ROUNDED_SETUP_ROOT="${ROUNDED_SETUP_ROOT}")
    target_link_libraries(test_preview PRIVATE Qt6::Widgets KF6::I18n)
endif()

if(ROUNDED_SETUP_ROOT)
    set(runtime "${KDE_INSTALL_DATADIR}/kde-rounded-setup/runtime")
    install(PROGRAMS "${ROUNDED_SETUP_ROOT}/install.sh"
            DESTINATION "${runtime}" COMPONENT RoundedRuntime)
    install(DIRECTORY "${ROUNDED_SETUP_ROOT}/assets"
            DESTINATION "${runtime}" COMPONENT RoundedRuntime)
    install(DIRECTORY "${ROUNDED_SETUP_ROOT}/scripts" DESTINATION "${runtime}" COMPONENT RoundedRuntime
            FILES_MATCHING PATTERN "*.py" PATTERN "test-*" EXCLUDE PATTERN "__pycache__" EXCLUDE)
endif()
