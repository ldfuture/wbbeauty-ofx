// ============================================================================
// BeautyPlugin.cpp - 达芬奇美颜插件 OFX 主入口（OpenFX 1.4 / ASWF 官方 API）
// 实现完整生命周期：Load / Describe / DescribeInContext / CreateInstance /
// Render / Destroy。参数面板与「剪映专业版 美颜美体」对齐，分组展示。
// API 用法参照 AcademySoftwareFoundation/openfx Examples/Basic/basic.cpp。
// ============================================================================

#include "ofx/ofxCore.h"
#include "ofx/ofxImageEffect.h"
#include "ofx/ofxParam.h"
#include "ofx/ofxProperty.h"

#include "BeautySettings.h"
#include "core/BeautyProcessor.h"
#include "core/Logger.h"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <cstring>
#include <cstdio>
#include <string>
#include <ctime>
#include <memory>
#include <new>

#if defined(_WIN32)
#include <windows.h>
// MSVC 链接器内置符号：指向本 .ofx 模块基址。用它拿模块路径 100% 可靠，
// 不依赖 GetModuleHandleEx(函数地址) 反查（后者在达芬奇进程里曾静默失败）。
extern "C" IMAGE_DOS_HEADER __ImageBase;
// 前置声明：依赖 DLL 加载器与报告（定义在文件末尾），供 Load/Render 阶段使用。
extern std::string g_bootReport;
void ensureDllsLoaded();
#endif

// ---------------------------------------------------------------------------
// Host suites
// ---------------------------------------------------------------------------
static OfxHost               *gHost         = nullptr;
static OfxImageEffectSuiteV1 *gEffectSuite  = nullptr;
static OfxPropertySuiteV1    *gPropSuite    = nullptr;
static OfxParameterSuiteV1   *gParamSuite   = nullptr;
static OfxMessageSuiteV1     *gMessageSuite = nullptr;

extern "C" int OfxGetNumberOfPlugins(void);  // 前置声明（用于反查模块句柄；导出属性在定义处）

// 返回本插件 .ofx 所在目录（UTF-8）。用于定位随插件分发的 Haar 级联文件
// 以及写诊断日志。Windows 上用导出函数地址反查模块句柄，最可靠。
static std::string moduleDir() {
#if defined(_WIN32)
    // __ImageBase 是本模块 PE 基址，(HMODULE)&__ImageBase 即模块句柄，
    // 比 GetModuleHandleEx(函数地址) 反查可靠得多。
    char path[MAX_PATH] = {0};
    DWORD n = GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        for (int i = (int)n - 1; i >= 0; --i) {
            if (path[i] == '\\' || path[i] == '/') { path[i] = '\0'; break; }
        }
        return std::string(path);
    }
#endif
    return std::string();
}

// 诊断日志：Windows 版达芬奇没有控制台，stderr 不可见，因此同时写文件。
// 文件放在 .ofx 同目录（该目录通常可写；不可写时静默降级为仅 stderr）。
static std::string g_logPath;
static bool g_logPathTried = false;

static void ensureLogPath() {
    if (g_logPathTried) return;
    g_logPathTried = true;
#if defined(_WIN32)
    std::string dir = moduleDir();
    if (!dir.empty()) g_logPath = dir + "\\wbbeauty.log";
#endif
}

// 时间戳（本地时间 HH:MM:SS），用于区分本次运行与历史残留日志。
static const char* logStamp() {
    static char buf[16];
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
    return buf;
}

// 每次 Load 时清空旧日志，确保用户看到的是本次运行的真实打点。
static void diagLogReset() {
    ensureLogPath();
    std::fprintf(stderr, "[WBBeauty] ===== 新会话 %s =====\n", logStamp());
#if defined(_WIN32)
    if (!g_logPath.empty()) {
        FILE *f = std::fopen(g_logPath.c_str(), "w");  // 清空
        if (f) {
            std::fprintf(f, "===== WB Beauty 诊断日志 新会话 %s =====\n", logStamp());
            std::fclose(f);
        }
    }
#endif
}

static void diagLog(const std::string &msg) {
    std::fprintf(stderr, "[WBBeauty] %s\n", msg.c_str());
#if defined(_WIN32)
    ensureLogPath();
    if (!g_logPath.empty()) {
        FILE *f = std::fopen(g_logPath.c_str(), "a");
        if (f) {
            std::fprintf(f, "[%s] %s\n", logStamp(), msg.c_str());
            std::fclose(f);
        }
    }
#endif
}

static OfxStatus fetchSuites() {
    gEffectSuite  = static_cast<OfxImageEffectSuiteV1*>(
        const_cast<void*>(gHost->fetchSuite(gHost->host, kOfxImageEffectSuite, 1)));
    gPropSuite    = static_cast<OfxPropertySuiteV1*>(
        const_cast<void*>(gHost->fetchSuite(gHost->host, kOfxPropertySuite, 1)));
    gParamSuite   = static_cast<OfxParameterSuiteV1*>(
        const_cast<void*>(gHost->fetchSuite(gHost->host, kOfxParameterSuite, 1)));
    gMessageSuite = static_cast<OfxMessageSuiteV1*>(
        const_cast<void*>(gHost->fetchSuite(gHost->host, kOfxMessageSuite, 1)));
    if (!gEffectSuite || !gPropSuite || !gParamSuite) return kOfxStatErrMissingHostFeature;
    return kOfxStatOK;
}

