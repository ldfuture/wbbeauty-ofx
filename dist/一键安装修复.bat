@echo off
chcp 65001 >nul
setlocal EnableDelayedExpansion

echo ================================================================
echo  WB Beauty 达芬奇美颜插件 - 一键安装修复
echo ================================================================
echo.

:: 检查管理员权限
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 请右键本文件，选择"以管理员身份运行"！
    pause
    exit /b 1
)

set "SCRIPT_DIR=%~dp0"
set "BUNDLE_SRC=%SCRIPT_DIR%WBBeauty.ofx.bundle"
set "OFX_DIR=C:\Program Files\Common Files\OFX\Plugins"
set "WIN64_DIR=%OFX_DIR%\WBBeauty.ofx.bundle\Contents\Win64"

echo [1/5] 创建 OFX 插件目录...
if not exist "%OFX_DIR%" mkdir "%OFX_DIR%"

echo [2/5] 复制插件 bundle...
if exist "%OFX_DIR%\WBBeauty.ofx.bundle" rmdir /s /q "%OFX_DIR%\WBBeauty.ofx.bundle"
xcopy "%BUNDLE_SRC%" "%OFX_DIR%\WBBeauty.ofx.bundle\" /E /I /H /Y /Q >nul
if %errorlevel% neq 0 (
    echo [错误] 复制失败，请检查压缩包是否完整解压
    pause
    exit /b 1
)
echo       已复制到: %OFX_DIR%\WBBeauty.ofx.bundle

echo [3/5] 把依赖 DLL 目录加入系统 PATH（关键！达芬奇加载时需要）...
set "OLD_PATH="
for /f "tokens=2,*" %%A in ('reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment" /v Path 2^>nul ^| findstr /i "Path"') do set "OLD_PATH=%%B"
echo !OLD_PATH! | findstr /i /C:"%WIN64_DIR%" >nul
if %errorlevel% neq 0 (
    setx /M PATH "!OLD_PATH!;%WIN64_DIR%" >nul
    echo       已加入系统 PATH: %WIN64_DIR%
) else (
    echo       已在 PATH 中，跳过
)

echo [4/5] 清理旧的插件缓存...
set "CACHE=%APPDATA%\Blackmagic Design\DaVinci Resolve\Support\OFXPluginCacheV2.xml"
if exist "%CACHE%" (
    ren "%CACHE%" "OFXPluginCacheV2.xml.old" 2>nul
    echo       已清理缓存
) else (
    echo       无需清理（当前用户下无缓存）
)

echo [5/5] 检查 VC++ 运行库...
reg query "HKLM\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\X64" >nul 2>&1
if %errorlevel% neq 0 (
    echo       [警告] 未检测到 VC++ 2015-2022 x64 运行库！
    echo       插件极可能因缺少它而加载失败。
    echo       请下载安装: https://aka.ms/vs/17/release/vc_redist.x64.exe
    echo       安装后重新运行本脚本。
) else (
    echo       VC++ 运行库已安装
)

echo.
echo ================================================================
echo  完成！请重新启动达芬奇，然后在：
echo  设置 → 系统 → 视频插件 里查看 WB Beauty 状态
echo  应为 "Loaded Successfully"
echo ================================================================
echo.
pause
