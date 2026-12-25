#include "asm/includes.h"
#include "asm/sfc_flash.h"
#include "bsp_malloc.h"

extern void io_debug(u8 en);

extern void flash_area_init(void);
extern int flash_area_erase(u32 addr, u32 len);
extern int flash_area_write(u32 addr, u8 *buf, u32 len);
extern int flash_area_read(u32 addr, u8 *buf, u32 len);

u32 vm_start_addr = 0;
#define TEST_ADDR   0x9000 //VM_START_ADDR
#define TEST_SIZE   (16 * 1024) //256 //512
static u8 buf[TEST_SIZE] __attribute__((aligned(4)));
static u8 buf1[TEST_SIZE] __attribute__((aligned(4)));
void user_flash_test(void)
{
    log_info("%s", __func__);

    //1.初始化flash硬件，并读取ID、UUID、容量等
    flash_area_init();

    //4096字节读写测试
    log_info("%s -> read_write_test", __func__);
    io_debug(1);

    flash_area_read(vm_start_addr, buf, sizeof(buf)); //测试，读
    put_buf(buf, 16);
    put_buf(buf + TEST_SIZE - 16, 16);

    for(u32 i = 0; i < sizeof(buf); i++)
    {
        buf[i] += i;
    }
    flash_area_erase(vm_start_addr, sizeof(buf));

    //2.写数据
    put_buf(buf, 16);
    put_buf(buf + TEST_SIZE - 16, 16);
    flash_area_write(vm_start_addr, buf, sizeof(buf)); //测试，写

    memset(buf1, 0, sizeof(buf1));
    put_buf(buf1, 16);
    put_buf(buf1 + TEST_SIZE - 16, 16);
    //3.读数据
    flash_area_read(vm_start_addr, buf1, sizeof(buf1)); //测试，读
    put_buf(buf1, 16);
    put_buf(buf1 + TEST_SIZE - 16, 16);

    if(0 == memcmp(buf, buf1, sizeof(buf))){
        log_info("buf and buf1 memcpy pass");
    }else{
        log_info("buf and buf1 memcpy err");
    }
    io_debug(0);
}
