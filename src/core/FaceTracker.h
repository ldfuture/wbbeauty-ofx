#pragma once

// ============================================================================
// FaceTracker.h - 人脸时序跟踪
// 对逐帧检测结果做跨帧匹配，分配稳定 ID 并对关键点做指数平滑，
// 避免瘦脸/大眼等形变在视频中逐帧抖动。
// ============================================================================

#include "BeautyTypes.h"
#include <deque>
#include <vector>
#include <cstdint>

namespace dvbeauty {

class FaceTracker {
public:
    explicit FaceTracker(int maxMiss = 6);

    // 输入本帧检测结果，输出平滑后的跟踪目标
    std::vector<TrackedFace> update(const std::vector<FaceDetection> &dets,
                                    const std::vector<std::vector<cv::Point2f>> &landmarks);

    void reset();

private:
    struct Track {
        int id = -1;
        int missed = 0;
        TrackedFace face;
    };

    float iou(const cv::Rect &a, const cv::Rect &b) const;
    float centerDist(const cv::Rect &a, const cv::Rect &b) const;

    int m_maxMiss;
    int m_nextId = 0;
    std::vector<Track> m_tracks;
    float m_smooth = 0.55f; // 平滑系数：越大越跟手，越小越稳定
};

} // namespace dvbeauty
