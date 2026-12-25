@echo off
setlocal
cd /d "%~dp0..\..\..\.."
set CC=C:\JL\pi32\bin\clang.exe
set CXX=C:\JL\pi32\bin\clang.exe
set AR=C:\JL\pi32\bin\pi32v2-lto-ar.exe
set LIB=cpu\br33\liba\ui_lv9_core.a
set RSP=%~dp0lvgl_flags_win.rsp
set RSP_CXX=%~dp0lvgl_cxx_flags_win.rsp

del /q "%LIB%" 2>nul

if not exist "cpu\br33\liba" mkdir "cpu\br33\liba"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\amap" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\amap"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\gltf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\gltf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\keypad_encoder" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\keypad_encoder"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\map" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\map"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\music" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\music"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\render" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\render"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\stress" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\stress"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\emoji" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\emoji"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\event" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\event"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\barcode" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\barcode"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\bmp" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\bmp"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gstreamer" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gstreamer"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libjpeg_turbo" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libjpeg_turbo"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libwebp" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libwebp"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\qrcode" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\qrcode"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tjpgd" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tjpgd"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gestures" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gestures"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfilter" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfilter"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfont" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfont"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\snapshot" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\snapshot"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\animimg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\animimg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arclabel" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arclabel"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\imagebutton" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\imagebutton"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\led" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\led"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\line" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\line"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\span" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\span"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinner" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinner"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tileview" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tileview"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\win" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\win"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\autofit" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\autofit"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bdf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bdf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bzip2" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bzip2"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cache" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cache"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cff" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cff"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cid" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cid"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\dlg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\dlg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gxvalid" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gxvalid"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gzip" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gzip"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\lzw" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\lzw"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\otvalid" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\otvalid"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pcf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pcf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pfr" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pfr"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psaux" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psaux"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pshinter" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pshinter"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psnames" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psnames"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\raster" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\raster"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sdf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sdf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sfnt" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sfnt"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\smooth" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\smooth"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\svg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\svg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\truetype" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\truetype"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type1" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type1"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type42" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type42"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\winfonts" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\winfonts"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\core" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\core"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\monkey" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\monkey"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\sysmon" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\sysmon"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\vg_lite_tvg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\vg_lite_tvg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\display" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\display"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\helium" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\helium"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\neon" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\neon"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\opengles" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\opengles"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sdl" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sdl"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\snapshot" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\snapshot"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\riscv_v" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\riscv_v"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\fb" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\fb"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ft81x" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ft81x"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ili9341" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ili9341"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\lcd" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\lcd"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nv3007" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nv3007"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nxp_elcdif" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nxp_elcdif"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\renesas_glcdc" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\renesas_glcdc"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7735" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7735"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7789" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7789"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7796" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7796"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st_ltdc" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st_ltdc"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\draw\eve" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\draw\eve"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\evdev" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\evdev"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\qnx" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\qnx"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\font" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\font"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\font\binfont_loader" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\font\binfont_loader"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\font\fmt_txt" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\font\fmt_txt"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\font\imgfont" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\font\imgfont"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\indev" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\indev"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_c3" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_c3"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\album" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\album"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\arcmenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\arcmenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\curvemenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\curvemenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gearmenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gearmenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gridmenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gridmenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imagemask" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imagemask"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imglist" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imglist"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\kaleidoscopemenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\kaleidoscopemenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\listmenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\listmenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\polygonmenu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\polygonmenu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\spectrum" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\spectrum"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\textprogress" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\textprogress"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\flex" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\flex"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\grid" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\grid"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bin_decoder" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bin_decoder"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bmp" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bmp"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\ffmpeg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\ffmpeg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gif" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gif"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_environment" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_environment"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\math" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\math"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gstreamer" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gstreamer"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libjpeg_turbo" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libjpeg_turbo"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libpng" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libpng"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libwebp" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libwebp"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lz4" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lz4"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\nanovg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\nanovg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rle" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rle"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rlottie" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rlottie"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tiny_ttf" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tiny_ttf"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLiteKernel" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLiteKernel"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\misc" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\misc"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\osal" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\osal"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\others\file_explorer" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\others\file_explorer"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\others\translation" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\others\translation"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\micropython" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\micropython"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\uefi" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\uefi"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\themes" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\themes"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\default" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\default"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\mono" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\mono"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\simple" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\simple"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\tick" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\tick"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\3dtexture" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\3dtexture"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\animimage" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\animimage"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arc" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arc"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arclabel" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arclabel"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\bar" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\bar"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\button" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\button"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\buttonmatrix" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\buttonmatrix"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\canvas" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\canvas"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\chart" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\chart"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\checkbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\checkbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\dropdown" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\dropdown"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\gif" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\gif"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\image" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\image"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\imagebutton" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\imagebutton"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\ime" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\ime"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\keyboard" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\keyboard"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\label" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\label"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\led" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\led"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\line" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\line"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\list" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\list"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\lottie" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\lottie"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\menu" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\menu"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\msgbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\msgbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\objx_templ" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\objx_templ"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\roller" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\roller"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\scale" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\scale"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\slider" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\slider"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\span" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\span"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinbox" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinbox"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinner" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinner"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\switch" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\switch"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\table" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\table"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tabview" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tabview"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\textarea" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\textarea"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tileview" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tileview"
if not exist "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\win" mkdir "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\win"

