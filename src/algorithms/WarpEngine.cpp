#include "WarpEngine.h"

#include <opencv2/imgproc.hpp>
#include <cmath>
#include <functional>

namespace dvbeauty {

float WarpEngine::falloff(float t, float feather) {
    // t 归一化到 [0,1]，超出返回 0
    if (t >= 1.f) return 0.f;
    t = t < 0.f ? 0.f : t;
    // 基础平滑核 (1-t^2)^2
    float base = (1.f - t * t);
    base = base * base;
    // feather: 0 -> 更陡峭(更集中)，1 -> 更平滑(更分散)
    float gamma = 1.f + feather * 2.f;
    return std::pow(base, gamma);
}

void WarpEngine::remapBy(cv::Mat &img, const SampleFunc &func) {
    if (img.empty()) return;
    cv::Mat mapX(img.size(), CV_32FC1);
    cv::Mat mapY(img.size(), CV_32FC1);
    for (int y = 0; y < img.rows; ++y) {
        for (int x = 0; x < img.cols; ++x) {
            cv::Point2f src = func(static_cast<float>(x), static_cast<float>(y));
            mapX.at<float>(y, x) = src.x;
            mapY.at<float>(y, x) = src.y;
        }
    }
    cv::Mat out;
    cv::remap(img, out, mapX, mapY, cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    out.copyTo(img);
}

void WarpEngine::localScale(cv::Mat &img, const cv::Point2f &center,
                            float radius, float factor, float feather) {
    if (radius <= 1.f || std::fabs(factor - 1.f) < 1e-3f) return;
    float r2inv = 1.f / (radius * radius);
    remapBy(img, [=](float x, float y) -> cv::Point2f {
        float dx = x - center.x, dy = y - center.y;
        float d2 = (dx * dx + dy * dy) * r2inv;
        if (d2 >= 1.f) return cv::Point2f(x, y);
        float w = falloff(std::sqrt(d2), feather);
        // 反向映射：目标点采样源点。放大(factor>1)时源点更靠近中心。
        float s = 1.f + (factor - 1.f) * w;
        return cv::Point2f(center.x + dx / s, center.y + dy / s);
    });
}

void WarpEngine::localTranslate(cv::Mat &img, const cv::Point2f &center,
                                float radius, const cv::Point2f &delta,
                                float feather) {
    if (radius <= 1.f || (std::fabs(delta.x) < 1e-3f && std::fabs(delta.y) < 1e-3f)) return;
    float r2inv = 1.f / (radius * radius);
    remapBy(img, [=](float x, float y) -> cv::Point2f {
        float dx = x - center.x, dy = y - center.y;
        float d2 = (dx * dx + dy * dy) * r2inv;
        if (d2 >= 1.f) return cv::Point2f(x, y);
        float w = falloff(std::sqrt(d2), feather);
        // 反向映射：内容向 delta 移动，则采样点向 -delta 偏移
        return cv::Point2f(x - delta.x * w, y - delta.y * w);
    });
}

void WarpEngine::axialPinch(cv::Mat &img, const cv::Point2f &center,
                            float radius, const cv::Point2f &linePoint,
                            const cv::Point2f &lineDir, float amount,
                            float feather) {
    if (radius <= 1.f || std::fabs(amount) < 1e-3f) return;
    // 归一化直线方向
    cv::Point2f dir = lineDir;
    float len = std::hypot(dir.x, dir.y);
    if (len < 1e-5f) return;
    dir.x /= len; dir.y /= len;
    // 直线法向量
    cv::Point2f normal(-dir.y, dir.x);
    float r2inv = 1.f / (radius * radius);

    remapBy(img, [=](float x, float y) -> cv::Point2f {
        float dx = x - center.x, dy = y - center.y;
        float d2 = (dx * dx + dy * dy) * r2inv;
        if (d2 >= 1.f) return cv::Point2f(x, y);
        float w = falloff(std::sqrt(d2), feather);
        // 计算点到直线的有符号距离（沿法向）
        float px = x - linePoint.x, py = y - linePoint.y;
        float signedDist = px * normal.x + py * normal.y;
        // 向直线收拢：采样点沿法向远离 amount*w*sign
        float shift = amount * w * (signedDist > 0 ? 1.f : -1.f);
        return cv::Point2f(x + normal.x * shift, y + normal.y * shift);
    });
}

} // namespace dvbeauty
