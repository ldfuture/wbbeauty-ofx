#pragma once

// ============================================================================
// BeautyProcessor.h - 美颜处理总控
// 串联：人脸/人体检测 -> 关键点跟踪 -> 形变 -> 像素美颜 -> 美妆 -> 美体。
// 插件实例独占一个 Processor，保持跟踪器状态跨帧连续。
// ============================================================================

#include "BeautyTypes.h"
#include "FaceDetector.h"
#include "FaceLandmarker.h"
#include "FaceTracker.h"
#include "BodyDetector.h"
#include "../BeautySettings.h"

namespace dvbeauty {

class BeautyProcessor {
public:
    BeautyProcessor();
    ~BeautyProcessor();

    // 初始化检测器与模型。lbfModel 为空则用几何关键点方案。
    // resourceDir 为插件所在目录，用于定位 haarcascade_frontalface_default.xml。
    bool initialize(const std::string &lbfModel = "",
                    const std::string &resourceDir = "");

    // 处理一帧。bgr 为 BGR 8U 三通道图像，就地修改。
    void process(cv::Mat &bgr, const BeautySettings &s);

    // 重置跟踪状态（时间线跳转时调用）
    void reset();

    // 统计信息（用于调试面板）
    struct Stats {
        int  faceCount = 0;
        int  bodyCount = 0;
        bool usingLbf = false;
    };
    Stats stats() const;

    // 是否检测器已就绪（供宿主诊断日志使用）
    bool isReady() const { return m_initialized && m_faceDetector.isReady(); }

    // 供宿主绘制人脸框：返回上一帧检测到的人脸（含 id / bbox / 是否被选中）。
    struct FaceBoxInfo {
        int     id = -1;
        cv::Rect bbox;
        bool    selected = false;   // 是否应用了美颜（受 targetFace 过滤）
    };
    const std::vector<FaceBoxInfo> &faceBoxes() const { return m_lastFaceBoxes; }

private:
    FaceDetector   m_faceDetector;
    FaceLandmarker m_landmarker;
    FaceTracker    m_faceTracker;
    BodyDetector   m_bodyDetector;
    bool m_initialized = false;
    bool m_bodyInitAttempted = false;
    int  m_lastFaceCount = 0;
    int  m_lastBodyCount = 0;
    std::vector<FaceBoxInfo> m_lastFaceBoxes;
};

} // namespace dvbeauty
