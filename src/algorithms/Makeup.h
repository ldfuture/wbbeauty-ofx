#pragma once

// ============================================================================
// Makeup.h - 美妆渲染
// 基于人脸关键点在唇、颊、眼、眉等区域叠加妆效颜色。
// 采用 Lab 空间着色 + 蒙版混合，保持皮肤质感。
// 所有强度 0~1，0 关闭。
// ============================================================================

#include "BeautyTypes.h"
#include <opencv2/core.hpp>

namespace dvbeauty {

struct MakeupParams {
    double lipstick = 0.0;   // 口红
    double blush     = 0.0;   // 腮红
    double contour   = 0.0;   // 修容（阴影+高光）
    double eyeShadow = 0.0;   // 眼影
    double eyebrow   = 0.0;   // 眉毛
    double eyeliner  = 0.0;   // 眼线
    double pupil     = 0.0;   // 美瞳
    double teeth     = 0.0;   // 白牙

    // 颜色（BGR）
    cv::Scalar lipColor     = cv::Scalar(60, 40, 150);   // 经典红
    cv::Scalar blushColor   = cv::Scalar(110, 130, 200); // 粉橘
    cv::Scalar shadowColor  = cv::Scalar(90, 70, 60);    // 大地色眼影
};

class Makeup {
public:
    static void apply(cv::Mat &img, const MakeupParams &p,
                      const std::vector<cv::Point2f> &landmarks);

private:
    // 在指定蒙版区域叠加目标颜色
    static void tintRegion(cv::Mat &img, const cv::Mat &mask,
                           const cv::Scalar &color, double strength,
                           bool preserveTexture = true);
};

} // namespace dvbeauty
