# Builds libpooriaxr.so: the portable POORIA XR core (../../../core)
# plus the JNI bridge. No ARCore/OpenXR SDK is linked: the core's
# OpenXR backend dlopen()s a loader at runtime if a host asks for
# it, but the Android host does not instantiate it yet (docs/OPENXR.md).
cmake_minimum_required(VERSION 3.22.1)
project(pooria_xr_android C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_subdirectory(../../../../../core xr_core_build)

add_library(pooriaxr SHARED xr_jni.c)
target_link_libraries(pooriaxr PRIVATE xr_core android log m)
target_include_directories(pooriaxr PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
