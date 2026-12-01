#include "BodyDetector.h"
#include "Logger.h"

#include <opencv2/imgproc.hpp>

namespace dvbeauty {

BodyDetector::BodyDetector() = default;

bool BodyDetector::init() {
    try {
        m_hog.setSVMDetector(cv::HOGDescriptor::getDefaultPeopleDetector());
        m_ready = true;
        DV_LOG_INFO("HOG 人体检测器初始化成功");
    } catch (const cv::Exception &e) {
        DV_LOG_WARN(std::string("HOG 初始化失败: ") + e.what());
        m_ready = false;
    }
    return m_ready;
}

std::vector<TrackedBody> BodyDetector::detect(const cv::Mat &image) {
    std::vector<TrackedBody> out;
    if (!m_ready || image.empty()) return out;

    std::vector<cv::Rect> found;
    std::vector<double> weights;
    m_hog.detectMultiScale(image, found, weights, 0.0, cv::Size(8, 8), cv::Size(32, 32), 1.03, 4);

    for (size_t i = 0; i < found.size(); ++i) {
        TrackedBody body;
        body.bbox = found[i]; // 复用 bbox 字段存储人体框
        body.confidence = static_cast<float>(weights[i]);
        body.landmarks = estimateByGeometry(found[i]);
        body.valid = true;
        out.push_back(body);
    }
    return out;
}

// COCO 17 点几何估算（归一化坐标 0~1，原点人体框左上）
std::vector<cv::Point2f> BodyDetector::estimateByGeometry(const cv::Rect &body) {
    static const float pts[17][2] = {
        {0.50f,0.06f}, // 0 nose
        {0.44f,0.04f},{0.56f,0.04f}, // 1,2 eyes
        {0.40f,0.06f},{0.60f,0.06f}, // 3,4 ears
        {0.34f,0.28f},{0.66f,0.28f}, // 5,6 shoulders
        {0.24f,0.48f},{0.76f,0.48f}, // 7,8 elbows
        {0.16f,0.68f},{0.84f,0.68f}, // 9,10 wrists
        {0.40f,0.52f},{0.60f,0.52f}, // 11,12 hips
        {0.38f,0.76f},{0.62f,0.76f}, // 13,14 knees
        {0.37f,0.98f},{0.63f,0.98f}  // 15,16 ankles
    };
    std::vector<cv::Point2f> out;
    out.reserve(17);
    for (int i = 0; i < 17; ++i) {
        out.emplace_back(body.x + pts[i][0] * body.width,
                         body.y + pts[i][1] * body.height);
    }
    return out;
}

} // namespace dvbeauty
