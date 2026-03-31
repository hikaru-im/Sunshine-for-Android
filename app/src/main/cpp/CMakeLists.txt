cmake_minimum_required(VERSION 3.22.1)
project("sunshine")

# ============================================================
# 路径定义
# ============================================================
set(SUNSHINE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/sunshine)
set(SUNSHINE_SRC ${SUNSHINE_DIR}/src)
set(SUNSHINE_THIRD_PARTY ${SUNSHINE_DIR}/third-party)
set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third-party)
set(BOOST_DIR ${THIRD_PARTY_DIR}/boost)
set(NLOHMANN_JSON_DIR ${THIRD_PARTY_DIR}/nlohmann_json)
set(PREBUILT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/prebuilt)

# ============================================================
# 预编译外部依赖（OpenSSL, Opus）
# ============================================================

# ANDROID_ABI → 预编译子目录名映射
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set(PREBUILT_ARCH "arm64")
elseif(ANDROID_ABI STREQUAL "armeabi-v7a")
    set(PREBUILT_ARCH "armv7a")
elseif(ANDROID_ABI STREQUAL "x86_64")
    set(PREBUILT_ARCH "x86_64")
elseif(ANDROID_ABI STREQUAL "x86")
    set(PREBUILT_ARCH "x86")
endif()

# OpenSSL: 预编译
# 设置 OPENSSL_ROOT_DIR 供子模块的 find_package(OpenSSL) 使用（module 模式）
set(OPENSSL_ROOT_DIR "${PREBUILT_DIR}/openssl/openssl-${PREBUILT_ARCH}")
set(OpenSSL_DIR "${OPENSSL_ROOT_DIR}/lib/cmake/OpenSSL")
find_package(OpenSSL CONFIG REQUIRED)

# Opus: 预编译
set(Opus_DIR "${PREBUILT_DIR}/opus/opus-${PREBUILT_ARCH}/lib/cmake/Opus")
find_package(Opus CONFIG REQUIRED)

# cURL: 不需要，fake_curl.cpp 提供 stub 实现
# （httpcommon.cpp 中的 cURL 仅用于下载 igdb.com 游戏封面图）

# ============================================================
# Boost: 从本地源码编译（版本 1.89.0，与上游 Sunshine 一致）
# ============================================================

set(BOOST_COMPONENTS
    asio            # 网络（Simple-Web-Server, stream.cpp）
    filesystem      # 文件系统（config, file_handler）
    property_tree   # JSON/XML 解析（config, confighttp, nvhttp）
    crc             # CRC 校验（httpcommon）
    log             # 日志（logging.cpp）
    locale          # 本地化（config.cpp）
    program_options # 命令行解析（config.cpp）
    system          # 系统工具（common.h）
)

set(BOOST_ENABLE_CMAKE ON)
set(BOOST_INCLUDE_LIBRARIES ${BOOST_COMPONENTS})

# 交叉编译时 Boost.Charconv 需要预设测试结果
if(CMAKE_CROSSCOMPILING)
    set(BOOST_CHARCONV_QUADMATH_FOUND_EXITCODE 0 CACHE STRING "" FORCE)
endif()

add_subdirectory(${BOOST_DIR} ${CMAKE_BINARY_DIR}/boost-build SYSTEM)

