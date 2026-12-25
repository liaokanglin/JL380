#include "media/audio_iis.h"
#include "app_config.h"
#include "audio_config.h"
#include "audio_cvp.h"
#include "Resample_api.h"
#include "audio_multi_mic.h"
#include "gpio_config.h"
#if MULTI_MIC_NODE_PDM_ENABLE
#include "audio_pdm.h"
#endif
#include "effects/convert_data.h"

#if defined(CONFIG_CPU_BR28)
#include "audio_tdm.h"
#endif

#if TCFG_MULTI_MIC_NODE_ENABLE

#if 0
#define MULTI_MIC_LOG	printf
#else
#define MULTI_MIC_LOG(...)
#endif/*log_en*/

static void *multi_mic_alink_hdl = NULL;
static void *multi_mic_alink_ch = NULL;
static ALINK_PARM multi_mic_alink_param;
static struct alnk_hw_ch *multi_mic_alink_ch_cfg = NULL;

#ifndef TDM_CH_NUM
#define TDM_CH_NUM          2
#endif

#define MULTI_MIC_SLOT_IDX          	 	(0)
#define MULTI_MIC_AXIS_USED          		(0)
#define IIS_DMA_SIZE            			(4096)
#if defined(CONFIG_CPU_BR28)
u8 axis_data[IIS_DMA_SIZE / 2 / 8];
#endif

struct pdm_file_cfg {
    u8 plnk_ch_num;
    u16 io_sclk_uuid;
    u16 io_ch0_uuid;
    u16 io_ch1_uuid;
} __attribute__((packed));

struct iis_cfg {
    u8  ch_en[ALINK_CH_NUM_MAX];	//0:关闭 1：使能
    u8  ch_dir[ALINK_CH_NUM_MAX];	//1:输入 0:输出
    struct iis_file_cfg file_cfg;   // ALINK配置
    struct iis_io_cfg   io_cfg;     // IO配置
};

#if MULTI_MIC_NODE_PDM_ENABLE
struct pdm_mic_cfg {
    void *pdm_mic;
    u8 dump_cnt;
    PLNK_PARM *pdm_mic_param;
};

static struct pdm_mic_cfg *pdm_g = NULL;
#endif
static struct iis_cfg	iis_cfg_g;

static u8 multi_mic_dig_slot_num;           /* 每帧 SLOT 数 */
static u8 multi_mic_dig_slot_idx;           /* 取第几个 SLOT */
static multi_mic_dig_isr_t multi_mic_dig_isr_cb;

void multi_mic_dig_set_slot(u8 slot_idx)
{
    multi_mic_dig_slot_idx = slot_idx;
}

void multi_mic_dig_set_isr_cb(multi_mic_dig_isr_t cb)
{
    multi_mic_dig_isr_cb = cb;
}

static void multi_mic_dig_config(u8 slot_num)
{
    multi_mic_dig_slot_num = slot_num;
}


/* 提取2通道slot中slot 0或者slot 1通道的数据 */
int  pcm_two_slot_to_single(void *input, void *output, u16 len, u8 ch)
{
    short *in;
    short *out;
    if (input == NULL || output == NULL) {
        return -1;
    }

    if (ch != 0 && ch != 1) {
        return -1;
    }

    in = (short *)input;
    out = (short *)output;
    u16 points = len >> 2;
    for (int i = 0; i < points; i++) {
        out[i] = in[i * 2 + ch];
    }
    return 0;
}

/* 提取4通道slot中slot 0和slot 2通道的数据 */
int pcm_four_slot_to_dual(void *out, void *in, u16 len)
{
    if (!out || !in) {
        return -1;
    }
    s16 *outbuf = out;
    s16 *inbuf = in;
    len >>= 3;
    while (len--) {
        *outbuf++ = inbuf[0];
        *outbuf++ = inbuf[2];
        inbuf += 4;
    }
    return 0;
}

/* 提取4通道数据中指定通道的数据 */
int pcm_qual_to_sigle_pcm(u8 index, void *out, void *in, u16 len)
{
    if (!out || !in) {
        return -1;
    }
    s16 *outbuf = out;
    s16 *inbuf = in;
    len >>= 3;
    while (len--) {
        *outbuf++ = inbuf[index];
        inbuf += 4;
    }
    return 0;
}

