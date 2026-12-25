#include "app_camera_mpi_priv.h"
#include "system/malloc.h"

/* MPI OUTSIDE 分配器(类型与 lib/video/mpi/common/memory/mpi_memory.h 一致): 录像/预览
 * 物理缓冲(如 VENC stream pool)换用 phy_malloc, 物理连续且释放合并回收、申请不到时自动
 * 整理碎片, 避免长时间录像反复申请释放后通用堆碎片导致 P_MEM 风暴死机 */
typedef void *(*mpi_mem_outside_malloc_fn_t)(size_t size);
typedef void *(*mpi_mem_outside_realloc_fn_t)(void *ptr, size_t size);
typedef void (*mpi_mem_outside_free_fn_t)(void *ptr);
typedef struct {
    mpi_mem_outside_malloc_fn_t malloc_fn;
    mpi_mem_outside_realloc_fn_t realloc_fn;
    mpi_mem_outside_free_fn_t free_fn;
} mpi_mem_outside_allocator_t;
extern int mpi_mem_set_outside_allocator(const mpi_mem_outside_allocator_t *allocator);
extern int mpi_mem_set_internal_allocator(const mpi_mem_outside_allocator_t *allocator);

/* 0: 用 MPI 默认 malloc(通用堆); 1: 换 phy_malloc(物理连续池) */
#define APP_CAMERA_ALLOC_USE_PHY 0

#define Q_APP_CAMERA_EVENT_MASK   BIT(18)

app_camera_ret_t app_camera_register_event_handler(
    app_camera_handle_t handle,
    void *priv,
    app_camera_event_handler_t handler)
{
    const char *owner;

    if (handle == NULL || handler == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    owner = APP_CAMERA_EVENT_TASK_NAME;

    handle->event_handler = handler;
    handle->event_priv = priv;
    handle->event_owner = owner;

    return APP_CAMERA_OK;
}

app_camera_ret_t app_camera_post_event(app_camera_handle_t handle,
                                       int argc,
                                       int *argv)
{
    int err;
    int msg[32];

    if (handle == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    if (handle->event_handler == NULL || handle->event_owner == NULL) {
        return APP_CAMERA_OK;
    }

    if (argc <= 0 || argv == NULL) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    if ((u32)(argc + 3) > ARRAY_SIZE(msg)) {
        return APP_CAMERA_ERR_INVALID_ARG;
    }

    msg[0] = (int)handle->event_handler;
    msg[1] = BIT(10) | (1 + argc);
    msg[2] = (int)handle->event_priv;
    memcpy(msg + 3, argv, argc * sizeof(int));

    err = os_taskq_post_type(handle->event_owner,
                             Q_CALLBACK | Q_APP_CAMERA_EVENT_MASK,
                             argc + 3,
                             msg);
    if (err != OS_NO_ERR && err != OS_ERR_NONE) {
        printf("failed to post camera event to task %s, err=%d\n", handle->event_owner, err);
        return APP_CAMERA_ERR_IO;
    }

    return APP_CAMERA_OK;
}

static void app_camera_event_task(void *arg)
{
    int msg[32];

    (void)arg;

    while (1) {
        if (os_taskq_pend("taskq", msg, ARRAY_SIZE(msg)) != OS_TASKQ) {
            continue;
        }
    }
}

static int app_camera_mpi_init(void)
{
    int ret;

#if APP_CAMERA_ALLOC_USE_PHY
    mpi_mem_set_outside_allocator(&(mpi_mem_outside_allocator_t) {
        .malloc_fn  = phy_malloc,
        .realloc_fn = NULL,
        .free_fn    = phy_free,
    });
    mpi_mem_set_internal_allocator(&(mpi_mem_outside_allocator_t) {
        .malloc_fn  = phy_malloc,
        .realloc_fn = NULL,
        .free_fn    = phy_free,
    });
#else
    mpi_mem_set_outside_allocator(&(mpi_mem_outside_allocator_t) {
        .malloc_fn  = malloc,
        .realloc_fn = NULL,
        .free_fn    = free,
    });
    mpi_mem_set_internal_allocator(&(mpi_mem_outside_allocator_t) {
        .malloc_fn  = malloc,
        .realloc_fn = NULL,
        .free_fn    = free,
    });
#endif

    ret = thread_fork(APP_CAMERA_EVENT_TASK_NAME,
                      APP_CAMERA_EVENT_TASK_PRIO,
                      APP_CAMERA_EVENT_TASK_STACK,
                      APP_CAMERA_EVENT_TASK_Q_SIZE,
                      NULL,
                      app_camera_event_task,
                      NULL);
    if (ret != OS_NO_ERR && ret != OS_ERR_NONE) {
        printf("failed to create camera event task, ret=%d\n", ret);
    }

    return 0;
}
late_initcall(app_camera_mpi_init);
