#include "FaceLandmarker.h"
#include "Logger.h"

#include <opencv2/imgproc.hpp>
#ifdef WB_HAVE_OPENCV_FACE
#include <opencv2/face/facemark.hpp>
#endif

namespace dvbeauty {

FaceLandmarker::FaceLandmarker() = default;
FaceLandmarker::~FaceLandmarker() = default;

bool FaceLandmarker::loadModel(const std::string &path) {
#ifndef WB_HAVE_OPENCV_FACE
    DV_LOG_WARN("当前构建未包含 OpenCV face 模块，固定使用几何平均脸关键点方案");
    (void)path;
    m_useLbf = false;
    return false;
#else
    if (path.empty()) {
        DV_LOG_WARN("未提供 LBF 模型，将使用几何平均脸关键点方案");
        m_useLbf = false;
        return false;
    }
    try {
        m_facemark = cv::face::FacemarkLBF::create();
        m_facemark->loadModel(path);
        m_useLbf = true;
        DV_LOG_INFO("Facemark LBF 模型加载成功: " + path);
        return true;
    } catch (const cv::Exception &e) {
        DV_LOG_WARN(std::string("LBF 模型加载失败，降级为几何方案: ") + e.what());
        m_useLbf = false;
        return false;
    }
#endif
}

void FaceLandmarker::detect(const cv::Mat &image,
                            const std::vector<cv::Rect> &faces,
                            std::vector<std::vector<cv::Point2f>> &out) {
    out.clear();
    if (faces.empty()) return;

#ifdef WB_HAVE_OPENCV_FACE
    if (m_useLbf && m_facemark) {
        std::vector<std::vector<cv::Point2f>> landmarks;
        if (m_facemark->fit(image, faces, landmarks) && !landmarks.empty()) {
            out = landmarks;
            return;
        }
        DV_LOG_WARN("LBF fit 失败，本帧降级为几何方案");
    }
#else
    (void)image;
#endif

    // 几何平均脸降级方案
    out.reserve(faces.size());
    for (const auto &f : faces) {
        out.push_back(estimateByGeometry(f));
    }
}

// iBUG 68 点平均脸模板（归一化坐标 0~1，原点为人脸框左上角）
// 依据标准 68 点标注统计平均形状整理，足以驱动瘦脸/大眼等形变。
// 分组：轮廓0-16(17) 右眉17-21(5) 左眉22-26(5) 鼻梁27-30(4) 鼻翼31-35(5)
//       右眼36-41(6) 左眼42-47(6) 外唇48-59(12) 内唇60-67(8) = 68
static const float kMeanFace68[68][2] = {
    // 脸部轮廓 0-16（下颌线，8 为下巴尖）
    {0.290f,0.545f},{0.312f,0.655f},{0.344f,0.765f},{0.385f,0.865f},{0.433f,0.945f},
    {0.468f,0.975f},{0.489f,0.986f},{0.500f,0.990f},{0.511f,0.986f},{0.532f,0.975f},
    {0.567f,0.945f},{0.615f,0.865f},{0.656f,0.765f},{0.688f,0.655f},{0.710f,0.545f},
    {0.620f,0.540f},{0.380f,0.540f},
    // 右眉 17-21
    {0.310f,0.375f},{0.355f,0.342f},{0.407f,0.333f},{0.458f,0.344f},{0.500f,0.355f},
    // 左眉 22-26
    {0.543f,0.355f},{0.585f,0.344f},{0.636f,0.333f},{0.688f,0.342f},{0.733f,0.375f},
    // 鼻梁 27-30
    {0.500f,0.372f},{0.500f,0.430f},{0.500f,0.488f},{0.500f,0.545f},
    // 鼻翼 31-35
    {0.424f,0.572f},{0.462f,0.558f},{0.500f,0.554f},{0.538f,0.558f},{0.576f,0.572f},
    // 右眼 36-41
    {0.365f,0.450f},{0.388f,0.437f},{0.418f,0.437f},{0.447f,0.450f},{0.418f,0.463f},{0.388f,0.464f},
    // 左眼 42-47
    {0.553f,0.450f},{0.582f,0.437f},{0.612f,0.437f},{0.635f,0.450f},{0.612f,0.464f},{0.582f,0.463f},
    // 外唇 48-59
    {0.405f,0.665f},{0.432f,0.650f},{0.468f,0.646f},{0.500f,0.650f},{0.532f,0.646f},{0.568f,0.650f},
    {0.595f,0.665f},{0.568f,0.699f},{0.532f,0.712f},{0.500f,0.717f},{0.468f,0.712f},{0.432f,0.699f},
    // 内唇 60-67
    {0.432f,0.665f},{0.468f,0.661f},{0.500f,0.665f},{0.532f,0.661f},{0.568f,0.665f},
    {0.532f,0.688f},{0.500f,0.693f},{0.468f,0.688f}
};

std::vector<cv::Point2f> FaceLandmarker::estimateByGeometry(const cv::Rect &face) {
    std::vector<cv::Point2f> pts;
    pts.reserve(68);
    // 模板中部分点索引排版：上面数组为 0-16(17) + 17-21(5) + 22-26(5)
    // + 27-30(4) + 31-35(5) + 36-41(6) + 42-47(6) + 48-59(12) + 60-67(8) = 68
    for (int i = 0; i < 68; ++i) {
        float nx = kMeanFace68[i][0];
        float ny = kMeanFace68[i][1];
        pts.emplace_back(face.x + nx * face.width,
                         face.y + ny * face.height);
    }
    return pts;
}

} // namespace dvbeauty
