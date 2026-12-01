#pragma once

// ============================================================================
// FaceDetector.h - 人脸检测器
// 基于 OpenCV Haar 级联（零外部依赖即可运行），可选 DNN 高精度后端。
// ============================================================================

#include "BeautyTypes.h"
#include <opencv2/objdetect.hpp>
#include <opencv2/dnn.hpp>
#include <string>
#include <vector>

namespace dvbeauty {

class FaceDetector {
public:
    enum class Backend { Haar, Dnn };

    FaceDetector();
    ~FaceDetector();

    // 初始化。haarPath 为空则使用 OpenCV 内置路径。
    bool init(Backend backend = Backend::Haar,
              const std::string &modelConfig = "",
              const std::string &modelWeights = "");

    // 检测人脸框。image 为 BGR 8U。
    std::vector<FaceDetection> detect(const cv::Mat &image);

    // 设置检测灵敏度（阈值，越小越灵敏但误检越多）
    void setConfidenceThreshold(float t) { m_threshold = t; }

    bool isReady() const { return m_ready; }
    Backend backend() const { return m_backend; }

private:
    bool initHaar(const std::string &path);
    bool initDnn(const std::string &config, const std::string &weights);
    std::vector<FaceDetection> detectHaar(const cv::Mat &image);
    std::vector<FaceDetection> detectDnn(const cv::Mat &image);

    Backend m_backend = Backend::Haar;
    bool m_ready = false;
    float m_threshold = 0.6f;
    cv::CascadeClassifier m_haar;
    cv::dnn::Net m_dnn;
};

} // namespace dvbeauty
