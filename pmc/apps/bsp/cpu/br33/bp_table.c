#include "breakpoint.h"

// 如果修改q32s代码，该地址可能改变，需要查看q32s工程的p11.lst确认.或者通过读取中断向量表获取
#define exception_irq_handler_q32s (void *)0x7e4044a

extern void exception_irq_handler(void);

/* --------------------------------------------------------------------------*/
/**
 * @brief 断点表
 * @note 如果需要动态修改或调用breakpoint_reg_modify则需要去掉const
 */
/* ----------------------------------------------------------------------------*/
const BP_ST break_point_table[] = {
    // 示例
    /* {BREAKPOINT_NORMAL_SKIP_MODE, func_rom, func_overwrite}, */
    {BREAKPOINT_NORMAL_SKIP_MODE, exception_irq_handler_q32s, exception_irq_handler},
};

int app_breakpoint_init(void)
{
    return breakpoint_init((BP_ST *)break_point_table, ARRAY_SIZE(break_point_table));
}

/* early_initcall(app_breakpoint_init); */

