#include "dual_bank_updata_api_v2.h"
#include "syscfg_id.h"
#include "device/vm.h"
#include "system/malloc.h"
#include <string.h>

#define LOG_TAG_CONST     UPDATE
#define LOG_TAG           "[UPDATE]"
#define LOG_INFO_ENABLE
#define LOG_ERROR_ENABLE
#include "debug.h"

/*
 * 断点续传 VM 版本
 *
 * 使用两个 VM_ID 存储断点数据，替代原有的独立 Flash 区方案：
 *   VM_BREAKPOINT_PRIV: 存储 {fw_crc, fw_size, priv_len, 私有数据}
 *                       save_priv_data 时写入一次，包含固件校验信息和SDK升级状态
 *   VM_BREAKPOINT_INFO: 存储 {offset, crc}
 *                       save_breakpoint 时覆盖写入，只保留最新断点位置和CRC16
 *
 * 使用前需在 isd_config_rule.c 中确认 VM 区域配置正确（VM_ADR/VM_LEN/VM_OPT）。
 * 不再需要配置独立的 BREAKPOINT_ADR/BREAKPOINT_LEN/BREAKPOINT_OPT。
 *
 * VM 刷写策略：
 *   正常情况下不主动刷新 VM，避免频繁擦写 Flash。当检测到升级中断（上位机断开连接、
 *   写入失败等）时，上层应调用 db_update_v2_breakpoint_flush() 将当前断点数据从
 *   RAM 刷新到 Flash，确保下次开机可以恢复。
 *
 *   如果终端产品确实需要防范断电场景，可开启 VM_FLUSH_IMMEDIATELY，但会增加 Flash 擦写频率。
 */

/* VM_ID 配置（用户可根据实际使用情况修改） */
#define VM_BREAKPOINT_INFO          DUAL_BANK_BP_STEP
#define VM_BREAKPOINT_PRIV          DUAL_BANK_BP_FW_CODE

/* 私有数据长度上限，防止 VM 内容异常时 priv_len 回绕导致超大分配 */
#define VM_BREAKPOINT_PRIV_MAX_SIZE 2048

/*
 * VM 立即刷新开关（默认关闭，不建议开启）
 *
 * 关闭时：syscfg_write 写入后不主动刷新 VM，而是由上层在检测到升级中断时
 *         调用 db_update_v2_breakpoint_flush() 手动刷新。适用于大多数产品场景
 *         （中断通常来自上位机断开连接，非断电）。
 *
 * 开启时：每次 syscfg_write 之后立即 vm_flush2flash()，适合断电风险高的场景，
 *         但会增加 Flash 擦写频率。
 */
#define VM_FLUSH_IMMEDIATELY        0

static void vm_flush_if_need(void)
{
#if VM_FLUSH_IMMEDIATELY
    if (get_vm_ram_storage_enable() || get_vm_ram_storage_in_irq_enable()) {
        vm_flush2flash(1);
    }
#endif
}

/*
 * 断点刷写接口
 *
 * 上层在检测到升级中断时（如 dual_bank_update_write 返回错误、上位机断开连接等）
 * 调用此函数，将当前缓存在 RAM 中的断点数据刷新到 Flash。
 * 当 VM_FLUSH_IMMEDIATELY=0 时需要在中断时手动调用；当 VM_FLUSH_IMMEDIATELY=1 时
 * 每次 syscfg_write 已自动刷新，此接口仍可调用但不必要。
 */
int db_update_v2_breakpoint_flush(void)
{
    if (get_vm_ram_storage_enable() || get_vm_ram_storage_in_irq_enable()) {
        vm_flush2flash(1);
        log_info("breakpoint flushed\n");
    }
    return 0;
}

/* 私有数据结构（存入 VM_BREAKPOINT_PRIV，save_priv_data 时写入一次） */
struct bp_priv {
    u32 fw_crc;       /* 固件整体 CRC */
    u32 fw_size;      /* 固件总大小 */
    u32 priv_len;     /* SDK 私有数据长度 */
    u8 priv_data[];   /* SDK 私有数据 */
};

/* 断点信息结构（存入 VM_BREAKPOINT_INFO，每次断点覆盖写入） */
struct bp_info {
    u32 offset;      /* 断点偏移量 */
    u16 crc;         /* 断点 CRC16 */
};

struct breakpoint_ctrl {
    u32 fw_crc;
    u32 fw_size;
    u8 *priv_data;
    u32 priv_len;
};

static struct breakpoint_ctrl *bpc;

#define __this (bpc)

static int save_priv_data_callback(void *priv_data, u32 priv_len, u32 point_len);
static int save_breakpoint_callback(u32 offset, void *point_info);
int db_update_v2_breakpoint_release(void);