# add_subdirectory 不会自动创建 Boost::boost umbrella target。
# 手动创建一个 INTERFACE library 提供所有头文件路径
if(NOT TARGET Boost::boost)
    add_library(_sunshine_boost INTERFACE)
    # cmake tarball 中头文件分布在 libs/<name>/include/ 下（可能有嵌套如 numeric/conversion）
    file(GLOB_RECURSE BOOST_INCLUDE_DIRS LIST_DIRECTORIES true ${BOOST_DIR}/libs/*/include)
    list(FILTER BOOST_INCLUDE_DIRS INCLUDE REGEX "/include$")
    target_include_directories(_sunshine_boost INTERFACE ${BOOST_INCLUDE_DIRS})
    add_library(Boost::boost ALIAS _sunshine_boost)
endif()

# ============================================================
# Sunshine 子模块中的第三方库
# ============================================================

# moonlight-common-c: Moonlight 协议实现
# 自带构建系统，包含 enet 子模块、OpenSSL 查找、nanors 头文件
add_subdirectory(${SUNSHINE_THIRD_PARTY}/moonlight-common-c ${CMAKE_BINARY_DIR}/moonlight-common-c-build SYSTEM)

# nanors: Reed-Solomon 纠删编码（Sunshine 直接使用）
add_library(nanors STATIC
    ${SUNSHINE_THIRD_PARTY}/nanors/rs.c
)
target_include_directories(nanors PUBLIC
    ${SUNSHINE_THIRD_PARTY}/nanors
    ${SUNSHINE_THIRD_PARTY}/nanors/deps/obl
)

# Simple-Web-Server: header-only HTTP/HTTPS 服务器
add_library(simple-web-server INTERFACE)
target_include_directories(simple-web-server INTERFACE
    ${SUNSHINE_THIRD_PARTY}/Simple-Web-Server
    ${SUNSHINE_THIRD_PARTY}/Simple-Web-Server/include
)
target_link_libraries(simple-web-server INTERFACE
    OpenSSL::SSL
    OpenSSL::Crypto
    Boost::boost
)

# ============================================================
# Sunshine 源文件（从子模块复用）
# ============================================================

set(SUNSHINE_SOURCES
    # 协议层
    ${SUNSHINE_SRC}/crypto.cpp
    ${SUNSHINE_SRC}/rtsp.cpp
    ${SUNSHINE_SRC}/nvhttp.cpp
    ${SUNSHINE_SRC}/httpcommon.cpp
    ${SUNSHINE_SRC}/network.cpp
    ${SUNSHINE_SRC}/logging.cpp
    ${SUNSHINE_SRC}/file_handler.cpp

    # 核心逻辑
    ${SUNSHINE_SRC}/config.cpp
    ${SUNSHINE_SRC}/stream.cpp
    # ${SUNSHINE_SRC}/audio.cpp
    # ${SUNSHINE_SRC}/input.cpp
    ${SUNSHINE_SRC}/confighttp.cpp
    ${SUNSHINE_SRC}/entry_handler.cpp
    ${SUNSHINE_SRC}/globals.cpp

    # 工具/基础设施
    ${SUNSHINE_SRC}/rswrapper.c
    ${SUNSHINE_SRC}/stat_trackers.cpp
)

# ============================================================
# Android 平台代码
# ============================================================

set(PLATFORM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android_misc.cpp    # 平台抽象层实现
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android_input.cpp   # 输入 stub
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android_proc.cpp    # 进程管理（Scheme A）
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android_video.cpp   # 视频捕获 (MediaCodec 零拷贝)
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android_audio.cpp   # 音频捕获 (AAudio/Opus)
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/fake_curl.cpp       # cURL stub
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/fake_ffmpeg.cpp     # FFmpeg stub
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/fake_display_device.cpp  # display_device stub
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/fake_video_globals.cpp  # video 全局变量 stub
)

# ============================================================
# 主库（libsunshine.so）
# ============================================================

add_library(${CMAKE_PROJECT_NAME} SHARED
    ${CMAKE_CURRENT_SOURCE_DIR}/sunshine.cpp       # JNI bridge
    ${SUNSHINE_SOURCES}
    ${PLATFORM_SOURCES}
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/platform    # 平台目录优先（shadow nvenc_config.h 等）
    ${SUNSHINE_SRC}                          # 子模块头文件
    ${SUNSHINE_DIR}                          # common.h 需要 #include "src/config.h"
    ${SUNSHINE_THIRD_PARTY}                  # moonlight-common-c/src/Input.h 等引用需要
    ${SUNSHINE_THIRD_PARTY}/moonlight-common-c/enet/include  # enet/enet.h
    ${NLOHMANN_JSON_DIR}/single_include      # nlohmann/json.hpp
)

target_compile_features(${CMAKE_PROJECT_NAME} PUBLIC cxx_std_20)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    __ANDROID__=1
    SUNSHINE_ASSETS_DIR="${SUNSHINE_DIR}/assets"
    SUNSHINE_PLATFORM="android"
    PROJECT_VERSION="0.1.0"
    SUNSHINE_PUBLISHER_NAME="LizardByte"
    SUNSHINE_PUBLISHER_WEBSITE="https://github.com/LizardByte/Sunshine"
    SUNSHINE_PUBLISHER_ISSUE_URL="https://github.com/LizardByte/Sunshine/issues"
)

# ============================================================
# 链接
# ============================================================

target_link_libraries(${CMAKE_PROJECT_NAME}
    # Android 系统库
    android
    log

    # 子模块第三方库
    moonlight-common-c
    nanors
    simple-web-server

    # 外部依赖
    OpenSSL::SSL
    OpenSSL::Crypto
    Boost::boost
    boost_log
    boost_log_setup
    Opus::opus

    # POSIX 线程（Android NDK 已内置 pthread，无需显式链接）
)
