<#
.SYNOPSIS
  WB Beauty —— DaVinci Resolve 美颜插件 Windows 一键编译+安装脚本
.DESCRIPTION
  自动完成：下载 OpenCV 预编译包 -> 配置 CMake -> 编译 WBBeauty.ofx -> 安装到达芬奇插件目录。
  前提：已安装 Visual Studio 2019/2022 (含 "使用 C++ 的桌面开发") 与 CMake。
  用法：在本工程根目录打开 PowerShell，执行：  .\build_windows.ps1
#>

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

function Write-Step($msg) { Write-Host "`n===== $msg =====" -ForegroundColor Cyan }

# ---------- 1. 检查前置工具 ----------
Write-Step "检查编译环境"
$vsFound = $false
foreach ($p in @(
    "$env:ProgramFiles\Microsoft Visual Studio\2022\Community",
    "$env:ProgramFiles\Microsoft Visual Studio\2022\Professional",
    "$env:ProgramFiles\Microsoft Visual Studio\2022\Enterprise",
    "$env:ProgramFiles\Microsoft Visual Studio\2019\Community",
    "$env:ProgramFiles\Microsoft Visual Studio\2019\Professional",
    "$env:ProgramFiles(x86)\Microsoft Visual Studio\2019\BuildTools"
)) {
    if (Test-Path $p) { $vsFound = $true; break }
}
if (-not $vsFound) {
    Write-Host "[错误] 未检测到 Visual Studio 2019/2022 (需勾选 '使用 C++ 的桌面开发')。" -ForegroundColor Red
    Write-Host "  请安装：https://visualstudio.microsoft.com/zh-hans/downloads/" -ForegroundColor Yellow
    Write-Host "  安装后再运行本脚本。" -ForegroundColor Yellow
    exit 1
}
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmake) {
    Write-Host "[错误] 未检测到 CMake。请安装：https://cmake.org/download/ (安装时勾选 Add to PATH)" -ForegroundColor Red
    exit 1
}
Write-Host "[OK] Visual Studio 与 CMake 已就绪"

# ---------- 2. 准备 OpenCV ----------
Write-Step "准备 OpenCV 4.10.0"
# 用无空格路径，避免 NSIS 静默安装 /D= 参数因空格失败
$opencvDir = "C:\WBBeauty_OpenCV"
$opencvBuild = "$opencvDir\build"
if (-not (Test-Path "$opencvBuild\OpenCVConfig.cmake")) {
    $installer = "$env:TEMP\opencv-4.10.0-windows.exe"
    if (-not (Test-Path $installer)) {
        Write-Host "正在下载 OpenCV (约 174MB，请耐心等待)..."
        Invoke-WebRequest `
            -Uri "https://github.com/opencv/opencv/releases/download/4.10.0/opencv-4.10.0-windows.exe" `
            -OutFile $installer -UseBasicParsing
    }
    Write-Host "正在静默解压 OpenCV 到 $opencvDir ..."
    # NSIS: /S 静默；/D=路径 必须是最后一个参数且不带引号
    Start-Process -FilePath $installer -ArgumentList @("/S", "/D=$opencvDir") -Wait
}
if (-not (Test-Path "$opencvBuild\OpenCVConfig.cmake")) {
    Write-Host "[错误] OpenCV 解压失败。" -ForegroundColor Red
    Write-Host "  请手动下载 opencv-4.10.0-windows.exe 并以管理员运行，解压到 $opencvDir，" -ForegroundColor Yellow
    Write-Host "  使 $opencvBuild\OpenCVConfig.cmake 存在后重新运行本脚本。" -ForegroundColor Yellow
    exit 1
}
Write-Host "[OK] OpenCV 就绪: $opencvBuild"

# ---------- 3. CMake 配置与编译 ----------
Write-Step "配置并编译插件"
$buildDir = "$Root\build_win"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
cmake -S $Root -B $buildDir -G "Visual Studio 17 2022" `
    -A x64 `
    -DOpenCV_DIR="$opencvBuild" `
    -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) {
    # 退回 VS2019
    Write-Host "VS2022 生成器失败，尝试 VS2019..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
    New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
    cmake -S $Root -B $buildDir -G "Visual Studio 16 2019" `
        -A x64 -DOpenCV_DIR="$opencvBuild"
    if ($LASTEXITCODE -ne 0) { Write-Host "[错误] CMake 配置失败" -ForegroundColor Red; exit 1 }
}
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { Write-Host "[错误] 编译失败" -ForegroundColor Red; exit 1 }

# 查找编译产物
$ofx = Get-ChildItem -Path $buildDir -Filter "WBBeauty.ofx" -Recurse | Select-Object -First 1
if (-not $ofx) { Write-Host "[错误] 未找到编译产物 WBBeauty.ofx" -ForegroundColor Red; exit 1 }
Write-Host "[OK] 编译成功: $($ofx.FullName)"

# ---------- 4. 安装到达芬奇 ----------
Write-Step "安装到 DaVinci Resolve"
$ofxTarget = "$env:COMMONPROGRAMFILES\OFX\Plugins\WBBeauty.ofx.bundle\Contents\Win64"
if (-not (Test-Path "$env:COMMONPROGRAMFILES")) { $ofxTarget = "C:\Program Files (x86)\Common Files\OFX\Plugins\WBBeauty.ofx.bundle\Contents\Win64" }
$installed = $false
try {
    New-Item -ItemType Directory -Force -Path $ofxTarget | Out-Null
    Copy-Item -Path $ofx.FullName -Destination $ofxTarget -Force
    $installed = $true
} catch {
    Write-Host "无法写入系统 OFX 目录（需管理员权限），将复制到本地输出目录。" -ForegroundColor Yellow
}
if ($installed) {
    Write-Host "[OK] 已安装到: $ofxTarget" -ForegroundColor Green
} else {
    $local = "$Root\output"
    New-Item -ItemType Directory -Force -Path $local | Out-Null
    Copy-Item -Path $ofx.FullName -Destination $local -Force
    Write-Host "[提示] 插件在: $local\WBBeauty.ofx" -ForegroundColor Yellow
    Write-Host "  请手动复制到: C:\Program Files (x86)\Common Files\OFX\Plugins\" -ForegroundColor Yellow
}

Write-Step "完成"
Write-Host "请完全退出并重启 DaVinci Resolve Studio，" -ForegroundColor Green
Write-Host "在 调色页 -> Open FX -> 滤镜 中搜索 'WB Beauty' 使用。" -ForegroundColor Green
Write-Host "`n提示：默认使用几何平均脸关键点（形变可用）。如需 LBF 精确 68 点，" -ForegroundColor DarkGray
Write-Host "  需自行编译带 face 模块的 opencv_contrib，详见 docs/BUILD.md。" -ForegroundColor DarkGray
