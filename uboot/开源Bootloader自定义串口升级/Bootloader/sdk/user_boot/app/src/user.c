#include "user.h"
#include "printf.h"
#include "jlfs.h"
#include "usb/usb_stack.h"
#include "atomic.h"
#include "crc.h"
#include "dec.h"
#include "delay.h"

#define LOG_TAG_CONST       UPGRADE
#define LOG_TAG             "[user]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#include "log.h"

extern void chip_reset(void);
extern u32 get_uboot_offset(void);
extern void set_uboot_offset(u32 offset);
extern u16 jlfs_get_app_dir_head_datacrc(void);
extern u32 jlfs_get_flash_eoffset_size(void);
extern void *get_global_buffer(u32 size);
extern u8 *get_ut_up_buf_p(void);
extern u32 get_ut_up_rxlen(void);
extern void ut_up_tx_data(u8 *buf, u32 len);
extern void ut_device_mode(const char *ut_tx, const char *ut_rx, u32 baud);
extern void ut_devic_mode_close(void);
extern u32 usb_g_intr_read(const usb_dev usb_id, u32 ep, u8 *ptr, u32 len, u32 block);
extern u32 hid_tx_data(struct usb_device_t *usb_device, const u8 *buffer, u32 len);
extern void usb_disable_for_ota(void);
/*******************************************************************************
 *
 * 升级文件，必须和芯片的uboot一模一样
 * 不支持升级uboot，只支持app_code
 * 检查SDK工程 isd_config.ini，需要定义 SPECIAL_OPT=0; FORCE_4K_ALIGN=YES;
 *
 *******************************************************************************/

static JLFS_FILE fs;
typedef struct {
    u32 file_size;     // jl_isd.bin
    u32 file_crc;      // CRC_TYPE 的对应值
}FILE_INFO;
static FILE_INFO file_info;
static int update_written_size = 0;  // 已接收的bin文件大小
#define BUF_SIZE            (1024 * 4) //必须4K
static u8 bin_buf[BUF_SIZE];
enum{
    UPDATE_SEND_SUCCESS = 0,
    UPDATE_SEND_FAIL,
    UPDATE_SEND_CONTINUE,
};
static int update_send_msg_to_host(u32 msg);
typedef enum{
    UPDATE_STEP_START = 0,
    UPDATE_STEP_WRITE,
    UPDATE_STEP_VERIFY,
}UPDATE_STEP;
static UPDATE_STEP update_step = UPDATE_STEP_START;