"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\amap\amap_canvas.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\amap\amap_canvas.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_avatar.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_avatar.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_argb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_argb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_rgb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_rgb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_12_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_12_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_14_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_14_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_16_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_16_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_18_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_18_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_20_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_20_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_24_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_24_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_26_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_26_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\benchmark\lv_demo_benchmark.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\lv_demo_benchmark.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\gltf\lv_demo_gltf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\gltf\lv_demo_gltf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\keypad_encoder\lv_demo_keypad_encoder.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\keypad_encoder\lv_demo_keypad_encoder.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\lv_demos.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\lv_demos.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\gps_driver.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\gps_driver.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\graph_tile.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\graph_tile.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\map_route.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_route.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\map_svg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_svg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\map_tiles.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_tiles.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\map_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\nav_guide.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\nav_guide.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\map\nav_hud.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\nav_hud.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_corner_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_corner_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_logo.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_logo.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top_large.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top_large.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\lv_demo_music.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\lv_demo_music_list.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music_list.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\music\lv_demo_music_main.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music_main.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_arc_bg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_arc_bg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888_premultiplied.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888_premultiplied.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_i1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_i1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_l8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_l8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565_swapped.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565_swapped.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565a8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565a8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_xrgb8888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_xrgb8888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\render\lv_demo_render.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\lv_demo_render.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\stress\lv_demo_stress.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\stress\lv_demo_stress.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\vector_graphic\assets\img_demo_vector_avatar.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\assets\img_demo_vector_avatar.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\vector_graphic\lv_demo_vector_graphic.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\lv_demo_vector_graphic.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\assets\img_clothes.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_clothes.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_avatar.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_avatar.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_needle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_needle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\assets\img_lvgl_logo.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_lvgl_logo.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_analytics.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_analytics.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_components.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_components.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_profile.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_profile.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_shop.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_shop.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_timeline_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_timeline_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\animimg001.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg001.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\animimg002.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg002.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\animimg003.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg003.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\emoji\img_emoji_F617.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\emoji\img_emoji_F617.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_caret_down.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_caret_down.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_argb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_argb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_indexed16.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_indexed16.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_rgb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_rgb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_hand.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_hand.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_multilang_like.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_multilang_like.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_skew_strip.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_skew_strip.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_star.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_star.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_svg_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_svg_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\img_transform_avatar_15.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_transform_avatar_15.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\imgbtn_left.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_left.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\imgbtn_mid.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_mid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\assets\imgbtn_right.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_right.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_bubble.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_bubble.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_button.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_button.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_click.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_click.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_draw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_draw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_streak.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_streak.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\event\lv_example_event_trickle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_trickle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\barcode\lv_example_barcode_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\barcode\lv_example_barcode_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\bmp\lv_example_bmp_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\bmp\lv_example_bmp_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gif\img_bulb_gif.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif\img_bulb_gif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gif\lv_example_gif_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif\lv_example_gif_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\gstreamer\lv_example_gstreamer_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gstreamer\lv_example_gstreamer_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\libjpeg_turbo\lv_example_libjpeg_turbo_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libjpeg_turbo\lv_example_libjpeg_turbo_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\libpng\img_png_demo.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng\img_png_demo.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\libpng\lv_example_libpng_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng\lv_example_libpng_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\libwebp\lv_example_libwebp_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libwebp\lv_example_libwebp_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\lodepng\img_wink_png.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng\img_wink_png.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\lodepng\lv_example_lodepng_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng\lv_example_lodepng_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\qrcode\lv_example_qrcode_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\qrcode\lv_example_qrcode_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_approve.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_approve.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\ubuntu_font.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\ubuntu_font.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\libs\tjpgd\lv_example_tjpgd_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tjpgd\lv_example_tjpgd_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gestures\lv_example_gestures.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gestures\lv_example_gestures.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\imgfilter\lv_example_image_filter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfilter\lv_example_image_filter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\imgfont\lv_example_imgfont_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfont\lv_example_imgfont_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\snapshot\lv_example_snapshot_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\snapshot\lv_example_snapshot_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_9.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_9.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_10.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_10.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_11.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_11.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_12.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_12.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_13.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_13.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_14.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_14.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_15.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_15.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_16.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_16.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_17.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_17.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_18.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_18.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_19.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_19.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_20.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_20.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_21.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_21.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\styles\lv_example_style_9.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_9.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\animimg\lv_example_animimg_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\animimg\lv_example_animimg_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\arclabel\lv_example_arclabel_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arclabel\lv_example_arclabel_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_10.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_10.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_11.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_11.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_12.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_12.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_9.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_9.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\imagebutton\lv_example_imagebutton_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\imagebutton\lv_example_imagebutton_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\led\lv_example_led_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\led\lv_example_led_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\line\lv_example_line_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\line\lv_example_line_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_approve.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_approve.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_10.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_10.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_11.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_11.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_12.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_12.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_5.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_6.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_7.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_7.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_9.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_9.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\span\lv_example_span_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\span\lv_example_span_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_beam.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_beam.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_dot.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_dot.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_glow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_glow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_ribbon.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_ribbon.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_synth.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_synth.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_wave.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_wave.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spinbox\lv_example_spinbox_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinbox\lv_example_spinbox_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\spinner\lv_example_spinner_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinner\lv_example_spinner_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\tileview\lv_example_tileview_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tileview\lv_example_tileview_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\examples\widgets\win\lv_example_win_1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\win\lv_example_win_1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\autofit\autofit.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\autofit\autofit.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftbase.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftbase.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftbitmap.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftbitmap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftdebug.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftdebug.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftglyph.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftglyph.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftinit.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftinit.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftmm.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftmm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftstroke.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftstroke.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\base\ftsystem.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftsystem.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\bdf\bdf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bdf\bdf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\bzip2\ftbzip2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bzip2\ftbzip2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\cache\ftcache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cache\ftcache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\cff\cff.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cff\cff.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\cid\type1cid.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cid\type1cid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\dlg\dlgwrap.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\dlg\dlgwrap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\gxvalid\gxvalid.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gxvalid\gxvalid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\gzip\ftgzip.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gzip\ftgzip.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\lzw\ftlzw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\lzw\ftlzw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\otvalid\otvalid.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\otvalid\otvalid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\pcf\pcf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pcf\pcf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\pfr\pfr.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pfr\pfr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\psaux\psaux.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psaux\psaux.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\pshinter\pshinter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pshinter\pshinter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\psnames\psnames.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psnames\psnames.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\raster\raster.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\raster\raster.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\sdf\sdf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sdf\sdf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\sfnt\sfnt.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sfnt\sfnt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\smooth\smooth.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\smooth\smooth.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\svg\svg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\svg\svg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\truetype\truetype.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\truetype\truetype.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\type1\type1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type1\type1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\type42\type42.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type42\type42.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\freetype\src\winfonts\winfnt.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\winfonts\winfnt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_group.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_group.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_class.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_class.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_draw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_draw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_event.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_event.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_id_builtin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_id_builtin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_pos.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_pos.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_property.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_property.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_scroll.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_scroll.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_style.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_style.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_style_gen.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_style_gen.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_obj_tree.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_tree.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_observer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_observer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\core\lv_refr.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_refr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\monkey\lv_monkey.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\monkey\lv_monkey.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\sysmon\lv_sysmon.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\sysmon\lv_sysmon.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_fs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_fs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_helpers.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_helpers.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev_gesture.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev_gesture.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\test\lv_test_screenshot_compare.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_screenshot_compare.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\debugging\vg_lite_tvg\vg_lite_matrix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\vg_lite_tvg\vg_lite_matrix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\display\lv_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\display\lv_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\convert\helium\lv_draw_buf_convert_helium.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\helium\lv_draw_buf_convert_helium.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\convert\lv_draw_buf_convert.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\lv_draw_buf_convert.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\convert\neon\lv_draw_buf_convert_neon.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\neon\lv_draw_buf_convert_neon.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_buf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_buf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_letter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_letter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_ram_g.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_ram_g.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\eve\lv_eve.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_eve.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\jpeg_hw_lock.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\jpeg_hw_lock.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_ball.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_ball.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_box_shadow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_box_shadow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_common.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_common.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_letter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_letter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_mask_rect.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_mask_rect.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_cube.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_cube.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon_reflection.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon_reflection.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_lrb_mirror.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_lrb_mirror.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_manager.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_manager.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vec.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vec.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_3d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_3d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_blur.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_blur.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_buf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_buf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_mask.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_mask.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_rect.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_rect.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_draw_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\lv_image_decoder.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_image_decoder.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_3d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_3d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_box_shadow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_box_shadow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_grad.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_grad.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_layer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_layer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_mask_rect.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_mask_rect.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_fbo_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_fbo_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_image_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_image_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_layer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_layer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_stm32_hal.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_stm32_hal.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_nema_gfx_path.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_nema_gfx_path.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_buf_g2d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_buf_g2d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_buf_map.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_buf_map.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_buf_pxp.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_buf_pxp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_layer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_layer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_cfg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_cfg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_osa.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_osa.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\opengles\lv_draw_opengles.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\opengles\lv_draw_opengles.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_mask_rectangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_mask_rectangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sdl\lv_draw_sdl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sdl\lv_draw_sdl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\snapshot\lv_snapshot.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\snapshot\lv_snapshot.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_a8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_a8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_al88.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_al88.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888_premultiplied.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888_premultiplied.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_i1.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_i1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_l8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_l8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565_swapped.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565_swapped.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb565.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb565.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\blend\riscv_v\lv_draw_sw_blend_riscv_v_to_rgb888.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\riscv_v\lv_draw_sw_blend_riscv_v_to_rgb888.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_blur.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_blur.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_box_shadow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_box_shadow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_grad.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_grad.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_letter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_letter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask_rect.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask_rect.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_transform.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_transform.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_buf_vg_lite.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_buf_vg_lite.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_border.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_border.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_box_shadow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_box_shadow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_fill.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_fill.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_img.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_img.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_layer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_layer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_mask_rect.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_mask_rect.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_triangle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_triangle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_vector.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_vector.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_bitmap_font_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_bitmap_font_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_decoder.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_decoder.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_grad.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_grad.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_math.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_math.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_path.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_path.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_pending.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_pending.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_stroke.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_stroke.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_common.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_common.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_egl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_egl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\fb\lv_linux_fbdev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\fb\lv_linux_fbdev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\ft81x\lv_ft81x.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ft81x\lv_ft81x.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\ili9341\lv_ili9341.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ili9341\lv_ili9341.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\lcd\lv_lcd_generic_mipi.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\lcd\lv_lcd_generic_mipi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\nv3007\lv_nv3007.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nv3007\lv_nv3007.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\nxp_elcdif\lv_nxp_elcdif.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nxp_elcdif\lv_nxp_elcdif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\renesas_glcdc\lv_renesas_glcdc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\renesas_glcdc\lv_renesas_glcdc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\st7735\lv_st7735.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7735\lv_st7735.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\st7789\lv_st7789.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7789\lv_st7789.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\st7796\lv_st7796.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7796\lv_st7796.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\display\st_ltdc\lv_st_ltdc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st_ltdc\lv_st_ltdc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\draw\eve\lv_draw_eve_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\draw\eve\lv_draw_eve_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\evdev\lv_evdev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\evdev\lv_evdev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\libinput\lv_libinput.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput\lv_libinput.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\libinput\lv_xkb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput\lv_xkb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_entry.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_entry.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_fbdev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_fbdev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_image_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_image_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_lcd.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_lcd.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_libuv.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_libuv.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_mouse.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_mouse.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_profiler.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_profiler.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_touchscreen.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_touchscreen.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\assets\lv_opengles_shader.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\assets\lv_opengles_shader.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\egl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\egl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gles2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gles2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_debug.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_debug.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_driver.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_driver.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_egl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_egl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_glfw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_glfw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_texture.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_texture.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_manager.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_manager.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_program.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_program.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\qnx\lv_qnx.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\qnx\lv_qnx.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_egl.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_egl.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_keyboard.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_keyboard.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mouse.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mouse.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mousewheel.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mousewheel.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_sw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_sw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_texture.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_texture.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_window.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_window.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_context.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_context.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_keyboard.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_keyboard.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_pointer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_pointer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_touch.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_touch.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_private.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_private.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wayland.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wayland.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_egl_backend.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_egl_backend.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_g2d_backend.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_g2d_backend.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_keyboard.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_keyboard.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_pointer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_pointer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_seat.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_seat.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_shm_backend.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_shm_backend.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_touch.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_touch.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_window.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_window.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_xdg_shell.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_xdg_shell.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_context.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_context.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_input.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_input.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_display.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_display.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_input.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_input.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\binfont_loader\lv_binfont_loader.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\binfont_loader\lv_binfont_loader.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\fmt_txt\lv_font_fmt_txt.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\fmt_txt\lv_font_fmt_txt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager_recycle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager_recycle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\imgfont\lv_imgfont.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\imgfont\lv_imgfont.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_dejavu_16_persian_hebrew.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_dejavu_16_persian_hebrew.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_10.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_10.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_12.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_12.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14_aligned.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14_aligned.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_16.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_16.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_18.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_18.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_20.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_20.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_22.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_22.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_24.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_24.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_26.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_26.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28_compressed.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28_compressed.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_30.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_30.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_32.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_32.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_34.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_34.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_36.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_36.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_38.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_38.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_40.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_40.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_42.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_42.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_44.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_44.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_46.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_46.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_48.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_48.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_14_cjk.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_14_cjk.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_16_cjk.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_16_cjk.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_unscii_16.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_unscii_16.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\font\lv_font_unscii_8.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_unscii_8.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\indev\lv_gridnav.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_gridnav.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\indev\lv_indev.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\indev\lv_indev_gesture.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev_gesture.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\indev\lv_indev_scroll.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev_scroll.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\bind.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\bind.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\control.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\control.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_reader.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_reader.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\event.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\event.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\gui_parse_dyn.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\gui_parse_dyn.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\prop.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\prop.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_font.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_font.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\style.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\style.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_manager.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_manager.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_stack.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_stack.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_switch.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_switch.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\common\jl_common.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\jl_common.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\jl_extra.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\jl_extra.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_font_loader_jl_bin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_font_loader_jl_bin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_bin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_bin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_image_convert.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_image_convert.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_c3\jl_c3.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_c3\jl_c3.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_attention.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_attention.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_back.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_back.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_bounce.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_bounce.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_fade.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_fade.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_global.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_global.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_internal.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_internal.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_rotate.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_rotate.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_sliding.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_sliding.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_specials.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_specials.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_zooming.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_zooming.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\album\lv_album.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\album\lv_album.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\arcmenu\lv_arcmenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\arcmenu\lv_arcmenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\curvemenu\lv_curvemenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\curvemenu\lv_curvemenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gearmenu\lv_geramenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gearmenu\lv_geramenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gridmenu\lv_gridmenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gridmenu\lv_gridmenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imagemask\lv_imagemask.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imagemask\lv_imagemask.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imglist\lv_imglist.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imglist\lv_imglist.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\jlgifdec.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\jlgifdec.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\lv_jlgif.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\lv_jlgif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\kaleidoscopemenu\lv_kaleidoscopemenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\kaleidoscopemenu\lv_kaleidoscopemenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\listmenu\lv_listmenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\listmenu\lv_listmenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\polygonmenu\lv_polygonmenu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\polygonmenu\lv_polygonmenu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\spectrum\lv_spectrum.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\spectrum\lv_spectrum.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\extra\widgets\textprogress\lv_textprogress.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\textprogress\lv_textprogress.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\jieli\lv_jieli.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\lv_jieli.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\layouts\flex\lv_flex.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\flex\lv_flex.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\layouts\grid\lv_grid.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\grid\lv_grid.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\layouts\lv_layout.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\lv_layout.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_commands.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_commands.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_supplemental.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_supplemental.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\barcode\code128.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode\code128.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\barcode\lv_barcode.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode\lv_barcode.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\bin_decoder\lv_bin_decoder.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bin_decoder\lv_bin_decoder.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\bmp\lv_bmp.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bmp\lv_bmp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\ffmpeg\lv_ffmpeg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\ffmpeg\lv_ffmpeg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_glyph.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_glyph.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_outline.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_outline.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\freetype\lv_ftsystem.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_ftsystem.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\frogfs\src\decomp_raw.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src\decomp_raw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\frogfs\src\frogfs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src\frogfs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_cbfs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_cbfs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_fatfs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_fatfs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_frogfs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_frogfs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_littlefs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_littlefs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_memfs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_memfs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_posix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_posix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_stdio.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_stdio.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_uefi.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_uefi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_win32.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_win32.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gif\gif.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gif\gif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gltf\gltf_environment\lv_gltf_ibl_sampler.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_environment\lv_gltf_ibl_sampler.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\chromatic.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\chromatic.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\lv_gltf_view_shader.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\lv_gltf_view_shader.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gltf\math\lv_3dmath.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\math\lv_3dmath.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\gstreamer\lv_gstreamer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gstreamer\lv_gstreamer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\libjpeg_turbo\lv_libjpeg_turbo.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libjpeg_turbo\lv_libjpeg_turbo.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\libpng\lv_libpng.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libpng\lv_libpng.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\libwebp\lv_libwebp.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libwebp\lv_libwebp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\lodepng\lodepng.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng\lodepng.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\lodepng\lv_lodepng.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng\lv_lodepng.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\lz4\lz4.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lz4\lz4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\nanovg\nanovg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\nanovg\nanovg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\qrcode\lv_qrcode.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode\lv_qrcode.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\qrcode\qrcodegen.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode\qrcodegen.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\rle\lv_rle.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rle\lv_rle.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\rlottie\lv_rlottie.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rlottie\lv_rlottie.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\svg\lv_svg.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_decoder.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_decoder.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_parser.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_parser.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_render.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_render.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_token.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_token.c.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAccessor.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAccessor.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAnimation.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAnimation.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCanvas.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCanvas.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCapi.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCapi.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCompressor.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCompressor.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgFill.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgFill.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgGlCanvas.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgGlCanvas.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgInitializer.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgInitializer.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLoader.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLoader.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieAnimation.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieAnimation.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieBuilder.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieBuilder.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieExpressions.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieExpressions.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieInterpolator.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieInterpolator.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieLoader.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieLoader.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModel.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModel.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModifier.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModifier.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParser.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParser.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParserHandler.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParserHandler.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgMath.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgMath.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPaint.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPaint.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPicture.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPicture.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRawLoader.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRawLoader.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRender.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRender.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSaver.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSaver.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgScene.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgScene.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgShape.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgShape.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgStr.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgStr.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwCanvas.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwCanvas.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwFill.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwFill.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwImage.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwImage.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMath.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMath.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMemPool.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMemPool.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwPostEffect.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwPostEffect.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRaster.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRaster.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRenderer.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRenderer.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRle.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRle.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwShape.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwShape.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwStroke.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwStroke.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgTaskScheduler.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgTaskScheduler.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgText.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgText.cpp.o"
if errorlevel 1 goto :failed
"%CXX%" @"%RSP_CXX%" -c "apps\common\ui\lvgl_v9\src\libs\thorvg\tvgWgCanvas.cpp" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgWgCanvas.cpp.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\tiny_ttf\lv_tiny_ttf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tiny_ttf\lv_tiny_ttf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\tjpgd\lv_tjpgd.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd\lv_tjpgd.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\tjpgd\tjpgd.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd\tjpgd.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_matrix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_matrix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_path.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_path.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_stroke.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_stroke.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLiteKernel\vg_lite_kernel.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLiteKernel\vg_lite_kernel.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\lv_vg_lite_hal.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\lv_vg_lite_hal.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\vg_lite_os.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\vg_lite_os.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\lv_init.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\lv_init.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_ll.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_ll.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_rb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_rb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_sc_da.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_sc_da.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_header_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_header_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\lv_cache.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\lv_cache.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\cache\lv_cache_entry.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\lv_cache_entry.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_anim.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_anim.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_anim_timeline.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_anim_timeline.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_area.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_area.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_array.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_array.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_async.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_async.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_bidi.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_bidi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_circle_buf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_circle_buf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_color.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_color.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_color_op.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_color_op.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_event.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_event.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_fs.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_fs.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_grad.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_grad.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_iter.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_iter.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_ll.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_ll.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_log.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_log.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_lru.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_lru.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_math.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_math.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_matrix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_matrix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_palette.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_palette.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_pending.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_pending.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin_posix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin_posix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_rb.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_rb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_style.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_style.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_style_gen.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_style_gen.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_templ.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_templ.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_text.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_text.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_text_ap.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_text_ap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_timer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_timer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_tree.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_tree.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\misc\lv_utils.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_cmsis_rtos2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_cmsis_rtos2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_freertos.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_freertos.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_linux.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_linux.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_mqx.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_mqx.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_os.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_os_jieli.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os_jieli.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_os_none.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os_none.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_pthread.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_pthread.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_rtthread.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_rtthread.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_sdl2.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_sdl2.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\osal\lv_windows.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_windows.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\others\file_explorer\lv_file_explorer.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\others\file_explorer\lv_file_explorer.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment_manager.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment_manager.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\others\translation\lv_translation.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\others\translation\lv_translation.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_mem_core_builtin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_mem_core_builtin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_sprintf_builtin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_sprintf_builtin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_string_builtin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_string_builtin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_tlsf.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_tlsf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\clib\lv_mem_core_clib.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_mem_core_clib.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\clib\lv_sprintf_clib.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_sprintf_clib.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\clib\lv_string_clib.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_string_clib.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\lv_mem.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\lv_mem.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\micropython\lv_mem_core_micropython.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\micropython\lv_mem_core_micropython.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_mem_core_rtthread.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_mem_core_rtthread.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_sprintf_rtthread.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_sprintf_rtthread.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_string_rtthread.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_string_rtthread.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\stdlib\uefi\lv_mem_core_uefi.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\uefi\lv_mem_core_uefi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\themes\default\lv_theme_default.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\default\lv_theme_default.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\themes\lv_theme.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\lv_theme.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\themes\mono\lv_theme_mono.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\mono\lv_theme_mono.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\themes\simple\lv_theme_simple.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\simple\lv_theme_simple.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\tick\lv_tick.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\tick\lv_tick.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\3dtexture\lv_3dtexture.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\3dtexture\lv_3dtexture.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\animimage\lv_animimage.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\animimage\lv_animimage.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\arc\lv_arc.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arc\lv_arc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\arclabel\lv_arclabel.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arclabel\lv_arclabel.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\bar\lv_bar.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\bar\lv_bar.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\button\lv_button.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\button\lv_button.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\buttonmatrix\lv_buttonmatrix.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\buttonmatrix\lv_buttonmatrix.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_chinese.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_chinese.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_arrow.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_arrow.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_dropdown.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_dropdown.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\canvas\lv_canvas.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\canvas\lv_canvas.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\chart\lv_chart.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\chart\lv_chart.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\checkbox\lv_checkbox.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\checkbox\lv_checkbox.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\dropdown\lv_dropdown.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\dropdown\lv_dropdown.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\gif\lv_gif.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\gif\lv_gif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\image\lv_image.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\image\lv_image.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\imagebutton\lv_imagebutton.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\imagebutton\lv_imagebutton.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\ime\lv_ime_pinyin.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\ime\lv_ime_pinyin.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\keyboard\lv_keyboard.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\keyboard\lv_keyboard.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\label\lv_label.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\label\lv_label.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\led\lv_led.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\led\lv_led.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\line\lv_line.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\line\lv_line.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\list\lv_list.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\list\lv_list.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\lottie\lv_lottie.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\lottie\lv_lottie.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\menu\lv_menu.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\menu\lv_menu.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\msgbox\lv_msgbox.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\msgbox\lv_msgbox.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\objx_templ\lv_objx_templ.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\objx_templ\lv_objx_templ.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_animimage_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_animimage_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_arc_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_arc_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_bar_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_bar_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_buttonmatrix_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_buttonmatrix_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_chart_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_chart_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_checkbox_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_checkbox_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_dropdown_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_dropdown_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_image_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_image_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_keyboard_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_keyboard_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_label_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_label_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_led_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_led_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_line_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_line_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_menu_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_menu_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_obj_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_obj_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_roller_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_roller_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_scale_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_scale_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_slider_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_slider_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_span_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_span_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_spinbox_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_spinbox_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_spinner_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_spinner_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_style_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_style_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_switch_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_switch_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_table_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_table_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_tabview_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_tabview_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\property\lv_textarea_properties.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_textarea_properties.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\roller\lv_roller.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\roller\lv_roller.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\scale\lv_scale.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\scale\lv_scale.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\slider\lv_slider.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\slider\lv_slider.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\span\lv_span.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\span\lv_span.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\spinbox\lv_spinbox.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinbox\lv_spinbox.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\spinner\lv_spinner.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinner\lv_spinner.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\switch\lv_switch.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\switch\lv_switch.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\table\lv_table.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\table\lv_table.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\tabview\lv_tabview.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tabview\lv_tabview.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\textarea\lv_textarea.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\textarea\lv_textarea.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\tileview\lv_tileview.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tileview\lv_tileview.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\ui\lvgl_v9\src\widgets\win\lv_win.c" -o "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\win\lv_win.c.o"
if errorlevel 1 goto :failed

