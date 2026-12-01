#pragma once

// ============================================================================
// FaceLandmarker.h - 人脸关键点定位
// 优先使用 Facemark LBF（需 lbfmodel.yaml）输出精确 68 点；
// 若无模型则基于人脸框用几何平均脸模板生成 68 点，保证功能可用。
// ============================================================================

#include "BeautyTypes.h"
// OpenCV face 模块（Facemark LBF）为可选依赖：
// 定义了 WB_HAVE_OPENCV_FACE 时启用精确 68 点；否则用几何平均脸方案。
#ifdef WB_HAVE_OPENCV_FACE
#include <opencv2/face.hpp>
#endif
#include <memory>
#include <string>
#include <vector>

namespace dvbeauty {

class FaceLandmarker {
public:
    FaceLandmarker();
    ~FaceLandmarker();

    // 加载 LBF 模型，成功返回 true。失败时自动使用几何模板方案。
    bool loadModel(const std::string &lbfModelPath);

    // 对图像中的人脸框定位关键点。
    // faces: 输入人脸框；landmarksPerFace: 输出，每张脸 68 点。
    void detect(const cv::Mat &image,
                const std::vector<cv::Rect> &faces,
                std::vector<std::vector<cv::Point2f>> &landmarksPerFace);

    bool usingLbf() const { return m_useLbf; }

    // 由人脸框生成几何平均脸 68 点（降级方案，也供外部使用）
    static std::vector<cv::Point2f> estimateByGeometry(const cv::Rect &face);

private:
    bool m_useLbf = false;
#ifdef WB_HAVE_OPENCV_FACE
    cv::Ptr<cv::face::Facemark> m_facemark;
#endif
};

} // namespace dvbeauty