static u32 read_32(u8 *p)
{
    return ((u32)(p[3]) << 24) | ((u32)(p[2]) << 16) | ((u32)(p[1]) << 8) | (p[0]);
}
static volatile int new_data;
void set_new_data_flag(int flag)
{
    new_data = flag;
}
static int recv_new_data_from_host(u8 **buf)
{
    int len = 0;
    local_irq_disable();
    if (new_data) {
        new_data = 0;
        len = get_ut_up_rxlen();
        *buf = (u8 *)get_ut_up_buf_p();
    }
    local_irq_enable();
    return len;
}
//用户自定义，可以用于区分产品类型，避免烧写错误固件
static int jl_su_devcie_check(u32 sdk_id)
{
    log_info("%s()sdk_id:0x%x", __func__, sdk_id);
    int ret = 0;
    u8 pid[16];
    u8 vid[16];
    memset(pid, 0x00, sizeof(pid));
    memset(vid, 0x00, sizeof(vid));
    jlfs_get_pid_vid(pid, vid);
    log_info("PID:%s VID:%s", pid, vid);
    if (sdk_id != 0x12345678){
        log_info("%s[sdk_id is error]", __func__);
        return -1;
    }
    return ret;
}
static int jl_su_device_init(u32 file_size, u32 file_crc)
{
    log_info("%s[file_size:%d file_crc:0x%x]", __func__, file_size, file_crc);
    file_info.file_size = file_size;
    file_info.file_crc = file_crc;
    u8 ret;
    u8 mode = 0; //读取模式 app_dir_head:0, uboot_zone:0, 双备份:3
    char *name = "app_dir_head"; //
    if (mode == 3) {
        ret = jlfs_get_idle_bank_info(&fs, mode);
    } else {
        ret = jlfs_fopen_by_name(&fs, name, mode);
    }
    if (ret) {
        log_info("%s error:%d", __func__, ret);
        return -1;
    }
//    u32 eoffset = jlfs_get_flash_eoffset_size(); //EOFFSET=0;//n*4k
//    jlfs_fseek(&fs, eoffset);
    log_info("flash.addr:0x%x size:%d pos:0x%x", fs.addr, fs.size, fs.pos);
    return 0;
}
//实际擦除flash地址 == fs.addr + fs.pos
#define JL_ERASE_TYPE_PAGE        1
#define JL_ERASE_TYPE_SECTOR      2
#define JL_ERASE_TYPE_BLOCK       3
static int jl_su_erase(u32 addr)
{
    jlfs_fseek(&fs, addr);
    /* log_info("flash.addr:0x%x size:%d pos:0x%x", fs.addr, fs.size, fs.pos); */
    u32 len = 0;
    u32 type = JL_ERASE_TYPE_SECTOR; //不能改动
    switch (type) {
    case JL_ERASE_TYPE_PAGE:
        len = 256;
        break;
    case JL_ERASE_TYPE_SECTOR:
        len = 4096;
        break;
    case JL_ERASE_TYPE_BLOCK:
        len = 65536;
        break;
    default:
        break;
    }
    u32 ret = jlfs_erase(&fs, len);
    log_info("%s[jlfs_erase addr:0x%x type:%d len:%d ret:%d]",
             __func__, addr, type, len, ret);
    if (ret == 0) {
        log_info("%s[jlfs_erase error:%d]", __func__, ret);
        return -1;
    }
    return ret;
}
//addr == upgrade_eoffset + (file_addr升级文件地址 - upgrade_add区域地址)
//实际写入flash地址 == fs.addr + fs.pos
static int jl_su_write_flash(u32 addr, u8 *buf, u32 len)
{
    jlfs_fseek(&fs, addr);
    /* log_info("flash.addr:0x%x size:%d pos:0x%x", fs.addr, fs.size, fs.pos); */
    /* put_buf(buf, 16); */
    u32 ret = jlfs_write(&fs, buf, len);
    log_info("%s[jlfs_write addr:0x%x len:%d ret:%d]", __func__, addr, len, ret);
    if (ret != len) {
        log_info("%s[jlfs_write error:%d]", __func__, ret);
        return -1;
    }
    return ret;
}
static int jl_su_updata_dual_bank_crc()
{
    u16 crc = file_info.file_crc;
    u32 ret = jlfs_updata_dual_bank_info(&fs, crc);
    log_info("%s[crc:0x%x ret:%d]", __func__, crc, ret);
    return ret;
}
static int jl_su_flash_crc(u32 addr, u32 len)
{
    int ret = 0;
    u16 crc = 0;
    u32 block_size = 4096;
    u32 block_count = len / block_size;
    u32 size = jlfs_get_flash_align_size();
    u8 *buf = get_global_buffer(size); //4K
    log_info("%s()addr:%x len:%d block_size:%d block_count:%d",
             __func__, addr, len, block_size, block_count);
    jlfs_fseek(&fs, addr);
    for (int i = 0; i < block_count; i++) {
        log_info("flash.addr:0x%x size:%d pos:0x%x", fs.addr, fs.size, fs.pos);
        jlfs_fread(&fs, buf, size);
        crc = chip_crc16(buf, size); // CRC-16/XMODEM Standard 杰理默认的
        log_info("block:%d crc:0x%x", i, crc);
    }
    return ret;
}
/********************************************************************************
 * 跟上位机通信接口
 * 自行按照协议，自行修改，这个写法只是个demo
 * 数据来源：串口
 * 数据包很小，需要缓存成一包大包：BUF_SIZE，必须按照4K，一个扇区大小来操作
 * 必须跳过uboot区，不升级uboot，只升级app_code
 *********************************************************************************/
