#ifndef _DEBUG_H_
#define _DEBUG_H_

#include "asm/cpu.h"
#include "generic/typedef.h"
#include "dlog.h"

// -- output terminal color
#define RedBold             "\033[31;1m" // 红色加粗
#define RedBoldBlink        "\033[31;1;5m" // 红色加粗、闪烁
#define GreenBold             "\033[32;1m" // 红色加粗
#define GreenBoldBlink        "\033[32;1;5m" // 红色加粗、闪烁
#define YellowBold             "\033[33;1m" // 红色加粗
#define YellowBoldBlink        "\033[33;1;5m" // 红色加粗、闪烁
#define BlueBold            "\033[34;1m" // 蓝色加粗
#define BlueBoldBlink       "\033[34;1;5m" // 蓝色加粗、闪烁
#define PurpleBold          "\033[35;1m"   // 紫色加粗
#define PurpleBoldBlink     "\033[35;1;5m" // 紫色加粗、闪烁
#define DGreenBold             "\033[36;1m" // 红色加粗
#define DGreenBoldBlink        "\033[36;1;5m" // 红色加粗、闪烁
#define WhiteBold             "\033[37;1m" // 红色加粗
#define WhiteBoldBlink        "\033[37;1;5m" // 红色加粗、闪烁
#define Reset               "\033[0;25m"   // 颜色复位


void printf_buf(u8 *buf, u32 len);


#define LOG_VERB        v
#define LOG_INFO        i
#define LOG_DEBUG       d
#define LOG_WARN        w
#define LOG_ERROR       e
#define LOG_CHAR        c

#define _STR(x)     #x
#define STR(x)     "["_STR(x)"]"


#define _LOG_TAG_CONST_DECLARE(level, name)         extern const char log_tag_const_##level##_##name
#define LOG_TAG_CONST_DECLARE(level, name)          _LOG_TAG_CONST_DECLARE(level, name)

#define ___LOG_IS_ENABLE(level, name)   (log_tag_const_##level##_##name)
#define __LOG_IS_ENABLE(level, name)    ___LOG_IS_ENABLE(level, name)
#define _LOG_IS_ENABLE(level)           __LOG_IS_ENABLE(level, LOG_TAG_CONST)

#define LOG_BY_MACRO        1
#define LOG_BY_CONST        2

#ifdef LOG_TAG_CONST
LOG_TAG_CONST_DECLARE(LOG_VERB,     LOG_TAG_CONST);
LOG_TAG_CONST_DECLARE(LOG_INFO,     LOG_TAG_CONST);
LOG_TAG_CONST_DECLARE(LOG_DEBUG,    LOG_TAG_CONST);
LOG_TAG_CONST_DECLARE(LOG_WARN,     LOG_TAG_CONST);
LOG_TAG_CONST_DECLARE(LOG_ERROR,    LOG_TAG_CONST);
LOG_TAG_CONST_DECLARE(LOG_CHAR,     LOG_TAG_CONST);
#define LOG_IS_ENABLE(level)            _LOG_IS_ENABLE(level)
#define LOG_MODE            LOG_BY_CONST
#else
#define LOG_IS_ENABLE(x)    1
#define LOG_MODE            LOG_BY_MACRO
#endif

#ifndef CONFIG_RELEASE_ENABLE
#ifndef LOG_TAG
#error "undefined LOG_TAG"
#endif
#endif



/*
 *  LOG 通过宏控制
 */
#if (LOG_MODE == LOG_BY_MACRO)

