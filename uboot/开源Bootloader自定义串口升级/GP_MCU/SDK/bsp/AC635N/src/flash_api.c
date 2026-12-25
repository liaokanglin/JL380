#include "asm/crc16.h"
#include "asm/sfc_flash.h"
#include "bsp_malloc.h"

//==========================================用户flash API函数说明=====================================================//
/*norflash_open函数是初始化flash硬件，在用户使用flash的API接口首先需要打开才能使用flash API(多次打开没有影响)
参数：name、device、arg为NULL即可。
*/
int norflash_open(const char *name, void **device, void *arg);

/*norflash_origin_read函数是直接SPI读取flash函数，用户应该使用的API接口。
当通过norflash_write函数写，则norflash_origin_read读取与写的相同，需要加解密则应用层用户自行处理。
参数：buf:数据地址，offset:flash地址，len:数据长度
*/
int norflash_origin_read(u8 *buf, u32 offset, u32 len);

/*norflash_read函数是CPU读取flash，用户应使用该API接口时需要注意：读写地址小于VM区域时会做加解密处理。
参数：device为NULL，buf:数据地址，offset:flash地址，len:数据长度
*/
int norflash_read(void *device, void *buf, u32 len, u32 offset);

/*norflash_write函数是直接SPI写flash函数，用户应该使用的API接口。
当通过norflash_write函数写，则norflash_origin_read读取与写的相同，需要加解密则应用层用户自行处理。
参数：device为NULL，buf:数据地址，offset:flash地址，len:数据长度
*/
int norflash_write(void *device, void *buf, u32 len, u32 offset);

/*norflash_ioctl，flash操作命令接口
参数：device为NULL
cmd：
IOCTL_GET_CAPACITY，获取flash容量（flash实际物理容量大小），arg为容量缓冲区的地址
IOCTL_ERASE_SECTOR，擦除扇区命令，arg为擦除扇区地址
IOCTL_GET_ID，获取flash ID命令，arg为ID缓冲区的地址
IOCTL_GET_UNIQUE_ID，获取flash的UUID，arg为UUID缓冲区的地址，地址可用大小为16字节
*/
int norflash_ioctl(void *device, u32 cmd, u32 arg);


//==================flash写地址小于MV区，norflash_read函数读取的数据需要进行先加密写进=========================//
void doe(u16 k, void *pBuf, u32 lenIn, u32 addr);//系统的加密函数
u32 get_system_enc_key(void);//系统加密秘钥
u32 get_norflash_vm_addr(void);//获取VM地址，VM长度为isd_config.ini文件配置的VM_LEN

//写地址小于VM区，数据进行加密，norflash_read读取才不出错
//当写flash不加密时，读取只能用norflash_origin_read
void flash_data_doe(u8 *buf, int len)
{
    doe(get_system_enc_key(), buf, len, 0);
}


//================用户flash API读写函，用户可直接使用==========================//
//初始化flash硬件接口
void flash_area_init(void)
{
    log_info("%s", __func__);
    u32 cap_size = 0;
    u32 flash_id = 0;
    u8 uuid[16] = {0};

    norflash_open(NULL, NULL, NULL);
    norflash_ioctl(NULL, IOCTL_GET_ID, (u32)&flash_id);//获取ID
    norflash_ioctl(NULL, IOCTL_GET_UNIQUE_ID, (u32)&uuid);//获取UUID
    norflash_ioctl(NULL, IOCTL_GET_CAPACITY, (u32)&cap_size);//获取容量
    printf("--->flash id = 0x%x , cap_size = %dKB \n", flash_id, cap_size / 1024);
    printf("--->flash uuid:");
    put_buf(uuid, 16);
}

int flash_area_erase(u32 addr, u32 len)
{
    log_info("%s[addr:0x%x len:%d]", __func__, addr, len);
    int ret;
    u32 erase_total_size = len;
    u32 erase_addr = addr;
    u32 erase_size = 4096;
    log_info("%s[0x%x %dK]", __func__, erase_addr, erase_total_size/1024);
    log_info("%s 64K align:%s", __func__, erase_addr%0x10000 ? "flase":"true");
    log_info("%s 4K align:%s",  __func__, erase_addr%0x1000 ? "flase":"true");
    while(erase_total_size){
        ret = norflash_ioctl(NULL, IOCTL_ERASE_SECTOR, erase_addr);//根据len，循环擦除
        if(ret != 0){
            log_info("%s norflash_erase err:%d", __func__, ret);
            return -1;
        }
        erase_addr += erase_size;
        erase_total_size -= erase_size;
    }
    return 0;
}

//使用该函数前，先调用norflash_open函数初始化flash硬件接口
int flash_area_write(u32 addr, u8 *buf, u32 len)
{
    log_info("%s[addr:0x%x len:%d]", __func__, addr, len);
    int ret = norflash_write(NULL, buf, len, addr);
    if(ret < 0)
        log_info("%s err:%d", __func__, ret);
    return ret;
}

//使用该函数前，先调用norflash_open函数初始化flash硬件接口
int flash_area_read(u32 addr, u8 *buf, u32 len)
{
    log_info("%s[addr:0x%x len:%d]", __func__, addr, len);
    /* int ret = norflash_origin_read(buf, addr, len); */
    int ret = norflash_read(NULL, buf, len, addr);
    if(ret < 0)
        log_info("%s err:%d", __func__, ret);
    return ret;
}
//==================用户flash API读写函，用户可直接使用===================================//



