#pragma once

// ============================================================================
// BodyWarp.h - 人体形变（美体）
// 基于 17 点人体关键点实现：瘦身、瘦腰、长腿、小头、直角肩/宽肩。
// 所有强度 0~1。
// ============================================================================

#include "BeautyTypes.h"
#include "WarpEngine.h"
#include <opencv2/core.hpp>

namespace dvbeauty {

struct BodyWarpParams {
    double slim   = 0.0;  // 瘦身
    double waist  = 0.0;  // 瘦腰
    double legs   = 0.0;  // 长腿
    double smallHead = 0.0; // 小头
    double shoulder  = 0.5; // 肩宽 0~1（0.5 不变）
};

class BodyWarp {
public:
    static void apply(cv::Mat &img, const BodyWarpParams &p,
                      const TrackedBody &body);
};

} // namespace dvbeauty
