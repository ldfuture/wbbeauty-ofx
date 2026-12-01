#include "BeautyProcessor.h"
#include "Logger.h"

#include "algorithms/SkinRetouch.h"
#include "algorithms/FaceWarp.h"
#include "algorithms/Makeup.h"
#include "algorithms/BodyWarp.h"
#include "algorithms/ImageUtils.h"

#include <opencv2/imgproc.hpp>

namespace dvbeauty {

namespace {
// 判断某个参数是否为「中性」（无需处理）
bool isNeutral(const BeautySettings &s) {
    if (!s.enabled) return true;
    if (!s.needsFace() && !s.needsBody()) return true;
    return false;
}
} // anonymous

BeautyProcessor::BeautyProcessor() = default;
BeautyProcessor::~BeautyProcessor() = default;

bool BeautyProcessor::initialize(const std::string &lbfModel) {
    if (m_initialized) return true;

    if (!m_faceDetector.init(FaceDetector::Backend::Haar)) {
        DV_LOG_ERROR("人脸检测器初始化失败");
        return false;
    }
    m_landmarker.loadModel(lbfModel);
    m_initialized = true;
    DV_LOG_INFO("BeautyProcessor 初始化完成");
    return true;
}

void BeautyProcessor::reset() {
    m_faceTracker.reset();
}

BeautyProcessor::Stats BeautyProcessor::stats() const {
    Stats st;
    st.usingLbf = m_landmarker.usingLbf();
    return st;
}

void BeautyProcessor::process(cv::Mat &bgr, const BeautySettings &s) {
    if (!m_initialized || isNeutral(s) || bgr.empty()) return;

    std::vector<TrackedFace> faces;
    std::vector<TrackedBody> bodies;

    // ---- 1. 检测 ----
    if (s.needsFace()) {
        auto dets = m_faceDetector.detect(bgr);
        std::vector<cv::Rect> rects;
        rects.reserve(dets.size());
        for (const auto &d : dets) rects.push_back(d.bbox);

        std::vector<std::vector<cv::Point2f>> lms;
        m_landmarker.detect(bgr, rects, lms);
        faces = m_faceTracker.update(dets, lms);
    }

    if (s.needsBody()) {
        if (!m_bodyInitAttempted) {
            m_bodyDetector.init();
            m_bodyInitAttempted = true;
        }
        bodies = m_bodyDetector.detect(bgr);
    }

    // ---- 2. 逐人脸处理 ----
    for (const auto &face : faces) {
        if (!face.valid) continue;
        if (s.targetFace >= 0 && face.id != s.targetFace) continue;

        const auto &lm = face.landmarks;
        cv::Mat faceMask = ImageUtils::makeFaceMask(bgr, face.bbox, 0.25f);

        // (a) 几何形变（先形变，再像素美颜，避免形变把磨皮结果拉伸）
        FaceWarpParams wp;
        wp.faceSlim = s.faceSlim; wp.eyeBig = s.eyeBig; wp.noseSlim = s.noseSlim;
        wp.chin = s.chin; wp.mouth = s.mouth; wp.full = s.full;
        FaceWarp::apply(bgr, wp, lm);

        // (b) 核心美颜（磨皮 + 匀肤/美白/红润）
        if (s.smooth > 0.001) {
            SmoothParams sp;
            sp.strength = s.smooth;
            sp.detailKeep = 0.65;
            bgr = SkinRetouch::smooth(bgr, sp, faceMask);
        }
        if (s.whiten > 0.001 || s.ruddy > 0.001 || s.evenSkin > 0.001) {
            ToneParams tp;
            tp.whiten = s.whiten; tp.ruddy = s.ruddy; tp.even = s.evenSkin;
            bgr = SkinRetouch::tuneTone(bgr, tp, faceMask);
        }

        // (c) 祛法令纹
        if (s.deWrinkle > 0.001) {
            bgr = SkinRetouch::removeNasolabial(bgr, s.deWrinkle, lm);
        }

        // (d) 美妆
        MakeupParams mp;
        mp.lipstick = s.lipstick; mp.blush = s.blush; mp.contour = s.contour;
        mp.eyeShadow = s.eyeShadow; mp.eyebrow = s.eyebrow; mp.eyeliner = s.eyeliner;
        mp.pupil = s.pupil; mp.teeth = s.teeth;
        Makeup::apply(bgr, mp, lm);
    }

    // ---- 3. 美体（逐人体）----
    if (!bodies.empty()) {
        BodyWarpParams bp;
        bp.slim = s.bodySlim; bp.waist = s.waist; bp.legs = s.longLegs;
        bp.smallHead = s.smallHead; bp.shoulder = s.shoulder;
        for (const auto &body : bodies) {
            BodyWarp::apply(bgr, bp, body);
        }
    }

    // ---- 4. 全局锐化（最后一步，避免锐化被后续模糊抵消）----
    if (s.sharpen > 0.001) {
        bgr = SkinRetouch::sharpen(bgr, s.sharpen);
    }
}

} // namespace dvbeauty
