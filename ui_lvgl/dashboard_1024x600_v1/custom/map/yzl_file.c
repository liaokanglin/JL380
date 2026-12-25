/***************************************************************
*
*                       文件系统接口封装
*  内部实现：map_yzl_xxx 函数（基于JL fs/fs.h API）
*  外部暴露：file_t 句柄的统一文件操作接口
*
****************************************************************/

#include "system/includes.h"
#include "yzl_file.h"
#include "fs/fs.h"

/* file_t 与 FILE* 互转宏（32位平台指针可放入int） */
#define FH2FP(fh)  ((FILE *)(uintptr_t)(fh))
#define FP2FH(fp)  ((file_t)(uintptr_t)(fp))

/* 句柄有效性判断。file_t 是 FILE*，原来的 `fh < 0` 是**永远为假**的指针比较：
 * open 失败返回的 -1 变成 (FILE*)0xFFFFFFFF 一路放行，fclose() 进去走
 * fget_attrs() 按野指针读文件结构，直接 hmem read exception 打死芯片
 * （循环导航重启时 nav_system_deinit() -> map_yzl_close() 就是这么崩的）。
 * 合法句柄只有两种坏值：MAP_FILE_INVALID((file_t)-1) 和 NULL。 */
#define MAP_YZL_FH_INVALID(fh)  ((fh) == MAP_FILE_INVALID || (fh) == NULL)

// 确保POSIX标志宏定义（兼容不同系统）
#ifndef O_RDONLY
#define O_RDONLY    00
#define O_WRONLY    01
#define O_RDWR      02
#define O_CREAT     0100
#define O_TRUNC     01000
#define O_APPEND    02000
#endif

#ifndef SEEK_SET
#define SEEK_SET    0
#define SEEK_CUR    1
#define SEEK_END    2
#endif

/************************ 内部实现（map_yzl_xxx） ************************/
/*****************************************************************
 *
 *  Function: map_yzl_open
 *
 *  Description: 打开文件（基于JL fopen）
 *
 *  Parameters:
 *      - filename: 文件名
 *      - flags: 打开标志（O_RDONLY/O_WRONLY/O_RDWR/O_CREAT等）
 *
 *  Return:
 *      - file_t: 文件句柄，失败返回-1
 *
 *****************************************************************/
file_t map_yzl_open(const char* filename, int flags)
{
    if (filename == NULL || strlen(filename) == 0) {
        return MAP_FILE_INVALID;
    }
    FILE *fd = NULL;
    if (flags == O_RDONLY) {
        fd = fopen(filename, "r");
    } else if (flags == O_RDWR) {
        fd = fopen(filename, "w");//或"w+"，需调试
    } else {
        fd = fopen(filename, "w+");//或"w+"，需调试
    }
    if (fd == NULL) {
        return MAP_FILE_INVALID;
    }
    return FP2FH(fd);
}

/*****************************************************************
 *
 *  Function: map_yzl_read
 *
 *  Description: 读取文件（基于JL fread）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *      - buf: 数据缓冲区
 *      - len: 读取字节数
 *
 *  Return:
 *      - int: 实际读取字节数，0=EOF，失败返回-1
 *
 *****************************************************************/
int map_yzl_read(file_t fh, void* buf, size_t len)
{
    if (MAP_YZL_FH_INVALID(fh) || buf == NULL || len == 0) {
        return -1;
    }


    FILE *fp = FH2FP(fh);
    int ret = fread(buf, 1, len, fp);
    return ret;
}

/*****************************************************************
 *
 *  Function: map_yzl_write
 *
 *  Description: 写入文件（基于JL fwrite）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *      - buf: 数据缓冲区
 *      - len: 写入字节数
 *
 *  Return:
 *      - int: 实际写入字节数，失败返回-1
 *
 *****************************************************************/
/*****************************************************************
 *
 *  Function: map_yzl_write
 *
 *  Description: 写入文件（基于JL fwrite）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *      - buf: 数据缓冲区
 *      - len: 写入字节数
 *
 *  Return:
 *      - ssize_t: 实际写入字节数，失败返回-1
 *
 *****************************************************************/
/*****************************************************************
 *
 *  Function: map_yzl_write
 *
 *  Description: 写入文件（基于JL fwrite）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *      - buf: 数据缓冲区
 *      - len: 写入字节数
 *
 *  Return:
 *      - ssize_t: 实际写入字节数，失败返回-1
 *
 *****************************************************************/
