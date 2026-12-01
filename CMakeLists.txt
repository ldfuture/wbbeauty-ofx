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
# 查找 OpenCV
# 两种模式：
#   1) 手动模式：传入 -DOPENCV_INCLUDE=<头目录> -DOPENCV_LIBDIR=<库目录>（conda 等场景）
#   2) 标准模式：find_package(OpenCV)（官方安装包 / vcpkg）
# face 模块可选（官方预编译包通常不含 opencv_contrib 的 face）
# ---------------------------------------------------------------------------
if(DEFINED OPENCV_INCLUDE AND DEFINED OPENCV_LIBDIR AND EXISTS "${OPENCV_LIBDIR}/opencv_core4100.lib")
    set(WB_MANUAL_OPENCV TRUE)
    set(OpenCV_INCLUDE_DIRS "${OPENCV_INCLUDE}")
    # 收集本插件实际用到的模块库（4.10 版本后缀 4100，兼容其它版本用 GLOB）
    file(GLOB _core_libs "${OPENCV_LIBDIR}/opencv_core*.lib")
    file(GLOB _imgproc_libs "${OPENCV_LIBDIR}/opencv_imgproc*.lib")
    file(GLOB _objdetect_libs "${OPENCV_LIBDIR}/opencv_objdetect*.lib")
    file(GLOB _dnn_libs "${OPENCV_LIBDIR}/opencv_dnn*.lib")
    file(GLOB _imgcodecs_libs "${OPENCV_LIBDIR}/opencv_imgcodecs*.lib")
    set(OpenCV_LIBS ${_core_libs} ${_imgproc_libs} ${_objdetect_libs} ${_dnn_libs} ${_imgcodecs_libs})
    # dnn 依赖的第三方库
    file(GLOB _3rdparty "${OPENCV_LIBDIR}/libprotobuf*.lib" "${OPENCV_LIBDIR}/libtiff*.lib"
                        "${OPENCV_LIBDIR}/libjpeg*.lib" "${OPENCV_LIBDIR}/libpng*.lib"
                        "${OPENCV_LIBDIR}/libwebp*.lib" "${OPENCV_LIBDIR}/zlib*.lib"
                        "${OPENCV_LIBDIR}/libzlib*.lib" "${OPENCV_LIBDIR}/quirc*.lib"
                        "${OPENCV_LIBDIR}/libopenjp2*.lib" "${OPENCV_LIBDIR}/ittnotify*.lib")
    list(APPEND OpenCV_LIBS ${_3rdparty})
    list(REMOVE_DUPLICATES OpenCV_LIBS)
    message(STATUS "OpenCV 手动模式: include=${OPENCV_INCLUDE}")
    message(STATUS "OpenCV 库: ${OpenCV_LIBS}")
    # face 模块（可选）
    file(GLOB _face_libs "${OPENCV_LIBDIR}/opencv_face*.lib")
    if(_face_libs)
        set(WB_HAS_FACE TRUE)
        list(APPEND OpenCV_LIBS ${_face_libs})
        message(STATUS "检测到 opencv_face -> 启用 LBF 精确关键点")
    else()
        set(WB_HAS_FACE FALSE)
        message(STATUS "未检测到 opencv_face -> 使用几何平均脸关键点")
    endif()
else()
    set(WB_MANUAL_OPENCV FALSE)
    find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc objdetect dnn)
    message(STATUS "OpenCV version: ${OpenCV_VERSION}")
    if(TARGET opencv_face OR opencv_face_FOUND)
        set(WB_HAS_FACE TRUE)
        message(STATUS "检测到 OpenCV face 模块 -> 启用 Facemark LBF 精确关键点")
    else()
        set(WB_HAS_FACE FALSE)
        message(STATUS "未检测到 OpenCV face 模块 -> 使用几何平均脸关键点（形变可用，精度中等）")
    endif()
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
if(WB_HAS_FACE AND NOT WB_MANUAL_OPENCV)
    # 标准模式下 face 以 CMake target 形式提供；手动模式已放入 OpenCV_LIBS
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
    # /EHa：启用异步异常处理模型，使 __try/__except 能捕获结构化异常(SEH)，
    # 且与 C++ try/catch 共存。没有它，OpenCV 构造触发的访问违规会直接
    # 传播到宿主达芬奇导致闪退。
    if(MSVC)
        target_compile_options(WBBeauty.ofx PRIVATE /EHa)
    endif()
    # 关键：delay-load 所有 OpenCV DLL。
    # 达芬奇加载 .ofx 时不会把 .ofx 所在目录加入 DLL 搜索路径，
    # 若静态链接，依赖 DLL 在 OfxGetNumberOfPlugins 执行前就被解析 -> 加载失败。
    # delay-load 让依赖 DLL 推迟到首次调用其函数时才加载，那时
    # registerDllSearchPath() 已把本目录加入搜索路径，从而正确找到所有 DLL。
    if(WB_MANUAL_OPENCV)
        foreach(dll
            opencv_core4100.dll opencv_imgproc4100.dll opencv_objdetect4100.dll
            opencv_dnn4100.dll opencv_face4100.dll opencv_calib3d4100.dll
            opencv_features2d4100.dll opencv_flann4100.dll libprotobuf.dll
            abseil_dll.dll utf8_validity.dll zlib.dll)
            target_link_options(WBBeauty.ofx PRIVATE "/DELAYLOAD:${dll}")
        endforeach()
        target_link_libraries(WBBeauty.ofx PRIVATE delayimp.lib)
        # 用 .def 文件显式导出 OFX 入口，确保不被链接器优化掉
        target_sources(WBBeauty.ofx PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/BeautyPlugin.def)
        message(STATUS "Windows: 已为 OpenCV DLL 启用 delay-load + 运行时 DLL 路径自注册 + def 显式导出")
    endif()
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
    # 测试程序额外需要 imgcodecs（读写示例图片）；手动模式已包含 imgcodecs
    if(WB_MANUAL_OPENCV)
        target_link_libraries(beauty_test PRIVATE ${OpenCV_LIBS})
    else()
        target_link_libraries(beauty_test PRIVATE ${OpenCV_LIBS} opencv_imgcodecs)
    endif()
    if(WB_HAS_FACE)
        if(NOT WB_MANUAL_OPENCV)
            target_link_libraries(beauty_test PRIVATE opencv_face)
        endif()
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
