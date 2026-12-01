#pragma once

// ============================================================================
// FaceWarp.h - 人脸五官形变
// 基于 68 点关键点实现：瘦脸、大眼、瘦鼻、下巴调整、嘴大小、丰盈。
// 所有强度参数 0~1，0 表示该功能关闭。
// ============================================================================

#include "BeautyTypes.h"
#include "WarpEngine.h"
#include <opencv2/core.hpp>

namespace dvbeauty {

struct FaceWarpParams {
    double faceSlim = 0.0;   // 瘦脸 0~1
    double eyeBig   = 0.0;   // 大眼 0~1
    double noseSlim = 0.0;   // 瘦鼻 0~1
    double chin     = 0.5;   // 下巴长短 0~1（0.5 为不变，<0.5 变短，>0.5 变长）
    double mouth    = 0.5;   // 嘴大小 0~1（0.5 为不变）
    double full     = 0.0;   // 丰盈（苹果肌填充）0~1
};

class FaceWarp {
public:
    // 对单张人脸应用形变。landmarks 为 68 点关键点。
    static void apply(cv::Mat &img, const FaceWarpParams &p,
                      const std::vector<cv::Point2f> &landmarks);
};

} // namespace dvbeauty
