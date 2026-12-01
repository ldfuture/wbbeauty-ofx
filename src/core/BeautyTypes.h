#pragma once

// ============================================================================
// BeautyTypes.h - 达芬奇美颜插件公共类型定义
// 定义人脸/人体关键点索引、检测结果、跟踪目标等基础数据结构。
// 关键点顺序遵循 iBUG 68 点标准（与 dlib shape_predictor_68 一致）。
// ============================================================================

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <vector>
#include <cstdint>

namespace dvbeauty {

// ---------------------------------------------------------------------------
// 68 点人脸关键点索引
// ---------------------------------------------------------------------------
enum FaceLandmarkIndex {
    // 脸部轮廓 0-16（下巴在下颌线中点）
    FACE_OVAL_0 = 0,
    FACE_OVAL_2 = 2,
    CHIN = 8,
    FACE_OVAL_12 = 12,
    FACE_OVAL_16 = 16,

    // 右眉 17-21 / 左眉 22-26
    RIGHT_BROW_0 = 17, RIGHT_BROW_2 = 19, RIGHT_BROW_4 = 21,
    LEFT_BROW_0 = 22,  LEFT_BROW_2 = 24,  LEFT_BROW_4 = 26,

    // 鼻梁 27-30 / 鼻翼 31-35
    NOSE_BRIDGE_TOP = 27,
    NOSE_TIP = 30,
    NOSE_WING_L = 31, NOSE_WING_R = 35,

    // 右眼 36-41 / 左眼 42-47
    RIGHT_EYE_0 = 36, RIGHT_EYE_5 = 41,
    LEFT_EYE_0 = 42,  LEFT_EYE_5 = 47,

    // 外唇 48-59 / 内唇 60-67
    MOUTH_OUTER_0 = 48, MOUTH_OUTER_6 = 54, MOUTH_OUTER_19 = 59,
    MOUTH_INNER_0 = 60, MOUTH_INNER_11 = 67,

    FACE_LANDMARK_COUNT = 68
};

// 人体关键点（简化 COCO 17 点）
enum BodyLandmarkIndex {
    BODY_NOSE = 0,
    BODY_L_EYE = 1, BODY_R_EYE = 2,
    BODY_L_EAR = 3, BODY_R_EAR = 4,
    BODY_L_SHOULDER = 5, BODY_R_SHOULDER = 6,
    BODY_L_ELBOW = 7, BODY_R_ELBOW = 8,
    BODY_L_WRIST = 9, BODY_R_WRIST = 10,
    BODY_L_HIP = 11, BODY_R_HIP = 12,
    BODY_L_KNEE = 13, BODY_R_KNEE = 14,
    BODY_L_ANKLE = 15, BODY_R_ANKLE = 16,
    BODY_LANDMARK_COUNT = 17
};

// 单张人脸检测结果
struct FaceDetection {
    cv::Rect  bbox;        // 人脸框
    float     confidence;  // 检测置信度
    FaceDetection() : confidence(0.f) {}
};

// 被跟踪的人脸（带关键点与身份）
struct TrackedFace {
    int                        id = -1;         // 稳定 ID（多人场景）
    cv::Rect                   bbox;            // 人脸框
    std::vector<cv::Point2f>   landmarks;       // 68 点关键点
    float                      confidence = 0.f;
    bool                       valid = false;   // 关键点是否有效

    // 方便访问
    const cv::Point2f &p(int i) const { return landmarks[static_cast<size_t>(i)]; }
};

// 被跟踪的人体（美体用）
struct TrackedBody {
    int                        id = -1;
    cv::Rect                   bbox;            // 人体框
    std::vector<cv::Point2f>   landmarks;       // 17 点关键点
    float                      confidence = 0.f;
    bool                       valid = false;
    const cv::Point2f &p(int i) const { return landmarks[static_cast<size_t>(i)]; }
};

// 图像像素格式（与 OFX 交互时使用）
enum class PixelFormat {
    BGRA_8U,   // 8 位 BGRA（OpenCV 原生）
    RGBA_8U,   // 8 位 RGBA
    BGRA_32F,  // 32 位浮点 BGRA
    RGBA_32F   // 32 位浮点 RGBA
};

} // namespace dvbeauty