static void beautySetHost(OfxHost *host) {
    gHost = host;
    dvbeauty::Logger::instance().setSink(
        [](dvbeauty::Logger::Level, const std::string &msg) { diagLog(msg); });
}

// ---------------------------------------------------------------------------
// 插件标识
// ---------------------------------------------------------------------------
static const char *PLUGIN_IDENTIFIER = "com.workbuddy.davinci.beauty";
static const char *PLUGIN_LABEL      = "WB Beauty 剪映式美颜";
#define PLUGIN_VERSION_MAJOR 1
#define PLUGIN_VERSION_MINOR 0

// ---------------------------------------------------------------------------
// 参数名
// ---------------------------------------------------------------------------
static const char *P_ENABLE="enable", *P_SMOOTH="smooth", *P_WHITEN="whiten";
static const char *P_RUDDY="ruddy", *P_EVEN="evenSkin", *P_WRINKLE="deWrinkle";
static const char *P_SHARPEN="sharpen", *P_FACESLIM="faceSlim", *P_EYEBIG="eyeBig";
static const char *P_NOSLESLIM="noseSlim", *P_CHIN="chin", *P_MOUTH="mouth";
static const char *P_FULL="full", *P_LIPSTICK="lipstick", *P_BLUSH="blush";
static const char *P_CONTOUR="contour", *P_EYESHADOW="eyeShadow", *P_EYEBROW="eyebrow";
static const char *P_EYELINER="eyeliner", *P_PUPIL="pupil", *P_TEETH="teeth";
static const char *P_BODYSLIM="bodySlim", *P_WAIST="waist", *P_LEGS="longLegs";
static const char *P_HEAD="smallHead", *P_SHOULDER="shoulder";
static const char *P_TARGETFACE="targetFace", *P_CONF="detectConf", *P_LBFMODEL="lbfModel";

// ---------------------------------------------------------------------------
// 实例数据
// ---------------------------------------------------------------------------
struct BeautyInstance {
    // 关键：BeautyProcessor 内含 cv::CascadeClassifier / cv::dnn::Net 等 OpenCV
    // 对象，直接作为值成员会在 CreateInstance（拖节点）时构造，一旦触发
    // delay-load 加载 DLL 失败就是 SEH 崩溃，拖节点即闪退。改为延迟到 Render
    // 时再用 new 构造，那里有异常保护。拖节点阶段只分配纯 POD，绝不会崩。
    dvbeauty::BeautyProcessor *processor = nullptr;
    bool  initialized = false;
    std::string lastModelPath;
    // 参数句柄缓存（渲染时用 paramGetValueAtTime）
    OfxParamHandle hSmooth, hWhiten, hRuddy, hEven, hWrinkle, hSharpen;
    OfxParamHandle hFaceSlim, hEyeBig, hNoseSlim, hChin, hMouth, hFull;
    OfxParamHandle hLipstick, hBlush, hContour, hEyeShadow, hEyebrow, hEyeliner, hPupil, hTeeth;
    OfxParamHandle hBodySlim, hWaist, hLegs, hHead, hShoulder;
    OfxParamHandle hTargetFace, hConf, hLbfModel, hEnable;
};

static BeautyInstance* getInstance(OfxImageEffectHandle effect) {
    OfxPropertySetHandle props;
    gEffectSuite->getPropertySet(effect, &props);
    BeautyInstance *inst = nullptr;
    gPropSuite->propGetPointer(props, kOfxPropInstanceData, 0,
                               reinterpret_cast<void**>(&inst));
    return inst;
}

// ---------------------------------------------------------------------------
// 参数定义辅助
// ---------------------------------------------------------------------------
static void setLabel(OfxPropertySetHandle props, const char *label, const char *hint) {
    gPropSuite->propSetString(props, kOfxPropLabel, 0, label);
    if (hint) gPropSuite->propSetString(props, kOfxParamPropHint, 0, hint);
}

static void defineDouble(OfxParamSetHandle params, const char *name, const char *label,
                         const char *hint, double def, double min, double max,
                         const char *group = nullptr) {
    OfxPropertySetHandle props;
    gParamSuite->paramDefine(params, kOfxParamTypeDouble, name, &props);
    setLabel(props, label, hint);
    gPropSuite->propSetDouble(props, kOfxParamPropDefault, 0, def);
    gPropSuite->propSetDouble(props, kOfxParamPropMin, 0, min);
    gPropSuite->propSetDouble(props, kOfxParamPropMax, 0, max);
    gPropSuite->propSetDouble(props, kOfxParamPropDisplayMin, 0, min);
    gPropSuite->propSetDouble(props, kOfxParamPropDisplayMax, 0, max);
    if (group) gPropSuite->propSetString(props, kOfxParamPropParent, 0, group);
}

static void defineGroup(OfxParamSetHandle params, const char *name, const char *label) {
    OfxPropertySetHandle props;
    gParamSuite->paramDefine(params, kOfxParamTypeGroup, name, &props);
    setLabel(props, label, nullptr);
}

// ---------------------------------------------------------------------------
// Load / Unload
// ---------------------------------------------------------------------------
static OfxStatus beautyLoad(void) {
    diagLogReset();
    diagLog("[阶段1/6] Load 开始");
#if defined(_WIN32)
    // OfxGetNumberOfPlugins 阶段的预加载报告发生在清空日志之前，这里补写一遍。
    if (!g_bootReport.empty()) diagLog(g_bootReport);
#endif
    DV_LOG_INFO("WB Beauty 插件已加载");
    diagLog("[阶段1/6] Load 完成");
    return kOfxStatOK;
}
static OfxStatus beautyUnload(void) { return kOfxStatOK; }

