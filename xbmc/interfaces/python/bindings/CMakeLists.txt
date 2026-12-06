include(FetchContent)

# Only use the headers. The host's pybind11 CMake package can select a different Python.
FetchContent_Declare(pybind11
                     URL https://codeload.github.com/pybind/pybind11/tar.gz/refs/tags/v3.1.0
                     URL_HASH SHA256=ef712655692a2e9bf7bb7874c022564a45f91d847ddee987e720cd9e28849665
                     SOURCE_SUBDIR include)
FetchContent_MakeAvailable(pybind11)

set(SOURCES Interpreter.cpp
            Xbmc.cpp
            Xbmcaddon.cpp
            Xbmcdrm.cpp
            Xbmcgui.cpp
            Xbmcplugin.cpp
            Xbmcvfs.cpp)

if(TARGET ${APP_NAME_LC}::MicroHttpd)
  list(APPEND SOURCES Xbmcwsgi.cpp)
endif()

add_library(python_binding STATIC ${SOURCES})

set(python_api_manifest "${CORE_SOURCE_DIR}/addons/xbmc.python/addon.xml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${python_api_manifest}")
file(READ "${python_api_manifest}" python_api_xml)
if(NOT python_api_xml MATCHES "<addon[ \t\r\n][^>]*[ \t\r\n]version=\"([^\"]+)\"")
  message(FATAL_ERROR "Could not read the xbmc.python API version from ${python_api_manifest}")
endif()
target_compile_definitions(python_binding PRIVATE KODI_PYTHON_API_VERSION="${CMAKE_MATCH_1}")

if(MSVC)
  target_compile_options(python_binding PRIVATE /bigobj)
endif()
target_include_directories(python_binding SYSTEM PRIVATE "${pybind11_SOURCE_DIR}/include")
set_target_properties(python_binding PROPERTIES POSITION_INDEPENDENT_CODE TRUE
                                                CXX_VISIBILITY_PRESET hidden
                                                FOLDER "Build Utilities")
core_target_link_libraries(python_binding)
target_link_libraries(lib${APP_NAME_LC} PUBLIC python_binding)
