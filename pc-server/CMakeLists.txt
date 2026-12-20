cmake_minimum_required(VERSION 3.24)
project(MIRRORXServer LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "MIRRORX PC server currently targets Windows 10/11.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(mirrorx-server
  src/main.cpp
  src/Transport.cpp
  src/DxgiCapture.cpp
  src/NvencEncoder.cpp
  src/D3D11VideoConverter.cpp
  src/FramePipeline.cpp
  src/InputController.cpp
)

target_include_directories(mirrorx-server PRIVATE include)
target_link_libraries(mirrorx-server PRIVATE ws2_32 d3d11 dxgi)
target_compile_definitions(mirrorx-server PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

# The SDK is intentionally optional until its version-specific API adapter is completed.
set(MIRRORX_NVENC_SDK_ROOT "" CACHE PATH "NVIDIA Video Codec SDK root directory")
if(MIRRORX_NVENC_SDK_ROOT)
  find_path(MIRRORX_NVENC_INCLUDE_DIR nvEncodeAPI.h
    PATHS "${MIRRORX_NVENC_SDK_ROOT}/Interface" NO_DEFAULT_PATH)
  if(NOT MIRRORX_NVENC_INCLUDE_DIR)
    message(FATAL_ERROR "nvEncodeAPI.h was not found under MIRRORX_NVENC_SDK_ROOT/Interface")
  endif()
  target_include_directories(mirrorx-server PRIVATE "${MIRRORX_NVENC_INCLUDE_DIR}")
  target_compile_definitions(mirrorx-server PRIVATE MIRRORX_ENABLE_NVENC=1)
  message(STATUS "NVIDIA Video Codec SDK headers found. NVENC adapter implementation is still incomplete.")
endif()
