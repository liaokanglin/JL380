#ifndef  __MASKROM_H__
#define  __MASKROM_H__

struct os_argv_table {
    void (*free)(void *);
    void *(*malloc)(unsigned long);
    void *(*zalloc)(unsigned long);
    void (*stack_free)(void *);
    void *(*stack_malloc)(unsigned long);
    void (*os_enter_ctitical)(void);
    void (*os_exit_ctitical)(void);
    u32(*get_ms)(void);
    void (*cpu_task_sw)(u8);
    int (*cpu_irq_disabled)(void);
    void (*task_info_update_runtime)(void *, void *);

    u32(*sdk_clk_get)(const char *name);
    void (*low_power_sys_request)(void);
    int (*eSystemConfirmStopStatus)(void);

    // task.c
    const void *task_info_table;
    const int config_system_info;
};

struct phy_malloc_argv_table {
    void *(*get_pmalloc_pool_by_index)(u8);
    const int physic_malloc_defrag_enable;
#if CPU_CORE_NUM > 1
    void (*cpu_resume_other_core)(int);
    void (*cpu_suspend_other_core)(int);
#endif

    int (*pmalloc_defrag_debug_callback)(void);
};

struct systimer_argv_table {
    int (*sys_timer_hw_init)(void);
    void (*sys_timer_hw_stop)(void);
    void (*sys_timer_hw_run)(u32);

    void (*timer_no_response_callback)(const char *, void *, u32, void *, u32);
};

struct hwi_argv_table {
    void (*local_irq_enable)();
    void (*local_irq_disable)();

#if CPU_CORE_NUM > 1
    struct spin_lock_api {
        void (*lock_init)(void *lock);
        void (*lock)(void *lock);
        void (*unlock)(void *lock);
    } lock;
#endif
};

struct maskrom_argv {
    void (*pchar)(char);
    void (*exp_hook)(u32 *);
    void *log_e;

    char *(*flt)(char **str, char *end, double num, int size, int precision, char fmt, int flags);
    void (*udelay)(u32 usec);
    struct os_argv_table *os_argv;
    struct systimer_argv_table *systimer_argv;
    struct hwi_argv_table *hwi_argv;
    struct phy_malloc_argv_table *phy_m_argv;
};

void mask_init(const struct maskrom_argv *argv);


#endif  /*MASKROM_H*/
