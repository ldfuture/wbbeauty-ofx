#include "ImageUtils.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>

namespace dvbeauty {

cv::Mat ImageUtils::bgrToLab(const cv::Mat &bgr) {
    cv::Mat lab;
    cv::cvtColor(bgr, lab, cv::COLOR_BGR2Lab);
    return lab;
}

cv::Mat ImageUtils::labToBgr(const cv::Mat &lab) {
    cv::Mat bgr;
    cv::cvtColor(lab, bgr, cv::COLOR_Lab2BGR);
    return bgr;
}

cv::Mat ImageUtils::bgrToYCrCb(const cv::Mat &bgr) {
    cv::Mat ycrcb;
    cv::cvtColor(bgr, ycrcb, cv::COLOR_BGR2YCrCb);
    return ycrcb;
}

void ImageUtils::blendMasked(const cv::Mat &src, const cv::Mat &dst,
                             const cv::Mat &alpha, cv::Mat &out) {
    CV_Assert(src.size() == dst.size());
    CV_Assert(src.size() == alpha.size());
    std::vector<cv::Mat> channels;
    cv::split(src, channels);
    std::vector<cv::Mat> dstChannels;
    cv::split(dst, dstChannels);

    cv::Mat a;
    if (alpha.type() == CV_8UC1) {
        a.convertTo(alpha, CV_32FC1, 1.0 / 255.0);
    } else {
        alpha.convertTo(a, CV_32FC1);
    }
    if (alpha.type() != CV_8UC1) a = alpha;

    for (int c = 0; c < src.channels(); ++c) {
        cv::Mat sf, df;
        channels[c].convertTo(sf, CV_32FC1);
        dstChannels[c].convertTo(df, CV_32FC1);
        cv::Mat blended;
        cv::addWeighted(sf, 1.0, df, 1.0, 0.0, blended); // temp, overwritten below
        // blended = sf*(1-a) + df*a
        cv::Mat one_minus_a = cv::Scalar(1.0) - a;
        cv::multiply(sf, one_minus_a, sf);
        cv::multiply(df, a, df);
        cv::add(sf, df, blended);
        cv::Mat out8;
        blended.convertTo(out8, src.type());
        channels[c] = out8;
    }
    cv::merge(channels, out);
}

void ImageUtils::blendGlobal(const cv::Mat &src, const cv::Mat &dst,
                             double w, cv::Mat &out) {
    CV_Assert(src.size() == dst.size());
    if (w <= 0.0) { src.copyTo(out); return; }
    if (w >= 1.0) { dst.copyTo(out); return; }
    cv::addWeighted(src, 1.0 - w, dst, w, 0.0, out);
}

cv::Mat ImageUtils::makeFaceMask(const cv::Mat &image,
                                 const cv::Rect &faceRect, float feather) {
    cv::Mat mask = cv::Mat::zeros(image.size(), CV_8UC1);
    if (faceRect.width <= 0 || faceRect.height <= 0) return mask;

    cv::Point2f center(faceRect.x + faceRect.width * 0.5f,
                       faceRect.y + faceRect.height * 0.5f);
    // 椭圆略大于人脸框，覆盖下巴与额头
    cv::Size axes(static_cast<int>(faceRect.width * 0.62f),
                  static_cast<int>(faceRect.height * 0.70f));
    cv::ellipse(mask, center, axes, 0, 0, 360, cv::Scalar(255), cv::FILLED);

    int blur = std::max(3, static_cast<int>(std::min(axes.width, axes.height) * feather));
    blur |= 1; // 奇数
    cv::GaussianBlur(mask, mask, cv::Size(blur, blur), 0);
    return mask;
}

cv::Mat ImageUtils::makePolygonMask(const cv::Mat &image,
                                    const std::vector<cv::Point2f> &polygon,
                                    float blurRadius) {
    cv::Mat mask = cv::Mat::zeros(image.size(), CV_8UC1);
    if (polygon.size() < 3) return mask;
    std::vector<cv::Point> pts;
    pts.reserve(polygon.size());
    for (const auto &p : polygon) {
        pts.emplace_back(cvRound(p.x), cvRound(p.y));
    }
    cv::fillConvexPoly(mask, pts, cv::Scalar(255), cv::LINE_AA);
    int k = std::max(3, static_cast<int>(blurRadius * 2) | 1);
    cv::GaussianBlur(mask, mask, cv::Size(k, k), blurRadius);
    return mask;
}

cv::Mat ImageUtils::adjustBrightness(const cv::Mat &src, double delta) {
    cv::Mat lab = bgrToLab(src);
    std::vector<cv::Mat> ch;
    cv::split(lab, ch);
    ch[0].convertTo(ch[0], CV_8UC1, 1.0, delta); // L 通道偏移
    cv::merge(ch, lab);
    return labToBgr(lab);
}

cv::Mat ImageUtils::adjustContrast(const cv::Mat &src, double factor) {
    cv::Mat lab = bgrToLab(src);
    std::vector<cv::Mat> ch;
    cv::split(lab, ch);
    cv::Mat L;
    ch[0].convertTo(L, CV_32FC1);
    L = (L - 128.f) * static_cast<float>(factor) + 128.f;
    cv::Mat L8;
    L.convertTo(L8, CV_8UC1);
    ch[0] = L8;
    cv::merge(ch, lab);
    return labToBgr(lab);
}

cv::Mat ImageUtils::unsharpMask(const cv::Mat &src, double sigma, double amount) {
    if (amount <= 0.0) return src.clone();
    cv::Mat blur;
    cv::GaussianBlur(src, blur, cv::Size(0, 0), sigma);
    cv::Mat sharp;
    cv::addWeighted(src, 1.0 + amount, blur, -amount, 0.0, sharp);
    return sharp;
}

cv::Mat ImageUtils::bilateralSmooth(const cv::Mat &src, int diameter,
                                    double sigmaColor, double sigmaSpace) {
    cv::Mat out;
    cv::bilateralFilter(src, out, diameter, sigmaColor, sigmaSpace);
    return out;
}

double ImageUtils::clamp(double v, double lo, double hi) {
    return std::max(lo, std::min(hi, v));
}

float ImageUtils::clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

double ImageUtils::percent(double strength01, double lo, double hi) {
    return lo + (hi - lo) * clamp(strength01, 0.0, 1.0);
}

} // namespace dvbeauty
