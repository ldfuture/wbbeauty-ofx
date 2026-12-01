#pragma once

// ============================================================================
// SkinRetouch.h - 核心美颜算法（像素级）
// 实现频率分离磨皮、匀肤、美白、红润、祛法令纹、清晰度/锐化。
// 所有算法均支持强度参数与面部蒙版，避免过度处理。
// ============================================================================

#include "BeautyTypes.h"
#include "ImageUtils.h"
#include <opencv2/core.hpp>

namespace dvbeauty {

// 磨皮参数
struct SmoothParams {
    double strength = 0.30;   // 0~1 磨皮强度
    double detailKeep = 0.6;  // 0~1 细节保留（越高越保留纹理，避免塑料感）
};

// 肤色参数
struct ToneParams {
    double whiten = 0.15;   // 美白 0~1
    double ruddy  = 0.10;   // 红润 0~1
    double even   = 0.30;   // 匀肤 0~1
};

class SkinRetouch {
public:
    // 频率分离磨皮：低频统一肤色，高频保留细节。
    // strength/detailKeep 均 0~1；mask 为面部蒙版（8U 单通道），为空则全图处理。
    static cv::Mat smooth(const cv::Mat &bgr, const SmoothParams &p,
                          const cv::Mat &mask = cv::Mat());

    // 美白 + 红润 + 匀肤 组合处理（Lab 空间）
    static cv::Mat tuneTone(const cv::Mat &bgr, const ToneParams &p,
                            const cv::Mat &mask = cv::Mat());

    // 单独美白：提亮 L 通道并轻微降低黄调
    static cv::Mat whiten(const cv::Mat &bgr, double strength,
                          const cv::Mat &mask = cv::Mat());

    // 单独红润：在 a 通道向红色偏移
    static cv::Mat ruddy(const cv::Mat &bgr, double strength,
                         const cv::Mat &mask = cv::Mat());

    // 祛法令纹：对鼻翼两侧区域做局部柔化（引导滤波近似）
    static cv::Mat removeNasolabial(const cv::Mat &bgr, double strength,
                                    const std::vector<cv::Point2f> &landmarks);

    // 锐化 / 清晰度（USM）
    static cv::Mat sharpen(const cv::Mat &bgr, double strength);
};

} // namespace dvbeauty
