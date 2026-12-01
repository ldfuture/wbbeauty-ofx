#pragma once

// ============================================================================
// BeautySettings.h - 插件全局参数集合
// 所有参数与「剪映专业版 美颜美体」面板对齐，0~1 归一化强度。
// 该文件是 OFX 参数面板与算法层之间的桥梁。
// ============================================================================

#include "core/BeautyTypes.h"
#include "algorithms/SkinRetouch.h"
#include "algorithms/FaceWarp.h"
#include "algorithms/Makeup.h"
#include "algorithms/BodyWarp.h"
#include <cmath>

namespace dvbeauty {

struct BeautySettings {
    bool enabled = true;         // 总开关

    // ---- 美颜 ----
    double smooth       = 0.0;   // 磨皮
    double whiten       = 0.0;   // 美白
    double ruddy        = 0.0;   // 红润
    double evenSkin     = 0.0;   // 匀肤
    double deWrinkle    = 0.0;   // 祛法令纹
    double sharpen      = 0.0;   // 清晰度/锐化

    // ---- 脸型五官 ----
    double faceSlim     = 0.0;   // 瘦脸
    double eyeBig       = 0.0;   // 大眼
    double noseSlim     = 0.0;   // 瘦鼻
    double chin         = 0.5;   // 下巴（0.5 不变）
    double mouth        = 0.5;   // 嘴大小（0.5 不变）
    double full         = 0.0;   // 丰盈

    // ---- 美妆 ----
    double lipstick     = 0.0;   // 口红
    double blush        = 0.0;   // 腮红
    double contour      = 0.0;   // 修容
    double eyeShadow    = 0.0;   // 眼影
    double eyebrow      = 0.0;   // 眉毛
    double eyeliner     = 0.0;   // 眼线
    double pupil        = 0.0;   // 美瞳
    double teeth        = 0.0;   // 白牙

    // ---- 美体 ----
    double bodySlim     = 0.0;   // 瘦身
    double waist        = 0.0;   // 瘦腰
    double longLegs     = 0.0;   // 长腿
    double smallHead    = 0.0;   // 小头
    double shoulder     = 0.5;   // 肩宽（0.5 不变）

    // ---- 高级 ----
    int    targetFace   = -1;    // 目标人脸 ID，-1 表示全部
    double detectConf   = 0.6;   // 检测置信度阈值
    bool   useGpuHint   = false; // 预留：GPU 加速提示

    // 判断是否有形变类参数需要人体检测
    bool needsBody() const {
        return bodySlim > 0.001 || waist > 0.001 || longLegs > 0.001 ||
               smallHead > 0.001 || std::abs(shoulder - 0.5) > 0.001;
    }
    bool needsFace() const {
        return smooth > 0.001 || whiten > 0.001 || ruddy > 0.001 ||
               evenSkin > 0.001 || deWrinkle > 0.001 ||
               faceSlim > 0.001 || eyeBig > 0.001 || noseSlim > 0.001 ||
               std::abs(chin - 0.5) > 0.001 || std::abs(mouth - 0.5) > 0.001 ||
               full > 0.001 || lipstick > 0.001 || blush > 0.001 ||
               contour > 0.001 || eyeShadow > 0.001 || eyebrow > 0.001 ||
               eyeliner > 0.001 || pupil > 0.001 || teeth > 0.001;
    }
    // 全局锐化不依赖人脸/人体，单独启用时也必须进入处理流程。
    bool needsGlobal() const { return sharpen > 0.001; }
};

} // namespace dvbeauty
