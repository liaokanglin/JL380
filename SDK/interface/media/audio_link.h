#ifndef AUDIO_LINK_API_H
#define AUDIO_LINK_API_H

#include "generic/typedef.h"
#include "asm/alink.h"

//iis 模块相关
void *alink_init(void *hw_alink);  //iis 初始化
int alink_start(void *hw_alink);             //iis 开启
int alink_set_sr(void *hw_alink, u32 sr); 			//iis 设置采样率
int alink_get_sr(void *hw_alink); 				//iis 获取采样率
#if defined(ALINK_VERSION_01) && ALINK_VERSION_01
u32 alink_get_dma_len(void *hw_alink, u32 ch); 				//iis 获取DMA_LEN
void alink_set_rx_pns(void *hw_alink, u32 ch, u32 len);		//iis 设置接收PNS
void alink_set_tx_pns(void *hw_alink, u32 ch, u32 len);		//iis 设置发送PNS
#else
u32 alink_get_dma_len(void *hw_alink);
void alink_set_rx_pns(void *hw_alink, u32 len);
void alink_set_tx_pns(void *hw_alink, u32 len);
#endif
int alink_uninit_base(void *hw_alink, void *hw_channel);
int alink_uninit(void *hw_alink, void *hw_channel);
void alink_uninit_force(void *hw_alink);
void alink_sr(void *hw_alink, u32 rate);
u8 alink_get_irq_priority(void);				//iis 获取中断优先级(弱函数,应用可重定义)
/* void ALINK_OPNS_SET(u32 module, u32 ch, u32 x); */
// void ALINK_IPNS_SET(u32 module, u32 ch, u32 x);
// void ALINK_LEN_SET(u32 module, u32 ch, u32 x);
// u32 ALINK_FIFO_LEN(u32 module, u32 ch);

//iis 通道相关
void alink_set_irq_handler(void *hw_alink, void *hw_channel, void *priv, void (*handle)(void *priv, void *addr, int len));
void *alink_channel_init(void *hw_alink, void *hw_channel);
void alink_channel_io_init(void *hw_alink, void *hw_channel);
void alink_channel_close(void *hw_alink, void *hw_channel);
s32 *alink_get_addr(void *hw_channel);			//iis获取通道DMA地址
u32 alink_get_shn(void *hw_channel);			//iis获取通道SHN
u32 alink_get_shn_lock(void *hw_channel);
u32 alink_get_len(void *hw_channel);			//iis 获取长度LEN
void alink_set_shn(void *hw_channel, u32 len);	//iis设置通道SHN
void alink_set_shn_with_no_sync(void *hw_channel, u32 len);
u32 alink_get_swptr(void *hw_channel);			//iis获取通道swptr
void alink_set_swptr(void *hw_channel, u32 value);		//iis设置通道swptr
u32 alink_get_hwptr(void *hw_channel);			//iis获取通道hwptr
void alink_set_hwptr(void *hw_channel, u32 value);	//iis设置通道hwptr
void alink_set_ch_ie(void *hw_channel, u32 value);	//iis设置通道ie
void alink_clr_ch_pnd(void *hw_channel);			//iis清除通道pnd
int alink_get_ch_ie(void *hw_channel);
void alink_set_da2sync_ch(void *hw_alink);
void audio_alink_lock(u8 module_idx);
void audio_alink_unlock(u8 module_idx);
u32 alink_timestamp(u32 module_idx, u8 ch_idx);
void alink_sw_mute(void *hw_channel, u8 mute);

void alink0_info_dump(void);
void alink1_info_dump(void);

void alink_set_rx_mode(void *hw_alink, void *hw_channel);
void alink_release_rx_mode(void *hw_alink, void *hw_channel);
void alink_dma_free(void *hw_alink, void *hw_channel);
void alink_set_mrx_mode(void *hw_alink, void *hw_channel, u8 miis);
void alink_release_mrx_mode(void *hw_alink, u8 miis);
u32 alink_ch_mode(u32 alink_work_mode);
u32 alink_work_mode(u32 alink_work_mode);

#if defined(ALINK_VERSION_01) && ALINK_VERSION_01
//只支持iis base ch0直通dac,可配置界面选配dma是否使能
int audio_alink2dac_open(struct alink2da_param *param);
int audio_alink2dac_close(u8 module_idx);

//只支持dac直通iis base ch1，配置界面使能"DAC Alink DMA Shared En"
int audio_dac2alink_open(struct da2alink_param *param);
int audio_dac2alink_close(u8 module_idx);
#endif
#ifndef AUDIO_IIS_AT_RAM
#define AUDIO_IIS_AT_RAM
#endif
#endif