// ---------------------------------------------------------------------------
// Describe
// ---------------------------------------------------------------------------
static OfxStatus beautyDescribe(OfxImageEffectHandle effect) {
    diagLog("[阶段2/6] Describe 开始");
    OfxStatus st = fetchSuites();
    if (st != kOfxStatOK) {
        char b[128]; std::snprintf(b, sizeof(b), "[阶段2/6] Describe fetchSuites 失败 status=%d", (int)st);
        diagLog(b);
        return st;
    }

    OfxPropertySetHandle props;
    gEffectSuite->getPropertySet(effect, &props);

    gPropSuite->propSetString(props, kOfxPropLabel, 0, PLUGIN_LABEL);
    gPropSuite->propSetString(props, kOfxPropShortLabel, 0, "WB Beauty");
    gPropSuite->propSetString(props, kOfxPropLongLabel, 0, "WorkBuddy 剪映式美颜插件");
    gPropSuite->propSetString(props, kOfxImageEffectPluginPropGrouping, 0, "Beauty");

    const char *contexts[] = { kOfxImageEffectContextFilter, kOfxImageEffectContextGeneral };
    gPropSuite->propSetStringN(props, kOfxImageEffectPropSupportedContexts, 2, contexts);

    // 支持多位深
    gPropSuite->propSetInt(props, kOfxImageEffectPropSupportsMultipleClipDepths, 0, 1);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 0, kOfxBitDepthByte);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 1, kOfxBitDepthFloat);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportsMultiResolution, 0, "1");
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportsTiles, 0, "1");

    diagLog("[阶段2/6] Describe 完成");
    return kOfxStatOK;
}

// ---------------------------------------------------------------------------
// DescribeInContext
// ---------------------------------------------------------------------------
static OfxStatus beautyDescribeInContext(OfxImageEffectHandle effect,
                                          OfxPropertySetHandle /*inArgs*/) {
    diagLog("[阶段3/6] DescribeInContext 开始");
    OfxPropertySetHandle props;

    // 输出剪辑
    gEffectSuite->clipDefine(effect, kOfxImageEffectOutputClipName, &props);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedComponents, 1, kOfxImageComponentRGB);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 0, kOfxBitDepthByte);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 1, kOfxBitDepthFloat);

    // 源剪辑
    gEffectSuite->clipDefine(effect, kOfxImageEffectSimpleSourceClipName, &props);
    gPropSuite->propSetString(props, kOfxImageClipPropOptional, 0, "0");
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedComponents, 1, kOfxImageComponentRGB);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 0, kOfxBitDepthByte);
    gPropSuite->propSetString(props, kOfxImageEffectPropSupportedPixelDepths, 1, kOfxBitDepthFloat);

    OfxParamSetHandle params;
    gEffectSuite->getParamSet(effect, &params);

    // 总开关
    gParamSuite->paramDefine(params, kOfxParamTypeBoolean, P_ENABLE, &props);
    setLabel(props, "启用美颜", nullptr);
    gPropSuite->propSetInt(props, kOfxParamPropDefault, 0, 1);
    diagLog("[阶段3/6] 参数:总开关 OK");

    // 分组 1：皮肤管理
    defineGroup(params, "grpSkin", "皮肤管理");
    defineDouble(params, P_SMOOTH,   "磨皮", "0-100，过高失去纹理", 0, 0, 1, "grpSkin");
    defineDouble(params, P_WHITEN,   "美白", "提亮肤色", 0, 0, 1, "grpSkin");
    defineDouble(params, P_RUDDY,    "红润", "气色提亮", 0, 0, 1, "grpSkin");
    defineDouble(params, P_EVEN,     "匀肤", "统一肤色", 0, 0, 1, "grpSkin");
    defineDouble(params, P_WRINKLE,  "祛法令纹", "柔化鼻翼两侧", 0, 0, 1, "grpSkin");
    defineDouble(params, P_SHARPEN,  "清晰度", "USM 锐化", 0, 0, 1, "grpSkin");
    diagLog("[阶段3/6] 参数:皮肤管理 OK");

    // 分组 2：脸型五官
    defineGroup(params, "grpFace", "脸型五官");
    defineDouble(params, P_FACESLIM, "瘦脸", "收拢下颌", 0, 0, 1, "grpFace");
    defineDouble(params, P_EYEBIG,   "大眼", "放大眼部", 0, 0, 1, "grpFace");
    defineDouble(params, P_NOSLESLIM,"瘦鼻", "收窄鼻翼", 0, 0, 1, "grpFace");
    defineDouble(params, P_CHIN,     "下巴", "0.5 不变", 0.5, 0, 1, "grpFace");
    defineDouble(params, P_MOUTH,    "嘴大小", "0.5 不变", 0.5, 0, 1, "grpFace");
    defineDouble(params, P_FULL,     "丰盈", "苹果肌填充", 0, 0, 1, "grpFace");
    diagLog("[阶段3/6] 参数:脸型五官 OK");

    // 分组 3：美妆
    defineGroup(params, "grpMakeup", "美妆");
    defineDouble(params, P_LIPSTICK, "口红", "唇部着色", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_BLUSH,    "腮红", "颧骨红润", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_CONTOUR,  "修容", "阴影+高光", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_EYESHADOW,"眼影", "眼睑着色", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_EYEBROW,  "眉毛", "眉形加深", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_EYELINER, "眼线", "沿眼睑描边", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_PUPIL,    "美瞳", "虹膜着色", 0, 0, 1, "grpMakeup");
    defineDouble(params, P_TEETH,    "白牙", "内唇提亮", 0, 0, 1, "grpMakeup");
    diagLog("[阶段3/6] 参数:美妆 OK");

    // 分组 4：美体
    defineGroup(params, "grpBody", "美体");
    defineDouble(params, P_BODYSLIM, "瘦身", "躯干收拢", 0, 0, 1, "grpBody");
    defineDouble(params, P_WAIST,    "瘦腰", "腰部收拢", 0, 0, 1, "grpBody");
    defineDouble(params, P_LEGS,     "长腿", "下肢拉伸", 0, 0, 1, "grpBody");
    defineDouble(params, P_HEAD,     "小头", "头部缩小", 0, 0, 1, "grpBody");
    defineDouble(params, P_SHOULDER, "肩宽", "0.5 不变", 0.5, 0, 1, "grpBody");
    diagLog("[阶段3/6] 参数:美体 OK");

    // 分组 5：高级
    defineGroup(params, "grpAdv", "高级设置");
    gParamSuite->paramDefine(params, kOfxParamTypeInteger, P_TARGETFACE, &props);
    setLabel(props, "目标人脸ID", "-1 表示全部人脸");
    gPropSuite->propSetInt(props, kOfxParamPropDefault, 0, -1);
    gPropSuite->propSetInt(props, kOfxParamPropMin, 0, -1);
    gPropSuite->propSetInt(props, kOfxParamPropMax, 0, 20);
    gPropSuite->propSetString(props, kOfxParamPropParent, 0, "grpAdv");

    defineDouble(params, P_CONF, "检测置信度", "人脸检测阈值", 0.6, 0.1, 0.95, "grpAdv");

    gParamSuite->paramDefine(params, kOfxParamTypeString, P_LBFMODEL, &props);
    setLabel(props, "LBF模型路径", "68点模型lbfmodel.yaml绝对路径，留空用几何方案");
    gPropSuite->propSetString(props, kOfxParamPropDefault, 0, "");
    gPropSuite->propSetString(props, kOfxParamPropStringMode, 0, kOfxParamStringIsFilePath);
    gPropSuite->propSetString(props, kOfxParamPropParent, 0, "grpAdv");
    diagLog("[阶段3/6] 参数:高级/LBF OK");

    diagLog("[阶段3/6] DescribeInContext 完成");
    return kOfxStatOK;
}