/* 提取8通道数据中指定通道的数据 */
void pcm_data_get_index(u8 ch_idx, void *out, void *in, u16 len)
{
    s16 *outbuf = out;
    s16 *inbuf = in;

    u16 points = len >> 4;

    s16 *in_ptr = inbuf;
    s16 *out_ptr = outbuf;

    for (int i = 0; i < points; i++) {
        switch (ch_idx) {
        case 0:
            *out_ptr++ = *in_ptr;
            break;
        case 1:
            *out_ptr++ = *(in_ptr + 1);
            break;
        default:
            *out_ptr++ = *(in_ptr + 2);
            break;
        }
        in_ptr += 8;
    }
}

static void iis_tdm_rx_handle(void *priv, void *buf, int len)
{
    static s16 dig_tmp[MULTI_MIC_DIG_IRQ_POINTS];
    const s16 *in = (const s16 *)buf;
    u8 slots = multi_mic_dig_slot_num;
    u8 slot  = multi_mic_dig_slot_idx;

    (void)len;
    if (!slots || !multi_mic_dig_isr_cb) {
        return;
    }
    if (slot >= slots) {
        slot = 0;
    }

    for (u16 i = 0; i < MULTI_MIC_DIG_IRQ_POINTS; i++) {
        dig_tmp[i] = in[i * slots + slot];
    }
    multi_mic_dig_isr_cb(slot, dig_tmp, MULTI_MIC_DIG_IRQ_POINTS);
#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
#if defined(CONFIG_CPU_BR28)
    u8 *u8_buf = (u8 *)buf;
    u16 valid_len = len / 8;

    for (u16 i = 0; i < valid_len; i += 2) {
#if (MULTI_MIC_AXIS_USED == 0)
        //acc x axis
        axis_data[i + 0] = u8_buf[1];
        axis_data[i + 1] = u8_buf[2];
#elif (MULTI_MIC_AXIS_USED == 1)
        //acc y axis
        axis_data[i + 0] = u8_buf[6];
        axis_data[i + 1] = u8_buf[0];
#else
        //acc z axis
        axis_data[i + 0] = u8_buf[4];
        axis_data[i + 1] = u8_buf[5];
#endif
        u8_buf += 16;
    }
    audio_cvp_develop_tdm_iis_data_push((s16 *)axis_data, valid_len);
#else
    pcm_data_get_index(MULTI_MIC_SLOT_IDX, buf, buf, len);
    len >>= 3;
    audio_cvp_develop_tdm_iis_data_push(buf, len);
#endif
#endif
}

static void audio_tdm_iis_cfg_read(void)
{
    audio_iis_read_cfg(ALINK0, &iis_cfg_g.file_cfg);
    iis_cfg_g.io_cfg.mclk  = uuid2gpio(iis_cfg_g.file_cfg.io_mclk_uuid);
    iis_cfg_g.io_cfg.sclk  = uuid2gpio(iis_cfg_g.file_cfg.io_sclk_uuid);
    iis_cfg_g.io_cfg.lrclk = uuid2gpio(iis_cfg_g.file_cfg.io_lrclk_uuid);
    for (int i = 0; i < ALINK_CH_NUM_MAX; i++) {
        iis_cfg_g.ch_en[i]	= iis_cfg_g.file_cfg.hwcfg[i].en;
        iis_cfg_g.ch_dir[i]	= iis_cfg_g.file_cfg.hwcfg[i].dir;
        iis_cfg_g.io_cfg.data_io[i] = uuid2gpio(iis_cfg_g.file_cfg.hwcfg[i].data_io_uuid);
    }


#if 0
    MULTI_MIC_LOG("[CFG] role=%d clk_mode=%d | [IO] mclk=%d sclk=%d lrclk=%d | ",
                  iis_cfg_g.file_cfg.role, ALINK0_CLK_MODE,
                  iis_cfg_g.io_cfg.mclk,
                  iis_cfg_g.io_cfg.sclk,
                  iis_cfg_g.io_cfg.lrclk);

    for (int i = 0; i < ALINK_CH_NUM_MAX; i++) {
        MULTI_MIC_LOG("%d=ch_en:%d ch_dir:%d data:%d ", i, iis_cfg_g.ch_en[i], iis_cfg_g.ch_dir[i], iis_cfg_g.io_cfg.data_io[i]);
    }
#endif
}

static int get_enable_data_io(u8 *ch_idx)
{
    for (int i = 0; i < ALINK_CH_NUM_MAX; i++) {
        if (iis_cfg_g.ch_en[i] && iis_cfg_g.ch_dir[i]) {
            *ch_idx = i;
            return iis_cfg_g.io_cfg.data_io[i];
        }
    }
    return -1;
}


