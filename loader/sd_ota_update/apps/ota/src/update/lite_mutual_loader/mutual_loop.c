#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".mutual_loop.data.bss")
#pragma data_seg(".mutual_loop.data")
#pragma const_seg(".mutual_loop.text.const")
#pragma code_seg(".mutual_loop.text")
#endif
/* #include "lite_mutual_loader/mutual_sim_fat.h" */
#include "lite_mutual_loader/mutual_jlfs.h"
#include "lite_mutual_loader/mutual_sim_fat.h"
#include "lite_mutual_loader/mutual_uart_update.h"
#include "dec.h"
#include "device.h"
#include "sd_card.h"
#if USB_HOST_MODULE_CONTROL || USB_HID_MODULE_CONTROL
#include "usb/host/usb_storage.h"
#endif
#include "gpio.h"
#include "lib_include.h"
#include "update_main.h"
#if defined(FIRST_OTA_DEBUG_EXCEPTION) && FIRST_OTA_DEBUG_EXCEPTION
#include "mask_api.h"
#endif

#if SD_MODULE_CONTROL || USB_HOST_MODULE_CONTROL
static FIL pfi;//文件信息结构体实体
#endif

#define COMPRESS_ENABLE  0

extern u16 chip_crc16(void *ptr, u32 len);
/* extern void sfc_mode_to_flash(u32 data_width, u32 mode, u32 clk); */
extern void sfc_mode_init(u32 rebase_addr, u32 chip_key, u32 data_width, u32 mode, u32 clk);
extern void sfc_suspend(u32 enable_spi);
extern void IcuInitial(void);
extern void DcuInitial(void);
extern void latch_unlock(void);
extern void exception_deinit(void);
/* 与 mutual_jlfs.h 的精简结构体冲突，不能 include jlfs.h，此处直接声明 */
extern u8 *jlfs_get_isd_cfg_ptr(void);

static int update_run_sfc_baseaddr = 0;
static int g_flash_size = 0;

#if 1//defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT
extern int norflash_read(u8 *buf, u32 addr, u32 len);
extern u16 chip_crc16(void *ptr, u32 len);

u8 temp_buf[OTA_INFO_SIZE] = {0};
#endif
/* volatile unsigned long jiffies; */



typedef struct _UPDATA_SD_PARM {
    u16 parm_crc;
    u16 parm_type;
    u16 parm_result;
    u16 magic;
    u8  file_patch[32];
    u8  parm_priv[32];
    u32 ota_addr;
    u16 ext_arg_len;
    u16 ext_arg_crc;
} UPDATA_SD_PARM;


static u32 decode_data_by_user_key(u32 key, u8 *buff, u16 size, u32 dec_addr, u8 dec_len)
{
    u16 r_len;
#ifdef ROM_SECURE_BOOT
    extern u32 get_chip_key();
    key = get_chip_key();
#endif
    u16 key_addr;

    while (size) {
        r_len = (size > dec_len) ? dec_len : size;
        key_addr = (dec_addr >> 2)^key;
        doe(key_addr, buff, r_len, 0);
        buff += r_len;
        dec_addr += r_len;
        size -= r_len;
    }
    return dec_addr;
}


#if 0
enum EXT_ARG_TYPE {
    EXT_LDO_TRIM_RES = 0,
    EXT_JUMP_FLAG,
    EXT_BT_MAC_ADDR,
    EXT_RF_PA_INFO,
    EXT_RESERVED_UPDATE, // 用于sdk传入参数控制是否升级预留区域
    EXT_RESET_TIME_WITHOUT_CONN, // 用于sdk传入未连接状态保持多久就重启的超时时间
    EXT_SD_IO_INFO,
    EXT_BT_WLA_INFO,
    EXT_MUTIL_UPDATE_NAME = 0x8,
    EXT_USER_API_BIN_INFO,
    EXT_NEW_SDK_UPD_AGAIN,
    EXT_NEW_FILENAME,
    EXT_KEEP_ROMIO_INFO = 0x10,
    EXT_TYPE_MAX = 0xff,
};
#endif

