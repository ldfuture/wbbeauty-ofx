# 构建与安装指南

## 一、依赖

| 依赖 | 版本 | 用途 |
|---|---|---|
| CMake | ≥ 3.16 | 构建系统 |
| C++ 编译器 | 支持 C++14 | GCC 7+ / Clang 5+ / MSVC 2017+ |
| OpenCV | 4.x | 图像处理、人脸检测、DNN |

OpenCV 需要以下模块：`core`、`imgproc`、`objdetect`、`dnn`、`face`（contrib）、`imgcodecs`（仅测试）。

### Ubuntu / Debian

```bash
sudo apt-get update
sudo apt-get install -y cmake g++ libopencv-dev
# libopencv-dev 已包含 contrib 的 face 模块
```

### macOS

```bash
brew install cmake opencv
```

### Windows

推荐用 vcpkg 安装 OpenCV：

```powershell
vcpkg install opencv4:x64-windows
cmake -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
```

---

## 二、构建

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j4
```

产物：
- `WBBeauty.so`（Linux）/ `WBBeauty.dylib`（macOS）/ `WBBeauty.dll`（Windows）— OFX 插件
- `beauty_test` — 算法测试程序

---

## 三、安装到达芬奇

插件必须放在 OFX 标准目录，并打包成 `.ofx.bundle` 结构。

### 一键安装

```bash
cmake --install build
```

### 手动安装

按平台创建目录并复制动态库：

**Windows**
```
C:\Program Files\Common Files\OFX\Plugins\
└── WBBeauty.ofx.bundle\
    └── Contents\
        └── Win64\
            └── WBBeauty.ofx        ← 由 WBBeauty.dll 重命名
```
> Windows 需要管理员权限；将 `.dll` 重命名为 `.ofx`。

**macOS**
```
~/Library/OFX/Plugins/
└── WBBeauty.ofx.bundle/
    └── Contents/
        └── MacOS/
            └── WBBeauty.ofx
```

**Linux**
```
~/OFX/Plugins/
└── WBBeauty.ofx.bundle/
    └── Contents/
        └── Linux-x86-64/
            └── WBBeauty.so
```

### 验证加载

1. 启动 **DaVinci Resolve Studio**
2. Preferences → Video I/O and GPU → OpenFX → 点击「Auto Update Plugins」
3. 重启达芬奇
4. 在 Color 页 Open FX 面板搜索「WB Beauty」

> 免费版达芬奇不加载 OFX 插件，必须使用 Studio 版。

---

## 四、模型配置（可选但推荐）

默认用几何关键点方案即可运行。若追求精确形变：

```bash
bash scripts/download_models.sh
```

然后在插件「高级设置 → LBF模型路径」填入 `lbfmodel.yaml` 的绝对路径。

---

## 五、常见问题

**Q: 插件不显示？**
- 确认是 Studio 版（免费版不支持 OFX）
- 确认目录结构为 `.ofx.bundle/Contents/<平台>/`
- Windows 下 DLL 需重命名为 `.ofx`
- 点击 Auto Update Plugins 并重启

**Q: 检测不到人脸？**
- 确保画面有清晰正脸
- 尝试降低「检测置信度」（如 0.4）
- 配置 LBF 模型提升关键点精度

**Q: 实时预览卡顿？**
- 当前为 CPU 实现，1080p 较慢
- 降低预览分辨率，或使用代理素材
- 渲染输出不受影响（逐帧渲染）

**Q: 美体功能无效？**
- 美体依赖 HOG 人体检测，仅对全身站姿有效
- 半身/特写画面无法检测人体，美体参数不生效