#if MULTI_MIC_NODE_PDM_ENABLE
/* PDM麦初始化: 只注册DMIC通道并设置采样率, 不启动ADC */
int multi_mic_pdm_init(void *param, u32 sample_rate, u8 bit_width, u16 irq_points,
                       multi_mic_pdm_isr_t isr_cb, void *priv)
{
    struct pdm_file_cfg *p = (struct pdm_file_cfg *)param;

    pdm_g = zalloc(sizeof(struct pdm_mic_cfg));
    pdm_g->pdm_mic_param = zalloc(sizeof(PLNK_PARM));
    pdm_g->dump_cnt = 10;
#if MULTI_MIC_PDM_STANDALONE_IRQ
    pdm_g->pdm_mic_param->dma_len = irq_points * 2;
#else
    pdm_g->pdm_mic_param->dma_len = irq_points * ((bit_width == ADC_BIT_WIDTH_16) ? 2 : 4);
#endif
    pdm_g->pdm_mic_param->isr_cb  = isr_cb;
    pdm_g->pdm_mic_param->private_data = priv;

    u8 plnk_ch_num = p->plnk_ch_num;
    pdm_g->pdm_mic_param->sclk_io = uuid2gpio(p->io_sclk_uuid);
    MULTI_MIC_LOG("PDM_IDX: %d\n", plnk_ch_num);

    /*
     * V2芯片: ch0/ch1共用io_ch0(DAT0), ch2/ch3共用io_ch1(DAT1);
     * V1独立PLNK芯片: 选2路时ch1用io_ch1_uuid, 未配置则与ch0共用DAT0。
     */
    u8 pdm_io0 = uuid2gpio(p->io_ch0_uuid);
    u8 pdm_io1 = p->io_ch1_uuid ? uuid2gpio(p->io_ch1_uuid) : pdm_io0;

    pdm_g->pdm_mic_param->sclk_fre = MULTI_MIC_PDM_SCLK;
    pdm_g->pdm_mic_param->sr = sample_rate;
#if ((defined PDM_VERSION) && (PDM_VERSION == AUDIO_PDM_V2))
    if (plnk_ch_num & AUDIO_PDM_MIC_0) {
        pdm_g->pdm_mic_param->data_cfg[0].en = 1;
        pdm_g->pdm_mic_param->data_cfg[0].io = pdm_io0;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_1) {
        pdm_g->pdm_mic_param->data_cfg[1].en = 1;
        pdm_g->pdm_mic_param->data_cfg[1].io = pdm_io0;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_2) {
        pdm_g->pdm_mic_param->data_cfg[2].en = 1;
        pdm_g->pdm_mic_param->data_cfg[2].io = pdm_io1;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_3) {
        pdm_g->pdm_mic_param->data_cfg[3].en = 1;
        pdm_g->pdm_mic_param->data_cfg[3].io = pdm_io1;
    }
#else
    if (plnk_ch_num > 0) {
        pdm_g->pdm_mic_param->data_cfg[0].en = 1;
        pdm_g->pdm_mic_param->data_cfg[0].io = pdm_io0;
    }
#if MULTI_MIC_PDM_MAX_CH > 1
    if (plnk_ch_num > 1) {
        pdm_g->pdm_mic_param->data_cfg[1].en = 1;
        pdm_g->pdm_mic_param->data_cfg[1].io = pdm_io1;
    }
#endif
#endif

#if 0
    MULTI_MIC_LOG("plnk_ch_num %d", plnk_ch_num);
    MULTI_MIC_LOG("sclk_io %d", pdm_g->pdm_mic_param->sclk_io);
    MULTI_MIC_LOG("ch0_io %d", pdm_g->pdm_mic_param->data_cfg[0].io);
    MULTI_MIC_LOG("ch1_io %d", pdm_g->pdm_mic_param->data_cfg[1].io);
    MULTI_MIC_LOG("ch3_io %d", pdm_g->pdm_mic_param->data_cfg[2].io);
    MULTI_MIC_LOG("ch4_io %d", pdm_g->pdm_mic_param->data_cfg[3].io);
#endif

#if ((defined PDM_VERSION) && (PDM_VERSION == AUDIO_PDM_V2))
    if (plnk_ch_num & AUDIO_PDM_MIC_0) {
        pdm_g->pdm_mic_param->ch_cfg[0].en = 1;
        pdm_g->pdm_mic_param->ch_cfg[0].mode = DATA0_SCLK_RISING_EDGE;
        pdm_g->pdm_mic_param->ch_cfg[0].mic_type = DIGITAL_MIC_DATA;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_1) {
        pdm_g->pdm_mic_param->ch_cfg[1].en = 1;
        pdm_g->pdm_mic_param->ch_cfg[1].mode = DATA0_SCLK_FALLING_EDGE;
        pdm_g->pdm_mic_param->ch_cfg[1].mic_type = DIGITAL_MIC_DATA;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_2) {
        pdm_g->pdm_mic_param->ch_cfg[2].en = 1;
        pdm_g->pdm_mic_param->ch_cfg[2].mode = DATA1_SCLK_RISING_EDGE;
        pdm_g->pdm_mic_param->ch_cfg[2].mic_type = DIGITAL_MIC_DATA;
    }
    if (plnk_ch_num & AUDIO_PDM_MIC_3) {
        pdm_g->pdm_mic_param->ch_cfg[3].en = 1;
        pdm_g->pdm_mic_param->ch_cfg[3].mode = DATA1_SCLK_FALLING_EDGE;
        pdm_g->pdm_mic_param->ch_cfg[3].mic_type = DIGITAL_MIC_DATA;
    }
#else
    if (plnk_ch_num > 0) {
        pdm_g->pdm_mic_param->ch_cfg[0].en = 1;
        pdm_g->pdm_mic_param->ch_cfg[0].mode = DATA0_SCLK_RISING_EDGE;
        pdm_g->pdm_mic_param->ch_cfg[0].mic_type = DIGITAL_MIC_DATA;
    }
#if MULTI_MIC_PDM_MAX_CH > 1
    if (plnk_ch_num > 1) {
        pdm_g->pdm_mic_param->ch_cfg[1].en = 1;
        /* 与ch0同一根DAT0则取下降沿, 独立DAT1则取DATA1下降沿 */
        if (pdm_g->pdm_mic_param->data_cfg[0].io == pdm_g->pdm_mic_param->data_cfg[1].io) {
            pdm_g->pdm_mic_param->ch_cfg[1].mode = DATA0_SCLK_FALLING_EDGE;
        } else {
            pdm_g->pdm_mic_param->ch_cfg[1].mode = DATA1_SCLK_FALLING_EDGE;
        }
        pdm_g->pdm_mic_param->ch_cfg[1].mic_type = DIGITAL_MIC_DATA;
    }
#endif
#endif
    audio_mic_pwr_ctl(MIC_PWR_ON);
    pdm_g->pdm_mic = plnk_init(pdm_g->pdm_mic_param);
    return 0;
}

