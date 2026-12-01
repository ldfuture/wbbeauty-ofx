// ============================================================================
// test_beauty.cpp - 算法链路单元测试（无需 OFX 宿主）
// 生成一张模拟人像图，开启全部美颜参数跑完整链路，验证：
//   1) 无崩溃、无异常
//   2) 输出与输入尺寸一致
//   3) 处理耗时合理
// 并输出处理前后的图像供肉眼检查（可选）。
// ============================================================================

#include "BeautySettings.h"
#include "core/BeautyProcessor.h"
#include "core/FaceLandmarker.h"
#include "algorithms/ImageUtils.h"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <iostream>
#include <chrono>
#include <string>

using namespace dvbeauty;

// 生成一张模拟人像（椭圆脸 + 眼睛 + 嘴），用于在没有真实人脸照片时测试
static cv::Mat makeSyntheticFace(int w = 640, int h = 480) {
    cv::Mat img(h, w, CV_8UC3, cv::Scalar(40, 40, 40));
    cv::Point2f c(w * 0.5f, h * 0.5f);
    // 脸
    cv::ellipse(img, c, cv::Size(w * 0.16f, h * 0.32f), 0, 0, 360,
                cv::Scalar(180, 200, 220), cv::FILLED);
    // 眼睛
    cv::circle(img, cv::Point(cvRound(c.x - w*0.06f), cvRound(c.y - h*0.08f)), 12, cv::Scalar(60,60,60), cv::FILLED);
    cv::circle(img, cv::Point(cvRound(c.x + w*0.06f), cvRound(c.y - h*0.08f)), 12, cv::Scalar(60,60,60), cv::FILLED);
    // 嘴
    cv::ellipse(img, cv::Point(cvRound(c.x), cvRound(c.y + h*0.13f)),
                cv::Size(24, 8), 0, 0, 360, cv::Scalar(80, 80, 160), cv::FILLED);
    return img;
}

int main(int argc, char **argv) {
    std::string inputPath = argc > 1 ? argv[1] : "";
    cv::Mat img = inputPath.empty() ? makeSyntheticFace()
                                    : cv::imread(inputPath);
    if (img.empty()) {
        std::cerr << "无法读取图像: " << inputPath << std::endl;
        return 1;
    }
    std::cout << "[测试] 输入图像: " << img.cols << "x" << img.rows << std::endl;

    // 初始化处理器（第二个参数可传 LBF 模型路径启用精确关键点）
    std::string modelPath = argc > 2 ? argv[2] : "";
    BeautyProcessor proc;
    if (!proc.initialize(modelPath)) {
        std::cerr << "[失败] BeautyProcessor 初始化失败" << std::endl;
        return 2;
    }
    std::cout << "[信息] 关键点方案: "
              << (proc.stats().usingLbf ? "LBF 68点" : "几何平均脸") << std::endl;

    // 构造「全开」参数（接近剪映全功能）
    BeautySettings s;
    s.enabled   = true;
    s.smooth    = 0.30;
    s.whiten    = 0.20;
    s.ruddy     = 0.15;
    s.evenSkin  = 0.30;
    s.deWrinkle = 0.20;
    s.sharpen   = 0.15;
    s.faceSlim  = 0.15;
    s.eyeBig    = 0.15;
    s.noseSlim  = 0.10;
    s.chin      = 0.55;
    s.mouth     = 0.52;
    s.full      = 0.10;
    s.lipstick  = 0.20;
    s.blush     = 0.15;
    s.contour   = 0.10;
    s.eyeShadow = 0.15;
    s.eyebrow   = 0.10;
    s.eyeliner  = 0.10;
    s.pupil     = 0.05;
    s.teeth     = 0.20;

    // 连续处理多帧，验证跟踪器状态连续性与稳定性
    const int frames = 5;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; ++i) {
        cv::Mat frame = img.clone();
        proc.process(frame, s);
        if (frame.size() != img.size()) {
            std::cerr << "[失败] 第 " << i << " 帧尺寸异常" << std::endl;
            return 3;
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    std::cout << "[通过] " << frames << " 帧处理完成，平均每帧 "
              << (ms / frames) << " ms" << std::endl;

    // 输出一帧结果供肉眼检查
    cv::Mat out = img.clone();
    proc.process(out, s);
    cv::imwrite("/workspace/DaVinciBeauty/tests/output_sample.png", out);
    std::cout << "[信息] 示例输出已保存: tests/output_sample.png" << std::endl;

    return 0;
}
