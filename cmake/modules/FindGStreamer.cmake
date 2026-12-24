#.rst:
# FindGStreamer
# -------------
# Finds the GStreamer core library in the webOS SDK.

if(NOT TARGET ${APP_NAME_LC}::${CMAKE_FIND_PACKAGE_NAME})
  find_path(GSTREAMER_INCLUDE_DIR NAMES gst/gst.h PATH_SUFFIXES gstreamer-1.0)
  find_library(GSTREAMER_LIBRARY NAMES gstreamer-1.0)
  find_library(GLIB_LIBRARY NAMES glib-2.0)

  include(FindPackageHandleStandardArgs)
  find_package_handle_standard_args(GStreamer REQUIRED_VARS GSTREAMER_LIBRARY GSTREAMER_INCLUDE_DIR
                                                           GLIB_LIBRARY)

  if(GSTREAMER_FOUND)
    add_library(${APP_NAME_LC}::GStreamer UNKNOWN IMPORTED)
    set_target_properties(${APP_NAME_LC}::GStreamer PROPERTIES
                          IMPORTED_LOCATION "${GSTREAMER_LIBRARY}"
                          INTERFACE_INCLUDE_DIRECTORIES "${GSTREAMER_INCLUDE_DIR}"
                          INTERFACE_LINK_LIBRARIES "${APP_NAME_LC}::GObject;${GLIB_LIBRARY}")
  endif()
endif()
