# Builds libxr from the portable core sources (used by the Android NDK
# build in android/). The same sources build on the host via core/Makefile.
cmake_minimum_required(VERSION 3.22.1)
project(pooria_xr_core C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_library(xr_core STATIC
  xr_math.c xr_sensor.c xr_ray.c xr_marker.c
  xr_capability.c xr_vr.c xr_sync.c xr_scene.c xr_backend.c xr_openxr.c)
target_include_directories(xr_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/../vendor/openxr/include)
find_library(M_LIB m)
if(M_LIB)
  target_link_libraries(xr_core PUBLIC ${M_LIB})
endif()
# xr_openxr.c dlopen()s the OpenXR loader at runtime. On Linux that is
# libdl; on Android (minSdk 26) and macOS the symbols are in libc.
if(UNIX AND NOT APPLE AND NOT ANDROID)
  find_library(DL_LIB dl)
  if(DL_LIB)
    target_link_libraries(xr_core PUBLIC ${DL_LIB})
  endif()
endif()
