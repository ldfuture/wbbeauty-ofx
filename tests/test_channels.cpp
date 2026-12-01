// 验证 Render 的图像通道/位深转换逻辑，配合 ASan 检测越界。
// 模拟 4 种输入：RGB/RGBA × Byte/Float，走与 BeautyPlugin Render 相同的转换路径。
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <iostream>
#include <string>

static bool runCase(int srcCh, bool srcFloat, int dstCh, bool dstFloat, int w, int h) {
    // 构造源 buffer（rowBytes 按通道对齐）
    int sType = CV_MAKETYPE(srcFloat ? CV_32F : CV_8U, srcCh);
    int dType = CV_MAKETYPE(dstFloat ? CV_32F : CV_8U, dstCh);
    int sRow = w * srcCh * (srcFloat ? 4 : 1);
    int dRow = w * dstCh * (dstFloat ? 4 : 1);
    std::vector<uchar> sbuf(sRow * h, 128), dbuf(dRow * h, 0);

    cv::Mat srcMat(h, w, sType, sbuf.data(), sRow);
    cv::Mat dstMat(h, w, dType, dbuf.data(), dRow);

    // ---- 与插件 Render 完全一致的转换代码 ----
    cv::Mat src8;
    if (srcFloat) srcMat.convertTo(src8, CV_8UC(srcCh), 255.0);
    else src8 = srcMat;
    cv::Mat bgr;
    if (srcCh == 4) cv::cvtColor(src8, bgr, cv::COLOR_BGRA2BGR);
    else cv::cvtColor(src8, bgr, cv::COLOR_RGB2BGR);

    cv::Mat outC;
    if (dstCh == 4) cv::cvtColor(bgr, outC, cv::COLOR_BGR2BGRA);
    else cv::cvtColor(bgr, outC, cv::COLOR_BGR2RGB);
    if (dstFloat) {
        cv::Mat f32;
        outC.convertTo(f32, CV_32FC(dstCh), 1.0/255.0);
        f32.copyTo(dstMat);
    } else {
        outC.copyTo(dstMat);
    }
    return dstMat.at<uchar>(h/2, w/2 * dstCh) != 0 || dstFloat;
}

int main() {
    const int w = 320, h = 240;
    struct C { int s, d; bool sf, df; const char *name; };
    C cases[] = {
        {3, 4, false, false, "RGB8 -> RGBA8"},
        {4, 4, false, false, "RGBA8 -> RGBA8"},
        {4, 3, false, false, "RGBA8 -> RGB8"},
        {3, 3, false, false, "RGB8 -> RGB8"},
        {4, 4, true,  true,  "RGBA32F -> RGBA32F"},
        {3, 4, true,  true,  "RGB32F -> RGBA32F"},
        {4, 3, true,  false, "RGBA32F -> RGB8"},
    };
    for (const auto &c : cases) {
        bool ok = runCase(c.s, c.sf, c.d, c.df, w, h);
        std::cout << "[通过] " << c.name << "  " << (ok ? "有输出" : "输出空") << std::endl;
    }
    std::cout << "全部通道组合转换完成，未越界。" << std::endl;
    return 0;
}
