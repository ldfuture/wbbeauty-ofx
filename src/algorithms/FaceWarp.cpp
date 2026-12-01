#include "FaceWarp.h"

namespace dvbeauty {

void FaceWarp::apply(cv::Mat &img, const FaceWarpParams &p,
                     const std::vector<cv::Point2f> &lm) {
    if (lm.size() < 68 || img.empty()) return;

    // 用双眼距离作为尺度基准，使形变量随人脸大小自适应
    float eyeDist = cv::norm(lm[RIGHT_EYE_0] - lm[LEFT_EYE_5]);
    if (eyeDist < 1.f) eyeDist = 50.f;

    // ---- 1. 瘦脸：两颊向面部中轴收拢 ----
    if (p.faceSlim > 0.001) {
        cv::Point2f faceCenter(lm[CHIN].x, (lm[NOSE_TIP].y + lm[CHIN].y) * 0.5f);
        // 面部中轴近似为过鼻尖和下巴的竖直线
        cv::Point2f axisDir(lm[CHIN].x - lm[NOSE_TIP].x, lm[CHIN].y - lm[NOSE_TIP].y);
        float amount = static_cast<float>(p.faceSlim) * eyeDist * 0.20f;
        float radius = eyeDist * 1.6f;
        WarpEngine::axialPinch(img, faceCenter, radius, lm[NOSE_TIP], axisDir,
                               amount, 0.6f);
    }

    // ---- 2. 大眼：左右眼区域局部放大 ----
    if (p.eyeBig > 0.001) {
        auto eyeCenter = [&](int a, int b) {
            cv::Point2f c;
            for (int i = a; i <= b; ++i) c += lm[i];
            c.x /= (b - a + 1); c.y /= (b - a + 1);
            return c;
        };
        cv::Point2f re = eyeCenter(RIGHT_EYE_0, RIGHT_EYE_5);
        cv::Point2f le = eyeCenter(LEFT_EYE_0, LEFT_EYE_5);
        float eyeRadius = eyeDist * 0.9f;
        float factor = 1.f + static_cast<float>(p.eyeBig) * 0.35f;
        WarpEngine::localScale(img, re, eyeRadius, factor, 0.5f);
        WarpEngine::localScale(img, le, eyeRadius, factor, 0.5f);
    }

    // ---- 3. 瘦鼻：鼻翼向鼻梁中线收拢 ----
    if (p.noseSlim > 0.001) {
        cv::Point2f noseCenter = lm[NOSE_TIP];
        float amount = static_cast<float>(p.noseSlim) * eyeDist * 0.10f;
        float radius = eyeDist * 0.6f;
        // 竖直中轴
        WarpEngine::axialPinch(img, noseCenter, radius, noseCenter,
                               cv::Point2f(0.f, 1.f), amount, 0.5f);
    }

    // ---- 4. 下巴长短：下巴区域垂直平移 ----
    if (std::fabs(p.chin - 0.5) > 0.001) {
        cv::Point2f chinCenter = lm[CHIN];
        float deltaY = static_cast<float>(p.chin - 0.5) * eyeDist * 0.5f;
        float radius = eyeDist * 0.9f;
        WarpEngine::localTranslate(img, chinCenter, radius,
                                   cv::Point2f(0.f, deltaY), 0.55f);
    }

    // ---- 5. 嘴大小：嘴部局部缩放 ----
    if (std::fabs(p.mouth - 0.5) > 0.001) {
        cv::Point2f mouthCenter;
        for (int i = MOUTH_OUTER_0; i <= MOUTH_OUTER_19; ++i) mouthCenter += lm[i];
        mouthCenter.x /= 12.f; mouthCenter.y /= 12.f;
        float mouthWidth = cv::norm(lm[MOUTH_OUTER_0] - lm[MOUTH_OUTER_6]);
        float factor = 1.f + static_cast<float>(p.mouth - 0.5) * 0.9f;
        WarpEngine::localScale(img, mouthCenter, mouthWidth * 1.4f, factor, 0.55f);
    }

    // ---- 6. 丰盈：苹果肌区域轻微放大填充 ----
    if (p.full > 0.001) {
        cv::Point2f cheekL((lm[NOSE_WING_L].x + lm[FACE_OVAL_2].x) * 0.5f,
                           (lm[NOSE_WING_L].y + lm[NOSE_TIP].y) * 0.5f);
        cv::Point2f cheekR((lm[NOSE_WING_R].x + lm[FACE_OVAL_12].x) * 0.5f,
                           (lm[NOSE_WING_R].y + lm[NOSE_TIP].y) * 0.5f);
        float factor = 1.f + static_cast<float>(p.full) * 0.12f;
        float radius = eyeDist * 1.1f;
        WarpEngine::localScale(img, cheekL, radius, factor, 0.6f);
        WarpEngine::localScale(img, cheekR, radius, factor, 0.6f);
    }
}

} // namespace dvbeauty
