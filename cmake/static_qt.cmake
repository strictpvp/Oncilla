# Windows gets a single exe, so Qt and everything Qt needs are linked statically.
# The Qt package of MSYS2 looks for its libraries in the MSYS2 folders. Defining those
# targets first makes it take the archives in ONCILLA_QT_LIBRARIES instead.
set(ONCILLA_QT_LIBRARIES "" CACHE PATH "Folder with the static libraries that the MSYS2 build of Qt needs")

if(ONCILLA_QT_LIBRARIES)
    add_library(qt-libraries INTERFACE)
    foreach(library harfbuzz freetype png16 bz2 brotlidec brotlicommon graphite2 glib-2.0 intl iconv pcre2-16 pcre2-8 b2 z crypto)
        set(archive "${ONCILLA_QT_LIBRARIES}/lib${library}.a")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Missing library for the static Qt: ${archive}")
        endif()
        list(APPEND archives "${archive}")
    endforeach()
    target_link_libraries(qt-libraries INTERFACE -Wl,--start-group ${archives} -Wl,--end-group
        usp10 gdi32 rpcrt4 user32 dwrite ws2_32 ole32 winmm shlwapi uuid bcrypt crypt32 advapi32)
    foreach(name WrapZLIB::WrapZLIB Libb2::Libb2 WrapPCRE2::WrapPCRE2 WrapPNG::WrapPNG
            WrapHarfbuzz::WrapHarfbuzz WrapFreetype::WrapFreetype WrapBrotli::WrapBrotliDec WrapBrotli::WrapBrotliCommon
            WrapOpenSSL::WrapOpenSSL)
        add_library(${name} INTERFACE IMPORTED)
        target_link_libraries(${name} INTERFACE qt-libraries)
    endforeach()
    add_library(WrapVulkanHeaders::WrapVulkanHeaders INTERFACE IMPORTED)
    set_target_properties(WrapVulkanHeaders::WrapVulkanHeaders PROPERTIES _qt_is_nolink_target TRUE)
endif()

# Only the platform plugin is needed, the others would have to be installed too
set(QT_SKIP_AUTO_PLUGIN_INCLUSION ON)
set(QT_NO_QTPATHS_DEPLOYMENT_WARNING TRUE)
find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt6QWindowsIntegrationPlugin CONFIG REQUIRED PATHS "${Qt6Gui_DIR}" NO_DEFAULT_PATH)

get_target_property(qt_type Qt6::Core TYPE)
if(NOT qt_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "The Windows build needs a static Qt")
endif()
