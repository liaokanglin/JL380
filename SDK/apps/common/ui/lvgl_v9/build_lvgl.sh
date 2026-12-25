#!/bin/sh
# 由 tools/export_src_lib.py 生成,用于在导出包内做干净环境自检。
set -e
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
cd "$SCRIPT_DIR/../../../.."
CC="${CC:-/opt/reltool/pi32v2/bin/clang}"
CXX="${CXX:-/opt/reltool/pi32v2/bin/clang}"
AR="${AR:-/opt/pi32v2/bin/lto-ar}"
LIB="cpu/br33/liba/ui_lv9_core.a"
RSP="$SCRIPT_DIR/lvgl_flags.rsp"
RSP_CXX="$SCRIPT_DIR/lvgl_cxx_flags.rsp"

mkdir -p "$(dirname "cpu/br33/liba/ui_lv9_core.a")"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/amap/amap_canvas.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/amap/amap_canvas.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/amap/amap_canvas.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_avatar.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_avatar.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_avatar.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_argb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_argb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_argb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_rgb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_rgb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_rgb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_12_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_12_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_12_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_14_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_14_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_14_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_16_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_16_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_16_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_18_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_18_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_18_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_20_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_20_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_20_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_24_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_24_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_24_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_26_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_26_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_26_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/lv_demo_benchmark.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/benchmark/lv_demo_benchmark.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/lv_demo_benchmark.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/gltf/lv_demo_gltf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/gltf/lv_demo_gltf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/gltf/lv_demo_gltf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/keypad_encoder/lv_demo_keypad_encoder.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/keypad_encoder/lv_demo_keypad_encoder.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/keypad_encoder/lv_demo_keypad_encoder.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/lv_demos.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/lv_demos.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/lv_demos.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/gps_driver.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/gps_driver.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/gps_driver.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/graph_tile.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/graph_tile.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/graph_tile.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_route.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/map_route.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_route.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_svg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/map_svg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_svg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_tiles.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/map_tiles.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_tiles.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/map_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_guide.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/nav_guide.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_guide.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_hud.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/map/nav_hud.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_hud.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_corner_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_corner_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_corner_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_logo.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_logo.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_logo.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top_large.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top_large.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top_large.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/lv_demo_music.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_list.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/lv_demo_music_list.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_list.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_main.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/music/lv_demo_music_main.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_main.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_arc_bg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_arc_bg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_arc_bg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888_premultiplied.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888_premultiplied.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888_premultiplied.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_i1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_i1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_i1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_l8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_l8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_l8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565_swapped.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565_swapped.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565_swapped.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565a8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565a8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565a8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_xrgb8888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_xrgb8888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_xrgb8888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/lv_demo_render.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/render/lv_demo_render.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/lv_demo_render.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/stress/lv_demo_stress.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/stress/lv_demo_stress.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/stress/lv_demo_stress.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/assets/img_demo_vector_avatar.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/vector_graphic/assets/img_demo_vector_avatar.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/assets/img_demo_vector_avatar.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/lv_demo_vector_graphic.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/vector_graphic/lv_demo_vector_graphic.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/lv_demo_vector_graphic.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_clothes.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/assets/img_clothes.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_clothes.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_avatar.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_avatar.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_avatar.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_needle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_needle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_needle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_lvgl_logo.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/assets/img_lvgl_logo.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_lvgl_logo.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_analytics.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_analytics.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_analytics.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_components.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_components.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_components.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_profile.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_profile.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_profile.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_shop.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_shop.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_shop.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_timeline_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_timeline_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_timeline_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg001.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/animimg001.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg001.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg002.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/animimg002.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg002.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg003.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/animimg003.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg003.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/emoji/img_emoji_F617.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/emoji/img_emoji_F617.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/emoji/img_emoji_F617.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_caret_down.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_caret_down.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_caret_down.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_argb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_argb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_argb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_indexed16.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_indexed16.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_indexed16.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_rgb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_rgb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_rgb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_hand.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_hand.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_hand.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_multilang_like.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_multilang_like.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_multilang_like.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_skew_strip.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_skew_strip.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_skew_strip.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_star.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_star.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_star.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_svg_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_svg_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_svg_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_transform_avatar_15.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/img_transform_avatar_15.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_transform_avatar_15.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_left.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/imgbtn_left.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_left.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_mid.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/imgbtn_mid.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_mid.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_right.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/assets/imgbtn_right.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_right.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_bubble.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_bubble.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_bubble.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_button.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_button.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_button.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_click.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_click.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_click.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_draw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_draw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_draw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_streak.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_streak.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_streak.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_trickle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/event/lv_example_event_trickle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_trickle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/barcode/lv_example_barcode_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/barcode/lv_example_barcode_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/barcode/lv_example_barcode_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/bmp/lv_example_bmp_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/bmp/lv_example_bmp_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/bmp/lv_example_bmp_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/img_bulb_gif.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gif/img_bulb_gif.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/img_bulb_gif.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/lv_example_gif_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gif/lv_example_gif_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/lv_example_gif_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gstreamer/lv_example_gstreamer_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/gstreamer/lv_example_gstreamer_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gstreamer/lv_example_gstreamer_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libjpeg_turbo/lv_example_libjpeg_turbo_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/libjpeg_turbo/lv_example_libjpeg_turbo_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libjpeg_turbo/lv_example_libjpeg_turbo_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/img_png_demo.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/libpng/img_png_demo.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/img_png_demo.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/lv_example_libpng_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/libpng/lv_example_libpng_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/lv_example_libpng_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libwebp/lv_example_libwebp_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/libwebp/lv_example_libwebp_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libwebp/lv_example_libwebp_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/img_wink_png.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/lodepng/img_wink_png.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/img_wink_png.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/lv_example_lodepng_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/lodepng/lv_example_lodepng_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/lv_example_lodepng_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/qrcode/lv_example_qrcode_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/qrcode/lv_example_qrcode_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/qrcode/lv_example_qrcode_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_approve.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_approve.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_approve.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/ubuntu_font.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/ubuntu_font.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/ubuntu_font.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tjpgd/lv_example_tjpgd_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/libs/tjpgd/lv_example_tjpgd_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tjpgd/lv_example_tjpgd_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gestures/lv_example_gestures.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gestures/lv_example_gestures.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gestures/lv_example_gestures.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfilter/lv_example_image_filter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/imgfilter/lv_example_image_filter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfilter/lv_example_image_filter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfont/lv_example_imgfont_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/imgfont/lv_example_imgfont_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfont/lv_example_imgfont_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/snapshot/lv_example_snapshot_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/snapshot/lv_example_snapshot_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/snapshot/lv_example_snapshot_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_9.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_9.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_9.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_10.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_10.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_10.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_11.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_11.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_11.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_12.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_12.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_12.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_13.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_13.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_13.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_14.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_14.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_14.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_15.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_15.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_15.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_16.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_16.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_16.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_17.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_17.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_17.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_18.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_18.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_18.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_19.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_19.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_19.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_20.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_20.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_20.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_21.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_21.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_21.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_9.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/styles/lv_example_style_9.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_9.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/animimg/lv_example_animimg_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/animimg/lv_example_animimg_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/animimg/lv_example_animimg_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arclabel/lv_example_arclabel_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/arclabel/lv_example_arclabel_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arclabel/lv_example_arclabel_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_10.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_10.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_10.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_11.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_11.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_11.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_12.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_12.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_12.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_9.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_9.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_9.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/imagebutton/lv_example_imagebutton_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/imagebutton/lv_example_imagebutton_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/imagebutton/lv_example_imagebutton_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/led/lv_example_led_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/led/lv_example_led_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/led/lv_example_led_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/line/lv_example_line_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/line/lv_example_line_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/line/lv_example_line_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_approve.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_approve.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_approve.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_10.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_10.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_10.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_11.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_11.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_11.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_12.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_12.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_12.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_5.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_5.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_5.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_6.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_6.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_6.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_7.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_7.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_7.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_9.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_9.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_9.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/span/lv_example_span_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/span/lv_example_span_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/span/lv_example_span_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_beam.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_beam.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_beam.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_dot.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_dot.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_dot.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_glow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_glow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_glow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_ribbon.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_ribbon.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_ribbon.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_synth.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_synth.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_synth.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_wave.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_wave.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_wave.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinbox/lv_example_spinbox_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spinbox/lv_example_spinbox_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinbox/lv_example_spinbox_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinner/lv_example_spinner_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/spinner/lv_example_spinner_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinner/lv_example_spinner_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tileview/lv_example_tileview_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/tileview/lv_example_tileview_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tileview/lv_example_tileview_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/win/lv_example_win_1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/examples/widgets/win/lv_example_win_1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/win/lv_example_win_1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/autofit/autofit.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/autofit/autofit.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/autofit/autofit.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbase.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftbase.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbase.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbitmap.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftbitmap.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbitmap.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftdebug.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftdebug.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftdebug.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftglyph.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftglyph.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftglyph.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftinit.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftinit.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftinit.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftmm.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftmm.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftmm.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftstroke.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftstroke.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftstroke.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftsystem.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/base/ftsystem.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftsystem.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bdf/bdf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/bdf/bdf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bdf/bdf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bzip2/ftbzip2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/bzip2/ftbzip2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bzip2/ftbzip2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cache/ftcache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/cache/ftcache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cache/ftcache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cff/cff.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/cff/cff.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cff/cff.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cid/type1cid.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/cid/type1cid.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cid/type1cid.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/dlg/dlgwrap.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/dlg/dlgwrap.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/dlg/dlgwrap.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gxvalid/gxvalid.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/gxvalid/gxvalid.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gxvalid/gxvalid.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gzip/ftgzip.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/gzip/ftgzip.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gzip/ftgzip.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/lzw/ftlzw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/lzw/ftlzw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/lzw/ftlzw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/otvalid/otvalid.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/otvalid/otvalid.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/otvalid/otvalid.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pcf/pcf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/pcf/pcf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pcf/pcf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pfr/pfr.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/pfr/pfr.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pfr/pfr.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psaux/psaux.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/psaux/psaux.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psaux/psaux.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pshinter/pshinter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/pshinter/pshinter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pshinter/pshinter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psnames/psnames.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/psnames/psnames.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psnames/psnames.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/raster/raster.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/raster/raster.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/raster/raster.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sdf/sdf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/sdf/sdf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sdf/sdf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sfnt/sfnt.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/sfnt/sfnt.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sfnt/sfnt.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/smooth/smooth.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/smooth/smooth.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/smooth/smooth.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/svg/svg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/svg/svg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/svg/svg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/truetype/truetype.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/truetype/truetype.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/truetype/truetype.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type1/type1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/type1/type1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type1/type1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type42/type42.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/type42/type42.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type42/type42.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/winfonts/winfnt.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/freetype/src/winfonts/winfnt.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/winfonts/winfnt.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_group.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_group.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_group.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_class.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_class.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_class.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_draw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_draw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_draw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_event.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_event.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_event.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_id_builtin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_id_builtin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_id_builtin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_pos.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_pos.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_pos.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_property.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_property.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_property.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_scroll.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_scroll.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_scroll.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_style.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style_gen.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_style_gen.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style_gen.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_tree.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_obj_tree.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_tree.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_observer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_observer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_observer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_refr.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/core/lv_refr.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_refr.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/monkey/lv_monkey.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/monkey/lv_monkey.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/monkey/lv_monkey.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/sysmon/lv_sysmon.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/sysmon/lv_sysmon.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/sysmon/lv_sysmon.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_fs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_fs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_fs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_helpers.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_helpers.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_helpers.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev_gesture.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev_gesture.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev_gesture.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_screenshot_compare.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/test/lv_test_screenshot_compare.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_screenshot_compare.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/vg_lite_tvg/vg_lite_matrix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/debugging/vg_lite_tvg/vg_lite_matrix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/vg_lite_tvg/vg_lite_matrix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/display/lv_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/display/lv_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/display/lv_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/helium/lv_draw_buf_convert_helium.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/convert/helium/lv_draw_buf_convert_helium.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/helium/lv_draw_buf_convert_helium.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/lv_draw_buf_convert.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/convert/lv_draw_buf_convert.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/lv_draw_buf_convert.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/neon/lv_draw_buf_convert_neon.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/convert/neon/lv_draw_buf_convert_neon.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/neon/lv_draw_buf_convert_neon.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_buf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_buf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_buf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_letter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_letter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_letter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_ram_g.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_ram_g.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_ram_g.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_eve.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/eve/lv_eve.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_eve.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/jpeg_hw_lock.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/jpeg_hw_lock.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/jpeg_hw_lock.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_ball.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_ball.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_ball.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_box_shadow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_box_shadow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_box_shadow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_common.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_common.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_common.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_letter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_letter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_letter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_mask_rect.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_mask_rect.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_mask_rect.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_cube.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_cube.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_cube.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon_reflection.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon_reflection.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon_reflection.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_lrb_mirror.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_lrb_mirror.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_lrb_mirror.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_manager.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_manager.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_manager.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vec.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vec.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vec.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_3d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_3d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_3d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_blur.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_blur.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_blur.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_buf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_buf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_buf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_mask.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_mask.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_mask.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_rect.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_rect.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_rect.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_draw_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_image_decoder.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/lv_image_decoder.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_image_decoder.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_3d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_3d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_3d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_box_shadow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_box_shadow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_box_shadow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_grad.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_grad.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_grad.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_layer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_layer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_layer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_mask_rect.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_mask_rect.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_mask_rect.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_fbo_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_fbo_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_fbo_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_image_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_image_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_image_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_layer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_layer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_layer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_stm32_hal.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_stm32_hal.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_stm32_hal.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_nema_gfx_path.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_nema_gfx_path.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_nema_gfx_path.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_buf_g2d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_buf_g2d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_buf_g2d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_buf_map.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_buf_map.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_buf_map.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_buf_pxp.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_buf_pxp.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_buf_pxp.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_layer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_layer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_layer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_cfg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_cfg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_cfg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_osa.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_osa.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_osa.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/opengles/lv_draw_opengles.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/opengles/lv_draw_opengles.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/opengles/lv_draw_opengles.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_mask_rectangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_mask_rectangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_mask_rectangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sdl/lv_draw_sdl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sdl/lv_draw_sdl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sdl/lv_draw_sdl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/snapshot/lv_snapshot.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/snapshot/lv_snapshot.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/snapshot/lv_snapshot.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_a8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_a8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_a8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_al88.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_al88.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_al88.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888_premultiplied.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888_premultiplied.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888_premultiplied.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_i1.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_i1.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_i1.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_l8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_l8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_l8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565_swapped.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565_swapped.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565_swapped.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb565.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb565.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb565.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/riscv_v/lv_draw_sw_blend_riscv_v_to_rgb888.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/blend/riscv_v/lv_draw_sw_blend_riscv_v_to_rgb888.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/riscv_v/lv_draw_sw_blend_riscv_v_to_rgb888.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_blur.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_blur.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_blur.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_box_shadow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_box_shadow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_box_shadow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_grad.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_grad.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_grad.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_letter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_letter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_letter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask_rect.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask_rect.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask_rect.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_transform.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_transform.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_transform.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_buf_vg_lite.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_buf_vg_lite.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_buf_vg_lite.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_border.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_border.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_border.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_box_shadow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_box_shadow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_box_shadow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_fill.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_fill.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_fill.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_img.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_img.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_img.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_layer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_layer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_layer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_mask_rect.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_mask_rect.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_mask_rect.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_triangle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_triangle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_triangle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_vector.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_vector.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_vector.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_bitmap_font_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_bitmap_font_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_bitmap_font_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_decoder.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_decoder.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_decoder.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_grad.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_grad.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_grad.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_math.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_math.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_math.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_path.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_path.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_path.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_pending.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_pending.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_pending.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_stroke.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_stroke.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_stroke.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_common.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_common.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_common.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_egl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_egl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_egl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/fb/lv_linux_fbdev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/fb/lv_linux_fbdev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/fb/lv_linux_fbdev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ft81x/lv_ft81x.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/ft81x/lv_ft81x.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ft81x/lv_ft81x.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ili9341/lv_ili9341.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/ili9341/lv_ili9341.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ili9341/lv_ili9341.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/lcd/lv_lcd_generic_mipi.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/lcd/lv_lcd_generic_mipi.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/lcd/lv_lcd_generic_mipi.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nv3007/lv_nv3007.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/nv3007/lv_nv3007.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nv3007/lv_nv3007.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nxp_elcdif/lv_nxp_elcdif.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/nxp_elcdif/lv_nxp_elcdif.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nxp_elcdif/lv_nxp_elcdif.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/renesas_glcdc/lv_renesas_glcdc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/renesas_glcdc/lv_renesas_glcdc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/renesas_glcdc/lv_renesas_glcdc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7735/lv_st7735.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/st7735/lv_st7735.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7735/lv_st7735.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7789/lv_st7789.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/st7789/lv_st7789.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7789/lv_st7789.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7796/lv_st7796.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/st7796/lv_st7796.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7796/lv_st7796.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st_ltdc/lv_st_ltdc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/display/st_ltdc/lv_st_ltdc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st_ltdc/lv_st_ltdc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/draw/eve/lv_draw_eve_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/draw/eve/lv_draw_eve_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/draw/eve/lv_draw_eve_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/evdev/lv_evdev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/evdev/lv_evdev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/evdev/lv_evdev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_libinput.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/libinput/lv_libinput.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_libinput.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_xkb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/libinput/lv_xkb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_xkb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_entry.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_entry.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_entry.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_fbdev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_fbdev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_fbdev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_image_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_image_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_image_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_lcd.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_lcd.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_lcd.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_libuv.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_libuv.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_libuv.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_mouse.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_mouse.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_mouse.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_profiler.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_profiler.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_profiler.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_touchscreen.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_touchscreen.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_touchscreen.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/assets/lv_opengles_shader.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/assets/lv_opengles_shader.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/assets/lv_opengles_shader.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/egl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/egl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/egl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gles2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gles2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gles2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_debug.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_debug.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_debug.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_driver.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_driver.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_driver.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_egl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_egl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_egl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_glfw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_glfw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_glfw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_texture.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_texture.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_texture.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_manager.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_manager.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_manager.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_program.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_program.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_program.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/qnx/lv_qnx.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/qnx/lv_qnx.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/qnx/lv_qnx.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_egl.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_egl.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_egl.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_keyboard.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_keyboard.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_keyboard.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mouse.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mouse.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mouse.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mousewheel.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mousewheel.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mousewheel.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_sw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_sw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_sw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_texture.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_texture.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_texture.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_window.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_window.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_window.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_context.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_context.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_context.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_keyboard.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_keyboard.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_keyboard.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_pointer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_pointer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_pointer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_touch.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_touch.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_touch.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_private.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_private.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_private.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wayland.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wayland.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wayland.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_egl_backend.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_egl_backend.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_egl_backend.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_g2d_backend.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_g2d_backend.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_g2d_backend.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_keyboard.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_keyboard.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_keyboard.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_pointer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_pointer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_pointer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_seat.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_seat.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_seat.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_shm_backend.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_shm_backend.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_shm_backend.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_touch.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_touch.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_touch.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_window.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_window.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_window.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_xdg_shell.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_xdg_shell.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_xdg_shell.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_context.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_context.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_context.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_input.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_input.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_input.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_display.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_display.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_display.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_input.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_input.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_input.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/binfont_loader/lv_binfont_loader.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/binfont_loader/lv_binfont_loader.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/binfont_loader/lv_binfont_loader.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/fmt_txt/lv_font_fmt_txt.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/fmt_txt/lv_font_fmt_txt.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/fmt_txt/lv_font_fmt_txt.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager_recycle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager_recycle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager_recycle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/imgfont/lv_imgfont.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/imgfont/lv_imgfont.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/imgfont/lv_imgfont.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_dejavu_16_persian_hebrew.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_dejavu_16_persian_hebrew.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_dejavu_16_persian_hebrew.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_10.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_10.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_10.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_12.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_12.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_12.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14_aligned.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14_aligned.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14_aligned.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_16.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_16.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_16.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_18.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_18.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_18.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_20.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_20.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_20.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_22.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_22.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_22.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_24.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_24.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_24.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_26.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_26.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_26.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28_compressed.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28_compressed.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28_compressed.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_30.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_30.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_30.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_32.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_32.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_32.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_34.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_34.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_34.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_36.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_36.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_36.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_38.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_38.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_38.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_40.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_40.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_40.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_42.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_42.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_42.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_44.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_44.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_44.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_46.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_46.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_46.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_48.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_48.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_48.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_14_cjk.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_14_cjk.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_14_cjk.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_16_cjk.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_16_cjk.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_16_cjk.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_16.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_unscii_16.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_16.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_8.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/font/lv_font_unscii_8.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_8.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_gridnav.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/indev/lv_gridnav.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_gridnav.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/indev/lv_indev.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_gesture.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/indev/lv_indev_gesture.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_gesture.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_scroll.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/indev/lv_indev_scroll.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_scroll.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/bind.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/bind.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/bind.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/control.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/control.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/control.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_reader.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_reader.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_reader.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/event.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/event.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/event.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/gui_parse_dyn.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/gui_parse_dyn.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/gui_parse_dyn.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/prop.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/prop.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/prop.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_font.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_font.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_font.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/style.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/style.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/style.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_manager.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_manager.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_manager.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_stack.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_stack.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_stack.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_switch.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_switch.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_switch.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/jl_common.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/common/jl_common.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/jl_common.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/jl_extra.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/jl_extra.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/jl_extra.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_font_loader_jl_bin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_font_loader_jl_bin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_font_loader_jl_bin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_bin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_bin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_bin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_image_convert.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_image_convert.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_image_convert.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_c3/jl_c3.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_c3/jl_c3.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_c3/jl_c3.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_attention.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_attention.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_attention.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_back.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_back.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_back.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_bounce.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_bounce.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_bounce.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_fade.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_fade.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_fade.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_global.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_global.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_global.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_internal.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_internal.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_internal.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_rotate.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_rotate.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_rotate.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_sliding.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_sliding.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_sliding.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_specials.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_specials.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_specials.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_zooming.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_zooming.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_zooming.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/album/lv_album.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/album/lv_album.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/album/lv_album.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/arcmenu/lv_arcmenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/arcmenu/lv_arcmenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/arcmenu/lv_arcmenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/curvemenu/lv_curvemenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/curvemenu/lv_curvemenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/curvemenu/lv_curvemenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gearmenu/lv_geramenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gearmenu/lv_geramenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gearmenu/lv_geramenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gridmenu/lv_gridmenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gridmenu/lv_gridmenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gridmenu/lv_gridmenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imagemask/lv_imagemask.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imagemask/lv_imagemask.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imagemask/lv_imagemask.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imglist/lv_imglist.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imglist/lv_imglist.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imglist/lv_imglist.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/jlgifdec.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/jlgifdec.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/jlgifdec.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/lv_jlgif.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/lv_jlgif.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/lv_jlgif.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/kaleidoscopemenu/lv_kaleidoscopemenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/kaleidoscopemenu/lv_kaleidoscopemenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/kaleidoscopemenu/lv_kaleidoscopemenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/listmenu/lv_listmenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/listmenu/lv_listmenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/listmenu/lv_listmenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/polygonmenu/lv_polygonmenu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/polygonmenu/lv_polygonmenu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/polygonmenu/lv_polygonmenu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/spectrum/lv_spectrum.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/spectrum/lv_spectrum.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/spectrum/lv_spectrum.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/textprogress/lv_textprogress.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/extra/widgets/textprogress/lv_textprogress.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/textprogress/lv_textprogress.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/lv_jieli.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/jieli/lv_jieli.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/lv_jieli.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/flex/lv_flex.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/layouts/flex/lv_flex.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/flex/lv_flex.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/grid/lv_grid.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/layouts/grid/lv_grid.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/grid/lv_grid.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/lv_layout.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/layouts/lv_layout.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/lv_layout.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_commands.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_commands.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_commands.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_supplemental.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_supplemental.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_supplemental.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/code128.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/barcode/code128.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/code128.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/lv_barcode.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/barcode/lv_barcode.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/lv_barcode.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bin_decoder/lv_bin_decoder.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/bin_decoder/lv_bin_decoder.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bin_decoder/lv_bin_decoder.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bmp/lv_bmp.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/bmp/lv_bmp.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bmp/lv_bmp.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/ffmpeg/lv_ffmpeg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/ffmpeg/lv_ffmpeg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/ffmpeg/lv_ffmpeg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_glyph.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_glyph.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_glyph.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_outline.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_outline.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_outline.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_ftsystem.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/freetype/lv_ftsystem.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_ftsystem.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/decomp_raw.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/frogfs/src/decomp_raw.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/decomp_raw.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/frogfs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/frogfs/src/frogfs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/frogfs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_cbfs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_cbfs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_cbfs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_fatfs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_fatfs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_fatfs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_frogfs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_frogfs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_frogfs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_littlefs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_littlefs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_littlefs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_memfs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_memfs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_memfs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_posix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_posix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_posix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_stdio.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_stdio.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_stdio.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_uefi.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_uefi.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_uefi.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_win32.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_win32.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_win32.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gif/gif.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gif/gif.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gif/gif.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_environment/lv_gltf_ibl_sampler.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gltf/gltf_environment/lv_gltf_ibl_sampler.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_environment/lv_gltf_ibl_sampler.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/chromatic.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/chromatic.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/chromatic.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/lv_gltf_view_shader.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/lv_gltf_view_shader.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/lv_gltf_view_shader.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/math/lv_3dmath.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gltf/math/lv_3dmath.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/math/lv_3dmath.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gstreamer/lv_gstreamer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/gstreamer/lv_gstreamer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gstreamer/lv_gstreamer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libjpeg_turbo/lv_libjpeg_turbo.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/libjpeg_turbo/lv_libjpeg_turbo.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libjpeg_turbo/lv_libjpeg_turbo.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libpng/lv_libpng.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/libpng/lv_libpng.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libpng/lv_libpng.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libwebp/lv_libwebp.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/libwebp/lv_libwebp.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libwebp/lv_libwebp.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lodepng.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/lodepng/lodepng.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lodepng.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lv_lodepng.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/lodepng/lv_lodepng.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lv_lodepng.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lz4/lz4.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/lz4/lz4.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lz4/lz4.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/nanovg/nanovg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/nanovg/nanovg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/nanovg/nanovg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/lv_qrcode.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/qrcode/lv_qrcode.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/lv_qrcode.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/qrcodegen.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/qrcode/qrcodegen.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/qrcodegen.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rle/lv_rle.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/rle/lv_rle.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rle/lv_rle.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rlottie/lv_rlottie.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/rlottie/lv_rlottie.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rlottie/lv_rlottie.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/svg/lv_svg.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_decoder.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_decoder.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_decoder.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_parser.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_parser.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_parser.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_render.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_render.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_render.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_token.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_token.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_token.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAccessor.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAccessor.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAccessor.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAnimation.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAnimation.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAnimation.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCanvas.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCanvas.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCanvas.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCapi.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCapi.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCapi.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCompressor.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCompressor.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCompressor.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgFill.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgFill.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgFill.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgGlCanvas.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgGlCanvas.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgGlCanvas.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgInitializer.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgInitializer.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgInitializer.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLoader.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLoader.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLoader.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieAnimation.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieAnimation.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieAnimation.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieBuilder.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieBuilder.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieBuilder.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieExpressions.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieExpressions.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieExpressions.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieInterpolator.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieInterpolator.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieInterpolator.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieLoader.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieLoader.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieLoader.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModel.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModel.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModel.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModifier.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModifier.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModifier.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParser.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParser.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParser.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParserHandler.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParserHandler.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParserHandler.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgMath.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgMath.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgMath.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPaint.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPaint.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPaint.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPicture.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPicture.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPicture.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRawLoader.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRawLoader.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRawLoader.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRender.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRender.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRender.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSaver.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSaver.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSaver.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgScene.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgScene.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgScene.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgShape.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgShape.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgShape.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgStr.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgStr.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgStr.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwCanvas.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwCanvas.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwCanvas.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwFill.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwFill.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwFill.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwImage.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwImage.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwImage.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMath.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMath.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMath.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMemPool.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMemPool.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMemPool.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwPostEffect.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwPostEffect.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwPostEffect.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRaster.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRaster.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRaster.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRenderer.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRenderer.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRenderer.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRle.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRle.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRle.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwShape.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwShape.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwShape.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwStroke.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwStroke.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwStroke.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgTaskScheduler.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgTaskScheduler.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgTaskScheduler.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgText.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgText.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgText.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgWgCanvas.cpp.o")"
"$CXX" @"$RSP_CXX" -c "apps/common/ui/lvgl_v9/src/libs/thorvg/tvgWgCanvas.cpp" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgWgCanvas.cpp.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tiny_ttf/lv_tiny_ttf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/tiny_ttf/lv_tiny_ttf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tiny_ttf/lv_tiny_ttf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/lv_tjpgd.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/tjpgd/lv_tjpgd.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/lv_tjpgd.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/tjpgd.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/tjpgd/tjpgd.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/tjpgd.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_matrix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_matrix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_matrix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_path.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_path.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_path.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_stroke.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_stroke.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_stroke.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLiteKernel/vg_lite_kernel.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLiteKernel/vg_lite_kernel.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLiteKernel/vg_lite_kernel.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/lv_vg_lite_hal.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/lv_vg_lite_hal.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/lv_vg_lite_hal.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/vg_lite_os.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/vg_lite_os.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/vg_lite_os.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/lv_init.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/lv_init.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/lv_init.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_ll.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_ll.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_ll.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_rb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_rb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_rb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_sc_da.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_sc_da.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_sc_da.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_header_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_header_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_header_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/lv_cache.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache_entry.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/cache/lv_cache_entry.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache_entry.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_anim.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim_timeline.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_anim_timeline.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim_timeline.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_area.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_area.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_area.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_array.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_array.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_array.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_async.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_async.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_async.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_bidi.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_bidi.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_bidi.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_circle_buf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_circle_buf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_circle_buf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_color.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color_op.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_color_op.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color_op.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_event.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_event.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_event.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_fs.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_fs.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_fs.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_grad.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_grad.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_grad.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_iter.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_iter.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_iter.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_ll.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_ll.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_ll.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_log.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_log.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_log.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_lru.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_lru.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_lru.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_math.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_math.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_math.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_matrix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_matrix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_matrix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_palette.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_palette.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_palette.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_pending.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_pending.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_pending.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin_posix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin_posix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin_posix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_rb.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_rb.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_rb.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_style.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style_gen.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_style_gen.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style_gen.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_templ.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_templ.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_templ.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_text.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text_ap.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_text_ap.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text_ap.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_timer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_timer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_timer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_tree.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_tree.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_tree.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_utils.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/misc/lv_utils.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_utils.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_cmsis_rtos2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_cmsis_rtos2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_cmsis_rtos2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_freertos.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_freertos.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_freertos.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_linux.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_linux.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_linux.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_mqx.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_mqx.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_mqx.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_os.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_jieli.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_os_jieli.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_jieli.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_none.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_os_none.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_none.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_pthread.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_pthread.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_pthread.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_rtthread.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_rtthread.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_rtthread.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_sdl2.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_sdl2.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_sdl2.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_windows.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/osal/lv_windows.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_windows.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/others/file_explorer/lv_file_explorer.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/others/file_explorer/lv_file_explorer.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/others/file_explorer/lv_file_explorer.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment_manager.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment_manager.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment_manager.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/others/translation/lv_translation.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/others/translation/lv_translation.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/others/translation/lv_translation.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_mem_core_builtin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_mem_core_builtin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_mem_core_builtin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_sprintf_builtin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_sprintf_builtin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_sprintf_builtin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_string_builtin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_string_builtin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_string_builtin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_tlsf.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_tlsf.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_tlsf.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_mem_core_clib.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/clib/lv_mem_core_clib.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_mem_core_clib.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_sprintf_clib.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/clib/lv_sprintf_clib.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_sprintf_clib.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_string_clib.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/clib/lv_string_clib.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_string_clib.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/lv_mem.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/lv_mem.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/lv_mem.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/micropython/lv_mem_core_micropython.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/micropython/lv_mem_core_micropython.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/micropython/lv_mem_core_micropython.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_mem_core_rtthread.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_mem_core_rtthread.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_mem_core_rtthread.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_sprintf_rtthread.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_sprintf_rtthread.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_sprintf_rtthread.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_string_rtthread.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_string_rtthread.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_string_rtthread.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/uefi/lv_mem_core_uefi.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/stdlib/uefi/lv_mem_core_uefi.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/uefi/lv_mem_core_uefi.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/default/lv_theme_default.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/themes/default/lv_theme_default.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/default/lv_theme_default.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/lv_theme.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/themes/lv_theme.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/lv_theme.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/mono/lv_theme_mono.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/themes/mono/lv_theme_mono.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/mono/lv_theme_mono.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/simple/lv_theme_simple.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/themes/simple/lv_theme_simple.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/simple/lv_theme_simple.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/tick/lv_tick.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/tick/lv_tick.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/tick/lv_tick.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/3dtexture/lv_3dtexture.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/3dtexture/lv_3dtexture.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/3dtexture/lv_3dtexture.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/animimage/lv_animimage.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/animimage/lv_animimage.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/animimage/lv_animimage.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arc/lv_arc.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/arc/lv_arc.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arc/lv_arc.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arclabel/lv_arclabel.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/arclabel/lv_arclabel.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arclabel/lv_arclabel.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/bar/lv_bar.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/bar/lv_bar.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/bar/lv_bar.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/button/lv_button.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/button/lv_button.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/button/lv_button.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/buttonmatrix/lv_buttonmatrix.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/buttonmatrix/lv_buttonmatrix.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/buttonmatrix/lv_buttonmatrix.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_chinese.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_chinese.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_chinese.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_arrow.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_arrow.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_arrow.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_dropdown.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_dropdown.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_dropdown.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/canvas/lv_canvas.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/canvas/lv_canvas.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/canvas/lv_canvas.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/chart/lv_chart.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/chart/lv_chart.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/chart/lv_chart.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/checkbox/lv_checkbox.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/checkbox/lv_checkbox.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/checkbox/lv_checkbox.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/dropdown/lv_dropdown.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/dropdown/lv_dropdown.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/dropdown/lv_dropdown.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/gif/lv_gif.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/gif/lv_gif.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/gif/lv_gif.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/image/lv_image.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/image/lv_image.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/image/lv_image.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/imagebutton/lv_imagebutton.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/imagebutton/lv_imagebutton.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/imagebutton/lv_imagebutton.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/ime/lv_ime_pinyin.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/ime/lv_ime_pinyin.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/ime/lv_ime_pinyin.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/keyboard/lv_keyboard.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/keyboard/lv_keyboard.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/keyboard/lv_keyboard.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/label/lv_label.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/label/lv_label.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/label/lv_label.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/led/lv_led.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/led/lv_led.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/led/lv_led.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/line/lv_line.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/line/lv_line.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/line/lv_line.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/list/lv_list.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/list/lv_list.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/list/lv_list.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/lottie/lv_lottie.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/lottie/lv_lottie.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/lottie/lv_lottie.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/menu/lv_menu.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/menu/lv_menu.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/menu/lv_menu.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/msgbox/lv_msgbox.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/msgbox/lv_msgbox.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/msgbox/lv_msgbox.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/objx_templ/lv_objx_templ.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/objx_templ/lv_objx_templ.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/objx_templ/lv_objx_templ.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_animimage_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_animimage_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_animimage_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_arc_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_arc_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_arc_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_bar_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_bar_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_bar_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_buttonmatrix_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_buttonmatrix_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_buttonmatrix_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_chart_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_chart_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_chart_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_checkbox_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_checkbox_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_checkbox_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_dropdown_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_dropdown_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_dropdown_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_image_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_image_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_image_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_keyboard_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_keyboard_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_keyboard_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_label_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_label_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_label_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_led_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_led_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_led_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_line_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_line_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_line_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_menu_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_menu_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_menu_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_obj_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_obj_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_obj_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_roller_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_roller_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_roller_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_scale_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_scale_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_scale_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_slider_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_slider_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_slider_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_span_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_span_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_span_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinbox_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_spinbox_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinbox_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinner_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_spinner_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinner_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_style_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_style_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_style_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_switch_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_switch_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_switch_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_table_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_table_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_table_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_tabview_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_tabview_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_tabview_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_textarea_properties.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/property/lv_textarea_properties.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_textarea_properties.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/roller/lv_roller.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/roller/lv_roller.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/roller/lv_roller.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/scale/lv_scale.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/scale/lv_scale.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/scale/lv_scale.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/slider/lv_slider.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/slider/lv_slider.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/slider/lv_slider.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/span/lv_span.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/span/lv_span.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/span/lv_span.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinbox/lv_spinbox.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/spinbox/lv_spinbox.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinbox/lv_spinbox.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinner/lv_spinner.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/spinner/lv_spinner.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinner/lv_spinner.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/switch/lv_switch.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/switch/lv_switch.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/switch/lv_switch.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/table/lv_table.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/table/lv_table.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/table/lv_table.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tabview/lv_tabview.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/tabview/lv_tabview.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tabview/lv_tabview.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/textarea/lv_textarea.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/textarea/lv_textarea.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/textarea/lv_textarea.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tileview/lv_tileview.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/tileview/lv_tileview.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tileview/lv_tileview.c.o"
mkdir -p "$(dirname "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/win/lv_win.c.o")"
"$CC" @"$RSP" -c "apps/common/ui/lvgl_v9/src/widgets/win/lv_win.c" -o "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/win/lv_win.c.o"

: > lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/amap/amap_canvas.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_avatar.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_argb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/img_benchmark_lvgl_logo_rgb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_12_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_14_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_16_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_18_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_20_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_24_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/assets/lv_font_benchmark_montserrat_26_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/benchmark/lv_demo_benchmark.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/gltf/lv_demo_gltf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/keypad_encoder/lv_demo_keypad_encoder.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/lv_demos.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/gps_driver.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/graph_tile.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_route.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_svg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_tiles.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/map_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_guide.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/map/nav_hud.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_corner_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_pause_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_list_play_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_loop_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_next_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_pause_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_play_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_prev_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_btn_rnd_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_left_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_corner_right_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_1_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_2_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_cover_3_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_1_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_2_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_3_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_icon_4_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_list_border_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_logo.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_slider_knob_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_bottom_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/assets/img_lv_demo_music_wave_top_large.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_list.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/music/lv_demo_music_main.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_arc_bg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_argb8888_premultiplied.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_i1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_l8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565_swapped.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb565a8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_rgb888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/assets/img_render_lvgl_logo_xrgb8888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/render/lv_demo_render.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/stress/lv_demo_stress.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/assets/img_demo_vector_avatar.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/vector_graphic/lv_demo_vector_graphic.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_clothes.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_avatar.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_demo_widgets_needle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/assets/img_lvgl_logo.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_analytics.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_components.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_profile.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/demos/widgets/lv_demo_widgets_shop.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/anim/lv_example_anim_timeline_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg001.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg002.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/animimg003.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/emoji/img_emoji_F617.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_caret_down.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_argb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_indexed16.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_cogwheel_rgb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_hand.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_multilang_like.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_skew_strip.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_star.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_svg_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/img_transform_avatar_15.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_left.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_mid.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/assets/imgbtn_right.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_bubble.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_button.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_click.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_draw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_streak.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/event/lv_example_event_trickle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/get_started/lv_example_get_started_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/grad/lv_example_grad_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/flex/lv_example_flex_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/layouts/grid/lv_example_grid_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/barcode/lv_example_barcode_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/bmp/lv_example_bmp_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/ffmpeg/lv_example_ffmpeg_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/freetype/lv_example_freetype_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/img_bulb_gif.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gif/lv_example_gif_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gltf/lv_example_gltf_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/gstreamer/lv_example_gstreamer_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libjpeg_turbo/lv_example_libjpeg_turbo_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/img_png_demo.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libpng/lv_example_libpng_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/libwebp/lv_example_libwebp_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/img_wink_png.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/lodepng/lv_example_lodepng_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/qrcode/lv_example_qrcode_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/rlottie/lv_example_rlottie_approve.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/svg/lv_example_svg_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/lv_example_tiny_ttf_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tiny_ttf/ubuntu_font.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/libs/tjpgd/lv_example_tjpgd_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/file_explorer/lv_example_file_explorer_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/font_manager/lv_example_font_manager_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/fragment/lv_example_fragment_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gestures/lv_example_gestures.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/gridnav/lv_example_gridnav_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/ime/lv_example_ime_pinyin_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfilter/lv_example_image_filter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/imgfont/lv_example_imgfont_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/monkey/lv_example_monkey_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/observer/lv_example_observer_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/snapshot/lv_example_snapshot_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/others/translation/lv_example_translation_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/scroll/lv_example_scroll_9.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_10.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_11.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_12.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_13.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_14.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_15.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_16.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_17.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_18.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_19.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_20.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_21.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/styles/lv_example_style_9.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/animimg/lv_example_animimg_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arc/lv_example_arc_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/arclabel/lv_example_arclabel_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/bar/lv_example_bar_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/button/lv_example_button_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/buttonmatrix/lv_example_buttonmatrix_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/calendar/lv_example_calendar_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_10.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_11.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_12.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/canvas/lv_example_canvas_9.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/chart/lv_example_chart_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/checkbox/lv_example_checkbox_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/dropdown/lv_example_dropdown_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/image/lv_example_image_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/imagebutton/lv_example_imagebutton_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/keyboard/lv_example_keyboard_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/label/lv_example_label_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/led/lv_example_led_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/line/lv_example_line_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/list/lv_example_list_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/lottie/lv_example_lottie_approve.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/menu/lv_example_menu_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/msgbox/lv_example_msgbox_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/roller/lv_example_roller_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_10.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_11.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_12.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_5.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_6.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_7.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/scale/lv_example_scale_9.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/slider/lv_example_slider_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/span/lv_example_span_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_beam.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_dot.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_glow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_ribbon.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_synth.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spectrum/lv_example_spectrum_wave.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinbox/lv_example_spinbox_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/spinner/lv_example_spinner_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/switch/lv_example_switch_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/table/lv_example_table_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tabview/lv_example_tabview_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/textarea/lv_example_textarea_4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/tileview/lv_example_tileview_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/examples/widgets/win/lv_example_win_1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/autofit/autofit.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbase.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftbitmap.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftdebug.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftglyph.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftinit.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftmm.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftstroke.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/base/ftsystem.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bdf/bdf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/bzip2/ftbzip2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cache/ftcache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cff/cff.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/cid/type1cid.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/dlg/dlgwrap.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gxvalid/gxvalid.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/gzip/ftgzip.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/lzw/ftlzw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/otvalid/otvalid.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pcf/pcf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pfr/pfr.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psaux/psaux.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/pshinter/pshinter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/psnames/psnames.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/raster/raster.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sdf/sdf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/sfnt/sfnt.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/smooth/smooth.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/svg/svg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/truetype/truetype.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type1/type1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/type42/type42.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/freetype/src/winfonts/winfnt.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_group.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_class.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_draw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_event.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_id_builtin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_pos.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_property.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_scroll.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_style_gen.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_obj_tree.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_observer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/core/lv_refr.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/monkey/lv_monkey.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/sysmon/lv_sysmon.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_fs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_helpers.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_indev_gesture.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/test/lv_test_screenshot_compare.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/debugging/vg_lite_tvg/vg_lite_matrix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/display/lv_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/helium/lv_draw_buf_convert_helium.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/lv_draw_buf_convert.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/convert/neon/lv_draw_buf_convert_neon.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/dma2d/lv_draw_dma2d_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_buf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/espressif/ppa/lv_draw_ppa_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_letter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_ram_g.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_draw_eve_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/eve/lv_eve.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/jpeg_hw_lock.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_ball.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_box_shadow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_common.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_letter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_mask_rect.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_cube.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_hexagon_reflection.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_lrb_mirror.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_page_effect_manager.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vec.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/jlgpu/lv_draw_jlgpu_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_3d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_blur.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_buf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_mask.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_rect.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_draw_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/lv_image_decoder.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_3d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_box_shadow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_grad.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_layer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_mask_rect.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_draw_nanovg_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_fbo_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_image_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nanovg/lv_nanovg_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_layer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_stm32_hal.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_draw_nema_gfx_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nema_gfx/lv_nema_gfx_path.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_buf_g2d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_draw_g2d_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_buf_map.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/g2d/lv_g2d_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_buf_pxp.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_draw_pxp_layer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_cfg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_osa.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/nxp/pxp/lv_pxp_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/opengles/lv_draw_opengles.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_mask_rectangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/renesas/dave2d/lv_draw_dave2d_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sdl/lv_draw_sdl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/snapshot/lv_snapshot.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_a8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_al88.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_argb8888_premultiplied.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_i1.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_l8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb565_swapped.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/lv_draw_sw_blend_to_rgb888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb565.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/blend/riscv_v/lv_draw_sw_blend_riscv_v_to_rgb888.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_blur.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_box_shadow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_grad.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_letter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_mask_rect.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_transform.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/sw/lv_draw_sw_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_buf_vg_lite.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_border.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_box_shadow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_fill.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_img.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_layer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_mask_rect.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_triangle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_draw_vg_lite_vector.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_bitmap_font_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_decoder.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_grad.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_math.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_path.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_pending.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_stroke.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/draw/vg_lite/lv_vg_lite_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_common.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/drm/lv_linux_drm_egl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/fb/lv_linux_fbdev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ft81x/lv_ft81x.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/ili9341/lv_ili9341.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/lcd/lv_lcd_generic_mipi.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nv3007/lv_nv3007.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/nxp_elcdif/lv_nxp_elcdif.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/renesas_glcdc/lv_renesas_glcdc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7735/lv_st7735.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7789/lv_st7789.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st7796/lv_st7796.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/display/st_ltdc/lv_st_ltdc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/draw/eve/lv_draw_eve_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/evdev/lv_evdev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_libinput.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/libinput/lv_xkb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_entry.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_fbdev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_image_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_lcd.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_libuv.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_mouse.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_profiler.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/nuttx/lv_nuttx_touchscreen.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/assets/lv_opengles_shader.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/egl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/glad/src/gles2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_debug.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_driver.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_egl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_glfw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/lv_opengles_texture.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_manager.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/opengles/opengl_shader/lv_opengl_shader_program.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/qnx/lv_qnx.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_egl.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_keyboard.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mouse.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_mousewheel.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_sw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_texture.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/sdl/lv_sdl_window.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_context.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_keyboard.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_pointer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_indev_touch.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/uefi/lv_uefi_private.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wayland.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_egl_backend.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_g2d_backend.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_keyboard.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_pointer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_seat.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_shm_backend.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_touch.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_window.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/wayland/lv_wl_xdg_shell.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_context.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/windows/lv_windows_input.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_display.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/drivers/x11/lv_x11_input.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/binfont_loader/lv_binfont_loader.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/fmt_txt/lv_font_fmt_txt.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/font_manager/lv_font_manager_recycle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/imgfont/lv_imgfont.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_dejavu_16_persian_hebrew.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_10.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_12.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_14_aligned.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_16.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_18.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_20.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_22.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_24.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_26.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_28_compressed.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_30.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_32.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_34.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_36.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_38.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_40.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_42.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_44.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_46.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_48.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_montserrat_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_14_cjk.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_source_han_sans_sc_16_cjk.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_16.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/font/lv_font_unscii_8.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_gridnav.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_gesture.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/indev/lv_indev_scroll.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/bind.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/control.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_reader.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/dyn_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/event.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/gui_parse_dyn.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/prop.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_font.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/res_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/dyn/style.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_manager.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_stack.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/gui/scr/gui_scr_switch.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/common/jl_common.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/jl_extra.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_font_loader_jl_bin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_bin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_bin/lv_jl_image_convert.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/libs/jl_c3/jl_c3.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_attention.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_back.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_bounce.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_fade.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_global.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_internal.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_rotate.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_sliding.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_specials.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/others/anim_effect/lv_anim_effect_zooming.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/album/lv_album.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/arcmenu/lv_arcmenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/curvemenu/lv_curvemenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gearmenu/lv_geramenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/gridmenu/lv_gridmenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imagemask/lv_imagemask.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/imglist/lv_imglist.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/jlgifdec.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/jlgif/lv_jlgif.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/kaleidoscopemenu/lv_kaleidoscopemenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/listmenu/lv_listmenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/polygonmenu/lv_polygonmenu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/spectrum/lv_spectrum.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/extra/widgets/textprogress/lv_textprogress.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/jieli/lv_jieli.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/flex/lv_flex.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/grid/lv_grid.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/layouts/lv_layout.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_commands.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/FT800-FT813/EVE_supplemental.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/code128.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/barcode/lv_barcode.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bin_decoder/lv_bin_decoder.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/bmp/lv_bmp.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/ffmpeg/lv_ffmpeg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_glyph.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_freetype_outline.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/freetype/lv_ftsystem.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/decomp_raw.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/frogfs/src/frogfs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_cbfs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_fatfs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_frogfs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_littlefs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_memfs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_posix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_stdio.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_uefi.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/fsdrv/lv_fs_win32.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gif/gif.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_environment/lv_gltf_ibl_sampler.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/chromatic.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/gltf_view/assets/lv_gltf_view_shader.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gltf/math/lv_3dmath.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/gstreamer/lv_gstreamer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libjpeg_turbo/lv_libjpeg_turbo.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libpng/lv_libpng.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/libwebp/lv_libwebp.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lodepng.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lodepng/lv_lodepng.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/lz4/lz4.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/nanovg/nanovg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/lv_qrcode.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/qrcode/qrcodegen.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rle/lv_rle.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/rlottie/lv_rlottie.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_decoder.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_parser.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_render.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/svg/lv_svg_token.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAccessor.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgAnimation.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCanvas.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCapi.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgCompressor.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgFill.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgGlCanvas.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgInitializer.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLoader.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieAnimation.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieBuilder.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieExpressions.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieInterpolator.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieLoader.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModel.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieModifier.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParser.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgLottieParserHandler.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgMath.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPaint.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgPicture.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRawLoader.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgRender.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSaver.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgScene.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgShape.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgStr.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwCanvas.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwFill.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwImage.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMath.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwMemPool.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwPostEffect.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRaster.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRenderer.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwRle.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwShape.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgSwStroke.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgTaskScheduler.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgText.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/thorvg/tvgWgCanvas.cpp.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tiny_ttf/lv_tiny_ttf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/lv_tjpgd.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/tjpgd/tjpgd.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_matrix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_path.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLite/vg_lite_stroke.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/VGLiteKernel/vg_lite_kernel.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/lv_vg_lite_hal.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/libs/vg_lite_driver/lv_vg_lite_hal/vg_lite_os.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/lv_init.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_ll.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_lru_rb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/class/lv_cache_sc_da.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/instance/lv_image_header_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/cache/lv_cache_entry.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_anim_timeline.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_area.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_array.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_async.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_bidi.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_circle_buf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_color_op.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_event.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_fs.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_grad.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_iter.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_ll.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_log.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_lru.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_math.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_matrix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_palette.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_pending.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_profiler_builtin_posix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_rb.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_style_gen.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_templ.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_text_ap.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_timer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_tree.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/misc/lv_utils.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_cmsis_rtos2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_freertos.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_linux.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_mqx.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_jieli.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_os_none.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_pthread.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_rtthread.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_sdl2.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/osal/lv_windows.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/others/file_explorer/lv_file_explorer.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/others/fragment/lv_fragment_manager.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/others/translation/lv_translation.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_mem_core_builtin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_sprintf_builtin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_string_builtin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/builtin/lv_tlsf.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_mem_core_clib.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_sprintf_clib.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/clib/lv_string_clib.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/lv_mem.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/micropython/lv_mem_core_micropython.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_mem_core_rtthread.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_sprintf_rtthread.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/rtthread/lv_string_rtthread.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/stdlib/uefi/lv_mem_core_uefi.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/default/lv_theme_default.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/lv_theme.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/mono/lv_theme_mono.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/themes/simple/lv_theme_simple.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/tick/lv_tick.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/3dtexture/lv_3dtexture.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/animimage/lv_animimage.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arc/lv_arc.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/arclabel/lv_arclabel.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/bar/lv_bar.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/button/lv_button.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/buttonmatrix/lv_buttonmatrix.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_chinese.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_arrow.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/calendar/lv_calendar_header_dropdown.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/canvas/lv_canvas.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/chart/lv_chart.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/checkbox/lv_checkbox.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/dropdown/lv_dropdown.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/gif/lv_gif.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/image/lv_image.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/imagebutton/lv_imagebutton.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/ime/lv_ime_pinyin.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/keyboard/lv_keyboard.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/label/lv_label.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/led/lv_led.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/line/lv_line.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/list/lv_list.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/lottie/lv_lottie.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/menu/lv_menu.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/msgbox/lv_msgbox.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/objx_templ/lv_objx_templ.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_animimage_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_arc_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_bar_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_buttonmatrix_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_chart_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_checkbox_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_dropdown_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_image_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_keyboard_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_label_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_led_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_line_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_menu_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_obj_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_roller_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_scale_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_slider_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_span_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinbox_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_spinner_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_style_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_switch_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_table_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_tabview_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/property/lv_textarea_properties.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/roller/lv_roller.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/scale/lv_scale.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/slider/lv_slider.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/span/lv_span.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinbox/lv_spinbox.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/spinner/lv_spinner.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/switch/lv_switch.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/table/lv_table.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tabview/lv_tabview.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/textarea/lv_textarea.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/tileview/lv_tileview.c.o" >> lvgl_objs.rsp
echo "obj/lvgl/apps/common/ui/lvgl_v9/src/widgets/win/lv_win.c.o" >> lvgl_objs.rsp
rm -f "$LIB"
"$AR" -r -s "$LIB" @lvgl_objs.rsp
rm -f lvgl_objs.rsp
echo "Library rebuilt: $LIB"
