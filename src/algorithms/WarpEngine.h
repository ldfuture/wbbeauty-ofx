#pragma once

// ============================================================================
// WarpEngine.h - 液化形变引擎
// 提供基于 cv::remap 的局部形变原语：径向缩放、局部平移、轴向收拢。
// 所有原语采用「反向映射 + 平滑衰减」，保证边缘无接缝。
// ============================================================================

#include "BeautyTypes.h"
#include <opencv2/core.hpp>
#include <functional>

namespace dvbeauty {

class WarpEngine {
public:
    // 局部径向缩放。factor>1 放大，<1 缩小。radius 为影响半径。
    // feather 控制边缘过渡（0~1）。
    static void localScale(cv::Mat &img, const cv::Point2f &center,
                           float radius, float factor, float feather = 0.5f);

    // 局部平移：以 center 为中心、radius 为半径的区域内容按 delta 移动。
    static void localTranslate(cv::Mat &img, const cv::Point2f &center,
                               float radius, const cv::Point2f &delta,
                               float feather = 0.5f);

    // 局部轴向收拢（pinch）：区域内像素向指定直线做收拢。
    // linePoint + lineDir 定义一条直线，amount>0 收拢，<0 外扩。
    static void axialPinch(cv::Mat &img, const cv::Point2f &center,
                           float radius, const cv::Point2f &linePoint,
                           const cv::Point2f &lineDir, float amount,
                           float feather = 0.5f);

    // 通用反向重映射回调：func(x,y) 返回源坐标
    using SampleFunc = std::function<cv::Point2f(float, float)>;
    static void remapBy(cv::Mat &img, const SampleFunc &func);

private:
    // 平滑衰减：t=0 -> 1, t=1 -> 0，导数连续
    static float falloff(float t, float feather);
};

} // namespace dvbeauty