void multi_mic_pdm_start(void)
{
    plnk_start(pdm_g->pdm_mic);
}
#endif

static int audio_tdm_iis_alink_open(ALINK_MODE mode, u8 bit_width, u8 ch_mode,
                                    u8 slot_num, u8 ch_idx, u8 data_io, u32 dma_len,
                                    u32 sample_rate)
{
    u8 bw = (bit_width == 24) ? 24 : 16;

    memset(&multi_mic_alink_param, 0, sizeof(multi_mic_alink_param));
    multi_mic_alink_param.module      = ALINK0;
    multi_mic_alink_param.mclk_io     = iis_cfg_g.io_cfg.mclk;
    multi_mic_alink_param.sclk_io     = iis_cfg_g.io_cfg.sclk;
    multi_mic_alink_param.lrclk_io    = iis_cfg_g.io_cfg.lrclk;
    multi_mic_alink_param.mode        = mode;
    multi_mic_alink_param.role        = (ALINK_ROLE)iis_cfg_g.file_cfg.role;
    multi_mic_alink_param.clk_mode    = (ALINK_CLK_MODE)ALINK0_CLK_MODE;
    multi_mic_alink_param.bitwide     = (ALINK_DATA_BW)bw;
    multi_mic_alink_param.sample_rate = sample_rate;
    multi_mic_alink_param.buf_mode    = IIS_USE_DOUBLE_BUF_MODE_EN ? ALINK_BUF_DUAL : ALINK_BUF_CIRCLE;
    multi_mic_alink_param.da2sync_ch  = 0xff;
    multi_mic_alink_param.io_drive_strength_mode = ALINK0_IO_DRIVE_STRENGTH_MODE;

    multi_mic_alink_param.rx_pns = (u16)(MULTI_MIC_DIG_IRQ_POINTS *
                                         ((bw == 24) ? 4 : 2) * slot_num / 4);
#if ALINK_MODE_SEL
    multi_mic_alink_param.slot_num    = slot_num;
#endif
#if ALINK_FRAME_MODE_EN
    multi_mic_alink_param.sclk_per_frame = (bw == 24) ? ALINK_FRAME_64SCLK : ALINK_FRAME_32SCLK;
#endif
#if !(defined(ALINK_VERSION_01) && ALINK_VERSION_01)
    multi_mic_alink_param.dma_len = dma_len;
#endif

    multi_mic_alink_ch_cfg = zalloc(sizeof(struct alnk_hw_ch));
    /*
     * 只接 ALINK0 的 RX 麦克风通道, 必须使能通道中断;
     * rx_dma_ctrl=0 表示 DMA buf 在 init 时申请 (SDK 默认).
     * adv_cfg.slot_en/slot_gate_en 是 TX 用的 SLOT 高阻控制, RX 不涉及, 保持 0.
     */
    multi_mic_alink_ch_cfg->cfg.module    = ALINK0;
    multi_mic_alink_ch_cfg->cfg.ch_idx    = (ALINK_CH)ch_idx;
    multi_mic_alink_ch_cfg->cfg.bit_width = bw;
    multi_mic_alink_ch_cfg->cfg.data_io   = data_io;
    multi_mic_alink_ch_cfg->cfg.ch_ie     = 1;
    multi_mic_alink_ch_cfg->cfg.dir       = ALINK_DIR_RX;
    multi_mic_alink_ch_cfg->cfg.rx_dma_ctrl = 0;
    multi_mic_alink_ch_cfg->cfg.isr_cb    = iis_tdm_rx_handle;
    multi_mic_alink_ch_cfg->cfg.priv      = NULL;
#if ALINK_MODE_SEL
    multi_mic_alink_ch_cfg->cfg.ch_mode   = ch_mode;
#endif
#if defined(ALINK_VERSION_01) && ALINK_VERSION_01
    multi_mic_alink_ch_cfg->dma_len = dma_len;
    multi_mic_alink_ch_cfg->cfg.adv_cfg.dma_en = 1;
#endif

    multi_mic_alink_hdl = alink_init(&multi_mic_alink_param);
    multi_mic_alink_ch = alink_channel_init(multi_mic_alink_hdl, multi_mic_alink_ch_cfg);
    alink_start(multi_mic_alink_hdl);
    return 0;
}