// ---------------------------------------------------------------------------
// CreateInstance / DestroyInstance
// ---------------------------------------------------------------------------
static void cacheParam(OfxParamSetHandle params, const char *name, OfxParamHandle &h) {
    gParamSuite->paramGetHandle(params, name, &h, nullptr);
}

static OfxStatus beautyCreateInstance(OfxImageEffectHandle effect,
                                       OfxPropertySetHandle /*inArgs*/) {
    diagLog("[阶段4/6] CreateInstance 开始 new BeautyInstance");
    BeautyInstance *inst = new BeautyInstance();
    diagLog("[阶段4/6] CreateInstance new 完成, 缓存参数句柄");
    OfxPropertySetHandle props;
    gEffectSuite->getPropertySet(effect, &props);
    gPropSuite->propSetPointer(props, kOfxPropInstanceData, 0, inst);

    OfxParamSetHandle params;
    gEffectSuite->getParamSet(effect, &params);
    cacheParam(params, P_SMOOTH, inst->hSmooth); cacheParam(params, P_WHITEN, inst->hWhiten);
    cacheParam(params, P_RUDDY, inst->hRuddy); cacheParam(params, P_EVEN, inst->hEven);
    cacheParam(params, P_WRINKLE, inst->hWrinkle); cacheParam(params, P_SHARPEN, inst->hSharpen);
    cacheParam(params, P_FACESLIM, inst->hFaceSlim); cacheParam(params, P_EYEBIG, inst->hEyeBig);
    cacheParam(params, P_NOSLESLIM, inst->hNoseSlim); cacheParam(params, P_CHIN, inst->hChin);
    cacheParam(params, P_MOUTH, inst->hMouth); cacheParam(params, P_FULL, inst->hFull);
    cacheParam(params, P_LIPSTICK, inst->hLipstick); cacheParam(params, P_BLUSH, inst->hBlush);
    cacheParam(params, P_CONTOUR, inst->hContour); cacheParam(params, P_EYESHADOW, inst->hEyeShadow);
    cacheParam(params, P_EYEBROW, inst->hEyebrow); cacheParam(params, P_EYELINER, inst->hEyeliner);
    cacheParam(params, P_PUPIL, inst->hPupil); cacheParam(params, P_TEETH, inst->hTeeth);
    cacheParam(params, P_BODYSLIM, inst->hBodySlim); cacheParam(params, P_WAIST, inst->hWaist);
    cacheParam(params, P_LEGS, inst->hLegs); cacheParam(params, P_HEAD, inst->hHead);
    cacheParam(params, P_SHOULDER, inst->hShoulder);
    cacheParam(params, P_TARGETFACE, inst->hTargetFace); cacheParam(params, P_CONF, inst->hConf);
    cacheParam(params, P_LBFMODEL, inst->hLbfModel); cacheParam(params, P_ENABLE, inst->hEnable);
    diagLog("[阶段4/6] CreateInstance 完成");
    return kOfxStatOK;
}

