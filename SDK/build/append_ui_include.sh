#!/bin/sh

inc_file=build/Makefile.jl380n.include_dir.txt
ui_dir=apps/watch/ui/lvgl_ui_app/lvgl_v9/dashboard_1024x600_v1

if [ ! -f "$inc_file" ]; then
    : > "$inc_file" || exit $?
fi

for suffix in "" /custom /generated \
    /generated/gui_events /generated/gui_fonts /generated/gui_group \
    /generated/gui_images /generated/gui_msg /generated/gui_res \
    /generated/gui_scr /generated/gui_timelines /generated/i18n
do
    entry="-I$ui_dir$suffix"
    if ! tr -d '\r' < "$inc_file" | grep -Fqx -- "$entry"; then
        printf '%s\n' "$entry" >> "$inc_file" || exit $?
        printf 'Added %s\n' "$entry"
    fi
done