static u8 *mutual_update_param_ext_get(UPDATA_SD_PARM *p, u8 ext_type)
{
    if (p->ext_arg_len == 0) {
        return NULL;
    }
    u8 info_len;
    u32 ext_arg_len = p->ext_arg_len;
    u8 *pExt_arg = (u8 *)p + sizeof(UPDATA_SD_PARM);

    if (ext_arg_len > (256 - sizeof(*p))) {
        return NULL;
    }
    /* printf(">>>[test]:ext_len = %d %d\n", p->ext_arg_len, sizeof(*p)); */
    /* put_buf(p, 256); */
    /* printf(">>>[test]:pExt_arg:\n"); */
    /* put_buf(pExt_arg, p->ext_arg_len); */

    if (p->ext_arg_crc != chip_crc16(pExt_arg, p->ext_arg_len)) {			//crc not match
        if (ext_type != EXT_MUTIL_UPDATE_NAME) {
            return NULL;
        } else {
            p->ext_arg_len = (u32)&UPDATA_SIZE;
        }
    }

    while (1) {
        info_len = *(pExt_arg + 1) + 2;
        /* printf(">>>[test]:ext arg = %d, ext_type = %d, info_len = %d\n", *pExt_arg, ext_type, info_len); */
        if (0 == info_len || ext_arg_len < info_len) {
            break;
        }
        if (*pExt_arg == ext_type) {
            return pExt_arg + 2;			//2Byte: type + len
        }
        ext_arg_len -= info_len;
        pExt_arg += info_len;		// + len
    }
    return NULL;							//not find ext_type
}

#if MUTIL_CPU_ENABLE
static u32 mutual_update_target_check(FIL *fp)
{
    u32 ret = 0;
    struct ufw_syd_head_v1 syd_head;
    u32 dec_addr = 0;

    if (mutual_f_seek((void *)fp, 0)) {
        jlfs_printf(">>>[test]:seek ufw head error\n");
        return 0;
    }
    if (mutual_f_read((void *)fp, (u8 *)&syd_head, sizeof(struct ufw_syd_head_v1))
        != (u32)sizeof(struct ufw_syd_head_v1)) {
        jlfs_printf(">>>[test]:read ufw head error\n");
        return 0;
    }
    /* printf(">>>[test]:before!!!!!\n"); */
    /* put_buf(&syd_head, sizeof(struct ufw_syd_head_v1)); */

    decode_data_by_user_key(0xffff, (u8 *)&syd_head, sizeof(struct ufw_syd_head_v1), dec_addr, sizeof(struct ufw_syd_head_v1));
    put_buf((const u8 *)&syd_head, sizeof(struct ufw_syd_head_v1));
    u32 cnt = syd_head.FileCount;
    jlfs_printf(">>>[test]:cnt = %d\n", cnt);
    if (cnt == -1) {
        ret = 0;
        goto __exit;
    }

    /* UPDATA_SD_PARM *p = (UPDATA_SD_PARM *)UPDATE_FLAG_ADDR; */
    UPDATA_SD_PARM *p = (UPDATA_SD_PARM *)temp_buf;

    u8 *dev_update_name = mutual_update_param_ext_get((UPDATA_SD_PARM *)p, EXT_MUTIL_UPDATE_NAME);
    if (!dev_update_name) {
        ret = 0;
        goto __exit;
    }

    struct ufw_file_head_v1 file_head;
    for (int i = 0; i < cnt; i++) {
        memset(&file_head, 0, sizeof(struct ufw_file_head_v1));
        if (mutual_f_read((void *)fp, (u8 *)&file_head, sizeof(struct ufw_file_head_v1))
            != (u32)sizeof(struct ufw_file_head_v1)) {
            jlfs_printf(">>>[test]:read ufw file head error\n");
            ret = 0;
            goto __exit;
        }
        decode_data_by_user_key(0xffff, (u8 *)&file_head, sizeof(struct ufw_file_head_v1), dec_addr, sizeof(struct ufw_file_head_v1));

        /* put_buf(&file_head, sizeof(struct ufw_file_head_v1)); */
        /* u8 res = strcmp(file_head.name, "update.ufw"); */
        u8 res = memcmp(file_head.name, dev_update_name, strlen((const char *)file_head.name) - 4);
        jlfs_printf(">>>[test]:name = %s, dev_name = %s,  res = %d\n", file_head.name, dev_update_name, res);
        if (!res) {
            ret = file_head.Addr;
            goto __exit;
        }

    }
__exit:
    return ret;
}
#else

static u32 mutual_update_target_check(FIL *fp)
{
    return 0;
}
#endif