struct user_breakpoint my_breakpoint = {
    .step = 32 * 1024, // 32KB，推荐值
    .save_priv_data = save_priv_data_callback,
    .save_breakpoint = save_breakpoint_callback,
};

/*
 * save_priv_data 回调
 * SDK 在第一个断点（offset=0）前调用，上层将 SDK 升级状态原样保存到 VM
 */
static int save_priv_data_callback(void *priv_data, u32 priv_len, u32 point_len)
{
    if (!__this) {
        return -1;
    }

    u32 total_len = sizeof(struct bp_priv) + priv_len;
    u8 *buf = malloc(total_len);
    if (!buf) {
        return -1;
    }

    /* 用局部对齐变量填充头部,再 memcpy 到缓冲区,避免对 malloc 缓冲区做强转指针对齐访问 */
    struct bp_priv priv_hdr;
    priv_hdr.fw_crc   = __this->fw_crc;
    priv_hdr.fw_size  = __this->fw_size;
    priv_hdr.priv_len = priv_len;
    memcpy(buf, &priv_hdr, sizeof(priv_hdr));
    memcpy(buf + sizeof(struct bp_priv), priv_data, priv_len);

    int ret = syscfg_write(VM_BREAKPOINT_PRIV, buf, total_len);
    free(buf);
    if (ret <= 0) {
        log_error("save priv data fail, ret=%d\n", ret);
        return -1;
    }

    vm_flush_if_need();

    log_info("save priv data success, fw_crc=0x%x, fw_size=%u, priv_len=%u\n",
             priv_hdr.fw_crc, priv_hdr.fw_size, priv_len);
    return 0;
}

/*
 * save_breakpoint 回调
 * SDK 每写入 step 字节调用一次，上层覆盖写入最新的断点信息到 VM
 */
static int save_breakpoint_callback(u32 offset, void *point_info)
{
    if (!__this) {
        return -1;
    }

    /* point_info 由底层传入,不能假定其对齐,用 memcpy 取值 */
    u16 crc = 0;
    memcpy(&crc, point_info, sizeof(crc));

    struct bp_info info = {
        .offset  = offset,
        .crc     = crc,
    };

    int ret = syscfg_write(VM_BREAKPOINT_INFO, &info, sizeof(info));
    if (ret <= 0) {
        log_error("save breakpoint fail, ret=%d\n", ret);
        return -1;
    }

    vm_flush_if_need();

    log_debug("save breakpoint, offset=0x%x, crc=0x%x\n", offset, info.crc);
    return 0;
}

/*
 * 清除断点数据
 */
int db_update_v2_breakpoint_clear(void)
{
    if (!__this) {
        return -1;
    }
    log_info("db_update_v2_breakpoint_clear\n");

    /* 通过写入零长度或无效数据来清除 VM 项 */
    u32 clear = 0;
    syscfg_write(VM_BREAKPOINT_INFO, &clear, sizeof(clear));
    syscfg_write(VM_BREAKPOINT_PRIV, &clear, sizeof(clear));

    return 0;
}

/*
 * 断点区初始化
 * 只需分配控制结构，不需要操作 Flash
 */
int db_update_v2_breakpoint_init(u32 fw_crc, u32 fw_size)
{
    int ret;
    if (__this) {
        log_error("breakpoint reinit\n");
        return 0;
    }

    __this = malloc(sizeof(*__this));
    if (__this == NULL) {
        return -1;
    }
    memset(__this, 0, sizeof(*__this));

    __this->fw_crc = fw_crc;
    __this->fw_size = fw_size;

    /* 注册断点回调 */
    ret = dual_bank_passive_update_init_breakpoint_v2(&my_breakpoint);
    if (ret != 0) {
        log_error("init breakpoint fail: %d\n", ret);
        free(__this);
        __this = NULL;
        return -1;
    }

    log_info("breakpoint init\n");
    return 0;
}

/*
 * 断点区反初始化
 */
int db_update_v2_breakpoint_deinit(void)
{
    if (__this) {
        if (__this->priv_data) {
            free(__this->priv_data);
            __this->priv_data = NULL;
        }
        free(__this);
        __this = NULL;
    }
    return 0;
}

/*
 * 检查是否存在有效的断点数据
 * 只需检查 VM_BREAKPOINT_INFO 是否能读出完整结构
 */
int db_update_v2_breakpoint_vaild(void)
{
    struct bp_info info;
    int ret = syscfg_read(VM_BREAKPOINT_INFO, &info, sizeof(info));
    if (ret != sizeof(info)) {
        log_info("no valid breakpoint\n");
        return -1;
    }
    if (info.offset != 0) {
        log_info("breakpoint valid\n");
        return 0;
    } else {
        return 1;
    }
}

