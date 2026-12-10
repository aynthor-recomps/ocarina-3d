# The game's native library for Android (libmain.so, which SDL's activity loads): 3dsrecomp's runtime with its
# Vulkan GPU backend, the game's recompiled code, and our Android pieces (runtime-android/). Built by build.sh.
cmake_minimum_required(VERSION 3.20)
project(oot3d_android C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(RECOMP "" CACHE PATH "3dsrecomp's folder (its runtime, and generated/<GAME>)")
set(GAME oot3d CACHE STRING "generated/<GAME>: the game's recompiled code")
set(SHADERC "" CACHE PATH "shaderc built for Android (include/, libshaderc_combined.a)")
set(VULKAN_HEADERS "" CACHE PATH "Vulkan headers new enough for the backend (vulkan/, vk_video/)")
set(ADRENOTOOLS "" CACHE PATH "libadrenotools' source (github.com/bylaws/libadrenotools), for loading Turnip")
set(TURNIP "" CACHE FILEPATH "Turnip built for Android (Mesa's libvulkan_freedreno.so), shipped in the APK")
find_package(SDL3 REQUIRED CONFIG)
# what goes in the APK beside libmain.so (build-apk.sh takes every .so of extra-libs/): libadrenotools' hooks, Turnip
set(EXTRA_LIBS ${CMAKE_BINARY_DIR}/extra-libs)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_SAVED ${CMAKE_LIBRARY_OUTPUT_DIRECTORY})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${EXTRA_LIBS})
add_subdirectory(${ADRENOTOOLS} adrenotools EXCLUDE_FROM_ALL)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_LIBRARY_OUTPUT_DIRECTORY_SAVED})
if(TURNIP)
  configure_file(${TURNIP} ${EXTRA_LIBS}/libvulkan_freedreno.so COPYONLY)
endif()
# every Vulkan function, passed on to the driver thor_vk.cpp chooses (tools/vk_trampolines.py)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/vk_trampolines.cpp
                   COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/vk_trampolines.py ${VULKAN_HEADERS}/vulkan/vulkan_core.h
                           ${VULKAN_HEADERS}/vulkan/vulkan_android.h > ${CMAKE_BINARY_DIR}/vk_trampolines.cpp
                   DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/vk_trampolines.py)

file(GLOB RT_SRC CONFIGURE_DEPENDS ${RECOMP}/runtime/*.cpp ${RECOMP}/runtime/services/*.cpp
     ${RECOMP}/runtime/gpu/*.cpp ${RECOMP}/runtime/audio/*.cpp)
# the other systems' pieces, and those Android does not have (fonts by Fontconfig, libcurl, FFmpeg)
list(REMOVE_ITEM RT_SRC ${RECOMP}/runtime/text_freetype.cpp ${RECOMP}/runtime/cloud_curl.cpp
     ${RECOMP}/runtime/audio/aac_ffmpeg.cpp ${RECOMP}/runtime/audio/aac_audiotoolbox.cpp)
file(GLOB OUR_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/runtime-android/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../thor/*.cpp)
file(GLOB GEN_SRC CONFIGURE_DEPENDS ${RECOMP}/generated/${GAME}/*.c)

add_library(main SHARED ${RT_SRC} ${OUR_SRC} ${GEN_SRC} ${CMAKE_BINARY_DIR}/vk_trampolines.cpp)
add_dependencies(main main_hook hook_impl file_redirect_hook gsl_alloc_hook)
# the converter's kit (converter/make_kit.py): the same without the game's code, which the converter makes and
# compiles on the player's computer from their own copy of the game
add_library(runtime_kit STATIC EXCLUDE_FROM_ALL ${RT_SRC} ${OUR_SRC} ${CMAKE_BINARY_DIR}/vk_trampolines.cpp)
target_include_directories(runtime_kit PRIVATE ${VULKAN_HEADERS} ${CMAKE_CURRENT_SOURCE_DIR}/runtime-android ${CMAKE_CURRENT_SOURCE_DIR}/../thor
                           ${RECOMP}/runtime ${RECOMP}/third_party ${SHADERC}/include ${ADRENOTOOLS}/include)
target_compile_definitions(runtime_kit PRIVATE RECOMP_GAME="${GAME}" RECOMP_SOURCE_DIR="/nonexistent" RECOMP_THOR_PANEL
                           VK_USE_PLATFORM_ANDROID_KHR)
target_link_libraries(runtime_kit PRIVATE SDL3::SDL3)
target_include_directories(main PRIVATE ${VULKAN_HEADERS} ${CMAKE_CURRENT_SOURCE_DIR}/runtime-android ${CMAKE_CURRENT_SOURCE_DIR}/../thor ${RECOMP}/runtime
                           ${RECOMP}/third_party ${SHADERC}/include)
target_include_directories(main PRIVATE ${RECOMP}/generated/${GAME})
target_compile_definitions(main PRIVATE RECOMP_GAME="${GAME}" RECOMP_SOURCE_DIR="/nonexistent" RECOMP_THOR_PANEL
                           VK_USE_PLATFORM_ANDROID_KHR)
# the recompiled code as 3dsrecomp builds it (its CMakeLists' GEN_FLAGS), the runtime as it does
set_source_files_properties(${GEN_SRC} PROPERTIES COMPILE_OPTIONS "-O2;-w;-ffp-contract=off;-fno-strict-aliasing;-std=gnu11")
set_source_files_properties(${RT_SRC} ${OUR_SRC} PROPERTIES COMPILE_OPTIONS "-O2;-g;-Wno-unused-function;-Wno-unused-variable")
target_link_libraries(main PRIVATE SDL3::SDL3 ${SHADERC}/libshaderc_combined.a adrenotools EGL GLESv3 android log dl m)
# (-Bsymbolic-functions: our own Vulkan functions, never a libvulkan.so the process already has)
target_link_options(main PRIVATE -Wl,--export-dynamic -Wl,-Bsymbolic-functions)
