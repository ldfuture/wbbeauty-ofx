#include "BodyWarp.h"

namespace dvbeauty {

void BodyWarp::apply(cv::Mat &img, const BodyWarpParams &p,
                     const TrackedBody &body) {
    if (!body.valid || body.landmarks.size() < 17 || img.empty()) return;
    const auto &k = body.landmarks;
    float bodyH = static_cast<float>(body.bbox.height);
    if (bodyH < 1.f) bodyH = 300.f;

    auto mid = [&](int a, int b) {
        return cv::Point2f((k[a].x + k[b].x) * 0.5f, (k[a].y + k[b].y) * 0.5f);
    };

    // ---- 瘦身：躯干两侧向内收拢 ----
    if (p.slim > 0.001) {
        cv::Point2f torso = mid(BODY_L_SHOULDER, BODY_R_SHOULDER);
        torso.y = (torso.y + mid(BODY_L_HIP, BODY_R_HIP).y) * 0.5f;
        float amount = static_cast<float>(p.slim) * bodyH * 0.06f;
        float radius = bodyH * 0.35f;
        WarpEngine::axialPinch(img, torso, radius, torso, cv::Point2f(0.f, 1.f),
                               amount, 0.6f);
    }

    // ---- 瘦腰：腰部区域收拢 ----
    if (p.waist > 0.001) {
        cv::Point2f waist = mid(BODY_L_HIP, BODY_R_HIP);
        waist.y -= bodyH * 0.06f;
        float amount = static_cast<float>(p.waist) * bodyH * 0.05f;
        float radius = bodyH * 0.18f;
        WarpEngine::axialPinch(img, waist, radius, waist, cv::Point2f(0.f, 1.f),
                               amount, 0.6f);
    }

    // ---- 长腿：胯部以下整体向下拉伸（分段近似）----
    if (p.legs > 0.001) {
        cv::Point2f hip = mid(BODY_L_HIP, BODY_R_HIP);
        float stretch = static_cast<float>(p.legs) * bodyH * 0.12f;
        float radius = bodyH * 0.7f;
        // 以髋部为锚，下方内容向下平移形成拉长感
        WarpEngine::localTranslate(img, cv::Point2f(hip.x, hip.y + bodyH * 0.35f),
                                   radius, cv::Point2f(0.f, stretch), 0.4f);
    }

    // ---- 小头：头部区域缩小 ----
    if (p.smallHead > 0.001) {
        cv::Point2f head = k[BODY_NOSE];
        head.y += bodyH * 0.015f;
        float factor = 1.f - static_cast<float>(p.smallHead) * 0.18f;
        float radius = bodyH * 0.13f;
        WarpEngine::localScale(img, head, radius, factor, 0.55f);
    }

    // ---- 肩宽：肩部两侧外扩/内收 ----
    if (std::fabs(p.shoulder - 0.5) > 0.001) {
        cv::Point2f sh = mid(BODY_L_SHOULDER, BODY_R_SHOULDER);
        float amount = static_cast<float>(p.shoulder - 0.5) * bodyH * 0.10f;
        float radius = bodyH * 0.22f;
        // 用负的 pinch 实现外扩（amount<0 外扩）
        WarpEngine::axialPinch(img, sh, radius, sh, cv::Point2f(0.f, 1.f),
                               -amount, 0.5f);
    }
}

} // namespace dvbeauty