static OfxStatus beautyDestroyInstance(OfxImageEffectHandle effect) {
    BeautyInstance *inst = getInstance(effect);
    if (inst) delete inst->processor;
    delete inst;
    OfxPropertySetHandle props;
    gEffectSuite->getPropertySet(effect, &props);
    gPropSuite->propSetPointer(props, kOfxPropInstanceData, 0, nullptr);
    return kOfxStatOK;
}

// ---------------------------------------------------------------------------
// 参数读取（渲染时按时间取值，支持关键帧）
// ---------------------------------------------------------------------------
static double getD(OfxParamHandle h, OfxTime t, double def) {
    double v = def;
    if (h && gParamSuite->paramGetValueAtTime(h, t, &v) == kOfxStatOK) return v;
    return def;
}
static int getI(OfxParamHandle h, OfxTime t, int def) {
    int v = def;
    if (h && gParamSuite->paramGetValueAtTime(h, t, &v) == kOfxStatOK) return v;
    return def;
}
static std::string getS(OfxParamHandle h, OfxTime t) {
    const char *v = nullptr;
    if (h && gParamSuite->paramGetValueAtTime(h, t, &v) == kOfxStatOK && v) return v;
    return "";
}

static void readSettings(BeautyInstance *in, OfxTime t, dvbeauty::BeautySettings &s) {
    s.enabled   = getI(in->hEnable, t, 1) != 0;
    s.smooth=getD(in->hSmooth,t,0); s.whiten=getD(in->hWhiten,t,0);
    s.ruddy=getD(in->hRuddy,t,0);  s.evenSkin=getD(in->hEven,t,0);
    s.deWrinkle=getD(in->hWrinkle,t,0); s.sharpen=getD(in->hSharpen,t,0);
    s.faceSlim=getD(in->hFaceSlim,t,0); s.eyeBig=getD(in->hEyeBig,t,0);
    s.noseSlim=getD(in->hNoseSlim,t,0); s.chin=getD(in->hChin,t,0.5);
    s.mouth=getD(in->hMouth,t,0.5); s.full=getD(in->hFull,t,0);
    s.lipstick=getD(in->hLipstick,t,0); s.blush=getD(in->hBlush,t,0);
    s.contour=getD(in->hContour,t,0); s.eyeShadow=getD(in->hEyeShadow,t,0);
    s.eyebrow=getD(in->hEyebrow,t,0); s.eyeliner=getD(in->hEyeliner,t,0);
    s.pupil=getD(in->hPupil,t,0); s.teeth=getD(in->hTeeth,t,0);
    s.bodySlim=getD(in->hBodySlim,t,0); s.waist=getD(in->hWaist,t,0);
    s.longLegs=getD(in->hLegs,t,0); s.smallHead=getD(in->hHead,t,0);
    s.shoulder=getD(in->hShoulder,t,0.5);
    s.targetFace=getI(in->hTargetFace,t,-1); s.detectConf=getD(in->hConf,t,0.6);
}

// ---------------------------------------------------------------------------
// 图像获取 helper
// ---------------------------------------------------------------------------
struct ImgInfo {
    OfxPropertySetHandle handle = nullptr;
    void *data = nullptr;
    int rowBytes = 0;
    int bitDepth = 0;
    int channels = 4;   // 3 = RGB, 4 = RGBA
    bool isFloat = false;
    int x1=0,y1=0,x2=0,y2=0;
};

static bool getImage(OfxImageClipHandle clip, OfxTime t, ImgInfo &out) {
    OfxPropertySetHandle img = nullptr;
    if (gEffectSuite->clipGetImage(clip, t, nullptr, &img) != kOfxStatOK) return false;
    out.handle = img;
    gPropSuite->propGetPointer(img, kOfxImagePropData, 0, &out.data);
    gPropSuite->propGetInt(img, kOfxImagePropRowBytes, 0, &out.rowBytes);
    // 位深是字符串属性（kOfxImageEffectPropPixelDepth），值为 "OfxBitDepthFloat"/"OfxBitDepthByte"
    char *depthStr = nullptr;
    out.isFloat = false;
    if (gPropSuite->propGetString(img, kOfxImageEffectPropPixelDepth, 0, &depthStr) == kOfxStatOK && depthStr) {
        out.isFloat = (std::strcmp(depthStr, kOfxBitDepthFloat) == 0);
    }
    // 通道数：读实际 components，默认按 4 通道；RGB 时为 3
    out.channels = 4;
    char *comps = nullptr;
    if (gPropSuite->propGetString(img, kOfxImageEffectPropComponents, 0, &comps) == kOfxStatOK && comps) {
        if (std::strcmp(comps, kOfxImageComponentRGB) == 0) out.channels = 3;
        else if (std::strcmp(comps, kOfxImageComponentAlpha) == 0) out.channels = 1;
    }
    gPropSuite->propGetIntN(img, kOfxImagePropBounds, 4, &out.x1);
    return true;
}