ssize_t map_yzl_write(file_t fh, const void* buf, size_t len)
{
    printf("[MAP_YZL_WRITE] === Enter ===\n");
    printf("[MAP_YZL_WRITE] fh=%p, buf=%p, len=%d\n", fh, buf, (int)len);  // file_t 是 FILE*

    if (MAP_YZL_FH_INVALID(fh)) {
        printf("[MAP_YZL_WRITE] ERROR: Invalid file handle %p\n", fh);
        return -1;
    }

    if (buf == NULL) {
        printf("[MAP_YZL_WRITE] ERROR: Buffer is NULL\n");
        return -1;
    }

    if (len == 0) {
        printf("[MAP_YZL_WRITE] WARNING: len is 0, nothing to write\n");
        return 0;
    }

    FILE *fp = FH2FP(fh);
    printf("[MAP_YZL_WRITE] fp=%p\n", fp);

    if (fp == NULL) {
        printf("[MAP_YZL_WRITE] ERROR: Invalid FILE pointer (fp=NULL)\n");
        return -1;
    }

    // 打印前16字节
    printf("[MAP_YZL_WRITE] First 16 bytes of data: ");
    const unsigned char *data = (const unsigned char*)buf;
    int print_len = (len > 16 ? 16 : (int)len);
    for (int i = 0; i < print_len; i++) {
        printf("%02X ", data[i]);
    }
    printf("\n");

    // 执行写入
    printf("[MAP_YZL_WRITE] Calling fwrite... (len=%d)\n", (int)len);
    /* JL 平台的 fwrite 原型未声明 const，这里显式去掉限定符（只读写入不会修改源缓冲） */
    size_t ret = fwrite((void *)buf, len, 1, fp);
    printf("[MAP_YZL_WRITE] fwrite returned: %d\n", (int)ret);  // 改用 %d

    if (ret == 0 && len > 0) {
        printf("[MAP_YZL_WRITE] ERROR: fwrite returned 0 (write failed)\n");
        return -1;
    }

    if (ret != len) {
        printf("[MAP_YZL_WRITE] WARNING: Partial write! Wrote %d / %d bytes\n", (int)ret, (int)len);
    } else {
        printf("[MAP_YZL_WRITE] SUCCESS: Wrote all %d bytes\n", (int)ret);
    }

    printf("[MAP_YZL_WRITE] === Exit (return %d) ===\n", (int)ret);
    return (ssize_t)ret;
}
/*****************************************************************
 *
 *  Function: map_yzl_lseek
 *
 *  Description: 文件偏移（基于JL fseek）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *      - offset: 偏移量
 *      - whence: 偏移基准（SEEK_SET/SEEK_CUR/SEEK_END）
 *
 *  Return:
 *      - off_t: 新偏移量，失败返回-1
 *
 *****************************************************************/
off_t map_yzl_lseek(file_t fh, off_t offset, int whence)
{
    if (MAP_YZL_FH_INVALID(fh) || (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END)) {
        return -1;
    }


    FILE *fp = FH2FP(fh);
    return fseek(fp, offset, whence);
}

/*****************************************************************
 *
 *  Function: map_yzl_close
 *
 *  Description: 关闭文件（基于JL fclose）
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *
 *  Return:
 *      - int: 成功返回0，失败返回-1
 *
 *****************************************************************/
int map_yzl_close(file_t fh)
{
    if (MAP_YZL_FH_INVALID(fh)) {
        return -1;
    }


    FILE *fp = FH2FP(fh);
    return fclose(fp);
}

/*****************************************************************
 *
 *  Function: map_yzl_rm
 *
 *  Description: 删除文件（基于JL fdelete_by_name）
 *
 *  Parameters:
 *      - filename: 文件名
 *
 *  Return: None
 *
 *****************************************************************/
void map_yzl_rm(const char* filename)
{
    if (filename == NULL || strlen(filename) == 0) {
        return;
    }

    fdelete_by_name(filename);
}

/*****************************************************************
 *
 *  Function: map_yzl_get_size
 *
 *  Description: 获取文件大小
 *
 *  Parameters:
 *      - fh: 文件句柄（file_t）
 *
 *  Return:
 *      - int64_t: 文件大小（字节），失败返回 -1
 *
 *****************************************************************/
int map_yzl_get_size(file_t fh)
{
    if (MAP_YZL_FH_INVALID(fh)) {
        // printf("Error: Invalid file handle %d\n", fh);
        return -1;
    }

    FILE *fp = FH2FP(fh);
    if (fp == NULL) {
        // printf("Error: Invalid file pointer for handle %d\n", fh);
        return -1;
    }

    // 保存当前偏移位置
    long current_pos = ftell(fp);
    if (current_pos < 0) {
        // printf("Error: ftell failed\n");
        return -1;
    }

    // 移动到文件末尾
    if (fseek(fp, 0, SEEK_END) != 0) {
        // printf("Error: fseek to end failed\n");
        return -1;
    }

    // 获取文件大小
    int file_size = ftell(fp);
    if (file_size < 0) {
        // printf("Error: ftell at end failed\n");
        // 恢复原位置
        fseek(fp, current_pos, SEEK_SET);
        return -1;
    }

    // 恢复原位置
    fseek(fp, current_pos, SEEK_SET);

    // printf("File size: %d bytes\n", file_size);
    return (int)file_size;
}