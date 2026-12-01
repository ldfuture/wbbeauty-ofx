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
    if (!s.needsFace() && !s.needsBody() && !s.needsGlobal()) return true;
    return false;
}
} // anonymous

BeautyProcessor::BeautyProcessor() = default;
BeautyProcessor::~BeautyProcessor() = default;

bool BeautyProcessor::initialize(const std::string &lbfModel,
                                 const std::string &resourceDir) {
    if (m_initialized && m_faceDetector.isReady()) return true;

    // 依次尝试多个候选路径定位 Haar 级联文件。Windows 上插件层会传入
    // .ofx 所在目录（Win64），级联文件就放在同目录；同时兼容 bundle 的
    // Contents/Resources 目录以及当前工作目录。全部失败才判定初始化失败。
    std::vector<std::string> candidates;
    const char *fname = "haarcascade_frontalface_default.xml";
    // 插件自带目录优先（Windows 上由 OFX 层传入），最可靠
    if (!resourceDir.empty()) {
        candidates.push_back(resourceDir + "/" + fname);
        candidates.push_back(resourceDir + "/../Resources/" + fname);
        candidates.push_back(resourceDir + "/Resources/" + fname);
    }
#ifdef __linux__
    candidates.push_back("/usr/share/opencv4/haarcascades/" + std::string(fname));
    candidates.push_back("/usr/share/opencv/haarcascades/" + std::string(fname));
#endif
    candidates.push_back(fname);  // 相对当前工作目录（最后兜底）

    bool haarOk = false;
    for (const auto &p : candidates) {
        if (m_faceDetector.init(FaceDetector::Backend::Haar, p)) {
            haarOk = true;
            DV_LOG_INFO("Haar 级联加载成功: " + p);
            break;
        }
    }
    if (!haarOk) {
        DV_LOG_ERROR("人脸检测器初始化失败：找不到 haarcascade_frontalface_default.xml，"
                     "已尝试插件目录/Resources/当前目录");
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
    st.faceCount = m_lastFaceCount;
    st.bodyCount = m_lastBodyCount;
    return st;
}

void BeautyProcessor::process(cv::Mat &bgr, const BeautySettings &s) {
    if (isNeutral(s) || bgr.empty()) return;

    // 全局锐化不依赖人脸检测器，即使检测器未就绪也应生效。
    // 只有需要人脸/人体的处理才要求 m_initialized。
    const bool needFaceOrBody = s.needsFace() || s.needsBody();
    if (needFaceOrBody && !m_initialized) {
        DV_LOG_WARN("检测到美颜参数变化，但人脸检测器未就绪，跳过了人脸相关处理");
        return;
    }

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
    m_lastFaceCount = static_cast<int>(faces.size());

    // 记录本帧人脸框信息（供宿主绘制）。先全部记录，随后标记哪些被选中。
    m_lastFaceBoxes.clear();
    m_lastFaceBoxes.reserve(faces.size());
    for (const auto &f : faces) {
        FaceBoxInfo info;
        info.id = f.id;
        info.bbox = f.bbox;
        info.selected = f.valid && (s.targetFace < 0 || f.id == s.targetFace);
        m_lastFaceBoxes.push_back(info);
    }

    if (s.needsBody()) {
        if (!m_bodyInitAttempted) {
            m_bodyDetector.init();
            m_bodyInitAttempted = true;
        }
        bodies = m_bodyDetector.detect(bgr);
    }
    m_lastBodyCount = static_cast<int>(bodies.size());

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
