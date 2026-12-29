set(effect_SRCS
    Effect.h
    Effect.cpp
    BreezeConfig.h
    BreezeConfig.cpp
    Shader.h
    Shader.cpp
    Window.h
    Window.cpp
    TileChecker.h
    TileChecker.cpp
    FloatColor.h
    WindowConfig.h
    WindowConfig.cpp
    WindowManager.h
    WindowManager.cpp
    Animation.h
    Animation.cpp
    plugin.cpp
)

kconfig_add_kcfg_files(effect_SRCS Config.kcfgc)
kcoreaddons_add_plugin(kwin4_effect_shapecorners SOURCES ${effect_SRCS} INSTALL_NAMESPACE "${KWIN_NAMESPACE_PREFIX}/effects/plugins/")

target_include_directories(kwin4_effect_shapecorners PRIVATE "${ROUNDED_VULKAN_INCLUDE}")
target_link_libraries(kwin4_effect_shapecorners
    Qt${QT_MAJOR_VERSION}::DBus
    KF${QT_MAJOR_VERSION}::ConfigGui
    ${KWIN_LIB_NAME}::kwin
    Qt${QT_MAJOR_VERSION}::CorePrivate
)

string(REPLACE "." ";" _kwin_ver_list "${KWIN_VERSION}")
list(GET _kwin_ver_list 0 _kwin_ver_major)
list(GET _kwin_ver_list 1 _kwin_ver_minor)
list(GET _kwin_ver_list 2 _kwin_ver_patch)
math(EXPR _kwin_ver_num "(${_kwin_ver_major} << 16) | (${_kwin_ver_minor} << 8) | ${_kwin_ver_patch}")
target_compile_definitions(kwin4_effect_shapecorners PRIVATE KWIN_PLUGIN_VERSION_NUM=${_kwin_ver_num})

if(NOT KWIN_X11 AND KWIN_VERSION VERSION_GREATER_EQUAL 6.8)
    find_package(Qt6 REQUIRED COMPONENTS Quick ShaderTools)
    qt_add_shaders(kwin4_effect_shapecorners preview_mask
        PREFIX "/rounded" FILES PreviewMask.frag)
    target_sources(kwin4_effect_shapecorners PRIVATE Overview.cpp)
    # The scene renderer is private and its interface changes between KWin releases.
    if(KWIN_VERSION VERSION_LESS 6.8.80)
        target_compile_definitions(kwin4_effect_shapecorners PRIVATE ROUNDED_NATIVE_PREVIEW ROUNDED_BLUR_RADIUS)
        target_sources(kwin4_effect_shapecorners PRIVATE NativePreview.cpp PlasmaBlur.cpp)
        target_compile_definitions(kwin4_effect_shapecorners PRIVATE ROUNDED_PLASMA_BLUR)
        set(ROUNDED_PLASMA_BLUR ON)
        option(ROUNDED_PROFILE_PREVIEWS "Measure picker startup in an isolated test build" OFF)
        if(ROUNDED_PROFILE_PREVIEWS AND ROUNDED_SETUP_ROOT)
            target_include_directories(kwin4_effect_shapecorners PRIVATE "${ROUNDED_SETUP_ROOT}/tests")
            target_compile_definitions(kwin4_effect_shapecorners PRIVATE ROUNDED_PROFILE_PREVIEWS)
        endif()
    endif()
    target_link_libraries(kwin4_effect_shapecorners Qt6::Quick)
    target_compile_definitions(kwin4_effect_shapecorners PRIVATE ROUNDED_OVERVIEW)
    qt_add_resources(kwin4_effect_shapecorners overview PREFIX "/rounded" FILES Overview.qml)
endif()

if(ROUNDED_REQUIRE_PLASMA_BLUR AND NOT ROUNDED_PLASMA_BLUR)
    message(FATAL_ERROR "Plasma-only blur requires KWin 6.8 Wayland.")
endif()

option(DEBUG_INCLUSIONS "Add debug logs for inclusion & exclusion lists" OFF)
option(DEBUG_MAXIMIZED "Add debug logs for maximized windows" OFF)

if (CMAKE_BUILD_TYPE EQUAL "Debug")
    message("-- Debug: Using debug build type.")
endif ()

if (DEBUG_INCLUSIONS OR DEBUG_MAXIMIZED)
    message("-- Debug: Switched to debug mode because of other flags.")
    set(CMAKE_BUILD_TYPE "Debug")
    target_compile_definitions(kwin4_effect_shapecorners PRIVATE QT_DEBUG)
endif ()

if (DEBUG_INCLUSIONS)
    message("-- Debug: Inclusion & exclusion debug logs are enabled.")
    target_compile_definitions(kwin4_effect_shapecorners PRIVATE DEBUG_INCLUSIONS)
endif (DEBUG_INCLUSIONS)

if (DEBUG_MAXIMIZED)
    message("-- Debug: Maximized debug logs are enabled.")
    target_compile_definitions(kwin4_effect_shapecorners PRIVATE DEBUG_MAXIMIZED)
endif (DEBUG_MAXIMIZED)

add_subdirectory(kcm)
add_subdirectory(shaders)

if(ROUNDED_SETUP_ROOT AND ROUNDED_SETUP_TESTS)
    add_executable(test_blur_passes "${ROUNDED_SETUP_ROOT}/tests/test_blur_passes.cpp")
    target_include_directories(test_blur_passes PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(test_blur_passes PRIVATE Qt6::Core)
    add_executable(test_transition "${ROUNDED_SETUP_ROOT}/tests/test_transition.cpp")
    target_include_directories(test_transition PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_executable(test_breeze_config "${ROUNDED_SETUP_ROOT}/tests/test_breeze_config.cpp" BreezeConfig.cpp)
    target_include_directories(test_breeze_config PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(test_breeze_config PRIVATE KF${QT_MAJOR_VERSION}::ConfigCore)
endif()
