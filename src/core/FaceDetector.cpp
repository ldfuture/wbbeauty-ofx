#include "FaceDetector.h"
#include "Logger.h"

#include <opencv2/imgproc.hpp>
#include <opencv2/dnn.hpp>

namespace dvbeauty {

FaceDetector::FaceDetector() = default;
FaceDetector::~FaceDetector() = default;

bool FaceDetector::init(Backend backend, const std::string &modelConfig,
                        const std::string &modelWeights) {
    m_backend = backend;
    if (backend == Backend::Haar) {
        // 级联文件路径必须由调用方（OFX 插件层）传入绝对路径，指向插件目录内的
        // haarcascade_frontalface_default.xml。绝不写死 Linux 路径 —— Windows 上
        // 该路径不存在，会导致检测器初始化失败，进而所有美颜参数都不生效。
        // modelConfig 为空时退化为当前目录下的常见文件名，作为最后兜底。
        return initHaar(modelConfig.empty() ?
            std::string("haarcascade_frontalface_default.xml") : modelConfig);
    }
    return initDnn(modelConfig, modelWeights);
}

bool FaceDetector::initHaar(const std::string &path) {
    if (!m_haar.load(path)) {
        DV_LOG_ERROR("Haar 级联加载失败: " + path);
        m_ready = false;
        return false;
    }
    DV_LOG_INFO("Haar 人脸检测器加载成功: " + path);
    m_ready = true;
    return true;
}

bool FaceDetector::initDnn(const std::string &config, const std::string &weights) {
    if (config.empty() || weights.empty()) {
        DV_LOG_WARN("DNN 模型路径为空，无法初始化");
        m_ready = false;
        return false;
    }
    try {
        m_dnn = cv::dnn::readNetFromCaffe(config, weights);
        m_ready = !m_dnn.empty();
    } catch (const cv::Exception &e) {
        DV_LOG_ERROR(std::string("DNN 模型加载失败: ") + e.what());
        m_ready = false;
        return false;
    }
    DV_LOG_INFO("DNN 人脸检测器加载成功");
    return m_ready;
}

std::vector<FaceDetection> FaceDetector::detect(const cv::Mat &image) {
    if (!m_ready || image.empty()) return {};
    return (m_backend == Backend::Haar) ? detectHaar(image) : detectDnn(image);
}

std::vector<FaceDetection> FaceDetector::detectHaar(const cv::Mat &image) {
    cv::Mat gray;
    cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    cv::equalizeHist(gray, gray);

    std::vector<cv::Rect> rects;
    m_haar.detectMultiScale(gray, rects, 1.1, 3,
                            0 | cv::CASCADE_SCALE_IMAGE,
                            cv::Size(60, 60), cv::Size());

    std::vector<FaceDetection> out;
    out.reserve(rects.size());
    for (const auto &r : rects) {
        FaceDetection d;
        d.bbox = r;
        d.confidence = 1.f; // Haar 不输出置信度
        out.push_back(d);
    }
    return out;
}

std::vector<FaceDetection> FaceDetector::detectDnn(const cv::Mat &image) {
    // res10_300x300_ssd 标准输入
    cv::Mat blob = cv::dnn::blobFromImage(image, 1.0, cv::Size(300, 300),
                                          cv::Scalar(104, 177, 123));
    m_dnn.setInput(blob);
    cv::Mat det = m_dnn.forward();
    if (det.dims != 4) return {};

    std::vector<FaceDetection> out;
    int n = det.size[2];
    for (int i = 0; i < n; ++i) {
        float conf = det.at<float>(cv::Vec4i(0, 0, i, 2));
        if (conf < m_threshold) continue;
        float x1 = det.at<float>(cv::Vec4i(0, 0, i, 3)) * image.cols;
        float y1 = det.at<float>(cv::Vec4i(0, 0, i, 4)) * image.rows;
        float x2 = det.at<float>(cv::Vec4i(0, 0, i, 5)) * image.cols;
        float y2 = det.at<float>(cv::Vec4i(0, 0, i, 6)) * image.rows;
        FaceDetection d;
        d.bbox = cv::Rect(cvRound(x1), cvRound(y1),
                          cvRound(x2 - x1), cvRound(y2 - y1));
        d.confidence = conf;
        out.push_back(d);
    }
    return out;
}

} // namespace dvbeauty
