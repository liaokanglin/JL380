@echo off
setlocal enabledelayedexpansion

:: 确保命令行代码页为 UTF-8（如果不需要中文输出可去掉）
chcp 65001 >nul

:: 定义源目录
set "sourceDir=.\ui_res"

:: 检查源目录是否存在
if not exist "%sourceDir%\" (
    echo [ERROR] source dir not exist: %sourceDir%
    exit /b 1
)

:: 遍历 ui_res 下的所有子文件夹
for /d %%D in ("%sourceDir%\*") do (
    set "subName=%%~nxD"

    :: 根据子文件夹名决定目标目录
    if /I "!subName!"=="flash" (
        set "targetDir=.\..\..\..\SDK\cpu\br33\tools\ui_lvgl_res"
    ) else (
        set "targetDir=.\..\..\..\SDK\cpu\br33\tools\!subName!"
    )

    echo ============================================
    echo Sub folder : !subName!
    echo Target dir : !targetDir!
    echo ============================================

    :: 创建目标目录
    if not exist "!targetDir!\" (
        mkdir "!targetDir!"
    ) else (
        del /q "!targetDir!\*.*" 2>nul
    )

    :: 递归列出子文件夹下所有文件（含子目录），扁平化复制
    echo Copying files...
    for /f "usebackq delims=" %%F in (`dir /s /b /a-d "%%D"`) do (
        if /I "%%~nxF"==".gitkeep" (
            echo Skip: %%F
        ) else (
            copy /y "%%F" "!targetDir!\" >nul
        )
    )
)

:: 定义动态页面原始的路径 C
set "dyn_SourceDir=.\dyn\page"
:: 定义动态页面目标存放的路径 D
set "dyn_targetDir=.\..\..\..\SDK\cpu\br33\tools\download\watch\"

:: 切换到SDK根目录，更新cbp文件
cd .\..\..\..\SDK
powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File update_cbp.ps1

exit /b 0