// ---------------------------------------------------------------------------
// Render
// ---------------------------------------------------------------------------
static OfxStatus beautyRender(OfxImageEffectHandle effect,
                               OfxPropertySetHandle inArgs,
                               OfxPropertySetHandle /*outArgs*/) {
    BeautyInstance *inst = getInstance(effect);
    if (!inst) return kOfxStatFailed;

    OfxTime t = 0;
    gPropSuite->propGetDouble(inArgs, kOfxPropTime, 0, &t);

    dvbeauty::BeautySettings s;
    readSettings(inst, t, s);

    // 延迟构造：拖节点(CreateInstance)阶段绝不构造 OpenCV 对象。
    // 这里在 Render 中第一次真正需要时才 new，配合外层 SEH 防线，
    // 即使构造触发 DLL 加载异常也不会拖垮宿主。
    if (!inst->processor) {
#if defined(_WIN32)
        // 关键：构造 OpenCV 对象前，先把全部依赖 DLL 按绝对路径加载并持有。
        // 达芬奇渲染阶段可能重置 DLL 搜索路径，只靠 OfxGetNumberOfPlugins
        // 阶段的一次注册不够——这里再次确保（幂等）。
        ensureDllsLoaded();
        diagLog(g_bootReport);
#endif
        diagLog("[阶段5/6] Render 首次构造 BeautyProcessor");
        inst->processor = new (std::nothrow) dvbeauty::BeautyProcessor();
        if (!inst->processor) {
            diagLog("[阶段5/6] BeautyProcessor 构造返回空，跳过本帧");
            return kOfxStatOK;
        }
        diagLog("[阶段5/6] BeautyProcessor 构造成功");
    }

    std::string modelPath = getS(inst->hLbfModel, t);
    if (!inst->initialized || modelPath != inst->lastModelPath) {
        bool ok = inst->processor->initialize(modelPath, moduleDir());
        // 关键修复：初始化失败不再错误地标记为成功，下一帧会重试，
        // 同时诊断日志能如实反映检测器状态。
        inst->initialized = ok;
        if (ok) inst->lastModelPath = modelPath;
    }

    // 诊断日志：任一参数变化或周期性刷新，确保用户调任何滑块都能立刻在日志里看到。
    {
        static double lastVals[16];
        static bool firstLog = true;
        const double vals[16] = {
            s.smooth, s.whiten, s.ruddy, s.evenSkin, s.deWrinkle, s.sharpen,
            s.faceSlim, s.eyeBig, s.noseSlim, s.chin, s.mouth, s.full,
            s.lipstick, s.blush, s.bodySlim, (double)s.enabled
        };
        bool paramsChanged = firstLog;
        if (!firstLog) {
            for (int i = 0; i < 16; ++i) if (std::abs(vals[i] - lastVals[i]) > 1e-6) { paramsChanged = true; break; }
        }
        for (int i = 0; i < 16; ++i) lastVals[i] = vals[i];
        firstLog = false;
        static int logTick = 0;
        if (paramsChanged || (++logTick % 240 == 0)) {
            auto st = inst->processor->stats();
            char buf[512];
            std::snprintf(buf, sizeof(buf),
                "[状态] t=%.2f 初始化=%d 人脸数=%d 用LBF=%d "
                "磨皮=%.2f 美白=%.2f 瘦脸=%.2f 大眼=%.2f 瘦鼻=%.2f "
                "下巴=%.2f 嘴=%.2f 丰盈=%.2f 口红=%.2f 腮红=%.2f 瘦身=%.2f 清晰度=%.2f",
                (double)t, inst->processor->isReady() ? 1 : 0,
                st.faceCount, st.usingLbf ? 1 : 0,
                s.smooth, s.whiten, s.faceSlim, s.eyeBig, s.noseSlim,
                s.chin, s.mouth, s.full, s.lipstick, s.blush, s.bodySlim, s.sharpen);
            diagLog(buf);
        }
    }

    // 整个图像链路必须做异常保护：OFX 插件里抛出的 C++ 异常会传播到
    // 宿主（达芬奇）导致整个程序闪退。任何异常都吞掉并原样输出。
    OfxImageClipHandle srcClip = nullptr, dstClip = nullptr;
    ImgInfo src, dst;
    bool srcGot = false, dstGot = false;
    try {
        // 剪辑句柄
        gEffectSuite->clipGetHandle(effect, kOfxImageEffectSimpleSourceClipName, &srcClip, nullptr);
        gEffectSuite->clipGetHandle(effect, kOfxImageEffectOutputClipName, &dstClip, nullptr);

        if (!getImage(srcClip, t, src)) return kOfxStatFailed;
        srcGot = true;
        if (!getImage(dstClip, t, dst)) return kOfxStatFailed;
        dstGot = true;

        int width = src.x2 - src.x1, height = src.y2 - src.y1;
        if (width <= 0 || height <= 0 || !src.data || !dst.data) return kOfxStatOK;

        // 关键修复：按实际通道数构造 Mat。之前硬编码 4 通道，达芬奇传
        // RGB(3通道) 时按 BGRA 解析会越界读内存 -> 宿主闪退。
        int sCh = src.channels;   // 3 或 4（1=Alpha 不支持，跳过）
        int dCh = dst.channels;
        if (sCh < 3 || dCh < 3) return kOfxStatOK;
        int sType = CV_MAKETYPE(src.isFloat ? CV_32F : CV_8U, sCh);
        int dType = CV_MAKETYPE(dst.isFloat ? CV_32F : CV_8U, dCh);
        // 注意：src.data 指向 bounds 起点，rowBytes 已包含对齐
        cv::Mat srcMat(height, width, sType, src.data, src.rowBytes);
        cv::Mat dstMat(height, width, dType, dst.data, dst.rowBytes);

        // 源 -> 8U BGR（3 通道）
        cv::Mat src8;
        if (src.isFloat) {
            srcMat.convertTo(src8, CV_8UC(sCh), 255.0);
        } else {
            src8 = srcMat;
        }
        cv::Mat bgr;
        if (sCh == 4) cv::cvtColor(src8, bgr, cv::COLOR_BGRA2BGR);
        else          cv::cvtColor(src8, bgr, cv::COLOR_RGB2BGR);

        if (s.enabled) inst->processor->process(bgr, s);

        // BGR（3 通道）-> 目标通道/位深
        cv::Mat outC;
        if (dCh == 4) cv::cvtColor(bgr, outC, cv::COLOR_BGR2BGRA);
        else          cv::cvtColor(bgr, outC, cv::COLOR_BGR2RGB);

        if (dst.isFloat) {
            cv::Mat f32;
            outC.convertTo(f32, CV_32FC(dCh), 1.0 / 255.0);
            f32.copyTo(dstMat);
        } else {
            outC.copyTo(dstMat);
        }
    } catch (const cv::Exception &e) {
        diagLog(std::string("[异常] OpenCV: ") + e.what());
    } catch (const std::exception &e) {
        diagLog(std::string("[异常] std: ") + e.what());
    } catch (...) {
        diagLog("[异常] 未知异常，已跳过本帧处理");
    }

    if (srcGot) gEffectSuite->clipReleaseImage(src.handle);
    if (dstGot) gEffectSuite->clipReleaseImage(dst.handle);
    return kOfxStatOK;
}

