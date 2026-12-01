#pragma once

// ============================================================================
// BodyDetector.h - 人体检测（美体用）
// 基于 OpenCV DNN 人体检测 + 可选的几何关键点估算。
// 由于精确人体姿态需额外模型，这里提供：
//   1) 人体矩形检测（HOG 人形检测，零依赖）
//   2) 基于人体框比例的 17 点几何估算（驱动瘦身/长腿/小头）
// ============================================================================

#include "BeautyTypes.h"
#include <opencv2/objdetect.hpp>
#include <vector>

namespace dvbeauty {

class BodyDetector {
public:
    BodyDetector();

    bool init();

    // 检测人体并估算关键点。image 为 BGR 8U。
    std::vector<TrackedBody> detect(const cv::Mat &image);

    bool isReady() const { return m_ready; }

    // 由人体框生成 17 点几何估算（也供外部使用）
    static std::vector<cv::Point2f> estimateByGeometry(const cv::Rect &body);

private:
    bool m_ready = false;
    cv::HOGDescriptor m_hog;
};

} // namespace dvbeauty
