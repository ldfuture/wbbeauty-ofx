#pragma once

// ============================================================================
// ImageUtils.h - 图像处理底层工具
// 提供色彩空间转换、图像混合、蒙版生成等通用函数，供各美颜算法复用。
// ============================================================================

#include <opencv2/core.hpp>

namespace dvbeauty {

class ImageUtils {
public:
    // ---- 色彩空间 ----
    // BGR -> Lab（返回 8U 三通道，L:[0,255] a/b:[0,255] 偏移128）
    static cv::Mat bgrToLab(const cv::Mat &bgr);
    static cv::Mat labToBgr(const cv::Mat &lab);

    // BGR -> YCrCb（肤色检测常用）
    static cv::Mat bgrToYCrCb(const cv::Mat &bgr);

    // ---- 图像混合 ----
    // out = src*(1-alpha) + dst*alpha，alpha 为 0~1 单通道浮点蒙版（尺寸同 src）
    static void blendMasked(const cv::Mat &src, const cv::Mat &dst,
                            const cv::Mat &alpha, cv::Mat &out);

    // out = src*(1-w) + dst*w，w 为全局权重 0~1
    static void blendGlobal(const cv::Mat &src, const cv::Mat &dst,
                            double w, cv::Mat &out);

    // ---- 蒙版工具 ----
    // 由人脸框 + 关键点生成椭圆面部蒙版（羽化边缘），用于把美颜限制在脸部
    static cv::Mat makeFaceMask(const cv::Mat &image,
                                const cv::Rect &faceRect,
                                float feather = 0.25f);

    // 由多边形关键点生成柔化蒙版（用于唇部、眼部等局部区域）
    static cv::Mat makePolygonMask(const cv::Mat &image,
                                   const std::vector<cv::Point2f> &polygon,
                                   float blurRadius = 5.f);

    // ---- 亮度/对比度 ----
    static cv::Mat adjustBrightness(const cv::Mat &src, double delta);   // delta: -255~255
    static cv::Mat adjustContrast(const cv::Mat &src, double factor);    // factor: 0~3

    // ---- USM 锐化 ----
    static cv::Mat unsharpMask(const cv::Mat &src, double sigma, double amount);

    // ---- 双边滤波 ----
    static cv::Mat bilateralSmooth(const cv::Mat &src, int diameter,
                                   double sigmaColor, double sigmaSpace);

    // ---- 工具 ----
    static double clamp(double v, double lo, double hi);
    static float  clampf(float v, float lo, float hi);
    static double percent(double strength01, double lo, double hi); // 强度映射到区间
};

} // namespace dvbeauty
