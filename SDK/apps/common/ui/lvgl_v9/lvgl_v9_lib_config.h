#ifndef LVGL_V9_LIB_CONFIG_H
#define LVGL_V9_LIB_CONFIG_H

/*
 * Runtime configuration of the prebuilt lvgl_v9 core library
 * (ui_lv9_core.a).
 *
 * The library sources no longer read board/project macros at compile time;
 * they read these constants instead. The values are provided by the
 * application in apps/<APP_CASE>/log_config/lib_jlui_config.c, so one
 * prebuilt library can be reused by any project that keeps the same values
 * (and matches the actual flash/PSRAM layout at run time).
 */

/* Non-zero when the PSRAM device is available. Selects the PSRAM heaps for
 * FreeType glyph cache and the FreeType heap. */
extern const int LVGL_V9_PSRAM_ENABLE;

/* Read-only flash file systems that can be accessed directly (XIP). At most
 * one of them is expected to be non-zero. */
extern const int LVGL_V9_SDFILE_INSERT_FLASH_ENABLE;
extern const int LVGL_V9_SDFILE_EXTERN_FLASH_ENABLE;

/* Physical base address of the sdfile partition. Only used when one of the
 * two switches above is non-zero. */
extern const unsigned int LVGL_V9_SDFILE_FLASH_DEV_PATY_BASE;

/* Non-zero when the project uses JLFAT encoded long file names. */
extern const int LVGL_V9_JLFAT_ENABLE;

#endif /* LVGL_V9_LIB_CONFIG_H */