// ---------------------------------------------------------------------------
// 其他 action
// ---------------------------------------------------------------------------
static OfxStatus beautyIsIdentity(OfxImageEffectHandle, OfxPropertySetHandle,
                                   OfxPropertySetHandle) {
    return kOfxStatReplyNo;
}
static OfxStatus beautyInstanceChanged(OfxImageEffectHandle effect,
                                        OfxPropertySetHandle inArgs,
                                        OfxPropertySetHandle) {
    // 时间线跳转时可重置跟踪（简化：仅记录）
    (void)effect; (void)inArgs;
    return kOfxStatOK;
}

static OfxStatus beautyMainInner(const char *action, const void *handle,
                                  OfxPropertySetHandle inArgs, OfxPropertySetHandle outArgs) {
    // 记录宿主调用的每个 action（跳过高频的 Render 以免刷屏，Render 内部有独立打点）
    if (action && std::strcmp(action, kOfxImageEffectActionRender) != 0 &&
        std::strcmp(action, kOfxImageEffectActionIsIdentity) != 0) {
        diagLog(std::string("[Main] action=") + action);
    }
    OfxImageEffectHandle fx = reinterpret_cast<OfxImageEffectHandle>(const_cast<void*>(handle));
    if (std::strcmp(action, kOfxActionLoad) == 0) return beautyLoad();
    if (std::strcmp(action, kOfxActionUnload) == 0) return beautyUnload();
    if (std::strcmp(action, kOfxActionDescribe) == 0) return beautyDescribe(fx);
    if (std::strcmp(action, kOfxImageEffectActionDescribeInContext) == 0)
        return beautyDescribeInContext(fx, inArgs);
    if (std::strcmp(action, kOfxActionCreateInstance) == 0)
        return beautyCreateInstance(fx, inArgs);
    if (std::strcmp(action, kOfxActionDestroyInstance) == 0)
        return beautyDestroyInstance(fx);
    if (std::strcmp(action, kOfxImageEffectActionRender) == 0)
        return beautyRender(fx, inArgs, outArgs);
    if (std::strcmp(action, kOfxImageEffectActionIsIdentity) == 0)
        return beautyIsIdentity(fx, inArgs, outArgs);
    if (std::strcmp(action, kOfxActionInstanceChanged) == 0)
        return beautyInstanceChanged(fx, inArgs, outArgs);
    if (std::strcmp(action, kOfxActionPurgeCaches) == 0 ||
        std::strcmp(action, kOfxImageEffectActionBeginSequenceRender) == 0 ||
        std::strcmp(action, kOfxImageEffectActionEndSequenceRender) == 0)
        return kOfxStatOK;
    return kOfxStatReplyDefault;
}

// ---------------------------------------------------------------------------
// 结构化异常(SEH)总防线
// 达芬奇加载的 OFX 插件里，任何访问违规 / DLL 加载失败都会抛出 SEH，
// C++ try/catch 无法捕获，直接传播到宿主导致整个达芬奇闪退。
// 这里在最外层用 __try/__except 兜底：任何 SEH 都被吞掉，
// 最坏情况是本插件本次 action 失效，但绝不再拖垮达芬奇。
//
// 关键：MSVC 的 C2712 要求含 __try 的函数内不能有任何需析构的 C++ 对象。
// 因此 SEH 执行器 sehInvoke 只做 POD 操作（指针赋值 + 返回），
// 真正的分派逻辑在 beautyMainInner（独立函数，自己的栈帧展开），
// 日志也移到 __try 之外的 beautyMain 里。
// ---------------------------------------------------------------------------
#if defined(_WIN32)
static int sehInvoke(OfxStatus *outStatus, const char *action, const void *handle,
                     OfxPropertySetHandle inArgs, OfxPropertySetHandle outArgs,
                     volatile DWORD *outCode) {
    __try {
        *outStatus = beautyMainInner(action, handle, inArgs, outArgs);
        return 1;  // 正常返回
    }
    __except (*outCode = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return 0;  // 捕获到结构化异常
    }
}
#endif

