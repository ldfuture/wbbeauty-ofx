# ============================================================================
# CMakeLists.txt - WB Beauty 达芬奇美颜插件
# 构建产物为 OpenFX 插件动态库，按平台打包成 .ofx.bundle。
# 依赖：OpenCV 4.x (core, imgproc, objdetect, dnn, face)
# ============================================================================

cmake_minimum_required(VERSION 3.16)
project(WBBeauty VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# 查找 OpenCV（face 模块可选：官方预编译包通常不含 opencv_contrib 的 face）
# ---------------------------------------------------------------------------
find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc objdetect dnn)
message(STATUS "OpenCV version: ${OpenCV_VERSION}")

# 检测 face 模块是否存在，存在则启用 LBF 精确 68 点方案
if(TARGET opencv_face OR opencv_face_FOUND)
    set(WB_HAS_FACE TRUE)
    message(STATUS "检测到 OpenCV face 模块 -> 启用 Facemark LBF 精确关键点")
else()
    set(WB_HAS_FACE FALSE)
    message(STATUS "未检测到 OpenCV face 模块 -> 使用几何平均脸关键点（形变可用，精度中等）")
endif()

# ---------------------------------------------------------------------------
# 源文件
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/core/FaceDetector.cpp
    src/core/FaceLandmarker.cpp
    src/core/FaceTracker.cpp
    src/core/BodyDetector.cpp
    src/core/BeautyProcessor.cpp
)

set(ALGO_SOURCES
    src/algorithms/ImageUtils.cpp
    src/algorithms/SkinRetouch.cpp
    src/algorithms/WarpEngine.cpp
    src/algorithms/FaceWarp.cpp
    src/algorithms/Makeup.cpp
    src/algorithms/BodyWarp.cpp
)

set(PLUGIN_SOURCES
    src/BeautyPlugin.cpp
)

# ---------------------------------------------------------------------------
# 构建 OFX 插件模块（共享库，无 lib 前缀）
# ---------------------------------------------------------------------------
add_library(WBBeauty.ofx MODULE
    ${CORE_SOURCES}
    ${ALGO_SOURCES}
    ${PLUGIN_SOURCES}
)

set_target_properties(WBBeauty.ofx PROPERTIES
    PREFIX ""
    OUTPUT_NAME "WBBeauty"
    CXX_VISIBILITY_PRESET default
)

# Windows 上 OFX 插件必须是 .ofx 扩展名（本质是 DLL）
if(WIN32)
    set_target_properties(WBBeauty.ofx PROPERTIES SUFFIX ".ofx")
endif()

# 把 face 模块可用性传递给源码
if(WB_HAS_FACE)
    target_compile_definitions(WBBeauty.ofx PRIVATE WB_HAVE_OPENCV_FACE)
endif()

target_include_directories(WBBeauty.ofx PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/algorithms
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ofx
    ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(WBBeauty.ofx PRIVATE
    ${OpenCV_LIBS}
)
if(WB_HAS_FACE)
    target_link_libraries(WBBeauty.ofx PRIVATE opencv_face)
endif()

# 平台相关设置
if(APPLE)
    set_target_properties(WBBeauty.ofx PROPERTIES
        BUNDLE TRUE
        MACOSX_BUNDLE TRUE
    )
    target_compile_definitions(WBBeauty.ofx PRIVATE OFX_MAC)
elseif(WIN32)
    target_compile_definitions(WBBeauty.ofx PRIVATE
        OFX_WINDOWS
        _CRT_SECURE_NO_WARNINGS
        NOMINMAX
    )
else()
    target_compile_definitions(WBBeauty.ofx PRIVATE OFX_LINUX)
endif()

# ---------------------------------------------------------------------------
# 可选：构建单元测试（无需 OFX 宿主，验证算法链路）
# ---------------------------------------------------------------------------
option(WB_BUILD_TESTS "Build algorithm unit tests" ON)
if(WB_BUILD_TESTS)
    add_executable(beauty_test tests/test_beauty.cpp
        ${CORE_SOURCES}
        ${ALGO_SOURCES}
    )
    target_include_directories(beauty_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
        ${CMAKE_CURRENT_SOURCE_DIR}/src/algorithms
        ${OpenCV_INCLUDE_DIRS}
    )
    # 测试程序额外需要 imgcodecs（读写示例图片）
    target_link_libraries(beauty_test PRIVATE ${OpenCV_LIBS} opencv_imgcodecs)
    if(WB_HAS_FACE)
        target_link_libraries(beauty_test PRIVATE opencv_face)
        target_compile_definitions(beauty_test PRIVATE WB_HAVE_OPENCV_FACE)
    endif()
endif()

# ---------------------------------------------------------------------------
# 安装：按 OFX 规范打包到 .ofx.bundle
# ---------------------------------------------------------------------------
if(WIN32)
    set(OFX_PLUGIN_DIR "$ENV{COMMONPROGRAMFILES}\\OFX\\Plugins\\WBBeauty.ofx.bundle\\Contents\\Win64")
elseif(APPLE)
    set(OFX_PLUGIN_DIR "$ENV{HOME}/Library/OFX/Plugins/WBBeauty.ofx.bundle/Contents/MacOS")
else()
    set(OFX_PLUGIN_DIR "$ENV{HOME}/OFX/Plugins/WBBeauty.ofx.bundle/Contents/Linux-x86-64")
endif()

install(TARGETS WBBeauty.ofx
    LIBRARY DESTINATION "${OFX_PLUGIN_DIR}"
    RUNTIME DESTINATION "${OFX_PLUGIN_DIR}"
    BUNDLE  DESTINATION "${OFX_PLUGIN_DIR}"
)

message(STATUS "========================================")
message(STATUS " WB Beauty 构建配置完成")
message(STATUS " OFX 插件安装目录: ${OFX_PLUGIN_DIR}")
message(STATUS "========================================")
