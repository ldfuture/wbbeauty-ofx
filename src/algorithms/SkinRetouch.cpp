#include "SkinRetouch.h"
#include "Logger.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>

namespace dvbeauty {

namespace {
// 把 8U 单通道蒙版转成 0~1 的 32F，空蒙版返回全 1
cv::Mat maskToFloat(const cv::Mat &mask, const cv::Size &size) {
    cv::Mat m;
    if (mask.empty()) {
        m = cv::Mat::ones(size, CV_32FC1);
    } else if (mask.type() == CV_8UC1) {
        mask.convertTo(m, CV_32FC1, 1.0 / 255.0);
    } else {
        mask.convertTo(m, CV_32FC1);
    }
    return m;
}
} // anonymous

// ---------------------------------------------------------------------------
// 频率分离磨皮
// 原理：对图像做高斯模糊得到「低频层」（含肤色、光影、轮廓），
// 原图减去低频得到「高频层」（含毛孔、纹理、瑕疵）。
// 对高频层做衰减（保边）后再叠回，实现「去瑕疵但保留纹理」。
// ---------------------------------------------------------------------------
cv::Mat SkinRetouch::smooth(const cv::Mat &bgr, const SmoothParams &p,
                            const cv::Mat &mask) {
    if (p.strength <= 0.001) return bgr.clone();

    cv::Mat blurred;
    // 模糊半径随强度增大；保边靠高频衰减而非纯模糊
    double sigma = ImageUtils::percent(p.strength, 1.5, 6.0);
    int ksize = cvRound(sigma * 3) | 1;
    ksize = std::max(3, ksize);
    cv::GaussianBlur(bgr, blurred, cv::Size(ksize, ksize), sigma);

    // 高频 = 原图 - 低频
    cv::Mat high;
    cv::subtract(bgr, blurred, high, cv::noArray(), CV_16SC3);

    // 高频衰减系数：detailKeep 越高保留越多细节
    // strength 越大，衰减越狠，但受 detailKeep 约束
    double suppress = 1.0 - p.strength * (1.0 - p.detailKeep * 0.85);
    suppress = ImageUtils::clamp(suppress, 0.15, 1.0);

    cv::Mat highAtten;
    high.convertTo(highAtten, CV_32FC3, suppress);

    // 低频 + 衰减后的高频
    cv::Mat low32, result;
    blurred.convertTo(low32, CV_32FC3);
    cv::add(low32, highAtten, result, cv::noArray(), CV_32FC3);

    cv::Mat result8;
    result.convertTo(result8, CV_8UC3);

    // 与蒙版混合
    cv::Mat m = maskToFloat(mask, bgr.size());
    cv::Mat src32, res32;
    bgr.convertTo(src32, CV_32FC3);
    result8.convertTo(res32, CV_32FC3);
    std::vector<cv::Mat> sc, rc;
    cv::split(src32, sc);
    cv::split(res32, rc);
    std::vector<cv::Mat> oc(3);
    for (int c = 0; c < 3; ++c) {
        cv::Mat inv = cv::Scalar(1.0) - m;
        cv::multiply(sc[c], inv, sc[c]);
        cv::multiply(rc[c], m, rc[c]);
        cv::add(sc[c], rc[c], oc[c]);
    }
    cv::Mat outf;
    cv::merge(oc, outf);
    cv::Mat out;
    outf.convertTo(out, CV_8UC3);
    return out;
}

// ---------------------------------------------------------------------------
// 美白 + 红润 + 匀肤（Lab 空间，a/b 通道处理肤色，L 通道处理亮度）
// ---------------------------------------------------------------------------
cv::Mat SkinRetouch::tuneTone(const cv::Mat &bgr, const ToneParams &p,
                              const cv::Mat &mask) {
    if (p.whiten <= 0.001 && p.ruddy <= 0.001 && p.even <= 0.001) {
        return bgr.clone();
    }
    cv::Mat lab = ImageUtils::bgrToLab(bgr);
    std::vector<cv::Mat> ch;
    cv::split(lab, ch); // 0=L 1=a 2=b

    cv::Mat L, A, B;
    ch[0].convertTo(L, CV_32FC1);
    ch[1].convertTo(A, CV_32FC1);
    ch[2].convertTo(B, CV_32FC1);

    // --- 美白：提升 L，同时轻微降低 b（减黄）---
    if (p.whiten > 0.001) {
        float delta = static_cast<float>(ImageUtils::percent(p.whiten, 0.f, 26.f));
        L = L + delta;
        B = B - static_cast<float>(p.whiten) * 4.f; // 减黄偏向冷白
    }

    // --- 匀肤：用大尺度高斯模糊的 a/b 通道还原，压低局部色斑 ---
    if (p.even > 0.001) {
        cv::Mat aBlur, bBlur;
        cv::GaussianBlur(A, aBlur, cv::Size(0, 0),
                         ImageUtils::percent(p.even, 3.f, 18.f));
        cv::GaussianBlur(B, bBlur, cv::Size(0, 0),
                         ImageUtils::percent(p.even, 3.f, 18.f));
        float w = static_cast<float>(p.even) * 0.8f;
        A = A * (1.f - w) + aBlur * w;
        B = B * (1.f - w) + bBlur * w;
    }

    // --- 红润：a 通道向红偏移（a 越大越红）---
    if (p.ruddy > 0.001) {
        float delta = static_cast<float>(ImageUtils::percent(p.ruddy, 0.f, 12.f));
        A = A + delta;
    }

    cv::Mat L8, A8, B8;
    L.convertTo(L8, CV_8UC1);
    A.convertTo(A8, CV_8UC1);
    B.convertTo(B8, CV_8UC1);
    cv::Mat outLab;
    cv::merge(std::vector<cv::Mat>{L8, A8, B8}, outLab);
    cv::Mat tuned = ImageUtils::labToBgr(outLab);

    // 蒙版混合
    cv::Mat m = maskToFloat(mask, bgr.size());
    cv::Mat src32, res32;
    bgr.convertTo(src32, CV_32FC3);
    tuned.convertTo(res32, CV_32FC3);
    std::vector<cv::Mat> sc, rc, oc(3);
    cv::split(src32, sc);
    cv::split(res32, rc);
    cv::Mat inv = cv::Scalar(1.0) - m;
    for (int c = 0; c < 3; ++c) {
        cv::multiply(sc[c], inv, sc[c]);
        cv::multiply(rc[c], m, rc[c]);
        cv::add(sc[c], rc[c], oc[c]);
    }
    cv::Mat outf;
    cv::merge(oc, outf);
    cv::Mat out;
    outf.convertTo(out, CV_8UC3);
    return out;
}

cv::Mat SkinRetouch::whiten(const cv::Mat &bgr, double strength, const cv::Mat &mask) {
    ToneParams p;
    p.whiten = strength;
    return tuneTone(bgr, p, mask);
}

cv::Mat SkinRetouch::ruddy(const cv::Mat &bgr, double strength, const cv::Mat &mask) {
    ToneParams p;
    p.ruddy = strength;
    return tuneTone(bgr, p, mask);
}

// ---------------------------------------------------------------------------
// 祛法令纹：鼻翼两侧（点31/35 到嘴角 48/59 区域）局部柔化
// ---------------------------------------------------------------------------
cv::Mat SkinRetouch::removeNasolabial(const cv::Mat &bgr, double strength,
                                      const std::vector<cv::Point2f> &landmarks) {
    cv::Mat out = bgr.clone();
    if (strength <= 0.001 || landmarks.size() < 60) return out;

    const cv::Point2f &nl = landmarks[NOSE_WING_L];   // 鼻翼左
    const cv::Point2f &nr = landmarks[NOSE_WING_R];   // 鼻翼右
    const cv::Point2f &ml = landmarks[MOUTH_OUTER_0]; // 嘴角左
    const cv::Point2f &mr = landmarks[MOUTH_OUTER_0 + 6]; // 嘴角右（索引54）
    const cv::Point2f &chin = landmarks[CHIN];

    auto softenRegion = [&](const cv::Point2f &a, const cv::Point2f &b) {
        cv::Point2f center((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
        float radius = cv::norm(a - b) * 0.9f;
        cv::Mat regionMask = cv::Mat::zeros(bgr.size(), CV_8UC1);
        cv::circle(regionMask, center, cvRound(radius), cv::Scalar(255), cv::FILLED);
        cv::GaussianBlur(regionMask, regionMask, cv::Size(0, 0), radius * 0.5f);

        cv::Mat blurred;
        cv::GaussianBlur(out, blurred, cv::Size(0, 0),
                         ImageUtils::percent(strength, 2.f, 10.f));
        cv::Mat m;
        regionMask.convertTo(m, CV_32FC1, 1.0 / 255.0);
        m = m * static_cast<float>(strength);

        cv::Mat s32, b32;
        out.convertTo(s32, CV_32FC3);
        blurred.convertTo(b32, CV_32FC3);
        std::vector<cv::Mat> sc, bc, oc(3);
        cv::split(s32, sc); cv::split(b32, bc);
        cv::Mat inv = cv::Scalar(1.0) - m;
        for (int c = 0; c < 3; ++c) {
            cv::multiply(sc[c], inv, sc[c]);
            cv::multiply(bc[c], m, bc[c]);
            cv::add(sc[c], bc[c], oc[c]);
        }
        cv::Mat f; cv::merge(oc, f); f.convertTo(out, CV_8UC3);
    };

    softenRegion(nl, ml);
    softenRegion(nr, mr);
    (void)chin;
    return out;
}

// ---------------------------------------------------------------------------
// USM 锐化
// ---------------------------------------------------------------------------
cv::Mat SkinRetouch::sharpen(const cv::Mat &bgr, double strength) {
    if (strength <= 0.001) return bgr.clone();
    double sigma = ImageUtils::percent(strength, 0.5, 2.0);
    double amount = ImageUtils::percent(strength, 0.15, 0.9);
    return ImageUtils::unsharpMask(bgr, sigma, amount);
}

} // namespace dvbeauty
