#ifndef YZL_FILE_H
#define YZL_FILE_H

/***************************************************************
*
*                       文件系统接口封装头文件
*  声明内部封装的 map_yzl_xxx 系列函数
*  基于POSIX系统调用实现，仅暴露内部封装接口
*
****************************************************************/

// 引入必要的系统类型/宏定义

#include "mlp_tree.h"  // 用于size_t/off_t/file_t
#include <sys/types.h>  // 用于ssize_t

/* file_t 在杰理平台是 FILE*：open 失败返回 MAP_FILE_INVALID((file_t)-1)。
 * 旧代码用 `fh < 0` / `fh <= 0` 判断，对指针永远为假，统一改用本宏。 */
#define MAP_YZL_FH_INVALID(fh)  ((fh) == MAP_FILE_INVALID || (fh) == NULL)

/* fs/fs.h 已移至 yzl_file.c 内部包含，避免 FILE 类型污染其他编译单元 */

// 定义文件句柄类型（映射POSIX文件描述符）
// typedef int file_t;

// POSIX标志宏定义（兼容不同系统）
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

/************************ 内部封装函数声明 ************************/
#ifdef __cplusplus
extern "C" {
#endif




/**
 * @brief 内部封装 - 打开文件（基于POSIX open）
 * @param filename 文件名
 * @param flags 打开标志（O_RDONLY/O_WRONLY/O_RDWR/O_CREAT等）
 * @return 成功返回文件描述符（file_t），失败返回-1
 */
file_t map_yzl_open(const char* filename, int flags);

/**
 * @brief 内部封装 - 读取文件（基于POSIX read）
 * @param fh 文件描述符（file_t）
 * @param buf 数据缓冲区
 * @param len 读取字节数
 * @return 成功返回实际读取字节数，0=EOF，失败返回-1
 */
int map_yzl_read(file_t fh, void* buf, size_t len);

/**
 * @brief 内部封装 - 写入文件（基于POSIX write）
 * @param fh 文件描述符（file_t）
 * @param buf 数据缓冲区
 * @param len 写入字节数
 * @return 成功返回实际写入字节数，失败返回-1
 */
ssize_t map_yzl_write(file_t fh, const void* buf, size_t len);

/**
 * @brief 内部封装 - 设置文件偏移量（基于POSIX lseek）
 * @param fh 文件描述符（file_t）
 * @param offset 偏移量
 * @param whence 偏移基准（SEEK_SET/SEEK_CUR/SEEK_END）
 * @return 成功返回新偏移量，失败返回-1
 */
off_t map_yzl_lseek(file_t fh, off_t offset, int whence);

/**
 * @brief 内部封装 - 关闭文件（基于POSIX close）
 * @param fh 文件描述符（file_t）
 * @return 成功返回0，失败返回-1
 */
int map_yzl_close(file_t fh);

/**
 * @brief 内部封装 - 获取文件大小
 * @param fh 文件句柄（file_t）
 * @return 成功返回文件大小（字节），失败返回-1
 * @note 旧版漏了这条声明（实现一直有）。.mhp 方案合入时补上，调用方
 *       不再依赖隐式声明。
 */
int map_yzl_get_size(file_t fh);

/**
 * @brief 内部封装 - 获取文件状态（基于POSIX stat）
 * @param filename 文件名
 * @param buf 状态缓冲区
 * @return 成功返回0，失败返回-1
 * @note 该函数在实现中被注释，保留声明便于后续恢复
 */
//int map_yzl_stat(char* filename, struct stat* buf);

/**
 * @brief 内部封装 - 创建目录（基于POSIX mkdir）
 * @param path 目录路径
 * @param mode 目录权限
 * @return 成功返回0，失败返回-1
 * @note 该函数在实现中被注释，保留声明便于后续恢复
 */
//int map_yzl_mkdir(const char* path, mode_t mode);

/**
 * @brief 内部封装 - 删除文件（基于POSIX unlink/rm）
 * @param filename 要删除的文件名
 * @return 无返回值
 */
void map_yzl_rm(const char* filename);

#ifdef __cplusplus
}
#endif

#endif // YZL_FILE_H