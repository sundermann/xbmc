# FindDovi
# -------
# Finds the libdovi library
#
# This will define the following target:
#
#   ${APP_NAME_LC}::LibDovi   - The libDovi library

if(NOT TARGET ${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME})

  include(cmake/scripts/common/ModuleHelpers.cmake)

  set(${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC libdovi)
  set(${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME dovi)
  set(${CMAKE_FIND_PACKAGE_NAME}_SEARCH_PATH_SUFFIXES libdovi)
  set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE_LC}_DISABLE_VERSION ON)

  SETUP_BUILD_VARS()

  SETUP_FIND_SPECS()

  SEARCH_EXISTING_PACKAGES()

  if(${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME}_FOUND)
    add_library(${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME} ALIAS PkgConfig::${${CMAKE_FIND_PACKAGE_NAME}_SEARCH_NAME})

    if(TARGET_WEBOS)
      include(CheckSymbolExists)
      include(CMakePushCheckState)
      cmake_push_check_state(RESET)
      set(CMAKE_REQUIRED_LIBRARIES PkgConfig::dovi)
      check_symbol_exists(dovi_rpu_remove_mapping_component "libdovi/rpu_parser.h" LIBDOVI_HAS_COMPONENT_MAPPING)
      cmake_pop_check_state()
    endif()

    set(${${CMAKE_FIND_PACKAGE_NAME}_MODULE}_COMPILE_DEFINITIONS HAVE_LIBDOVI)
    ADD_TARGET_COMPILE_DEFINITION()
  endif()
endif()