int audio_tdm_iis_start(void *param)
{
    struct tdm_iis_param *p = (struct tdm_iis_param *)param;
    MULTI_MIC_LOG("nch=%d mic_type=%d in_sr=%d out_sr=%d iis_map=%d\n",
                  p->nch, p->mic_type,
                  p->in_sample_rate, p->out_sample_rate,
                  p->iis_ch_map);

    if ((p->mic_type == MULTI_MIC_IIS)
#if !(defined(CONFIG_CPU_BR28))
        || (p->mic_type == MULTI_MIC_TDM)
#endif
       ) {
        audio_tdm_iis_cfg_read();
    }

    u32 in_sr = ALINK0_SAMPLE_RATE ? ALINK0_SAMPLE_RATE : p->in_sample_rate;

    multi_mic_dig_config(0);

    if (p->mic_type == MULTI_MIC_IIS) {
        u8 data_io = iis_cfg_g.io_cfg.data_io[p->iis_ch_map];
#if (defined(CONFIG_CPU_BR27) || defined(CONFIG_CPU_BR28) || defined(CONFIG_CPU_BR29) || defined(CONFIG_CPU_BR36))
#if defined(TCFG_CVP_DEVELOP_ENABLE) && (CVP_THIRD_ALGO_TYPE & CVP_AURA_ALGO_BITMAP)
        audio_tdm_iis_alink_open(ALINK_MD_DSP0, 24, 0, 2, p->iis_ch_map,
                                 data_io, IIS_DMA_SIZE, ALINK_SR_32000);
#else
        multi_mic_dig_config(IIS_CH_NUM);
        audio_tdm_iis_alink_open(ALINK_MD_IIS, 16, 0, 2, p->iis_ch_map,
                                 data_io,
                                 audio_iis_fix_dma_len(ALINK0, TCFG_AUDIO_DAC_BUFFER_TIME_MS,
                                         MULTI_MIC_DIG_IRQ_POINTS, 0, IIS_CH_NUM,
                                         AUDIO_DAC_MAX_SAMPLE_RATE, p->iis_ch_map),
                                 in_sr);
#endif
#else
        multi_mic_dig_config(IIS_CH_NUM);
        audio_tdm_iis_alink_open(ALINK_MD_BASIC, 16, ALINK_CH_MD_BASIC_IIS, IIS_CH_NUM,
                                 p->iis_ch_map, data_io,
                                 audio_iis_fix_dma_len(ALINK0, TCFG_AUDIO_DAC_BUFFER_TIME_MS,
                                         MULTI_MIC_DIG_IRQ_POINTS, 0, IIS_CH_NUM,
                                         AUDIO_DAC_MAX_SAMPLE_RATE, p->iis_ch_map),
                                 in_sr);
#endif
    } else if (p->mic_type == MULTI_MIC_TDM) {
#if (defined(CONFIG_CPU_BR28))
#if (TCFG_TDM_RX_ENABLE || TCFG_MULTI_CH_TDM_RX_NODE_ENABLE)
        audio_tdm_rx_open(NULL);
#endif
#else
        u32 wm = ALINK0_WORK_MODE;
        u8 io_ch = 0;
        u8 enable_io = get_enable_data_io(&io_ch);
        u8 ch_mode = 0;
        u8 ch_idx = ALINK_CH0;
        u8 slot_num = ALINK0_CH_NUM;
        ALINK_MODE mode;

        if (wm < DSP0_SHORT) {
#if (defined(CONFIG_CPU_BR27) || defined(CONFIG_CPU_BR29))
            mode = (wm == IIS_LEFT) ? ALINK_MD_IIS_LALIGN :
                   (wm == IIS_RIGHT) ? ALINK_MD_IIS_RALIGN : ALINK_MD_IIS;
#else
            mode = ALINK_MD_BASIC;
#if ALINK_MODE_SEL
            ch_mode = (wm == IIS_LEFT) ? ALINK_CH_MD_BASIC_LALIGN :
                      (wm == IIS_RIGHT) ? ALINK_CH_MD_BASIC_RALIGN : ALINK_CH_MD_BASIC_IIS;
#endif
#endif
            ch_idx = io_ch;
            slot_num = IIS_CH_NUM;
        } else {
            u8 dsp1 = ((wm == DSP1_SHORT) || (wm == DSP1_LONG));
            u8 short_mode = ((wm == DSP0_SHORT) || (wm == DSP1_SHORT));
#if (defined(CONFIG_CPU_BR27) || defined(CONFIG_CPU_BR29))
            mode = dsp1 ? ALINK_MD_DSP1 : ALINK_MD_DSP0;
#else
            mode = short_mode ? ALINK_MD_DSP_SHORT : ALINK_MD_DSP_LONG;
#if ALINK_MODE_SEL
            ch_mode = dsp1 ? ALINK_CH_MD_DSP1 : ALINK_CH_MD_DSP0;
#endif
#endif
        }

        multi_mic_dig_config(slot_num);
        audio_tdm_iis_alink_open(mode, 16, ch_mode, slot_num, ch_idx,
                                 enable_io,
                                 audio_iis_fix_dma_len(ALINK0, TCFG_AUDIO_DAC_BUFFER_TIME_MS,
                                         MULTI_MIC_DIG_IRQ_POINTS, 0, slot_num,
                                         AUDIO_DAC_MAX_SAMPLE_RATE, io_ch),
                                 in_sr);
#endif
    }

    y_printf("success start!\n");
    return 0;
}