static int update_deal(u8 step, u8 *buf, u32 len) //升级流程处理
{
    int ret = 0;
    log_info("%s[step:%d]", __func__, step);
    switch(step){
    case UPDATE_STEP_START:
        /* jl_su_devcie_check(); //需要检查升级文件是否对应，则自行添加 */
        u32 *data = (u32 *)buf; //buf 地址需要aligned(4)
        u32 file_size = data[0];
        u32 file_crc  = data[1];
        ret = jl_su_device_init(file_size, file_crc);
        update_send_msg_to_host(UPDATE_SEND_SUCCESS);
        break;
    case UPDATE_STEP_WRITE:
        //需要跳过uboot区，不升级uboot，只升级app_code
        //需要将升级文件地址，换算成写flash的地址，不是一一对应
        if(update_written_size >= fs.addr){
            u32 flash_addr = update_written_size + jlfs_get_flash_eoffset_size();
            if(flash_addr % 0x1000){
                log_info("%s[error: addr not align]", __func__);
            }
            flash_addr -= fs.addr;
            ret = jl_su_erase(flash_addr);
            ret = jl_su_write_flash(flash_addr, buf, len);
        }
        if(ret < 0){
            update_send_msg_to_host(UPDATE_SEND_FAIL);
        }else{
            update_written_size += len;
            update_send_msg_to_host(UPDATE_SEND_CONTINUE);
        }
        break;
    case UPDATE_STEP_VERIFY:
        /* jl_su_flash_crc(); //需要校验，则自行添加 */
        update_send_msg_to_host(UPDATE_SEND_SUCCESS);
        return 0xFF;
        break;
    }
    return ret;
}
static int update_send_msg_to_host(u32 msg)
{
    int ret = 0;
    char * str = NULL;
    log_info("%s[msg:%d]", __func__, msg);
    switch(msg)
    {
    case UPDATE_SEND_SUCCESS:  //成功
        str = "success\r\n";
        break;
    case UPDATE_SEND_FAIL:     //失败
        str = "fail\r\n";
        break;
    case UPDATE_SEND_CONTINUE: //上一组数据处理成功，继续下一组
        str = "continue\r\n";
        break;
    }
    ut_up_tx_data((u8 *)str, strlen(str));
    return ret;
}
static void upgrade_loop(void)
{
    log_info("%s", __func__);
    static u8 *buf = NULL;
    static int len = 0;
    static u32 size = 0; //缓存大小
    int ret = 0;
    while (1) {
        len = recv_new_data_from_host(&buf);
        if (len <= 0) {
            wdt_clr();
            continue;
        }
        if(update_step == UPDATE_STEP_WRITE){
            if((size < BUF_SIZE) && (size + len <= BUF_SIZE)){
                memcpy(bin_buf + size, buf, len);
                size += len;
            }else{
                log_error("%s size + len over BUF_SIZE", __func__);
            }
            if((size == BUF_SIZE)
               ||(size + update_written_size >= file_info.file_size))
            {
                if(size + update_written_size >= file_info.file_size){
                    update_step = UPDATE_STEP_VERIFY;
                }
                //缓存到4KB，才能调用flash擦写接口
                update_deal(UPDATE_STEP_WRITE, bin_buf, size);
                size = 0;
            }
        }else{
            if((buf[0] == 0x55) && (buf[1] == 0xAA)){
                u32 data[2];
                data[0] = read_32(buf + 2); //file_size
                data[1] = read_32(buf + 6); //file_crc
                ret = update_deal(UPDATE_STEP_START, (u8 *)data, sizeof(data));
                if(ret == 0){
                    update_step = UPDATE_STEP_WRITE;
                }
            }
            if((buf[0] == 0xAA) && (buf[1] == 0x55)){
                ret = update_deal(UPDATE_STEP_VERIFY, NULL, 0);
                if(ret == 0xFF){
                    return; //升级成功，退出循环
                }
            }
        }
    }
}
u8 user_check_upgrade(u32 jlfs_err)
{
    log_info("%s[jlfs_err:%d]", __func__, jlfs_err);
    u8 pid[16];
    u8 vid[16];
    memset(pid, 0x00, sizeof(pid));
    memset(vid, 0x00, sizeof(vid));
    jlfs_get_pid_vid(pid, vid);
    log_info("PID:%s VID:%s", pid, vid);
    u8 mac[6];
    jlfs_get_bt_mac(mac);
    log_info("jlfs_get_bt_mac:");
    put_buf(mac, sizeof(mac));
    u32 flash_alignsize = jlfs_get_flash_align_size();
    u32 flash_app_base_addr = jlfs_get_flash_app_base_addr();
    u32 flash_offset_size = jlfs_get_flash_eoffset_size(); //EOFFSET=0;//n*4k
    u32 flash_uboot_offset = get_uboot_offset();
    log_info("flash_alignsize = %d", flash_alignsize);
    log_info("flash_app_start_addr = 0x%x", flash_app_base_addr);
    log_info("flash_offset_size = 0x%x", flash_offset_size);
    log_info("flash_uboot_offset = 0x%x", flash_uboot_offset);
    if (flash_uboot_offset == 1024 * 64) {
        log_info("cpoy uboot\n");
        JLFS_FILE app_head = {
            .addr = flash_app_base_addr,
            .size = flash_alignsize,
            .pos  = 0,
        };
        JLFS_FILE file_paste = {
            .addr = flash_offset_size,
            .size = flash_app_base_addr,
        };
        JLFS_FILE file_copy = {
            .addr = flash_uboot_offset,
            .size = flash_app_base_addr,
        };
        jlfs_erase(&app_head, app_head.size);
        set_uboot_offset(flash_offset_size);
        jlfs_fseek(&file_paste, 0);
        jlfs_erase(&file_paste, file_paste.size);
        u32 len;
        u32 size = flash_alignsize;
        u8 *buf = get_global_buffer(size);
        jlfs_fseek(&file_copy, 0);
        jlfs_fseek(&file_paste, 0);
        do {
            len = jlfs_fread(&file_copy, buf, size);
            if (!len) {
                break;
            }
            jlfs_write(&file_paste, buf, len);
        } while (1);
    }
    u8 ret = jlfs_fopen_by_name(&fs, "app_dir_head", 0);
    if (ret) {
        log_info("jlfs_fopen_by_name(app_dir_head) is error");
        return 1;
    }
    log_info("flash.addr:0x%x size:%d pos:0x%x", fs.addr, fs.size, fs.pos);
    ut_device_mode("PA01", "PA02", 1000000);
    upgrade_loop();
    //升级完成，退出uboot，启动app_code
#if (USB_MODE == 1)
    usb_disable_for_ota();
#else
    ut_devic_mode_close();
#endif
#if(USE_UPGRADE_MAGIC)
    uboot_set_uart_upgrade_succ();
#endif
    chip_reset();
    return 0;
}


/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////
//通过检测标志位进入升级，可以由app层跳转过来
//详细见文档说明
extern u32 nvram_list[];
#define NV_RAM_LIST_ADDR  (nvram_list)
//数据要与升级前匹配 start ok
static const u8 uboot_uart_upgrade_mode_magic[8] = {
    'u', 'b', 'o', 'o', 't', 0x5a, 's', 't',
};

static const u8 uboot_uart_upgrade_succ_magic[8] = {
    'u', 'b', 'o', 'o', 't', 0xa5, 'o', 'k',
};


u8 uboot_check_upgrade_magic()
{
    if (memcmp((char *)NV_RAM_LIST_ADDR, uboot_uart_upgrade_mode_magic,
               sizeof(uboot_uart_upgrade_mode_magic)) == 0) {
        memset((char *)NV_RAM_LIST_ADDR, 0, sizeof(uboot_uart_upgrade_mode_magic));
        log_info("\n*************** check_upgrade flag ok  *****************\n\n");
        return 1;
    }
    return 0;
}

void uboot_set_uart_upgrade_succ()
{
    memcpy((char *)NV_RAM_LIST_ADDR, uboot_uart_upgrade_succ_magic,
           sizeof(uboot_uart_upgrade_succ_magic));
}
