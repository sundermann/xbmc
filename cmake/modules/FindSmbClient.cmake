#.rst:
# FindSmbClient
# -------------
# Finds the SMB Client library
#
# This following imported target will be defined::
#
#   ${APP_NAME_LC}::SmbClient   - The SmbClient library

if(NOT TARGET ${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME})

  if(WIN32 OR WINDOWS_STORE)
    # UWP doesnt have native smb support. It receives it from an addon.
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
      add_library(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} INTERFACE IMPORTED)
      set_target_properties(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} PROPERTIES
                                                                       INTERFACE_COMPILE_DEFINITIONS HAS_FILESYSTEM_SMB)
    endif()
  elseif(NOT CORE_SYSTEM_NAME STREQUAL "wasm")
    include(cmake/scripts/common/ModuleHelpers.cmake)
    set(${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC libsmb2)
    SETUP_BUILD_VARS()
    SETUP_FIND_SPECS()
    find_package(PkgConfig ${SEARCH_QUIET})
    if(PKG_CONFIG_FOUND)
      pkg_check_modules(libsmb2 libsmb2${PC_SmbClient_FIND_SPEC} ${SEARCH_QUIET} IMPORTED_TARGET)
    endif()

    macro(buildmacroSmbClient)
      set(CMAKE_ARGS -DBUILD_SHARED_LIBS=OFF
                     -DENABLE_LIBKRB5=OFF
                     -DENABLE_GSSAPI=OFF
                     -DENABLE_LIBDCERPC=OFF
                     -DENABLE_UTILS=OFF)
      if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND CMAKE_ARGS -DENABLE_LIBQUIC=OFF -DENABLE_RDMA=OFF)
      endif()
      BUILD_DEP_TARGET()
    endmacro()

    if(ENABLE_INTERNAL_SMBCLIENT AND ("${libsmb2_VERSION}" VERSION_LESS ${LIBSMB2_VER} OR
       (CORE_SYSTEM_NAME STREQUAL linux AND NOT KODI_DEPENDSBUILD AND
        NOT "webos" IN_LIST CORE_PLATFORM_NAME_LC) OR
       CORE_SYSTEM_NAME STREQUAL freebsd))
      buildmacroSmbClient()
      SETUP_BUILD_TARGET()
      add_dependencies(${APP_NAME_LC}::SmbClient ${LIBSMB2_BUILD_NAME})
    elseif(TARGET PkgConfig::libsmb2)
      add_library(${APP_NAME_LC}::SmbClient ALIAS PkgConfig::libsmb2)
      if(libsmb2_VERSION VERSION_LESS 7.0.0)
        # libsmb2 6.x declares smb2_get_nterror but omits it from its autotools export list.
        include(CheckFunctionExists)
        include(CMakePushCheckState)
        cmake_push_check_state(RESET)
        set(CMAKE_REQUIRED_LIBRARIES PkgConfig::libsmb2)
        check_function_exists(smb2_get_nterror LIBSMB2_HAS_GET_NTERROR)
        cmake_pop_check_state()
        if(NOT LIBSMB2_HAS_GET_NTERROR)
          target_compile_definitions(PkgConfig::libsmb2 INTERFACE LIBSMB2_NO_GET_NTERROR)
        endif()
      endif()
    endif()

    if(TARGET ${APP_NAME_LC}::SmbClient)
      set(LIBSMB2_COMPILE_DEFINITIONS HAS_FILESYSTEM_SMB)
      ADD_TARGET_COMPILE_DEFINITION()
      ADD_MULTICONFIG_BUILDMACRO()
    endif()
  endif()
endif()