void audio_tdm_iis_close(u8 enable)
{
#if (defined(CONFIG_CPU_BR28))
    if (enable & MULTI_MIC_IIS) {
        alink_channel_close(multi_mic_alink_hdl, multi_mic_alink_ch);
        alink_uninit(multi_mic_alink_hdl, NULL);
    } else if (enable & MULTI_MIC_TDM) {
#if (TCFG_TDM_RX_ENABLE || TCFG_MULTI_CH_TDM_RX_NODE_ENABLE)
        audio_tdm_close();
#endif
    }
#else
    alink_channel_close(multi_mic_alink_hdl, multi_mic_alink_ch);
    alink_uninit(multi_mic_alink_hdl, NULL);
#endif

    free(multi_mic_alink_ch_cfg);
    multi_mic_alink_ch_cfg = NULL;
    multi_mic_alink_hdl = NULL;
    multi_mic_alink_ch = NULL;
}

#if MULTI_MIC_NODE_PDM_ENABLE
void multi_mic_pdm_close(void)
{
    plnk_uninit(pdm_g->pdm_mic);
    audio_mic_pwr_ctl(MIC_PWR_OFF);
    free(pdm_g->pdm_mic_param);
    free(pdm_g);
    pdm_g = NULL;
}
#endif
#endif