u8 mutual_get_ufw_file_data_info(FIL *fp, char *file_name, struct data_info *info)
{
    struct ufw_syd_head_v1 ufw_syd_head;
    int offset = mutual_update_target_check(fp);
    jlfs_printf(">>>[test]:offset = %d\n", offset);
    if (mutual_f_seek((void *)fp, offset)) {
        jlfs_printf(">>>[test]:seek ufw head error\n");
        return 1;
    }
    if (mutual_f_read((void *)fp, (u8 *)&ufw_syd_head, sizeof(struct ufw_syd_head_v1))
        != (u32)sizeof(struct ufw_syd_head_v1)) {
        jlfs_printf(">>>[test]:read ufw head error\n");
        return 1;
    }
    /* doe(0xffff, (u8 *)&ufw_syd_head, sizeof(struct ufw_syd_head_v1), 0); */
    decode_data_by_user_key(0xffff, (u8 *)&ufw_syd_head, sizeof(struct ufw_syd_head_v1), 0, sizeof(struct ufw_syd_head_v1));
    u16 crc = chip_crc16((u8 *)&ufw_syd_head.CrcOfSydFileHead, sizeof(struct ufw_syd_head_v1) - 2);
    if ((crc != ufw_syd_head.Crc) || (!ufw_syd_head.FileCount)) {
        jlfs_printf("0x%x(crc) != 0x%x(ufw_syd_head_crc)\n", crc, ufw_syd_head.Crc);
        jlfs_put_buf((u8 *)&ufw_syd_head, sizeof(struct ufw_syd_head_v1));
        return 1;
    }
    struct ufw_file_head_v1 ufw_file_head;
    jlfs_printf(">>>[test]:ufw_syd_head.FileCount = %d\n", ufw_syd_head.FileCount);
    for (u16 i = 0; i < ufw_syd_head.FileCount; i ++) {
        if (mutual_f_read((void *)fp, (u8 *)&ufw_file_head, sizeof(struct ufw_file_head_v1))
            != (u32)sizeof(struct ufw_file_head_v1)) {
            jlfs_printf(">>>[test]:read ufw file head error\n");
            return 1;
        }
        /* doe(0xffff, (u8 *)&ufw_file_head, sizeof(struct ufw_file_head_v1), 0); */
        decode_data_by_user_key(0xffff, (u8 *)&ufw_file_head, sizeof(struct ufw_file_head_v1), 0, sizeof(struct ufw_file_head_v1));
        jlfs_printf("file name : %s\n", ufw_file_head.name);
        /* jlfs_put_buf((u8 *)&ufw_file_head, sizeof(struct ufw_file_head_v1)); */
        if (0 == strcmp(file_name, ufw_file_head.name)) {
            info->addr = ufw_file_head.Addr + offset;
            info->len = ufw_file_head.Length;
            jlfs_printf("file_addr = 0x%x\n", info->addr);
            jlfs_printf("file_len  = 0x%x\n", info->len);
            return 0;
        }
    }
    return 1;
}

u8 mutual_get_ota_file_data_info(FIL *fp, struct data_info *ota_info, char *file_name, struct data_info *info)
{
    struct jlfs_file_head tmp_head;
#if COMPRESS_ENABLE
    struct compress_head cp_head;
#endif
    if (mutual_f_seek((void *)fp, ota_info->addr)) {
        jlfs_printf(">>>[test]:seek ota head error\n");
        return 1;
    }
    u32 len = 0;
    while (1) {
        if (mutual_f_read((void *)fp, (u8 *)&tmp_head, sizeof(struct jlfs_file_head))
            != (u32)sizeof(struct jlfs_file_head)) {
            jlfs_printf(">>>[test]:read ota head error\n");
            return 1;
        }
        u16 crc = chip_crc16((u8 *)&tmp_head.data_crc, 30);
        if (crc != tmp_head.head_crc) {
            jlfs_printf("0x%x(crc) != 0x%x(ota_head_crc)\n", crc, tmp_head.head_crc);
            jlfs_put_buf((u8 *)&tmp_head, 32);
            break;
        }
        if (len == 0) {
            len = tmp_head.addr; //第一个头的地址是整个OTA头的长度
        }
        jlfs_printf("ota file head name : %s\n", tmp_head.name);
        if (0 == strcmp(file_name, tmp_head.name)) {
            info->addr = ota_info->addr + tmp_head.addr;
#if COMPRESS_ENABLE
            if (mutual_f_seek((void *)fp, ota_info->addr + tmp_head.addr)
                || mutual_f_read((void *)fp, (u8 *)&cp_head, sizeof(cp_head))
                != (u32)sizeof(cp_head)) {
                jlfs_printf(">>>[test]:read compress head error\n");
                return 1;
            }
            info->addr = ota_info->addr + tmp_head.addr + 32;
            info->run_addr = cp_head.run_addr;
#endif
            info->len = tmp_head.len;
            jlfs_printf("file_addr = 0x%x\n", info->addr);
            jlfs_printf("file_len  = 0x%x\n", info->len);
            jlfs_printf("frun_addr = 0x%x\n", info->run_addr);
            return 0;
        }
        len -= sizeof(struct jlfs_file_head);
        if (len <= 0) {
            break;
        }
    }
    return 1;
}

