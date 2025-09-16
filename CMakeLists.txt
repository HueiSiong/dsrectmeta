cmake_minimum_required(VERSION 3.16)
project(dsrectmeta LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED
  gstreamer-1.0 gstreamer-base-1.0 gstreamer-video-1.0 glib-2.0 gobject-2.0)

# DeepStream root (adjust if your install differs)
set(DS_ROOT /opt/nvidia/deepstream/deepstream-7.1)

include_directories(
  ${GST_INCLUDE_DIRS}
  ${DS_ROOT}/sources/includes
  ${CMAKE_SOURCE_DIR}/include
)
link_directories(${GST_LIBRARY_DIRS} ${DS_ROOT}/lib)

add_compile_definitions(PACKAGE="dsrectmeta")

add_library(dsrectmeta MODULE
  src/dsrectmeta.cpp
  src/plugin.cpp
)

target_link_libraries(dsrectmeta

  ${GST_LIBRARIES}
  nvds_meta
  nvbufsurface
  dl
)

set_target_properties(dsrectmeta PROPERTIES
  OUTPUT_NAME "gstdsrectmeta"
  PREFIX "lib"
)

# Optional: warnings
target_compile_options(dsrectmeta PRIVATE -Wall -Wextra -Wpedantic)