static OfxStatus beautyMain(const char *action, const void *handle,
                             OfxPropertySetHandle inArgs, OfxPropertySetHandle outArgs) {
#if defined(_WIN32)
    OfxStatus st = kOfxStatFailed;
    volatile DWORD code = 0;
    int ok = sehInvoke(&st, action, handle, inArgs, outArgs, &code);
    if (!ok) {
        char buf[96];
        std::snprintf(buf, sizeof(buf),
                      "[致命] 捕获结构化异常(SEH) code=0x%X，已阻止崩溃传播到宿主",
                      (unsigned)code);
        diagLog(buf);
        return kOfxStatFailed;
    }
    return st;
#else
    return beautyMainInner(action, handle, inArgs, outArgs);
#endif
}

// ---------------------------------------------------------------------------
// 导出
// ---------------------------------------------------------------------------
static OfxPlugin beautyPlugin = {
    kOfxImageEffectPluginApi,
    kOfxImageEffectPluginApiVersion,
    PLUGIN_IDENTIFIER,
    PLUGIN_VERSION_MAJOR,
    PLUGIN_VERSION_MINOR,
    beautySetHost,
    beautyMain
};

// ---------------------------------------------------------------------------
// Windows: 把本 DLL 所在目录加入 DLL 搜索路径。
// 达芬奇用 LoadLibrary 加载 .ofx，但不会把 .ofx 所在目录加入搜索路径，
// 导致 conda 版 OpenCV 的依赖 DLL 找不到 -> "Failed to load"。
// 在 OfxGetNumberOfPlugins（宿主第一个调用的导出函数）里注册，配合
// delay-load 链接（见 CMakeLists），即可让所有依赖从本目录解析。
// ---------------------------------------------------------------------------
#if defined(_WIN32)
#include <windows.h>
// OfxGetNumberOfPlugins 已在文件开头声明（第 44 行），此处直接用。

// 持有的 DLL 句柄：绝不 FreeLibrary，确保达芬奇内部调用 SetDllDirectory("")
// 或 FreeLibrary 时不会把已加载的 OpenCV 依赖踢掉。这是 delay-load 能命中
// 的关键——DLL 一旦以绝对路径进进程，后续按名字 LoadLibrary 就直接复用。
static HMODULE g_heldDlls[24] = {0};
std::string g_bootReport;             // 缓存预加载报告，供 diagnostics 阶段输出（extern 声明在前）
static bool g_dllsReady = false;

// 确保全部依赖 DLL 已按绝对路径加载进进程（幂等，可重复调用）。
// 关键：必须在首次构造 OpenCV 对象（BeautyProcessor）之前调用。
void ensureDllsLoaded() {
    if (g_dllsReady) return;
    g_dllsReady = true;  // 先置位，避免重入

    // 依赖顺序：底层工具库在前，opencv 模块在后。
    static const char *kDlls[] = {
        "concrt140.dll", "zlib.dll", "abseil_dll.dll", "utf8_validity.dll",
        "libprotobuf.dll",
        "opencv_core4100.dll", "opencv_flann4100.dll", "opencv_imgproc4100.dll",
        "opencv_features2d4100.dll", "opencv_calib3d4100.dll", "opencv_dnn4100.dll",
        "opencv_objdetect4100.dll", "opencv_face4100.dll"
    };

    std::string dir = moduleDir();  // 基于 __ImageBase，100% 可靠
    g_bootReport = "[DLL预加载] 目录=" + dir;
    if (dir.empty()) {
        g_bootReport += " ★无法获取模块目录";
        diagLog(g_bootReport);
        return;
    }

    // 1) 用绝对路径把本目录加入 DLL 搜索路径（两份 API 都调，互为兜底）
    SetDllDirectoryA(dir.c_str());
    typedef BOOL (WINAPI *PFN_AddDllDirectory)(PCWSTR);  // 正确签名：PCWSTR
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    if (k32) {
        PFN_AddDllDirectory pAdd =
            reinterpret_cast<PFN_AddDllDirectory>(GetProcAddress(k32, "AddDllDirectory"));
        if (pAdd) {
            std::wstring wdir(dir.begin(), dir.end());
            pAdd(wdir.c_str());
        }
    }

    // 2) 逐个按绝对路径显式加载并持有句柄。LOAD_WITH_ALTERED_SEARCH_PATH
    //    让 DLL 自己的依赖也从本目录解析。
    const DWORD kAltered = 0x00000008;  // LOAD_WITH_ALTERED_SEARCH_PATH
    int held = 0;
    for (const char *dll : kDlls) {
        char full[MAX_PATH];
        std::snprintf(full, sizeof(full), "%s\\%s", dir.c_str(), dll);
        HMODULE h = LoadLibraryExA(full, nullptr, kAltered);
        if (h && held < (int)(sizeof(g_heldDlls)/sizeof(g_heldDlls[0]))) {
            g_heldDlls[held++] = h;  // 持有，不释放
        }
        std::string lastErr;
        if (!h) {
            DWORD e = GetLastError();
            char eb[64];
            std::snprintf(eb, sizeof(eb), " err=%u", e);
            lastErr = eb;
        }
        char buf[320];
        std::snprintf(buf, sizeof(buf), "\n[DLL预加载] %s : %s%s",
                      dll, h ? "OK" : "★失败", lastErr.c_str());
        g_bootReport += buf;
    }
    diagLog(g_bootReport);
}

// 兼容旧调用点
static void registerDllSearchPath() { ensureDllsLoaded(); }
#endif

extern "C" {
OfxExport int OfxGetNumberOfPlugins(void) {
#if defined(_WIN32)
    registerDllSearchPath();
#endif
    return 1;
}
OfxExport OfxPlugin *OfxGetPlugin(int nth) { return nth == 0 ? &beautyPlugin : nullptr; }
}