#if 0
u32 sfc_flash_addr2cpu_addr(u32 offset)
{
    if (offset < update_run_sfc_baseaddr) {
        offset += g_flash_size;
    }
    return offset + (u32)&SFC_MEMORY_START_ADDR - update_run_sfc_baseaddr;
}

#define LATCH_IO_NUM  10
static u32 latch_io[LATCH_IO_NUM] = {0};
static u8 val[LATCH_IO_NUM * 5] = {0};
#include "jlfs.h"
#include "gpio.h"
static u8 latch_buf[4096] __attribute__((aligned(4)));

static u32 lite_get_update_latch_io(void)
{
    struct jlfs_file_head *tmp_head = (struct jlfs_file_head *)latch_buf;
    /* printf_buf((u8 *)(u32)sfc_flash_addr2cpu_addr(64), 32); */
    memcpy((u8 *)latch_buf, (u8 *)sfc_flash_addr2cpu_addr(64), 32);
    /* put_buf((u8 *)latch_buf, 32); */
    doe(0xffff, (u8 *)latch_buf, 32, 0);
    /* printf(">>>[test]:addr = %d, len = %d, name = %s\n", tmp_head->addr, tmp_head->len, tmp_head->name); */
    /* put_buf((u8 *)latch_buf, 32); */
    memcpy((u8 *)(latch_buf + 32), (u8 *)sfc_flash_addr2cpu_addr(tmp_head->addr), tmp_head->len);

    u8 *ptr = (u8 *)(latch_buf + 32);
    if (dec_isd_cfg_ini("SD_LATCH_IO", (void *)val, ptr)) {
        put_buf(val, sizeof(val));
        int len = strlen(val);
        int i = 0;
        for (; i < LATCH_IO_NUM; i++) {
            if (len < i * 5) {
                break;
            }
            latch_io[i] = gpio_get_port(&val[i * 5]);
            printf(" latch_io[%d] = %d, port = %d\n", i, latch_io[i], val[i * 5]);
        }
        return i;
    } else {
        return -1;
    }
}
#endif

#if UPDATE_COMPATIBILITY_EN
static void mutual_get_update_latch_io(u8 *pos)
{
    if (!pos) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        u32 keep_io = get_gpio((const char *)&pos[i * 5]);
        printf(" latch_io[%d] = %d, %s\n", i, keep_io, &pos[i * 5]);
        if (keep_io < IO_PORT_MAX) {
            gpio_set_direction(keep_io, 0);
            gpio_set_output_value(keep_io, 1);
        }
    }
}
#endif

//写升级标志到ram to SDK, 通知SDK升级结果
void set_first_step_uart_result(u16 type, u16 result)
{
    UPDATA_PARM *p;

    printf("set update result :0x%x 0x%x\n", type, result);
    p = (UPDATA_PARM *)UPDATE_FLAG_ADDR;
    memset(p, 0x0, sizeof(UPDATA_PARM));
    p->parm_result = result;
    p->magic = type;
    p->parm_crc = chip_crc16(((u8 *)p) + 2, sizeof(UPDATA_PARM) - 2);
}


#if UPGRADE_LATCH_FLAG_NEW
#define LATCH_IO_NUM  10
/* static u32 latch_io[LATCH_IO_NUM] = {0}; */
static u8 g_val[LATCH_IO_NUM * 7 + 1] = {0};
//格式为PB01&0_PB02&1  &0\1表示输出低或者高

