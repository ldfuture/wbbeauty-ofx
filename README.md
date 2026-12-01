# WB Beauty — 达芬奇美颜插件（剪映式功能）

一个基于 **OpenFX 1.4** 标准的 DaVinci Resolve 美颜插件，功能对齐剪映专业版的「美颜美体」面板，使用 C++14 + OpenCV 4 实现。

> ⚠️ **重要前提**：OpenFX 插件仅 **DaVinci Resolve Studio（付费版）** 支持，免费版无法加载 OFX 插件。

---

## 功能清单

按剪映专业版面板分组，共 **25 项可调参数**：

| 分组 | 功能 | 实现原理 |
|---|---|---|
| **皮肤管理** | 磨皮、美白、红润、匀肤、祛法令纹、清晰度 | 频率分离磨皮 + Lab 色彩空间处理 + USM 锐化 |
| **脸型五官** | 瘦脸、大眼、瘦鼻、下巴、嘴大小、丰盈 | 基于 68 点关键点的局部液化形变（remap 径向扭曲） |
| **美妆** | 口红、腮红、修容、高光、眼影、眉毛、眼线、美瞳、白牙 | 关键点区域蒙版 + Lab 色度着色 |
| **美体** | 瘦身、瘦腰、长腿、小头、肩宽 | 基于人体 17 点估算的局部形变 |

全部参数支持**关键帧**（通过 OFX `paramGetValueAtTime` 读取）。

---

## 技术架构

```
src/
├── BeautyPlugin.cpp          # OFX 插件入口（生命周期 + 参数面板 + 渲染）
├── BeautySettings.h          # 全局参数集合（与剪映面板一一对应）
├── core/
│   ├── FaceDetector.*        # 人脸检测（Haar 零依赖 / 可选 DNN）
│   ├── FaceLandmarker.*      # 68 点关键点（LBF 模型 / 几何降级方案）
│   ├── FaceTracker.*         # 多人跟踪 + 关键点时序平滑（防抖动）
│   ├── BodyDetector.*        # 人体检测（HOG）+ 17 点几何估算
│   └── BeautyProcessor.*     # 总控：串联检测→形变→美颜→美妆→美体
└── algorithms/
    ├── ImageUtils.*          # 色彩空间/混合/蒙版工具
    ├── SkinRetouch.*         # 磨皮/美白/红润/匀肤/祛皱/锐化
    ├── WarpEngine.*          # 通用液化原语（缩放/平移/轴向收拢）
    ├── FaceWarp.*            # 五官形变
    ├── Makeup.*              # 美妆渲染
    └── BodyWarp.*            # 美体形变
```

**处理流程**：人脸检测 → 关键点跟踪 → 五官形变 → 频率分离磨皮 → 肤色调整 → 祛皱 → 美妆 → 人体形变 → 全局锐化

---

## 关键点方案（重要）

插件提供两级关键点方案，**开箱即用**：

1. **Facemark LBF 方案（推荐，精度高）**：工程中已内置 `models/lbfmodel.yaml`（54MB）。在「高级设置 → LBF模型路径」中填入该文件的绝对路径，启用精确 68 点检测，形变效果最佳。
2. **几何平均脸方案（零依赖降级）**：不填模型路径时自动使用，基于人脸框按比例生成 68 点。磨皮/美白/美妆可立即使用；瘦脸/大眼等形变精度中等。模型文件若丢失，可运行 `scripts/download_models.sh` 重新下载。

人体关键点采用 HOG 检测 + 几何估算，长腿/瘦身等为近似效果。

---

## 快速开始

### 1. 构建

```bash
# 依赖: CMake 3.16+, OpenCV 4.x (core/imgproc/objdetect/dnn/face)
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j4
```

详细见 [docs/BUILD.md](docs/BUILD.md)。

### 2. 安装

构建产物为 `WBBeauty.so` / `WBBeauty.dll`，按 OFX 规范打包：

```bash
cmake --install build
```

或手动复制到：

| 平台 | 插件路径 |
|---|---|
| Windows | `C:\Program Files\Common Files\OFX\Plugins\WBBeauty.ofx.bundle\Contents\Win64\` |
| macOS | `~/Library/OFX/Plugins/WBBeauty.ofx.bundle/Contents/MacOS/` |
| Linux | `~/OFX/Plugins/WBBeauty.ofx.bundle/Contents/Linux-x86-64/` |

### 3. 使用

1. 打开 DaVinci Resolve **Studio**，进入 Color 或 Edit 页面
2. 在 Open FX 面板搜索「**WB Beauty**」，拖到片段上
3. 按剪映的习惯调节参数（建议磨皮 20-35、瘦脸 15-25、大眼 10-20）
4. 多人场景：在「目标人脸ID」指定处理对象（-1 为全部）

---

## 运行测试

```bash
cd build && ./beauty_test
# 或指定真实人脸图片
./beauty_test /path/to/face.jpg
```

测试会跑完整处理链路并输出 `tests/output_sample.png` 供肉眼检查。

处理前后对比示例（卡通测试图，展示瘦脸/大眼/美白/腮红/口红效果）：

![美颜前后对比](tests/before_after.png)

---

## 性能说明

当前版本为 **CPU 实现**（基于 OpenCV），在无 GPU 加速环境下：
- 640×480 约 **105 ms/帧**
- 1080p 会显著更慢，实时预览可能掉帧

这是第一版的功能完整实现。后续优化方向见 [docs/ROADMAP.md](docs/ROADMAP.md)。

---

## 许可证与致谢

- OFX SDK 头文件来自 [AcademySoftwareFoundation/openfx](https://github.com/AcademySoftwareFoundation/openfx)（OpenFX 标准）
- 人脸/人体检测使用 OpenCV 内置级联分类器与 HOG
- 本项目代码供学习参考，商用请自行评估算法授权
