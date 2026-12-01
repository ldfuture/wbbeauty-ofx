#include "Makeup.h"
#include "ImageUtils.h"

#include <opencv2/imgproc.hpp>

namespace dvbeauty {

void Makeup::tintRegion(cv::Mat &img, const cv::Mat &mask,
                        const cv::Scalar &color, double strength,
                        bool preserveTexture) {
    if (strength <= 0.001 || mask.empty()) return;

    cv::Mat m;
    mask.convertTo(m, CV_32FC1, 1.0 / 255.0);
    m = m * static_cast<float>(strength);

    if (preserveTexture) {
        // Lab 空间：只改 a/b 通道（色度），保留 L（纹理/明暗）
        cv::Mat lab = ImageUtils::bgrToLab(img);
        std::vector<cv::Mat> ch;
        cv::split(lab, ch);
        cv::Mat colorLab = ImageUtils::bgrToLab(cv::Mat(1, 1, CV_8UC3, color));
        std::vector<cv::Mat> cch;
        cv::split(colorLab, cch);

        cv::Mat A, B;
        ch[1].convertTo(A, CV_32FC1);
        ch[2].convertTo(B, CV_32FC1);
        float targetA = static_cast<float>(cch[1].at<uchar>(0, 0));
        float targetB = static_cast<float>(cch[2].at<uchar>(0, 0));

        cv::Mat inv = cv::Scalar(1.0) - m;
        cv::Mat targetAMat(A.size(), A.type(), targetA);
        cv::Mat targetBMat(B.size(), B.type(), targetB);
        A = A.mul(inv) + targetAMat.mul(m);
        B = B.mul(inv) + targetBMat.mul(m);

        cv::Mat A8, B8;
        A.convertTo(A8, CV_8UC1);
        B.convertTo(B8, CV_8UC1);
        cv::merge(std::vector<cv::Mat>{ch[0], A8, B8}, lab);
        img = ImageUtils::labToBgr(lab);
    } else {
        cv::Mat dst(img.size(), CV_8UC3, color);
        ImageUtils::blendMasked(img, dst, m, img);
    }
}

void Makeup::apply(cv::Mat &img, const MakeupParams &p,
                   const std::vector<cv::Point2f> &lm) {
    if (lm.size() < 68 || img.empty()) return;
    float eyeDist = cv::norm(lm[RIGHT_EYE_0] - lm[LEFT_EYE_5]);
    if (eyeDist < 1.f) eyeDist = 50.f;

    // ---- 口红：外唇区域 ----
    if (p.lipstick > 0.001) {
        std::vector<cv::Point2f> lips;
        for (int i = MOUTH_OUTER_0; i <= MOUTH_OUTER_19; ++i) lips.push_back(lm[i]);
        cv::Mat mask = ImageUtils::makePolygonMask(img, lips, eyeDist * 0.04f);
        tintRegion(img, mask, p.lipColor, p.lipstick, true);
    }

    // ---- 腮红：两侧颧骨（苹果肌）----
    if (p.blush > 0.001) {
        cv::Point2f cheekL((lm[NOSE_WING_L].x + lm[FACE_OVAL_2].x) * 0.5f,
                           (lm[NOSE_TIP].y + lm[CHIN].y) * 0.5f);
        cv::Point2f cheekR((lm[NOSE_WING_R].x + lm[FACE_OVAL_12].x) * 0.5f,
                           (lm[NOSE_TIP].y + lm[CHIN].y) * 0.5f);
        float r = eyeDist * 0.6f;
        for (const auto &c : std::vector<cv::Point2f>{cheekL, cheekR}) {
            cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
            cv::circle(mask, c, cvRound(r), cv::Scalar(255), cv::FILLED);
            cv::GaussianBlur(mask, mask, cv::Size(0, 0), r * 0.5f);
            tintRegion(img, mask, p.blushColor, p.blush * 0.6, true);
        }
    }

    // ---- 修容：下颌边缘阴影 + T区/苹果肌高光 ----
    if (p.contour > 0.001) {
        // 阴影：沿下颌线外侧
        cv::Mat shadowMask = cv::Mat::zeros(img.size(), CV_8UC1);
        std::vector<cv::Point> jaw;
        for (int i = 0; i <= 16; ++i) jaw.emplace_back(cvRound(lm[i].x), cvRound(lm[i].y));
        cv::polylines(shadowMask, jaw, false, cv::Scalar(180), cvRound(eyeDist * 0.35));
        cv::GaussianBlur(shadowMask, shadowMask, cv::Size(0, 0), eyeDist * 0.15f);
        tintRegion(img, shadowMask, cv::Scalar(60, 50, 45), p.contour * 0.5, true);

        // 高光：鼻梁 + 额头
        cv::Mat hiMask = cv::Mat::zeros(img.size(), CV_8UC1);
        cv::line(hiMask, lm[NOSE_BRIDGE_TOP], lm[NOSE_TIP], cv::Scalar(200), cvRound(eyeDist * 0.2));
        cv::GaussianBlur(hiMask, hiMask, cv::Size(0, 0), eyeDist * 0.12f);
        cv::Mat lab = ImageUtils::bgrToLab(img);
        std::vector<cv::Mat> ch;
        cv::split(lab, ch);
        cv::Mat L;
        ch[0].convertTo(L, CV_32FC1);
        cv::Mat hf; hiMask.convertTo(hf, CV_32FC1, 1.0/255.0);
        hf = hf * static_cast<float>(p.contour) * 10.f;
        L = L + hf;
        cv::Mat L8; L.convertTo(L8, CV_8UC1); ch[0] = L8;
        cv::merge(ch, lab); img = ImageUtils::labToBgr(lab);
    }

    // ---- 眼影：上眼睑区域 ----
    if (p.eyeShadow > 0.001) {
        auto lidMask = [&](int a, int b, int brow) {
            std::vector<cv::Point2f> pts;
            for (int i = a; i <= b; ++i) pts.push_back(lm[i]);
            pts.push_back(lm[brow]);
            return ImageUtils::makePolygonMask(img, pts, eyeDist * 0.06f);
        };
        cv::Mat m1 = lidMask(RIGHT_EYE_0, RIGHT_EYE_5, RIGHT_BROW_2);
        cv::Mat m2 = lidMask(LEFT_EYE_0, LEFT_EYE_5, LEFT_BROW_2);
        tintRegion(img, m1, p.shadowColor, p.eyeShadow * 0.5, true);
        tintRegion(img, m2, p.shadowColor, p.eyeShadow * 0.5, true);
    }

    // ---- 眉毛：眉形区域加深 ----
    if (p.eyebrow > 0.001) {
        auto browMask = [&](int a, int b) {
            cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
            std::vector<cv::Point> pts;
            for (int i = a; i <= b; ++i) pts.emplace_back(cvRound(lm[i].x), cvRound(lm[i].y));
            cv::polylines(mask, pts, false, cv::Scalar(255), cvRound(eyeDist * 0.18));
            cv::GaussianBlur(mask, mask, cv::Size(0, 0), eyeDist * 0.06f);
            return mask;
        };
        cv::Mat m1 = browMask(RIGHT_BROW_0, RIGHT_BROW_4);
        cv::Mat m2 = browMask(LEFT_BROW_0, LEFT_BROW_4);
        cv::Mat dark = cv::Mat::zeros(img.size(), CV_8UC3);
        tintRegion(img, m1, cv::Scalar(30, 25, 25), p.eyebrow * 0.5, true);
        tintRegion(img, m2, cv::Scalar(30, 25, 25), p.eyebrow * 0.5, true);
        (void)dark;
    }

    // ---- 眼线：沿上下眼睑画线 ----
    if (p.eyeliner > 0.001) {
        cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
        std::vector<cv::Point> rEye, lEye;
        for (int i = RIGHT_EYE_0; i <= RIGHT_EYE_5; ++i) rEye.emplace_back(cvRound(lm[i].x), cvRound(lm[i].y));
        for (int i = LEFT_EYE_0; i <= LEFT_EYE_5; ++i) lEye.emplace_back(cvRound(lm[i].x), cvRound(lm[i].y));
        rEye.push_back(rEye[0]); lEye.push_back(lEye[0]);
        cv::polylines(mask, rEye, false, cv::Scalar(255), cvRound(eyeDist * 0.08));
        cv::polylines(mask, lEye, false, cv::Scalar(255), cvRound(eyeDist * 0.08));
        cv::GaussianBlur(mask, mask, cv::Size(0, 0), eyeDist * 0.02f);
        tintRegion(img, mask, cv::Scalar(20, 20, 20), p.eyeliner * 0.8, false);
    }

    // ---- 美瞳：虹膜区域着色 ----
    if (p.pupil > 0.001) {
        auto irisCenter = [&](int a, int b) {
            cv::Point2f c;
            for (int i = a; i <= b; ++i) c += lm[i];
            c.x /= (b - a + 1); c.y /= (b - a + 1);
            return c;
        };
        float r = eyeDist * 0.13f;
        for (cv::Point2f c : {irisCenter(RIGHT_EYE_0, RIGHT_EYE_5),
                              irisCenter(LEFT_EYE_0, LEFT_EYE_5)}) {
            cv::Mat mask = cv::Mat::zeros(img.size(), CV_8UC1);
            cv::circle(mask, c, cvRound(r), cv::Scalar(255), cv::FILLED);
            cv::GaussianBlur(mask, mask, cv::Size(0, 0), r * 0.3f);
            tintRegion(img, mask, cv::Scalar(90, 70, 55), p.pupil * 0.5, true);
        }
    }

    // ---- 白牙：内唇区域提亮 ----
    if (p.teeth > 0.001) {
        std::vector<cv::Point2f> inner;
        for (int i = MOUTH_INNER_0; i <= MOUTH_INNER_11; ++i) inner.push_back(lm[i]);
        cv::Mat mask = ImageUtils::makePolygonMask(img, inner, eyeDist * 0.03f);
        cv::Mat lab = ImageUtils::bgrToLab(img);
        std::vector<cv::Mat> ch;
        cv::split(lab, ch);
        cv::Mat L; ch[0].convertTo(L, CV_32FC1);
        cv::Mat mf; mask.convertTo(mf, CV_32FC1, 1.0/255.0);
        mf = mf * static_cast<float>(p.teeth);
        L = L + mf * 30.f;
        cv::Mat L8; L.convertTo(L8, CV_8UC1); ch[0] = L8;
        cv::merge(ch, lab); img = ImageUtils::labToBgr(lab);
    }
}

} // namespace dvbeauty