static u32 set_isd_cfg_io_state(const char *cfg_name)
{
    u8 *ptr = jlfs_get_isd_cfg_ptr();
    if (!ptr) {
        printf(">>>[test]:isd cfg ptr is NULL\n");
        return -1;
    }
    if (dec_isd_cfg_ini(cfg_name, (void *)g_val, ptr)) {
        put_buf(g_val, sizeof(g_val));
        int len = strlen(g_val);

        int i = 0;
        /* u8 *val_s = &g_val[0]; */
        u8 *pos = &g_val[0];
        u8 io_arg[10];
        while (1) {
            if (len < i * 7) {
                break;
            }
            //获取‘&’的位置,获取高低电平设置
            u8 *level = strchr(pos, '&');
            if (level == NULL) {
                break;
            }
            u8 value = (u8)(level[1] - '0');

            //获取IO的字符串，传给gpio();
            u32 io_len = (u32)(level - pos);
            if (io_len >= sizeof(io_arg)) {
                printf("io_len %d overflow, skip\n", io_len);
                break;
            }
            memset(io_arg, 0, sizeof(io_arg));
            memcpy(io_arg, pos, io_len);
            u32 keep_io = gpio_get_port(io_arg);

            //设置IO状态
            printf("keep_io[%d] = %d, %s,  value = %d\n", i, keep_io, io_arg, value);
#ifdef IO_PORT_USB_MASK
            if (keep_io == IO_PORT_DP || keep_io == IO_PORT_DM) {
                /* gpio_set_direction(keep_io, 1); */
                /* gpio_set_pull_up(keep_io, value); */
                /* gpio_set_pull_down(keep_io, !value); */
                if (value) {
                    gpio_set_mode(keep_io, PORT_INPUT_PULLUP_10K);
                } else {
                    gpio_set_mode(keep_io, PORT_INPUT_PULLDOWN_10K);
                }
            } else
#endif
            {
                /* gpio_set_direction(keep_io, 0); */
                /* gpio_set_output_value(keep_io, value); */
                if (value) {
                    gpio_set_mode(keep_io, PORT_OUTPUT_HIGH);
                } else {
                    gpio_set_mode(keep_io, PORT_OUTPUT_LOW);
                }
            }

            //基指针偏移
            pos = strchr(pos, '_');
            if (pos == NULL) {
                break;
            }
            pos ++;
            i++;
        }
        return i;
    } else {
        return -1;
    }
}


static void latch_reset_deal()
{
    ///////////////解除latch ////////////
    if (set_isd_cfg_io_state("LATCH_IO") != -1) {
        printf(">>>[test]:goto latch_unlock\n");
        latch_unlock();
    }
    printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
    ////////////////////////////////////////////////
}
#endif