#ifdef LOG_VERB_ENABLE
#define log_verb(format, ...)       \
    { \
        if(config_ulog_enable){ \
            log_print(__LOG_VERB, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_VERB, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }
#else
#define log_verb(...)
#endif

#ifdef LOG_INFO_ENABLE
#define log_info(format, ...)       \
    { \
        if(config_ulog_enable){ \
            log_print(__LOG_INFO, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
			dlog_printf(__LOG_INFO, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }
#else
#define log_info(...)
#endif

#ifdef LOG_DEBUG_ENABLE
#define log_debug(format, ...)       \
    { \
        if(config_ulog_enable){ \
            log_print(__LOG_DEBUG, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_DEBUG, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }
#define log_debug_hexdump(x, y)     printf_buf(x, y)
#else
#define log_debug(...)
#define log_debug_hexdump(x, y)
#endif

#ifdef LOG_ERROR_ENABLE
#define log_warn(format, ...)      \
    { \
        if(config_ulog_enable){ \
            log_print(__LOG_WARN, NULL, "<warning>:" LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_WARN, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }
#else
#define log_warn(...)
#endif

#ifdef LOG_ERROR_ENABLE
#define log_error(format, ...)      \
    { \
        if(config_ulog_enable){ \
            log_print(__LOG_ERROR, NULL, "<error>:" LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_ERROR, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }
#define log_error_hexdump(x, y)     printf_buf(x, y)
#else
#define log_error(...)
#define log_error_hexdump(...)
#endif

#ifdef LOG_DUMP_ENABLE
#define log_info_hexdump(x,y)       printf_buf(x,y)
#else
#define log_info_hexdump(...)
#endif

#ifdef LOG_CHAR_ENABLE
#define log_char(x)          putchar(x)
#else
#define log_char(x)
#endif

/*
 *  LOG 通过常量控制
 */
#elif (LOG_MODE == LOG_BY_CONST)

/**************************************************************************************/
#define REGISTER_LOG_TAG(v, d, i, w, e, c, name) \
    const char log_tag_const_v_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(v); \
    const char log_tag_const_d_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(d); \
    const char log_tag_const_i_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(i); \
    const char log_tag_const_w_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(w); \
    const char log_tag_const_e_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(e); \
    const char log_tag_const_c_##name AT(.LOG_TAG_CONST) = CONFIG_DEBUG_LIB(c);

#define _REGISTER_LOG_TAG(v, d, i, w, e, c, name) \
    const char log_tag_const_v_##name AT(.LOG_TAG_CONST) = (v); \
    const char log_tag_const_d_##name AT(.LOG_TAG_CONST) = (d); \
    const char log_tag_const_i_##name AT(.LOG_TAG_CONST) = (i); \
    const char log_tag_const_w_##name AT(.LOG_TAG_CONST) = (w); \
    const char log_tag_const_e_##name AT(.LOG_TAG_CONST) = (e); \
    const char log_tag_const_c_##name AT(.LOG_TAG_CONST) = (c);

#define log_verb(format, ...)       \
    if (LOG_IS_ENABLE(LOG_VERB)){ \
        if(config_ulog_enable){ \
            log_print(__LOG_VERB, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_VERB, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }

#define log_info(format, ...)       \
    if (LOG_IS_ENABLE(LOG_INFO)){ \
        if(config_ulog_enable){ \
            log_print(__LOG_INFO, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_INFO, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }

#define log_info_hexdump(x, y)     \
    if (LOG_IS_ENABLE(LOG_INFO)) \
        printf_buf(x, y)

#define log_debug(format, ...)       \
    if (LOG_IS_ENABLE(LOG_DEBUG)) { \
        if(config_ulog_enable){ \
            log_print(__LOG_DEBUG, NULL, LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_DEBUG, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }

#define log_debug_hexdump(x, y)     \
    if (LOG_IS_ENABLE(LOG_DEBUG)) \
        printf_buf(x, y)

#define log_warn(format, ...)       \
    if (LOG_IS_ENABLE(LOG_WARN)){ \
        if(config_ulog_enable){ \
            log_print(__LOG_WARN, NULL, "<warning> " LOG_TAG format, ## __VA_ARGS__); \
        } \
        if(config_dlog_enable) { \
            dlog_printf(__LOG_WARN, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }

#define log_error(format, ...)       \
    if (LOG_IS_ENABLE(LOG_ERROR)){ \
        if(config_ulog_enable){ \
            log_print(__LOG_ERROR, NULL, "<error> " LOG_TAG format, ## __VA_ARGS__); \
        } \
		if(config_dlog_enable) { \
			dlog_printf(__LOG_ERROR, LOG_TAG format, ##__VA_ARGS__) \
        } \
    }

#define log_error_hexdump(x, y)     \
    if (LOG_IS_ENABLE(LOG_ERROR)) \
        printf_buf(x, y)

#define log_char(x)       \
    if (LOG_IS_ENABLE(LOG_CHAR)) \
		putchar(x)

#endif


#define traceSUPER_MODE() \

/*{int icfg, rets, reti; \
__asm__ volatile("%0 = icfg" : "=r"(icfg)); \
__asm__ volatile("%0 = rets" :"=r"(rets)); \
__asm__ volatile("%0 = reti" :"=r"(reti)); \
ASSERT(icfg & BIT(10), "icfg 0x%x/ rets 0x%x / reti 0x%x", icfg, rets, reti)}*/


extern const int config_debug_mode_enable;

#define return_value_if_fail(condition, err_value, format, ...) \
        if (config_debug_mode_enable) { \
            if (!(condition)) { \
                if(config_ulog_enable){ \
                    log_print(__LOG_ERROR, NULL, "<error> " LOG_TAG format, ## __VA_ARGS__); \
                } \
                if(config_dlog_enable) { \
                    dlog_printf(__LOG_ERROR, LOG_TAG format, ##__VA_ARGS__) \
                } \
                return err_value; \
            } \
        }

#define return_if_fail(condition, format, ...) \
        if (config_debug_mode_enable) { \
            if (!(condition)) { \
                if(config_ulog_enable){ \
                    log_print(__LOG_ERROR, NULL, "<error> " LOG_TAG format, ## __VA_ARGS__); \
                } \
                if(config_dlog_enable) { \
                    dlog_printf(__LOG_ERROR, LOG_TAG format, ##__VA_ARGS__) \
                } \
                return; \
            } \
        }


#endif//__DEBUG_LOG_H_
