#include "FaceTracker.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace dvbeauty {

FaceTracker::FaceTracker(int maxMiss) : m_maxMiss(maxMiss) {}

void FaceTracker::reset() {
    m_tracks.clear();
    m_nextId = 0;
}

float FaceTracker::iou(const cv::Rect &a, const cv::Rect &b) const {
    cv::Rect inter = a & b;
    if (inter.width <= 0 || inter.height <= 0) return 0.f;
    float interArea = static_cast<float>(inter.area());
    float unionArea = static_cast<float>(a.area() + b.area()) - interArea;
    return unionArea > 0 ? interArea / unionArea : 0.f;
}

float FaceTracker::centerDist(const cv::Rect &a, const cv::Rect &b) const {
    float ax = a.x + a.width * 0.5f, ay = a.y + a.height * 0.5f;
    float bx = b.x + b.width * 0.5f, by = b.y + b.height * 0.5f;
    return std::hypot(ax - bx, ay - by);
}

std::vector<TrackedFace> FaceTracker::update(
        const std::vector<FaceDetection> &dets,
        const std::vector<std::vector<cv::Point2f>> &landmarks) {

    const size_t n = dets.size();

    // 贪心最近邻匹配：det -> track
    std::vector<int> matchTrack(n, -1);
    std::vector<bool> trackUsed(m_tracks.size(), false);
    std::vector<std::pair<float, std::pair<int,int>>> candidates; // (cost, det, track)

    for (size_t d = 0; d < n; ++d) {
        for (size_t t = 0; t < m_tracks.size(); ++t) {
            float overlap = iou(dets[d].bbox, m_tracks[t].face.bbox);
            float dist = centerDist(dets[d].bbox, m_tracks[t].face.bbox);
            float diag = std::max(1.f, static_cast<float>(std::hypot(
                dets[d].bbox.width, dets[d].bbox.height)));
            float cost = (1.f - overlap) + dist / diag;
            candidates.emplace_back(cost, std::make_pair(static_cast<int>(d), static_cast<int>(t)));
        }
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto &a, const auto &b) { return a.first < b.first; });

    for (const auto &c : candidates) {
        int d = c.second.first, t = c.second.second;
        if (matchTrack[d] != -1 || trackUsed[t]) continue;
        if (c.first > 1.5f) continue; // 代价过大，不视为同一目标
        matchTrack[d] = t;
        trackUsed[t] = true;
    }

    // 更新已匹配的 track
    for (size_t d = 0; d < n; ++d) {
        if (matchTrack[d] == -1) continue;
        Track &tr = m_tracks[matchTrack[d]];
        tr.missed = 0;

        TrackedFace &prev = tr.face;
        cv::Rect newBox = dets[d].bbox;
        // 框平滑
        float s = m_smooth;
        prev.bbox.x = cvRound(prev.bbox.x * s + newBox.x * (1.f - s));
        prev.bbox.y = cvRound(prev.bbox.y * s + newBox.y * (1.f - s));
        prev.bbox.width = cvRound(prev.bbox.width * s + newBox.width * (1.f - s));
        prev.bbox.height = cvRound(prev.bbox.height * s + newBox.height * (1.f - s));
        prev.confidence = dets[d].confidence;

        // 关键点平滑
        if (d < landmarks.size() && !landmarks[d].empty()) {
            const auto &lm = landmarks[d];
            if (prev.landmarks.size() != lm.size()) {
                prev.landmarks = lm;
            } else {
                for (size_t i = 0; i < lm.size(); ++i) {
                    prev.landmarks[i].x = prev.landmarks[i].x * s + lm[i].x * (1.f - s);
                    prev.landmarks[i].y = prev.landmarks[i].y * s + lm[i].y * (1.f - s);
                }
            }
            prev.valid = true;
        }
    }

    // 未匹配的检测 -> 新建 track
    for (size_t d = 0; d < n; ++d) {
        if (matchTrack[d] != -1) continue;
        Track tr;
        tr.id = m_nextId++;
        tr.missed = 0;
        tr.face.bbox = dets[d].bbox;
        tr.face.confidence = dets[d].confidence;
        tr.face.valid = false;
        if (d < landmarks.size()) tr.face.landmarks = landmarks[d];
        tr.face.valid = !tr.face.landmarks.empty();
        m_tracks.push_back(tr);
        // 新建的 track 本帧视为已匹配，同步扩容 trackUsed 防止后续越界
        trackUsed.push_back(true);
    }

    // 未匹配的 track -> 递增丢失计数
    for (size_t t = 0; t < m_tracks.size(); ++t) {
        if (!trackUsed[t]) m_tracks[t].missed++;
    }

    // 移除丢失过多的 track
    m_tracks.erase(
        std::remove_if(m_tracks.begin(), m_tracks.end(),
                       [this](const Track &tr) { return tr.missed > m_maxMiss; }),
        m_tracks.end());

    // 输出
    std::vector<TrackedFace> out;
    out.reserve(m_tracks.size());
    for (const auto &tr : m_tracks) {
        if (tr.missed <= 2) out.push_back(tr.face); // 短暂丢失仍输出，保持连贯
    }
    return out;
}

} // namespace dvbeauty