extern UPDATE_ARGS update_args;
void mutual_loop()
{
    int err  = 0;
    printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
    int flash_size = update_args.flash_size;
    int align_size = update_args.align_size;
    g_flash_size = flash_size;
    u8 *p_pfi = NULL;
    u8 dev_name[16] = {0};
    UPDATA_SD_PARM *p_t;
    u32 ext_len;
#if 1//defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT
    UPDATA_PARM update_flag_t;
    for (u32 addr = flash_size; addr > align_size; addr -= align_size) {
        wdt_clear();
        norflash_read((u8 *)&update_flag_t, addr - OTA_INFO_SIZE, sizeof(UPDATA_PARM));
        u16 crc = chip_crc16((u8 *)&update_flag_t.parm_type, sizeof(UPDATA_PARM) - 2);
        if ((crc == update_flag_t.parm_crc) && (update_flag_t.magic == 0x5441)) {
            memcpy(temp_buf, (u8 *)&update_flag_t, sizeof(UPDATA_PARM));
            if (update_flag_t.ext_arg_len + sizeof(UPDATA_PARM) >= OTA_INFO_SIZE) {
                ext_len = OTA_INFO_SIZE - sizeof(UPDATA_PARM);
                printf("ext len overflow\n");
            } else {
                ext_len = update_flag_t.ext_arg_len;
            }
            norflash_read(temp_buf + sizeof(UPDATA_PARM), addr - OTA_INFO_SIZE + sizeof(UPDATA_PARM), ext_len);
            break;
        }
    }
    p_t = (UPDATA_SD_PARM *)temp_buf;
    put_buf(temp_buf, OTA_INFO_SIZE);
#else
    p_t = (UPDATA_SD_PARM *)UPDATE_FLAG_ADDR;
    printf_buf(p_t, sizeof(UPDATA_SD_PARM));
    /* printf_buf(&p, sizeof(UPDATA_SD_PARM)); */
#endif

#if UPGRADE_LATCH_FLAG_NEW
    latch_reset_deal();
#endif

#if SD_MODULE_CONTROL || USB_HOST_MODULE_CONTROL

#if 0//defined(CONFIG_CPU_BD49)
    update_run_sfc_baseaddr = JL_SFC->OFFSET_ADR;
    printf(">>>[test]:update_run_sfc_baseaddr = 0x%x\n", update_run_sfc_baseaddr);
#endif

#if SD_MODULE_CONTROL
#if 0
    ///////////////sfc初始化////////////

#if 1//!defined(__UPDATE_NEED_SFC)
    /* sfc_mode_to_flash(2, 2, 3); */
    sfc_mode_init(0, 0, 2, 0, 3);
#endif

    printf(">>>[test]:sfc con = 0x%x\n", JL_SFC->CON);
    /* printf(">>>[test]:sfc enc_con = 0x%x\n", JL_SFC->ENC_CON); */
    ///////////////////////////////////
    u32 cap = sfc_flash_addr2cpu_addr(flash_size);
    printf(">>>[test]:cap = 0x%x\n", cap);
    int calc_crc;
    UPDATA_SD_PARM p;
    printf_buf((u8 *)(u32)&SFC_MEMORY_START_ADDR, 64);

    align_size = 256;
    while (cap > 0) {
        cap -= align_size;
        memcpy((u8 *)&p, (u8 *)cap, sizeof(UPDATA_SD_PARM));
        /* printf(">>>[test]:cap = 0x%x\n", cap); */
        /* put_buf((const char *)&p, sizeof(UPDATA_SD_PARM)); */
        calc_crc = chip_crc16(&p.parm_type, sizeof(UPDATA_SD_PARM) - 2);
        if ((p.parm_crc == calc_crc) && calc_crc && (p.parm_type >= 0x5a00) && (p.magic == 0x5441)) {
            printf(">>>[test]:find parm addr = 0x%x!!!!!!!!\n", cap);
            break;
        }
        if (cap <= (u32)&SFC_MEMORY_START_ADDR) {
            printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
            break;
        }
    }

    ///////////////解除latch////////////
    //会增加1Kbyte左右空间
    int num = lite_get_update_latch_io();
    if (num > 0) {
        for (int i = 0; i < num; i++) {
            gpio_set_direction(latch_io[i], 0);
            gpio_set_output_value(latch_io[i], 1);
        }
    }
    latch_unlock();
    printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
    /////////////////////////////////////
#endif


    struct sd_pdate_type sd_data;
    memset((u8 *)&sd_data, 0x0, sizeof(sd_data));
    /* memcpy((u8 *)&sd_data, (void *)&p.parm_priv[0], sizeof(sd_data)); */
    memcpy((u8 *)&sd_data, (void *)p_t->parm_priv, sizeof(sd_data));

    u8 *data = mutual_update_param_ext_get(p_t, EXT_SD_IO_INFO);
    if (data) {
        u32 io;

        io = gpio_get_port(&data[0]);
        if (io < IO_PORT_MAX) {
            sd_data.control_io_clk = io;
        } else {
            printf(">>>[test]:invalid sd clk io\n");
        }
        io = gpio_get_port(&data[5]);
        if (io < IO_PORT_MAX) {
            sd_data.control_io_cmd = io;
        } else {
            printf(">>>[test]:invalid sd cmd io\n");
        }
        io = gpio_get_port(&data[10]);
        if (io < IO_PORT_MAX) {
            sd_data.control_io_dat = io;
        } else {
            printf(">>>[test]:invalid sd dat io\n");
        }
    }

#if 0//!defined(__UPDATE_NEED_SFC)
    sfc_suspend(1); //关闭SFC
#endif
    printf("\n******* sd card init *********\n");
    err = sd_init_card(&sd_data);
    if (err) {
        printf("sd card init faild !\n");
        goto __loader_end;
    }
    memcpy(dev_name, "sd0", sizeof("sd0"));
#endif

#if USB_HOST_MODULE_CONTROL
#if defined(CONFIG_CPU_BR27)
    UPDATE_UDISK usb_pdata;
    memset((u8 *)&usb_pdata, 0x0, sizeof(UPDATE_UDISK));
    memcpy((u8 *)&usb_pdata, (void *)p_t->parm_priv, sizeof(UPDATE_UDISK));
    /* printf(">>>[test]:----------first ota-------------\n"); */
    /* printf_buf((u8 *)&usb_pdata.u, 32); */
    usb_private_param_config((u8 *)&usb_pdata.u, 32);
#endif
    /* static u8 read_buf[512]; */
    printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
    err = usb_host_mount(0, 0, 3, 20, 2000);
    if (err != 0) {
        printf(">>>[test]:usb_host_mount error err = %d\n", err);
        goto __loader_end;
    }
    memcpy(dev_name, "udisk0", sizeof("udisk0"));
#endif

    err = fat_init((const u8 *)dev_name);
    if (err) {
        printf(">>>[test]:fat init error err = %d\n", err);
        goto __loader_end;
    }
    printf("\n********* fat init *********\n");
    /* char file_patch[16] = "update.ufw"; */
    char file_patch[16] = "/*.ufw";

    //修改传入的名字
    u8 *p_latch_flag = mutual_update_param_ext_get(p_t, EXT_NEW_FILENAME);
    if (p_latch_flag) {
        printf(">>>[test]:new name = %s\n", p_latch_flag);
        memcpy(file_patch, p_latch_flag, strlen((const char *)p_latch_flag));
    }

    char ota_loader_patch[16] = {0};
#if USB_HOST_MODULE_CONTROL
    memcpy(ota_loader_patch, "usb_sec_ota.bin", sizeof(ota_loader_patch));
    /* char ota_loader_patch[16] = "usb_update2.bin"; */
#elif SD_MODULE_CONTROL
    memcpy(ota_loader_patch, "sd_sec_ota.bin", sizeof(ota_loader_patch));
    /* char ota_loader_patch[16] = "sd_update2.bin"; */
#else
    /* #error "not support ///" */
#endif

    err = mutual_f_open(&pfi, file_patch, FA_OPEN_EXISTING);
    if (err) {
        printf("fat open file faild !%s\n", file_patch);
        goto __loader_end;
    }
    printf("fat open file success ! file_size = %d\n", pfi.fs_msg.dinfo.obj.fsize);
    p_pfi = (void *)&pfi;

#endif

#if UART_UPDATA_MODULE_CONTROL
    TESTBOX_UP_UART uart_param;
    memcpy(&uart_param, p_t->parm_priv, sizeof(TESTBOX_UP_UART));

    //TODO: test
    /* memcpy(&uart_param.io_port[0], "USBDP", 5); */
    /* uart_param.baud = 500000; */
    //////////////////////

    /* char io_port_tx[4 + 1] = {0}; */
    /* char io_port_rx[4 + 1] = {0}; */
    /* sprintf(&io_port_tx[0], "P%c%02d", uart_param.control_io_tx / 16 + 'A', uart_param.control_io_tx % 16); */
    /* sprintf(&io_port_rx[0], "P%c%02d", uart_param.control_io_rx / 16 + 'A', uart_param.control_io_rx % 16); */
    jlfs_printf(">>>[test]:uart init , tx = %s, rx = %s, baud = %d\n", (const char *)&uart_param.io_port[0], (const char *)&uart_param.io_port[0], uart_param.baud);

    /* jlfs_printf(">>>[test]:io status : pu0 : %d, pd0: %d, hd0/1: %d. %d, con: %d \n", JL_PORTC->PU0 & BIT(4), JL_PORTC->PD0 & BIT(4), JL_PORTC->HD0 & BIT(4), JL_PORTC->HD1 & BIT(4), JL_PORTC->CON & BIT(4)); */

    uart_update_init((const char *)&uart_param.io_port[0], (const char *)&uart_param.io_port[0], uart_param.baud);

    char ota_loader_patch[16] = {0};
    memcpy(ota_loader_patch, "ut2_sec_ota.bin", sizeof(ota_loader_patch));

    p_pfi = NULL;
#endif

#if (defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT) || (defined(FIRST_EDR_UPDATA_SUPPORT_CONNECT) && FIRST_EDR_UPDATA_SUPPORT_CONNECT)
    int mutual_update_main_init(void *p);
    int ret = mutual_update_main_init(p_t);
    if (ret) {
        printf(">>>[test]:ble init error\n");
        goto __loader_end;
    }
    printf(">>>[test]:init OK\n");
    if (mutual_f_open(NULL, NULL, FA_OPEN_EXISTING)) {
        printf(">>>[test]:ble open error\n");
        goto __loader_end;
    }

    char ota_loader_patch[16] = {0};
#if defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT
    memcpy(ota_loader_patch, "ble_sec_ota.bin", sizeof(ota_loader_patch));
#endif
#if defined(FIRST_EDR_UPDATA_SUPPORT_CONNECT) && FIRST_EDR_UPDATA_SUPPORT_CONNECT
    memcpy(ota_loader_patch, "edr_sec_ota.bin", sizeof(ota_loader_patch));
#endif
    p_pfi = NULL;
#endif

    jlfs_printf(">>>[test]:find ota.bin\n");
    struct data_info ota_data_info;
    err = mutual_get_ufw_file_data_info((FIL *)p_pfi, "ota.bin", &ota_data_info);
    if (err) {
        printf("find ufw file_head error !\n");
        goto __loader_end;
    }

    jlfs_printf(">>>[test]:find second phase ota_loader\n");
    struct data_info loader1_data_info;
    err = mutual_get_ota_file_data_info((FIL *)p_pfi, &ota_data_info, ota_loader_patch, &loader1_data_info);
    if (err) {
        printf("find ota file_head error !\n");
        goto __loader_end;
    }

#if COMPRESS_ENABLE
    u8 *pdata = (u8 *)loader1_data_info.run_addr;
#else
    /* u8 *pdata = (u8 *)0x16000;//OTA_CODE_BEGIN; */
    u8 *pdata = (u8 *)&SEC_OTA_CODE_BEGIN;
#endif

#if defined(CONFIG_CPU_WL83) && defined(CONFIG_SDRAM_ENABLE)
    IcuInitial();
    DcuInitial();
#endif

    printf(">>>[test]:pdata = 0x%x\n", (u32)pdata);
#if (defined(FIRST_BLE_UPDATA_SUPPORT_CONNECT) && FIRST_BLE_UPDATA_SUPPORT_CONNECT) || (defined(FIRST_EDR_UPDATA_SUPPORT_CONNECT) && FIRST_EDR_UPDATA_SUPPORT_CONNECT)
    if (!mutual_notify_len(loader1_data_info.len)) {
        printf(">>>[test]:notify update len error\n");
        goto __loader_end;
    }
    u32 new_addr = loader1_data_info.addr + 32;
    u32 new_len = loader1_data_info.len;
    u16 read_len = 512;
    for (u32 i = 0; i < new_len;) {
        if (read_len + i > new_len) {
            read_len = new_len - i;
        }
        if (mutual_f_seek((void *)p_pfi, new_addr + i)) {
            printf(">>>[test]:ble seek addr:0x%x error\n", new_addr + i);
            goto __loader_end;
        }
        u32 rlen = mutual_f_read((void *)p_pfi, pdata + i, read_len);
        printf(">>>[test]:i= 0x%x, ram_addr = 0x%x\n", i, pdata + i);
        /* put_buf(pdata + i, rlen); */
        if (rlen != read_len) {
            printf(">>>[test]:ble read read_len:%d error\n", read_len);
            goto __loader_end;
        }
        i += read_len;
        wdt_clear();
    }
#else
    if (mutual_f_seek((void *)p_pfi, loader1_data_info.addr + 32)) {
        printf(">>>[test]:seek addr:0x%x error\n", loader1_data_info.addr + 32);
        goto __loader_end;
    }
    u32 rlen = mutual_f_read((void *)p_pfi, pdata, loader1_data_info.len);
    if (rlen != loader1_data_info.len) {
        printf(">>>[test]:read len:%d, expect:%d error\n", rlen, loader1_data_info.len);
        goto __loader_end;
    }
#endif
    printf(">>>[test]:jump second ota:\n");
    put_buf(pdata, 512);

#if defined(CONFIG_CPU_WL83) && defined(CONFIG_SDRAM_ENABLE)
    DcuFlushinvAll();
    IcuFlushinvAll();
#endif

#if UART_UPDATA_MODULE_CONTROL
    void uart_close();
    //串口一级跳到二级避免占住串口
    uart_close();
#endif

    // 跳转前,关闭所有中断的使能(硬件不可屏蔽中断除外),避免中断影响二级loader
    for (u16 i = 3; i < MAX_IRQ_ENTRY_NUM; i++) {
        bit_clr_ie(i);
    }
#if defined(FIRST_OTA_DEBUG_EXCEPTION) && FIRST_OTA_DEBUG_EXCEPTION
    exception_deinit();
    mask_api_init(putchar, NULL);
#endif
    // 关闭中断后不可再加打印

    void (*fun)() = (void (*)(void))pdata;
    /* fun(); */
    fun((void *)&update_args);
    /* printf(">>>[test]:pSDF = 0x%x\n", pSDF); */
    /* u32 ret = ((u32(*)(void *))pdata)((void *)pSDF); */


__loader_end:
    jlfs_printf("\n********** do finish *********\n");

    /* memset((u8 *)up_parm, 0, sizeof(struct UPDATA_PARM)); */
#if 1
    set_first_step_uart_result(UART_UPDATA, UPDATA_DEV_ERR);
    extern void chip_reset();
    chip_reset();
#else
    while (1) {
        wdt_clear();
    }
#endif


}

