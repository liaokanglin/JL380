#ifndef __CAM_UVC_JPEG_CHECK_H__
#define __CAM_UVC_JPEG_CHECK_H__

#include <stdint.h>

/* UVC 摄像头 MJPEG 帧结构校验(baseline JPEG)。
 *
 * 背景: 摄像头经 USB 发来的 MJPEG 帧偶有损坏 —— 熵编码数据中插入/丢失
 * 少量字节, 表现为照片底部出现花屏、彩色噪点或绿条纹; 极少数情况下还会
 * 在帧中间插入一个 FF D9(EOI)。这些损坏只影响最后一小段图像, 解码器
 * 不会报错, 但照片上能明显看出来。
 *
 * 校验方式: 按 JPEG 段结构走到 SOS, 然后用哈夫曼表把整帧扫描数据解一遍,
 * 检查 1) 每个 MCU 的码字都合法; 2) 系数游程不越界; 3) 扫描数据在解码
 * 完所有 MCU 之后才结束(中途遇到 EOI/其它标记即为截断); 4) 解完后紧跟
 * 的标记是 EOI。任何一项不满足都判定该帧损坏, 拍照时换下一帧。
 *
 * 只校验 baseline(SOF0/SOF1) 顺序编码; 渐进式(SOF2)等无法校验, 返回
 * OK 并在 reason 里标记 UNSUPPORT, 由调用方照常使用。 */

#define CAM_UVC_JPEG_OK              0
#define CAM_UVC_JPEG_ERR_FORMAT      1   /* 段结构非法 */
#define CAM_UVC_JPEG_ERR_MARKER      2   /* 未解完所有 MCU 就遇到标记(提前结束) */
#define CAM_UVC_JPEG_ERR_HUFF        3   /* 非法哈夫曼码 */
#define CAM_UVC_JPEG_ERR_COEF        4   /* 系数/游程越界(AC 溢出) */
#define CAM_UVC_JPEG_ERR_SHORT       5   /* 数据和段长度不足 */
#define CAM_UVC_JPEG_ERR_TAIL        6   /* 解完后不是 EOI */
#define CAM_UVC_JPEG_ERR_UNSUPPORT   7   /* 非 baseline, 未校验(视为通过) */

struct cam_uvc_jpeg_info {
    uint32_t mcus_total;   /* 该帧应有的 MCU 总数 */
    uint32_t mcus_done;    /* 实际解出的 MCU 数 */
    uint16_t width;
    uint16_t height;
    uint8_t  components;
    uint8_t  reason;       /* CAM_UVC_JPEG_* */
};

/* 返回 CAM_UVC_JPEG_OK 表示帧结构完整可放心存盘; 其它值见错误码。
 * UNSUPPORT 也会返回 OK(不认识的格式不做校验)。 */
int cam_uvc_jpeg_check(const uint8_t *data, uint32_t len,
                       struct cam_uvc_jpeg_info *info);

#endif /* __CAM_UVC_JPEG_CHECK_H__ */
