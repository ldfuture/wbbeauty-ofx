WB Beauty - DaVinci Resolve 美颜插件 (Linux x86-64)

【重要前提】
1. 必须是 DaVinci Resolve Studio(付费版)，免费版不加载任何第三方 OFX 插件。
2. 本目录是 Linux x86-64 版本，仅能在 Linux 版达芬奇上加载。
   Windows / macOS 无法使用此文件，需对应平台重新编译。

【安装】
方式一：终端运行  chmod +x install.sh && ./install.sh
方式二：手动把 WBBeauty.so 复制到以下任一目录后重启达芬奇：
  - 用户级：~/.local/share/DaVinciResolve/Plugins/OFX/
  - 系统级：/opt/resolve/plugins/OFX/

【使用】
调色页面 -> Open FX 面板 -> 滤镜 -> 搜索 "WB Beauty" -> 拖到节点上。
参数分 5 组：皮肤管理 / 脸型五官 / 美妆 / 美体 / 高级，共 25 项，全部支持关键帧。
高级组中的 "LBF模型路径" 默认会尝试同目录的 lbfmodel.yaml；
若检测不到脸或形变不精确，填入 lbfmodel.yaml 的绝对路径即可启用 68 点精确关键点。

【性能】
CPU 实现：640x480 约 100ms/帧，1080p 实时预览可能掉帧，渲染输出不受影响。

【文件清单】
  WBBeauty.so            插件主体(OFX 1.4，导出 OfxGetPlugin / OfxGetNumberOfPlugins)
  models/lbfmodel.yaml   68 点人脸关键点模型(可选，精度更高)
  install.sh             自动安装脚本