"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\demos\amap\amap_canvas.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_avatar.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_argb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\img_benchmark_lvgl_logo_rgb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_12_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_14_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_16_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_18_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_20_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_24_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\assets\lv_font_benchmark_montserrat_26_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\benchmark\lv_demo_benchmark.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\gltf\lv_demo_gltf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\keypad_encoder\lv_demo_keypad_encoder.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\lv_demos.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\gps_driver.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\graph_tile.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_route.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_svg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_tiles.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\map_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\nav_guide.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\map\nav_hud.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_corner_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_pause_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_list_play_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_loop_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_next_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_pause_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_play_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_prev_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_btn_rnd_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_left_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_corner_right_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_1_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_2_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_cover_3_large.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_1_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_2_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_3_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_icon_4_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_list_border_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_logo.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_slider_knob_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_bottom_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\assets\img_lv_demo_music_wave_top_large.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music_list.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\music\lv_demo_music_main.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_arc_bg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_argb8888_premultiplied.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_i1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_l8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565_swapped.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb565a8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_rgb888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\assets\img_render_lvgl_logo_xrgb8888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\render\lv_demo_render.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\stress\lv_demo_stress.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\assets\img_demo_vector_avatar.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\vector_graphic\lv_demo_vector_graphic.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_clothes.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_avatar.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_demo_widgets_needle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\assets\img_lvgl_logo.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_analytics.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_components.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_profile.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\demos\widgets\lv_demo_widgets_shop.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\anim\lv_example_anim_timeline_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg001.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg002.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\animimg003.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\emoji\img_emoji_F617.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_caret_down.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_argb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_indexed16.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_cogwheel_rgb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_hand.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_multilang_like.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_skew_strip.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_star.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_svg_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\img_transform_avatar_15.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_left.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_mid.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\assets\imgbtn_right.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_bubble.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_button.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_click.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_draw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_streak.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\event\lv_example_event_trickle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\get_started\lv_example_get_started_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\grad\lv_example_grad_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\flex\lv_example_flex_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\layouts\grid\lv_example_grid_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\barcode\lv_example_barcode_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\bmp\lv_example_bmp_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\ffmpeg\lv_example_ffmpeg_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\freetype\lv_example_freetype_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif\img_bulb_gif.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gif\lv_example_gif_1.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gltf\lv_example_gltf_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\gstreamer\lv_example_gstreamer_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libjpeg_turbo\lv_example_libjpeg_turbo_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng\img_png_demo.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libpng\lv_example_libpng_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\libwebp\lv_example_libwebp_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng\img_wink_png.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\lodepng\lv_example_lodepng_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\qrcode\lv_example_qrcode_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\rlottie\lv_example_rlottie_approve.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\svg\lv_example_svg_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\lv_example_tiny_ttf_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tiny_ttf\ubuntu_font.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\libs\tjpgd\lv_example_tjpgd_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\file_explorer\lv_example_file_explorer_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\font_manager\lv_example_font_manager_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\fragment\lv_example_fragment_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gestures\lv_example_gestures.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\gridnav\lv_example_gridnav_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\ime\lv_example_ime_pinyin_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfilter\lv_example_image_filter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\imgfont\lv_example_imgfont_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\monkey\lv_example_monkey_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\observer\lv_example_observer_7.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\snapshot\lv_example_snapshot_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\others\translation\lv_example_translation_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\scroll\lv_example_scroll_9.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_10.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_11.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_12.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_13.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_14.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_15.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_16.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_17.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_18.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_19.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_20.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_21.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\styles\lv_example_style_9.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\animimg\lv_example_animimg_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arc\lv_example_arc_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\arclabel\lv_example_arclabel_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\bar\lv_example_bar_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\button\lv_example_button_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_2.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\buttonmatrix\lv_example_buttonmatrix_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\calendar\lv_example_calendar_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_10.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_11.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_12.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\canvas\lv_example_canvas_9.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\chart\lv_example_chart_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\checkbox\lv_example_checkbox_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\dropdown\lv_example_dropdown_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\image\lv_example_image_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\imagebutton\lv_example_imagebutton_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\keyboard\lv_example_keyboard_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\label\lv_example_label_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\led\lv_example_led_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\line\lv_example_line_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\list\lv_example_list_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_2.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\lottie\lv_example_lottie_approve.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\menu\lv_example_menu_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\msgbox\lv_example_msgbox_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\roller\lv_example_roller_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_10.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_11.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_12.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_5.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_6.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_7.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\scale\lv_example_scale_9.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\slider\lv_example_slider_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\span\lv_example_span_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_beam.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_dot.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_glow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_ribbon.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_synth.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spectrum\lv_example_spectrum_wave.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinbox\lv_example_spinbox_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\spinner\lv_example_spinner_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\switch\lv_example_switch_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\table\lv_example_table_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tabview\lv_example_tabview_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\textarea\lv_example_textarea_4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\tileview\lv_example_tileview_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\examples\widgets\win\lv_example_win_1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\autofit\autofit.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftbase.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftbitmap.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftdebug.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftglyph.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftinit.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftmm.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftstroke.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\base\ftsystem.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bdf\bdf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\bzip2\ftbzip2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cache\ftcache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cff\cff.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\cid\type1cid.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\dlg\dlgwrap.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gxvalid\gxvalid.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\gzip\ftgzip.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\lzw\ftlzw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\otvalid\otvalid.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pcf\pcf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pfr\pfr.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psaux\psaux.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\pshinter\pshinter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\psnames\psnames.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\raster\raster.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sdf\sdf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\sfnt\sfnt.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\smooth\smooth.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\svg\svg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\truetype\truetype.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type1\type1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\type42\type42.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\freetype\src\winfonts\winfnt.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_group.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_class.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_draw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_event.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_id_builtin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_pos.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_property.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_scroll.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_style.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_style_gen.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_obj_tree.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_observer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\core\lv_refr.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\monkey\lv_monkey.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\sysmon\lv_sysmon.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_fs.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_helpers.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_indev_gesture.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\test\lv_test_screenshot_compare.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\debugging\vg_lite_tvg\vg_lite_matrix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\display\lv_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\helium\lv_draw_buf_convert_helium.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\lv_draw_buf_convert.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\convert\neon\lv_draw_buf_convert_neon.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\dma2d\lv_draw_dma2d_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_buf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\espressif\ppa\lv_draw_ppa_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_letter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_ram_g.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_draw_eve_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\eve\lv_eve.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\jpeg_hw_lock.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_ball.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_box_shadow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_common.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_letter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_mask_rect.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_cube.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_hexagon_reflection.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_lrb_mirror.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_page_effect_manager.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vec.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\jlgpu\lv_draw_jlgpu_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_3d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_blur.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_buf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_image.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_mask.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_rect.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_draw_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\lv_image_decoder.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_3d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_box_shadow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_grad.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_layer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_mask_rect.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_draw_nanovg_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_fbo_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_image_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nanovg\lv_nanovg_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_layer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_stm32_hal.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_draw_nema_gfx_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nema_gfx\lv_nema_gfx_path.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_buf_g2d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_draw_g2d_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_buf_map.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\g2d\lv_g2d_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_buf_pxp.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_draw_pxp_layer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_cfg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_osa.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\nxp\pxp\lv_pxp_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\opengles\lv_draw_opengles.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_mask_rectangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\renesas\dave2d\lv_draw_dave2d_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sdl\lv_draw_sdl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\snapshot\lv_snapshot.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_a8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_al88.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_argb8888_premultiplied.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_i1.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_l8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb565_swapped.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\lv_draw_sw_blend_to_rgb888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb565.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\neon\lv_draw_sw_blend_neon_to_rgb888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\blend\riscv_v\lv_draw_sw_blend_riscv_v_to_rgb888.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_blur.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_box_shadow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_grad.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_img.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_letter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_mask_rect.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_transform.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\sw\lv_draw_sw_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_buf_vg_lite.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_border.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_box_shadow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_fill.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_img.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_layer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_mask_rect.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_triangle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_draw_vg_lite_vector.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_bitmap_font_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_decoder.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_grad.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_math.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_path.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_pending.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_stroke.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\draw\vg_lite\lv_vg_lite_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_common.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\drm\lv_linux_drm_egl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\fb\lv_linux_fbdev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ft81x\lv_ft81x.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\ili9341\lv_ili9341.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\lcd\lv_lcd_generic_mipi.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nv3007\lv_nv3007.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\nxp_elcdif\lv_nxp_elcdif.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\renesas_glcdc\lv_renesas_glcdc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7735\lv_st7735.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7789\lv_st7789.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st7796\lv_st7796.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\display\st_ltdc\lv_st_ltdc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\draw\eve\lv_draw_eve_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\evdev\lv_evdev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput\lv_libinput.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\libinput\lv_xkb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_entry.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_fbdev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_image_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_lcd.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_libuv.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_mouse.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_profiler.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\nuttx\lv_nuttx_touchscreen.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\assets\lv_opengles_shader.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\egl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\glad\src\gles2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_debug.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_driver.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_egl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_glfw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\lv_opengles_texture.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_manager.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\opengles\opengl_shader\lv_opengl_shader_program.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\qnx\lv_qnx.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_egl.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_keyboard.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mouse.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_mousewheel.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_sw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_texture.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\sdl\lv_sdl_window.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_context.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_keyboard.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_pointer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_indev_touch.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\uefi\lv_uefi_private.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wayland.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_egl_backend.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_g2d_backend.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_keyboard.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_pointer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_seat.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_shm_backend.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_touch.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_window.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\wayland\lv_wl_xdg_shell.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_context.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\windows\lv_windows_input.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_display.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\drivers\x11\lv_x11_input.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\binfont_loader\lv_binfont_loader.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\fmt_txt\lv_font_fmt_txt.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\font_manager\lv_font_manager_recycle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\imgfont\lv_imgfont.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_dejavu_16_persian_hebrew.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_10.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_12.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_14_aligned.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_16.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_18.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_20.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_22.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_24.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_26.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_28_compressed.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_30.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_32.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_34.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_36.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_38.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_40.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_42.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_44.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_46.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_48.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_montserrat_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_14_cjk.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_source_han_sans_sc_16_cjk.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_unscii_16.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\font\lv_font_unscii_8.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_gridnav.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev_gesture.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\indev\lv_indev_scroll.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\bind.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\control.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_reader.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\dyn_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\event.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\gui_parse_dyn.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\prop.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_font.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\res_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\dyn\style.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_manager.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_stack.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\gui\scr\gui_scr_switch.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\common\jl_common.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\jl_extra.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_font_loader_jl_bin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_bin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_bin\lv_jl_image_convert.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\libs\jl_c3\jl_c3.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_attention.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_back.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_bounce.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_fade.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_global.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_internal.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_rotate.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_sliding.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_specials.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\others\anim_effect\lv_anim_effect_zooming.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\album\lv_album.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\arcmenu\lv_arcmenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\curvemenu\lv_curvemenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gearmenu\lv_geramenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\gridmenu\lv_gridmenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imagemask\lv_imagemask.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\imglist\lv_imglist.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\jlgifdec.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\jlgif\lv_jlgif.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\kaleidoscopemenu\lv_kaleidoscopemenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\listmenu\lv_listmenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\polygonmenu\lv_polygonmenu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\spectrum\lv_spectrum.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\extra\widgets\textprogress\lv_textprogress.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\jieli\lv_jieli.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\flex\lv_flex.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\grid\lv_grid.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\layouts\lv_layout.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_commands.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\FT800-FT813\EVE_supplemental.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode\code128.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\barcode\lv_barcode.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bin_decoder\lv_bin_decoder.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\bmp\lv_bmp.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\ffmpeg\lv_ffmpeg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_glyph.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_freetype_outline.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\freetype\lv_ftsystem.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src\decomp_raw.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\frogfs\src\frogfs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_cbfs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_fatfs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_frogfs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_littlefs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_memfs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_posix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_stdio.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_uefi.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\fsdrv\lv_fs_win32.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gif\gif.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_environment\lv_gltf_ibl_sampler.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\chromatic.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\gltf_view\assets\lv_gltf_view_shader.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gltf\math\lv_3dmath.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\gstreamer\lv_gstreamer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libjpeg_turbo\lv_libjpeg_turbo.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libpng\lv_libpng.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\libwebp\lv_libwebp.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng\lodepng.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lodepng\lv_lodepng.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\lz4\lz4.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\nanovg\nanovg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode\lv_qrcode.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\qrcode\qrcodegen.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rle\lv_rle.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\rlottie\lv_rlottie.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_decoder.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_parser.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_render.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\svg\lv_svg_token.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAccessor.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgAnimation.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCanvas.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCapi.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgCompressor.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgFill.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgGlCanvas.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgInitializer.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLoader.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieAnimation.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieBuilder.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieExpressions.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieInterpolator.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieLoader.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModel.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieModifier.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParser.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgLottieParserHandler.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgMath.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPaint.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgPicture.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRawLoader.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgRender.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSaver.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgScene.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgShape.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgStr.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwCanvas.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwFill.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwImage.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMath.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwMemPool.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwPostEffect.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRaster.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRenderer.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwRle.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwShape.cpp.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgSwStroke.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgTaskScheduler.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgText.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\thorvg\tvgWgCanvas.cpp.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tiny_ttf\lv_tiny_ttf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd\lv_tjpgd.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\tjpgd\tjpgd.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_matrix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_path.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLite\vg_lite_stroke.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\VGLiteKernel\vg_lite_kernel.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\lv_vg_lite_hal.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\libs\vg_lite_driver\lv_vg_lite_hal\vg_lite_os.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\lv_init.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_ll.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_lru_rb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\class\lv_cache_sc_da.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\instance\lv_image_header_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\lv_cache.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\cache\lv_cache_entry.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_anim.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_anim_timeline.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_area.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_array.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_async.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_bidi.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_circle_buf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_color.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_color_op.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_event.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_fs.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_grad.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_iter.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_ll.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_log.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_lru.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_math.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_matrix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_palette.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_pending.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_profiler_builtin_posix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_rb.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_style.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_style_gen.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_templ.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_text.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_text_ap.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_timer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_tree.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\misc\lv_utils.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_cmsis_rtos2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_freertos.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_linux.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_mqx.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os_jieli.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_os_none.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_pthread.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_rtthread.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_sdl2.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\osal\lv_windows.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\others\file_explorer\lv_file_explorer.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\others\fragment\lv_fragment_manager.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\others\translation\lv_translation.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_mem_core_builtin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_sprintf_builtin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_string_builtin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\builtin\lv_tlsf.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_mem_core_clib.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_sprintf_clib.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\clib\lv_string_clib.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\lv_mem.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\micropython\lv_mem_core_micropython.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_mem_core_rtthread.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_sprintf_rtthread.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\rtthread\lv_string_rtthread.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\stdlib\uefi\lv_mem_core_uefi.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\default\lv_theme_default.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\lv_theme.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\mono\lv_theme_mono.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\themes\simple\lv_theme_simple.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\tick\lv_tick.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\3dtexture\lv_3dtexture.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\animimage\lv_animimage.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arc\lv_arc.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\arclabel\lv_arclabel.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\bar\lv_bar.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\button\lv_button.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\buttonmatrix\lv_buttonmatrix.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_chinese.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_arrow.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\calendar\lv_calendar_header_dropdown.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\canvas\lv_canvas.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\chart\lv_chart.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\checkbox\lv_checkbox.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\dropdown\lv_dropdown.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\gif\lv_gif.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\image\lv_image.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\imagebutton\lv_imagebutton.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\ime\lv_ime_pinyin.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\keyboard\lv_keyboard.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\label\lv_label.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\led\lv_led.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\line\lv_line.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\list\lv_list.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\lottie\lv_lottie.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\menu\lv_menu.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\msgbox\lv_msgbox.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\objx_templ\lv_objx_templ.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_animimage_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_arc_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_bar_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_buttonmatrix_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_chart_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_checkbox_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_dropdown_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_image_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_keyboard_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_label_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_led_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_line_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_menu_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_obj_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_roller_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_scale_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_slider_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_span_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_spinbox_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_spinner_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_style_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_switch_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_table_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_tabview_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\property\lv_textarea_properties.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\roller\lv_roller.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\scale\lv_scale.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\slider\lv_slider.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\span\lv_span.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinbox\lv_spinbox.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\spinner\lv_spinner.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\switch\lv_switch.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\table\lv_table.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tabview\lv_tabview.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\textarea\lv_textarea.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\tileview\lv_tileview.c.o" "obj\lvgl\apps\common\ui\lvgl_v9\src\widgets\win\lv_win.c.o"
if errorlevel 1 goto :failed
"%AR%" -s "%LIB%"
if errorlevel 1 goto :failed

echo Library rebuilt: "%LIB%"
exit /b 0
:failed
echo ERROR: library build failed.
exit /b 1