/*
 * 获取当前断点偏移
 */
u32 db_update_v2_breakpoint_curr_offset(void)
{
    struct bp_info info;
    int ret = syscfg_read(VM_BREAKPOINT_INFO, &info, sizeof(info));
    if (ret != sizeof(info)) {
        return 0;
    }
    return info.offset;
}

/*
 * 断点恢复
 *
 * 返回 >=0: 恢复成功，返回 resume_offset，上层从此偏移继续发送数据
 * 返回 <0:  无有效断点或恢复失败，上层从 offset 0 开始
 */
int db_update_v2_breakpoint_check(void)
{
    int ret;
    u8 *buf = NULL;

    if (__this == NULL) {
        return -1;
    }

    /* 第一次读取:只读头部,先拿到 priv_len,避免一次性分配并读取 2KB */
    struct bp_priv priv_hdr;
    ret = syscfg_read(VM_BREAKPOINT_PRIV, &priv_hdr, sizeof(priv_hdr));
    if (ret != sizeof(priv_hdr)) {
        log_info("read priv header fail, ret=%d\n", ret);
        return -1;
    }

    /* priv_len 来自 VM,内容异常时可能是个极大值,先做上限校验,避免长度回绕和超大分配 */
    if (priv_hdr.priv_len > VM_BREAKPOINT_PRIV_MAX_SIZE) {
        log_error("invalid priv_len:%u\n", priv_hdr.priv_len);
        db_update_v2_breakpoint_clear();
        return -1;
    }

    /* 校验固件是否匹配 */
    if (priv_hdr.fw_crc != __this->fw_crc || priv_hdr.fw_size != __this->fw_size) {
        log_error("firmware mismatch: stored(crc=0x%x, size=%u), current(crc=0x%x, size=%u)\n",
                  priv_hdr.fw_crc, priv_hdr.fw_size, __this->fw_crc, __this->fw_size);
        db_update_v2_breakpoint_clear();
        return -1;
    }

    /* 第二次读取:按实际长度分配后完整读取(头部 + 私有数据) */
    u32 total_len = sizeof(struct bp_priv) + priv_hdr.priv_len;
    buf = malloc(total_len);
    if (buf == NULL) {
        return -1;
    }
    ret = syscfg_read(VM_BREAKPOINT_PRIV, buf, total_len);
    if (ret != (int)total_len) {
        log_info("read priv data fail, ret=%d\n", ret);
        free(buf);
        return -1;
    }

    u8 *priv_data = buf + sizeof(struct bp_priv);

    /* 保存恢复后的私有数据供后续使用(必须在 free(buf) 之前拷贝) */
    if (priv_hdr.priv_len) {
        /* 重复调用时先释放上一次的数据,避免泄漏 */
        if (__this->priv_data) {
            free(__this->priv_data);
            __this->priv_data = NULL;
        }
        __this->priv_data = malloc(priv_hdr.priv_len);
        if (__this->priv_data == NULL) {
            log_error("malloc priv data fail, priv_len=%u\n", priv_hdr.priv_len);
            free(buf);
            return -1;
        }
        memcpy(__this->priv_data, priv_data, priv_hdr.priv_len);
    }
    __this->priv_len = priv_hdr.priv_len;

    free(buf);

    log_info("breakpoint resume success\n");
    return 0;
}

int db_update_v2_breakpoint_resume(void)
{
    int ret;
    struct bp_info info;

    if (__this == NULL) {
        return -1;
    }

    /* 读取断点信息 */
    ret = syscfg_read(VM_BREAKPOINT_INFO, &info, sizeof(info));
    if (ret != sizeof(info)) {
        log_info("no breakpoint info\n");
        return -1;
    }
    log_info("resume breakpoint at offset 0x%x\n", info.offset);

    /* 调用 SDK 恢复接口 */
    ret = dual_bank_passive_update_resume_breakpoint_v2(
              info.offset, &info.crc, sizeof(u16), __this->priv_data, __this->priv_len);
    if (ret != 0) {
        log_error("resume breakpoint fail: %d\n", ret);
        db_update_v2_breakpoint_clear();
    }
    return ret;
}

/*
 * 清除断点数据
 * 升级成功后调用，清除 VM 中的断点信息，释放控制结构
 */
int db_update_v2_breakpoint_release(void)
{
    if (!__this) {
        return -1;
    }
    db_update_v2_breakpoint_clear();

    if (__this->priv_data) {
        free(__this->priv_data);
        __this->priv_data = NULL;
    }
    free(__this);
    __this = NULL;

    log_info("breakpoint cleared\n");
    return 0;
}
