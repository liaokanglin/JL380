#ifdef SUPPORT_MS_EXTENSIONS
#pragma bss_seg(".usb.data.bss")
#pragma data_seg(".usb.data")
#pragma code_seg(".usb.text")
#pragma const_seg(".usb.text.const")
#pragma str_literal_override(".usb.text.const")
#endif

#include "system/includes.h"
#include "generic/circular_buf.h"
#include "device/device.h"
#include "usb/host/usb_host.h"
#include "usb_ctrl_transfer.h"
#include "usb/device/uac_audio.h"
#include "usb/device/uac_audio_v2.h"
#include "uac_host.h"
#include "device_drive.h"
#include "usb_config.h"
#include "app_config.h"

#if TCFG_HOST_AUDIO_ENABLE

#define LOG_TAG_CONST       USB
#define LOG_TAG             "[UAC]"
#define LOG_ERROR_ENABLE
#define LOG_WARN_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

// #define UAC_HOST_TEST_MODE


#define UAC_SPK_BUFFER_SIZE     (4 * 1024)
#define UAC_MIC_BUFFER_SIZE     (2 * 1024)

/* The jlstream bridge owns both UAC directions; disable the legacy sine/echo test. */
#undef UAC_HOST_TEST_MODE

typedef struct {
    u8 in_terminal_id;
    u8 feature_src_id;
    u8 feature_id;
    u8 select_src_id;
    u8 select_id;
    u8 out_terminal_src_id;
    u8 out_terminal_id;
    u8 channels;
} UAC_ID_INFO;


// Centralized context struct for all UAC host state
static struct {
    UAC_ID_INFO *spk_id;
    UAC_ID_INFO *mic_id;
    UAC_INFO *spk_info;
    UAC_INFO *mic_info;
    cbuffer_t spk_cbuf;
    u8 spk_buf[UAC_SPK_BUFFER_SIZE];
    cbuffer_t mic_cbuf;
    u8 mic_buf[UAC_MIC_BUFFER_SIZE];
    u32 fill_pkt_len;
    u32 fill_pkt_cnt;
    u8 *ep_in_dma_buf;
    u8 *ep_out_dma_buf;
} uac = {0};

/* Bound UAC1 parsing by the configuration buffer provided during matching.
 * AC wTotalLength is advisory for devices that under-report their AC block. */
static const u8 *uac_cfg_begin;
static const u8 *uac_cfg_end;

static int _uac_control_parser(const u8 *pBuf, u32 buf_len)
{
    const u8 *parse_begin = pBuf;
    if (!pBuf || buf_len < USB_DT_INTERFACE_SIZE ||
        pBuf[0] < USB_DT_INTERFACE_SIZE || pBuf[0] > buf_len ||
        pBuf[1] != USB_DT_INTERFACE) {
        return -1;
    }
    log_debug("func:_uac_control_parser, line:%d\n", __LINE__);
    struct usb_interface_descriptor *intr_desc = (struct usb_interface_descriptor *)pBuf;
    u8 interface_num = intr_desc->bInterfaceNumber;
    u32 total_len = 0, len = 0;
    buf_len -= pBuf[0];
    pBuf += pBuf[0]; //HEADER 解析开始
    if (buf_len < 8 || pBuf[0] < 8 || pBuf[0] > buf_len) {
        return -1;
    }
    struct uac1_ac_header_descriptor *head_desc = (struct uac1_ac_header_descriptor *)pBuf;
    if (pBuf[1] != USB_DT_CS_INTERFACE || head_desc->bDescriptorSubtype != UAC_HEADER ||
        (u32)pBuf[0] < 8u + pBuf[7]) {
        log_warn("uac_header->bDescriptorSubtype = 0x%x error!\n", head_desc->bDescriptorSubtype);
        return -1;
    } else {
        total_len = head_desc->wTotalLength;
        log_info("UAC_HEADER\n");
        log_debug_hexdump((u8 *)pBuf, pBuf[0]);
    }
    uac.spk_id = zalloc(sizeof(*uac.spk_id));
    uac.mic_id = zalloc(sizeof(*uac.mic_id));
    if (!uac.spk_id || !uac.mic_id) {
        goto err_free;
    }
    len += pBuf[0]; //解析结束
    buf_len -= pBuf[0];
    pBuf += pBuf[0];
    u8 wtotal_short = 0;

    while (buf_len) {
        /* Check the prefix before reading bLength/type/subtype, then check
         * the complete entity before casting it or accessing its fields. */
        if (buf_len < 2 || pBuf[0] < 2 || pBuf[0] > buf_len) {
            log_warn("invalid UAC1 AC descriptor length at %u/%u\n", len, total_len);
            goto err_free;
        }
        if (pBuf[1] != USB_DT_CS_INTERFACE) {
            break; /* The next interface belongs to the outer parser. */
        }
        if (pBuf[0] < 3) {
            goto err_free;
        }
        if (!wtotal_short && len + pBuf[0] > total_len) {
            log_warn("UAC1 AC wTotalLength %u shorter than actual\n", total_len);
            wtotal_short = 1;
        }
        switch (pBuf[2]) {
        case UAC_INPUT_TERMINAL:
            if (pBuf[0] < 12) {
                goto err_free;
            }
            log_info("UAC_INPUT_TERMINAL\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac_input_terminal_descriptor *in_terminal_desc = (struct uac_input_terminal_descriptor *)pBuf;
            if (in_terminal_desc->wTerminalType == UAC_TERMINAL_STREAMING) {
                uac.spk_id->in_terminal_id = in_terminal_desc->bTerminalID;
                uac.spk_id->channels = in_terminal_desc->bNrChannels;
                uac.spk_info->ctrl_intr_num = interface_num;
            } else {
                uac.mic_id->in_terminal_id = in_terminal_desc->bTerminalID;
                uac.mic_id->channels = in_terminal_desc->bNrChannels;
                uac.mic_info->ctrl_intr_num = interface_num;
            }
            break;
        case UAC_FEATURE_UNIT:
            log_info("UAC_FEATURE_UNIT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac_feature_unit_descriptor *feature_desc = (struct uac_feature_unit_descriptor *)pBuf;
            if (pBuf[0] < 7 || !feature_desc->bControlSize) {
                log_warn("invalid UAC1 feature unit\n");
                goto err_free;
            }
            UAC_ID_INFO *id_info = NULL;
            UAC_INFO *info = NULL;
            if (uac.spk_id->in_terminal_id &&
                feature_desc->bSourceID == uac.spk_id->in_terminal_id) {
                id_info = uac.spk_id;
                info = uac.spk_info;
            } else if (uac.mic_id->in_terminal_id &&
                       feature_desc->bSourceID == uac.mic_id->in_terminal_id) {
                id_info = uac.mic_id;
                info = uac.mic_info;
            } else {
                log_warn("unmatched UAC1 feature unit %u source %u\n",
                         feature_desc->bUnitID, feature_desc->bSourceID);
                break;
            }
            id_info->feature_id = feature_desc->bUnitID;
            id_info->feature_src_id = feature_desc->bSourceID;
            info->feature_id = feature_desc->bUnitID;
            /* One entry per channel plus master, followed by iFeature.
             * Bound both descriptor reads and controls[3] writes. */
            u32 control_count = (pBuf[0] - 7) / feature_desc->bControlSize;
            if (control_count < (u32)id_info->channels + 1) {
                log_warn("short UAC1 feature unit %u controls\n", info->feature_id);
                goto err_free;
            }
            memset(info->controls, 0, sizeof(info->controls));
            for (u32 i = 0; i < sizeof(info->controls) &&
                 i < (u32)id_info->channels + 1; i++) {
                info->controls[i] = feature_desc->bmaControls[i * feature_desc->bControlSize];
            }
            break;
        case UAC_SELECTOR_UNIT:
            if (pBuf[0] < 7 || !pBuf[4] || pBuf[0] < 6 + pBuf[4]) {
                goto err_free;
            }
            log_info("UAC_SELECTOR_UNIT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac_selector_unit_descriptor *select_desc = (struct uac_selector_unit_descriptor *)pBuf;
            if (uac.spk_id->feature_id &&
                select_desc->baSourceID[0] == uac.spk_id->feature_id) {
                uac.spk_id->select_id = select_desc->bUnitID;
                uac.spk_id->select_src_id = select_desc->baSourceID[0];
            } else if (uac.mic_id->feature_id &&
                       select_desc->baSourceID[0] == uac.mic_id->feature_id) {
                uac.mic_id->select_id = select_desc->bUnitID;
                uac.mic_id->select_src_id = select_desc->baSourceID[0];
            }
            break;
        case UAC_OUTPUT_TERMINAL:
            if (pBuf[0] < 9) {
                goto err_free;
            }
            log_info("UAC_OUTPUT_TERMINAL\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac1_output_terminal_descriptor *out_terminal_desc = (struct uac1_output_terminal_descriptor *)pBuf;
            if (out_terminal_desc->wTerminalType == UAC_TERMINAL_STREAMING) {
                uac.mic_id->out_terminal_id = out_terminal_desc->bTerminalID;
                uac.mic_id->out_terminal_src_id = out_terminal_desc->bSourceID;
            } else {
                uac.spk_id->out_terminal_id = out_terminal_desc->bTerminalID;
                uac.spk_id->out_terminal_src_id = out_terminal_desc->bSourceID;
            }
            break;
        default:
            log_warn("uac->bDescriptorSubtype = 0x%x error!\n", head_desc->bDescriptorSubtype);
            break;
        }
        len += pBuf[0]; //解析结束
        buf_len -= pBuf[0];
        pBuf += pBuf[0];
    }

    log_debug_hexdump((u8 *)uac.spk_id, sizeof(UAC_ID_INFO));
    log_debug_hexdump((u8 *)uac.mic_id, sizeof(UAC_ID_INFO));
    return (int)(pBuf - parse_begin);

err_free:
    free(uac.spk_id);
    free(uac.mic_id);
    uac.spk_id = NULL;
    uac.mic_id = NULL;
    return -1;
}
static int _uac_streaming_parser(const u8 *pBuf)
{
    log_debug("func:_uac_streaming_parser, line:%d\n", __LINE__);
    struct usb_interface_descriptor *intr_desc = (struct usb_interface_descriptor *)pBuf;
    u32 len = 0;
    if ((intr_desc->bAlternateSetting == 0) && (intr_desc->bNumEndpoints == 0)) {
        log_info("interface: %d, AlternateSetting: %d, NumEndpoints: %d\n",
                 intr_desc->bInterfaceNumber, intr_desc->bAlternateSetting, intr_desc->bNumEndpoints);
        len = pBuf[0];
        pBuf += pBuf[0];
    }

    UAC_INFO *uac_info = NULL;
    intr_desc = (struct usb_interface_descriptor *)pBuf;
    u8 interface_num = intr_desc->bInterfaceNumber;
    u8 altersetting = intr_desc->bAlternateSetting;
    u8 parse_end = 1;
    while (parse_end) {
        len += pBuf[0];
        pBuf += pBuf[0];
        switch (pBuf[1]) {
        case USB_DT_CS_INTERFACE:
            if (pBuf[2] == UAC_AS_GENERAL) {
                log_info("UAC_AS_GENERAL\n");
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
                struct uac1_as_header_descriptor *as_general_desc = (struct uac1_as_header_descriptor *)pBuf;
                if (as_general_desc->bTerminalLink == uac.spk_id->in_terminal_id) {
                    uac_info = uac.spk_info;
                } else if (as_general_desc->bTerminalLink == uac.mic_id->out_terminal_id) {
                    uac_info = uac.mic_info;
                }
                uac_info->intr_num = interface_num;
                uac_info->as_cfg[altersetting].alterset = altersetting;
            } else if (pBuf[2] == UAC_FORMAT_TYPE) {
                log_info("UAC_FORMAT_TYPE\n");
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
                struct uac_format_type_i_discrete_descriptor *format_type_desc = (struct uac_format_type_i_discrete_descriptor *)pBuf;
                uac_info->as_cfg[altersetting].ch = format_type_desc->bNrChannels;
                uac_info->as_cfg[altersetting].bit_res = format_type_desc->bBitResolution;
                for (u8 i = 0; i < format_type_desc->bSamFreqType; i++) {
                    uac_info->as_cfg[altersetting].sample_freq[i] =
                        (u32)(format_type_desc->tSamFreq[i][0] |
                              format_type_desc->tSamFreq[i][1] << 8 |
                              format_type_desc->tSamFreq[i][2] << 16);
                }
            } else {
                log_warn("uac->bDescriptorSubtype = 0x%x error!\n", pBuf[2]);
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            }
            break;
        case USB_DT_ENDPOINT:
            log_info("USB_DT_ENDPOINT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct usb_endpoint_descriptor *endpoint_desc = (struct usb_endpoint_descriptor *)pBuf;
            /* UAC_ENDPOINT_DESC *endpoint_desc = (UAC_ENDPOINT_DESC *)pBuf; */
            uac_info->as_cfg[altersetting].target_ep = endpoint_desc->bEndpointAddress;
            uac_info->as_cfg[altersetting].max_packet_size = (u32)endpoint_desc->wMaxPacketSize & 0x3fff;
            uac_info->as_cfg[altersetting].interval = endpoint_desc->bInterval;
            break;
        case USB_DT_CS_ENDPOINT:
            log_info("USB_DT_CS_ENDPOINT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            uac_info->as_cfg[altersetting].ep_attr = pBuf[3];
            break;
        case USB_DT_INTERFACE:
            intr_desc = (struct usb_interface_descriptor *)pBuf;
            if (intr_desc->bInterfaceNumber == interface_num) {
                parse_end = 1;
                altersetting = intr_desc->bAlternateSetting;
            } else {
                parse_end = 0;
            }
            break;
        default:
            //如果audio streaming描述符后面没有其他描述符（例如HID），整个
            //usb描述符已经结束，需要退出while()循环
            parse_end = 0;
            break;
        }
    }
    return len;
}

/*
 * UAC2.0 AudioControl interface parser.
 * Layout per Audio20.md 4.7.2: header is 9 bytes (no baInterfaceNr), entities
 * carry bCSourceID, FeatureUnit bmaControls is (ch+1) x 4-byte bit pairs.
 * Keeps the UAC1 semantics of uac.spk_id/uac.mic_id so streaming matching and
 * volume control paths stay version-agnostic.
 */
static int _uac2_control_parser(const u8 *pBuf)
{
    log_debug("func:_uac2_control_parser, line:%d\n", __LINE__);
    if (!uac.spk_id) {
        uac.spk_id = (UAC_ID_INFO *)malloc(sizeof(UAC_ID_INFO));
    }
    if (!uac.mic_id) {
        uac.mic_id = (UAC_ID_INFO *)malloc(sizeof(UAC_ID_INFO));
    }
    memset(uac.spk_id, 0, sizeof(UAC_ID_INFO));
    memset(uac.mic_id, 0, sizeof(UAC_ID_INFO));
    struct usb_interface_descriptor *intr_desc = (struct usb_interface_descriptor *)pBuf;
    u8 interface_num = intr_desc->bInterfaceNumber;
    struct uac2_ac_header_descriptor *head_desc;
    u32 total_len = 0, len = 0;
    pBuf += pBuf[0];
    head_desc = (struct uac2_ac_header_descriptor *)pBuf;
    if (head_desc->bDescriptorSubtype != UAC_HEADER) {
        log_warn("uac2_header->bDescriptorSubtype = 0x%x error!\n", head_desc->bDescriptorSubtype);
        free(uac.spk_id);
        uac.spk_id = NULL;
        free(uac.mic_id);
        uac.mic_id = NULL;
        return -1;
    }
    total_len = head_desc->wTotalLength;
    log_info("UAC2_HEADER bcdADC 0x%x total %d\n", head_desc->bcdADC, total_len);
    log_debug_hexdump((u8 *)pBuf, pBuf[0]);
    uac.spk_info->uac_version = UAC_VERSION_2;
    uac.mic_info->uac_version = UAC_VERSION_2;
    uac.spk_info->ctrl_intr_num = interface_num;
    uac.mic_info->ctrl_intr_num = interface_num;
    len += pBuf[0];

    /* collect clock source entities first: terminals claim them via bCSourceID */
    u8 clock_id_list[4] = {0};
    u8 clock_bmcontrols_list[4] = {0};
    u8 clock_cnt = 0;
    const u8 *p_clock = pBuf;
    u32 clock_len = len;
    while (clock_len < total_len) {
        p_clock += p_clock[0];
        if (p_clock[1] != USB_DT_CS_INTERFACE) {
            break;
        }
        if (p_clock[2] == UAC2_CLOCK_SOURCE && clock_cnt < sizeof(clock_id_list)) {
            struct uac_clock_source_descriptor *clock_desc = (struct uac_clock_source_descriptor *)p_clock;
            clock_id_list[clock_cnt] = clock_desc->bClockID;
            clock_bmcontrols_list[clock_cnt] = clock_desc->bmControls;
            clock_cnt++;
            log_info("UAC2_CLOCK_SOURCE id %d bmControls 0x%x\n", clock_desc->bClockID, clock_desc->bmControls);
        }
        clock_len += p_clock[0];
    }

    while (len < total_len) {
        pBuf += pBuf[0];
        if (pBuf[1] != USB_DT_CS_INTERFACE) {
            log_warn("uac2->bDescriptorType = 0x%x error!\n", pBuf[1]);
            break;
        }
        switch (pBuf[2]) {
        case UAC_INPUT_TERMINAL: {
            log_info("UAC2_INPUT_TERMINAL\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac2_input_terminal_descriptor *in_terminal_desc = (struct uac2_input_terminal_descriptor *)pBuf;
            if (in_terminal_desc->wTerminalType == UAC_TERMINAL_STREAMING) {
                uac.spk_id->in_terminal_id = in_terminal_desc->bTerminalID;
                uac.spk_id->channels = in_terminal_desc->bNrChannels;
            } else {
                uac.mic_id->in_terminal_id = in_terminal_desc->bTerminalID;
                uac.mic_id->channels = in_terminal_desc->bNrChannels;
            }
            UAC_INFO *uac_info = (in_terminal_desc->wTerminalType == UAC_TERMINAL_STREAMING) ? uac.spk_info : uac.mic_info;
            for (u8 i = 0; i < clock_cnt; i++) {
                if (clock_id_list[i] == in_terminal_desc->bCSourceID) {
                    uac_info->clock_id = clock_id_list[i];
                    uac_info->clock_bmcontrols = clock_bmcontrols_list[i];
                    break;
                }
            }
            break;
        }
        case UAC2_CLOCK_SOURCE:
            /* already collected in the pre-scan above */
            break;
        case UAC_FEATURE_UNIT: {
            log_info("UAC2_FEATURE_UNIT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac2_feature_unit_descriptor *feature_desc = (struct uac2_feature_unit_descriptor *)pBuf;
            UAC_INFO *uac_info = NULL;
            UAC_ID_INFO *id_info = NULL;
            if (feature_desc->bSourceID == uac.spk_id->in_terminal_id) {
                uac_info = uac.spk_info;
                id_info = uac.spk_id;
            } else {
                uac_info = uac.mic_info;
                id_info = uac.mic_id;
            }
            id_info->feature_id = feature_desc->bUnitID;
            id_info->feature_src_id = feature_desc->bSourceID;
            uac_info->feature_id = feature_desc->bUnitID;
            /* bmaControls: (ch+1) x 4-byte bit pairs; fold MUTE/VOLUME readable
             * flags into the UAC1-style controls[] bytes */
            const u32 *bma = (const u32 *)(pBuf + 6);
            for (u8 i = 0; i < sizeof(uac_info->controls) && i < id_info->channels + 1; i++) {
                u8 ctrl = 0;
                /* NOTE: this SDK's uac2_control_is_readable() shifts by
                 * control*2 (Linux shifts by (control-1)*2), i.e. it indexes
                 * bit pairs from 0; the FU MUTE(0x01)/VOLUME(0x02) selector
                 * values must be passed as 0/1 here. */
                if (uac2_control_is_readable(bma[i], 0)) {
                    ctrl |= BIT(0);
                }
                if (uac2_control_is_readable(bma[i], 1)) {
                    ctrl |= BIT(1);
                }
                uac_info->controls[i] = ctrl;
            }
            break;
        }
        case UAC_OUTPUT_TERMINAL: {
            log_info("UAC2_OUTPUT_TERMINAL\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac2_output_terminal_descriptor *out_terminal_desc = (struct uac2_output_terminal_descriptor *)pBuf;
            if (out_terminal_desc->wTerminalType == UAC_TERMINAL_STREAMING) {
                uac.mic_id->out_terminal_id = out_terminal_desc->bTerminalID;
                uac.mic_id->out_terminal_src_id = out_terminal_desc->bSourceID;
                for (u8 i = 0; i < clock_cnt; i++) {
                    if (clock_id_list[i] == out_terminal_desc->bCSourceID) {
                        uac.mic_info->clock_id = clock_id_list[i];
                        uac.mic_info->clock_bmcontrols = clock_bmcontrols_list[i];
                        break;
                    }
                }
            } else {
                uac.spk_id->out_terminal_id = out_terminal_desc->bTerminalID;
                uac.spk_id->out_terminal_src_id = out_terminal_desc->bSourceID;
            }
            break;
        }
        case UAC_SELECTOR_UNIT:
            log_info("UAC2_SELECTOR_UNIT\n");
            break;
        default:
            /* CLOCK_SELECTOR/CLOCK_MULTIPLIER/EFFECT/XU etc: keep scanning */
            break;
        }
        len += pBuf[0];
    }

    log_debug_hexdump((u8 *)uac.spk_id, sizeof(UAC_ID_INFO));
    log_debug_hexdump((u8 *)uac.mic_id, sizeof(UAC_ID_INFO));
    len += USB_DT_INTERFACE_SIZE;
    return (int)len;
}

/*
 * UAC2.0 AudioStreaming interface parser.
 * Key layout changes vs UAC1: bNrChannels lives in AS_GENERAL (16 bytes),
 * FORMAT_TYPE is a fixed 6 bytes (bSubslotSize/bBitResolution, no tSamFreq
 * list — supported rates come from the clock source RANGE request at open
 * time), endpoint descriptors keep the same offsets.
 */
static int _uac2_streaming_parser(const u8 *pBuf)
{
    log_debug("func:_uac2_streaming_parser, line:%d\n", __LINE__);
    struct usb_interface_descriptor *intr_desc = (struct usb_interface_descriptor *)pBuf;
    u32 len = 0;
    if ((intr_desc->bAlternateSetting == 0) && (intr_desc->bNumEndpoints == 0)) {
        log_info("interface: %d, AlternateSetting: %d, NumEndpoints: %d\n",
                 intr_desc->bInterfaceNumber, intr_desc->bAlternateSetting, intr_desc->bNumEndpoints);
        len = pBuf[0];
        pBuf += pBuf[0];
    }

    UAC_INFO *uac_info = NULL;
    intr_desc = (struct usb_interface_descriptor *)pBuf;
    u8 interface_num = intr_desc->bInterfaceNumber;
    u8 altersetting = intr_desc->bAlternateSetting;
    u8 parse_end = 1;
    while (parse_end) {
        len += pBuf[0];
        pBuf += pBuf[0];
        switch (pBuf[1]) {
        case USB_DT_CS_INTERFACE:
            if (pBuf[2] == UAC_AS_GENERAL) {
                log_info("UAC2_AS_GENERAL\n");
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
                struct uac2_as_header_descriptor *as_general_desc = (struct uac2_as_header_descriptor *)pBuf;
                if (as_general_desc->bTerminalLink == uac.spk_id->in_terminal_id) {
                    uac_info = uac.spk_info;
                } else if (as_general_desc->bTerminalLink == uac.mic_id->out_terminal_id) {
                    uac_info = uac.mic_info;
                }
                uac_info->intr_num = interface_num;
                uac_info->as_cfg[altersetting].alterset = altersetting;
                uac_info->as_cfg[altersetting].ch = as_general_desc->bNrChannels;
            } else if (pBuf[2] == UAC_FORMAT_TYPE) {
                log_info("UAC2_FORMAT_TYPE\n");
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
                struct uac2_format_type_i_descriptor *format_type_desc = (struct uac2_format_type_i_descriptor *)pBuf;
                uac_info->as_cfg[altersetting].subslot_size = format_type_desc->bSubslotSize;
                uac_info->as_cfg[altersetting].bit_res = format_type_desc->bBitResolution;
            } else {
                log_warn("uac2->bDescriptorSubtype = 0x%x error!\n", pBuf[2]);
                log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            }
            break;
        case USB_DT_ENDPOINT:
            log_info("USB_DT_ENDPOINT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct usb_endpoint_descriptor *endpoint_desc = (struct usb_endpoint_descriptor *)pBuf;
            uac_info->as_cfg[altersetting].target_ep = endpoint_desc->bEndpointAddress;
            uac_info->as_cfg[altersetting].max_packet_size = (u32)endpoint_desc->wMaxPacketSize & 0x3fff;
            uac_info->as_cfg[altersetting].interval = endpoint_desc->bInterval;
            if (endpoint_desc->wMaxPacketSize & 0x1800) {
                log_warn("alt %d ep 0x%x high-bandwidth (maxp 0x%x) not supported, ignore\n",
                         altersetting, endpoint_desc->bEndpointAddress, endpoint_desc->wMaxPacketSize);
                uac_info->as_cfg[altersetting].ch = 0;
            }
            break;
        case USB_DT_CS_ENDPOINT:
            log_info("USB_DT_CS_ENDPOINT\n");
            log_debug_hexdump((u8 *)pBuf, pBuf[0]);
            struct uac2_iso_endpoint_descriptor *iso_endpoint_desc = (struct uac2_iso_endpoint_descriptor *)pBuf;
            uac_info->as_cfg[altersetting].ep_attr = iso_endpoint_desc->bmAttributes;
            break;
        case USB_DT_INTERFACE:
            intr_desc = (struct usb_interface_descriptor *)pBuf;
            if (intr_desc->bInterfaceNumber == interface_num) {
                parse_end = 1;
                altersetting = intr_desc->bAlternateSetting;
            } else {
                parse_end = 0;
            }
            break;
        default:
            //非音频类描述符(例如HID)或描述符已结束,退出while()循环
            parse_end = 0;
            break;
        }
    }
    return len;
}
static int set_power(struct usb_host_device *host_dev, u32 value)
{
    return DEV_ERR_NONE;
}
static int get_power(struct usb_host_device *host_dev, u32 value)
{
    return DEV_ERR_NONE;
}
static const struct interface_ctrl uac_ctrl = {
    .interface_class = USB_CLASS_AUDIO,
    .set_power = set_power,
    .get_power = get_power,
    .ioctl = NULL,
};
static const struct usb_interface_info usb_info = {
    .ctrl = (struct interface_ctrl *) &uac_ctrl,
    .dev = NULL,
};
/*
 * Reset per-device parse/stream state. Called at the first AC interface of
 * each enumeration so leftovers from a previous device (or a half-parsed
 * failed one) never leak into this round.
 * Runs in usb_task context (enumeration state machine), NOT in ISR.
 */
static void _uac_state_reset(void)
{
    if (uac.spk_id) {
        free(uac.spk_id);
        uac.spk_id = NULL;
    }
    if (uac.mic_id) {
        free(uac.mic_id);
        uac.mic_id = NULL;
    }
    if (uac.spk_info) {
        memset(uac.spk_info, 0, sizeof(UAC_INFO));
    }
    if (uac.mic_info) {
        memset(uac.mic_info, 0, sizeof(UAC_INFO));
    }
    cbuf_clear(&uac.spk_cbuf);
    cbuf_clear(&uac.mic_cbuf);
    uac.fill_pkt_len = 0;
    uac.fill_pkt_cnt = 0;
    /*ep_in/ep_out_dma_buf 归 close_spk/close_mic 或 unmount 管理,
     *这里不动(枚举阶段设备在线, 旧流理论上已关)*/
}

int usb_audio_parser(struct usb_host_device *host_dev, u8 interface_num, const u8 *pBuf)
{
    log_debug("func:usb_audio_parser, line:%d\n", __LINE__);
    if (!uac_cfg_begin || !pBuf || pBuf < uac_cfg_begin || pBuf > uac_cfg_end ||
        (u32)(uac_cfg_end - pBuf) < USB_DT_INTERFACE_SIZE ||
        pBuf[0] < USB_DT_INTERFACE_SIZE || pBuf[0] > (u32)(uac_cfg_end - pBuf)) {
        return -1;
    }
    struct usb_interface_descriptor *intr_desc = (struct usb_interface_descriptor *)pBuf;
    int desc_len = -1;
    /* UAC1/2 share subclass codes; the interface protocol tells them apart */
    u8 uac2 = (intr_desc->bInterfaceProtocol == UAC_VERSION_2);
    if (intr_desc->bInterfaceSubClass == USB_SUBCLASS_AUDIOCONTROL) {
        /*AC 接口是每个音频设备的解析起点, 在此重置上一轮设备的全部状态;
         *同时兜底释放上一轮解析失败可能遗留的 spk_id/mic_id*/
        _uac_state_reset();
    }
    switch (intr_desc->bInterfaceSubClass) {
    case USB_SUBCLASS_AUDIOCONTROL:
        desc_len = uac2 ? _uac2_control_parser(pBuf) :
                   _uac_control_parser(pBuf, (u32)(uac_cfg_end - pBuf));
        break;
    case USB_SUBCLASS_AUDIOSTREAMING:
        desc_len = uac2 ? _uac2_streaming_parser(pBuf) : _uac_streaming_parser(pBuf);
        break;
    case USB_SUBCLASS_MIDISTREAMING:
        break;
    default:
        log_warn("uac_interface->bInterfaceSubClass = 0x%x error!\n", intr_desc->bInterfaceSubClass);
        break;
    }
    host_dev->interface_info[interface_num] = &usb_info;
    return desc_len;
}

void uac_host_info_dump()
{
    log_info("func:uac_host_info_dump, line:%d\n", __LINE__);

    log_info("uac.spk_info\n");
    log_info("|   uac_version:0x%x\n", uac.spk_info->uac_version);
    log_info("|   intr_num:%d\n", uac.spk_info->intr_num);
    log_info("|   feature_id:%d\n", uac.spk_info->feature_id);
    log_info("|   controls[0]:0x%x, controls[1]:0x%x, controls[2]:0x%x\n", uac.spk_info->controls[0], uac.spk_info->controls[1], uac.spk_info->controls[2]);
    log_info("|   clock_id:%d, clock_bmcontrols:0x%x\n", uac.spk_info->clock_id, uac.spk_info->clock_bmcontrols);
    log_info("|   host_ep:0x%x\n", uac.spk_info->host_ep);
    for (u8 i = 1; i < UAC_MAX_CFG; i++) {
        if (uac.spk_info->as_cfg[i].ch == 0) {
            continue;
        }
        log_info("|       alterseting %d\n", i);
        log_info("|   ch:%d\n", uac.spk_info->as_cfg[i].ch);
        log_info("|   bit_res:%d\n", uac.spk_info->as_cfg[i].bit_res);
        log_info("|   subslot_size:%d\n", uac.spk_info->as_cfg[i].subslot_size);
        log_info("|   target_ep:0x%x\n", uac.spk_info->as_cfg[i].target_ep);
        log_info("|   max_packet_size:%d\n", uac.spk_info->as_cfg[i].max_packet_size);
        for (u8 j = 0; j < 6; j++) {
            if (uac.spk_info->as_cfg[i].sample_freq[j]) {
                log_info("|   sample_freq[%d]:%d\n", j, uac.spk_info->as_cfg[i].sample_freq[j]);
            }
        }
    }
    log_info("uac.mic_info\n");
    log_info("|   uac_version:0x%x\n", uac.mic_info->uac_version);
    log_info("|   intr_num:%d\n", uac.mic_info->intr_num);
    log_info("|   feature_id:%d\n", uac.mic_info->feature_id);
    log_info("|   controls[0]:0x%x, controls[1]:0x%x, controls[2]:0x%x\n", uac.mic_info->controls[0], uac.mic_info->controls[1], uac.mic_info->controls[2]);
    log_info("|   clock_id:%d, clock_bmcontrols:0x%x\n", uac.mic_info->clock_id, uac.mic_info->clock_bmcontrols);
    log_info("|   host_ep:0x%x\n", uac.mic_info->host_ep);
    for (u8 i = 1; i < UAC_MAX_CFG; i++) {
        if (uac.mic_info->as_cfg[i].ch == 0) {
            continue;
        }
        log_info("|       alterseting %d\n", i);
        log_info("|   ch:%d\n", uac.mic_info->as_cfg[i].ch);
        log_info("|   bit_res:%d\n", uac.mic_info->as_cfg[i].bit_res);
        log_info("|   subslot_size:%d\n", uac.mic_info->as_cfg[i].subslot_size);
        log_info("|   target_ep:0x%x\n", uac.mic_info->as_cfg[i].target_ep);
        log_info("|   max_packet_size:%d\n", uac.mic_info->as_cfg[i].max_packet_size);
        for (u8 j = 0; j < 6; j++) {
            if (uac.mic_info->as_cfg[i].sample_freq[j]) {
                log_info("|   sample_freq[%d]:%d\n", j, uac.mic_info->as_cfg[i].sample_freq[j]);
            }
        }
    }
}

#ifdef UAC_HOST_TEST_MODE
static const s16 sin_48k[] = {
    0, 2139, 4240, 6270, 8192, 9974, 11585, 12998,
    14189, 15137, 15826, 16244, 16384, 16244, 15826, 15137,
    14189, 12998, 11585, 9974, 8192, 6270, 4240, 2139,
    0, -2139, -4240, -6270, -8192, -9974, -11585, -12998,
    -14189, -15137, -15826, -16244, -16384, -16244, -15826, -15137,
    -14189, -12998, -11585, -9974, -8192, -6270, -4240, -2139
};
static s16 test_buf[96];
static u16 uac_test_timer_id = 0;
static u8 uac_test_echo = 0; //1: mic数据回灌spk(echo模式); 0: 无mic, 正弦推spk
//向spk_cbuf灌正弦, 保持cbuf处于接近满的状态(每10ms补一次)
static void uac_host_test_func()
{
    u32 free_len = uac.spk_cbuf.total_len - cbuf_get_data_size(&uac.spk_cbuf);
    while (free_len >= sizeof(test_buf)) {
        memcpy(&test_buf[0], sin_48k, sizeof(sin_48k));
        memcpy(&test_buf[48], sin_48k, sizeof(sin_48k));
        cbuf_write(&uac.spk_cbuf, test_buf, sizeof(test_buf));
        free_len = uac.spk_cbuf.total_len - cbuf_get_data_size(&uac.spk_cbuf);
    }
}
static void spk_isr_hanlder(void *priv)
{
    //putchar('s');
}
static void mic_isr_hanlder(void *priv)
{
    //putchar('m');
}
#endif

/*
 * UAC2 control requests (Audio20.md 5.2): requests are addressed to an
 * entity via wIndex=(entity_id<<8)|AC_interface, wValue=(CS<<8)|CN, and the
 * sampling frequency is a 4-byte LE value on the clock source entity —
 * not a 3-byte endpoint request like UAC1.
 */
static int uac2_clock_freq_control(struct usb_host_device *host_dev,
                                   UAC_INFO *uac_info, u8 b_request, void *data, u16 len)
{
    u16 w_index = (uac_info->clock_id << 8) | uac_info->ctrl_intr_num;
    return usb_control_msg(host_dev, b_request,
                           USB_TYPE_CLASS | USB_RECIP_INTERFACE | USB_DIR_IN,
                           (UAC2_CS_CONTROL_SAM_FREQ << 8), w_index, data, len);
}

static int uac2_clock_freq_set(struct usb_host_device *host_dev,
                               UAC_INFO *uac_info, u32 sample_freq)
{
    u32 freq = sample_freq;
    u16 w_index = (uac_info->clock_id << 8) | uac_info->ctrl_intr_num;
    return usb_control_msg(host_dev, UAC2_CS_CUR,
                           USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                           (UAC2_CS_CONTROL_SAM_FREQ << 8), w_index, &freq, 4);
}

/*
 * Read the clock source SAM_FREQ RANGE and fill as_cfg->sample_freq[].
 * Returns true when sample_freq[] holds a usable discrete list.
 */
static bool uac2_clock_freq_range_get(struct usb_host_device *host_dev,
                                      UAC_INFO *uac_info, u8 alt)
{
    if (uac_info->clock_id == 0) {
        log_warn("uac2 no clock source for this direction\n");
        return false;
    }
    /* Windows 采两步探测: 先 wLength=2 拿 wNumSubRanges, 再按实际子区间数取全量。
     * 本设备(35d8:149b)对一次大 wLength 的 RANGE 只回 3 个子区间(截断列表),
     * 两步探测才能拿到完整 5 档(44.1/48/88.2/96/384k) */
    u16 num_sub = 0;
    int ret = uac2_clock_freq_control(host_dev, uac_info, UAC2_CS_RANGE, (u8 *)&num_sub, 2);
    if (ret != DEV_ERR_NONE) {
        log_warn("uac2 clock SAM_FREQ range probe fail %d\n", ret);
        return false;
    }
    if (num_sub == 0) {
        return false;
    }
    if (num_sub > 6) {
        num_sub = 6; //sample_freq[6] 容器上限
    }
    u8 range_buf[2 + 12 * 6];
    ret = uac2_clock_freq_control(host_dev, uac_info, UAC2_CS_RANGE, range_buf, sizeof(range_buf));
    if (ret != DEV_ERR_NONE) {
        log_warn("uac2 clock SAM_FREQ range get fail %d\n", ret);
        return false;
    }
    log_info("uac2 clock %d freq subranges %d\n", uac_info->clock_id, num_sub);
    u32 *freq_list = uac_info->as_cfg[alt].sample_freq;
    u8 cnt = 0;
    const u8 *p = range_buf + 2;
    /* treat each subrange as min..max; devices reporting a single wide range
     * with res=1 expose it as discrete steps, otherwise keep min/max only */
    for (u16 i = 0; i < num_sub && cnt < 6; i++) {
        u32 dmin = p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24);
        u32 dmax = p[4] | (p[5] << 8) | (p[6] << 16) | ((u32)p[7] << 24);
        u32 dres = p[8] | (p[9] << 8) | (p[10] << 16) | ((u32)p[11] << 24);
        log_info("uac2 freq range [%d %d %d]\n", dmin, dmax, dres);
        if (dmin == dmax) {
            freq_list[cnt++] = dmin;
        } else if (dres && dres <= 1000 && (dmax - dmin) / dres <= 6) {
            for (u32 f = dmin; f <= dmax && cnt < 6; f += dres) {
                freq_list[cnt++] = f;
            }
        } else {
            freq_list[cnt++] = dmin;
            if (cnt < 6) {
                freq_list[cnt++] = dmax;
            }
        }
        p += 12;
    }
    return cnt != 0;
}

typedef struct  {
    u16 cur;
    u16 min;
    u16 max;
    u16 res;
    u8  mute;
} UAC_VOLUME;

/*
 * Windows 在开流前会把 FU 的 VOLUME CUR 读出再写回(即使值不变)。
 * 部分 UAC2 设备(如 35d8:149b)的模拟通路要到收到一次 SET_CUR 才真正打开,
 * 只读不写时 ADC 输出恒 0。此处按 Windows 行为回写。
 */
static void uac2_volume_kick(struct usb_host_device *host_dev, UAC_INFO *uac_info)
{
    if (uac_info->feature_id == 0) {
        return;
    }
    for (u8 ch = 0; ch < 3; ch++) {
        if (!(uac_info->controls[ch] & BIT(1))) {
            continue;
        }
        u16 cur = 0;
        u16 w_index = (uac_info->feature_id << 8) | uac_info->ctrl_intr_num;
        usb_control_msg(host_dev, UAC2_CS_CUR, 0xa1,
                        (UAC_FU_VOLUME << 8) | ch, w_index, &cur, 2);
        //原值回写; 读不到值时写 0dB(0x0000)
        usb_control_msg(host_dev, UAC2_CS_CUR, 0x21,
                        (UAC_FU_VOLUME << 8) | ch, w_index, &cur, 2);
        log_info("uac2 %s FU%d volume kick ch%d 0x%04x\n",
                 uac_info == uac.spk_info ? "spk" : "mic", uac_info->feature_id, ch, cur);
    }
}

/* UAC1 speaker compatibility: clear a reported mute and rewrite a
 * successfully queried volume. A failed GET must never become a SET of 0 dB. */
static void uac1_volume_kick(struct usb_host_device *host_dev, UAC_INFO *info)
{
    if (!info->feature_id) {
        return;
    }
    u16 index = (info->feature_id << 8) | info->ctrl_intr_num;
    for (u8 ch = 0; ch < sizeof(info->controls); ch++) {
        if (info->controls[ch] & BIT(0)) {
            u8 mute = 0;
            int ret = usb_control_msg(host_dev, UAC_GET_CUR, 0xa1,
                                      (0x01 << 8) | ch, index, &mute, 1);
            if (ret) {
                log_warn("spk FU%d mute ch%d GET failed %d\n", info->feature_id, ch, ret);
            } else {
                log_info("spk FU%d mute ch%d cur=%u\n", info->feature_id, ch, mute);
                if (mute) {
                    mute = 0;
                    ret = usb_control_msg(host_dev, UAC_SET_CUR, 0x21,
                                          (0x01 << 8) | ch, index, &mute, 1);
                    log_info("spk FU%d unmute ch%d ret=%d\n", info->feature_id, ch, ret);
                }
            }
        }
        if (info->controls[ch] & BIT(1)) {
            u16 volume = 0;
            int ret = usb_control_msg(host_dev, UAC_GET_CUR, 0xa1,
                                      (0x02 << 8) | ch, index, &volume, 2);
            if (ret) {
                log_warn("spk FU%d volume ch%d GET failed %d\n", info->feature_id, ch, ret);
                continue;
            }
            ret = usb_control_msg(host_dev, UAC_SET_CUR, 0x21,
                                  (0x02 << 8) | ch, index, &volume, 2);
            log_info("spk FU%d volume kick ch%d 0x%04x ret=%d\n",
                     info->feature_id, ch, volume, ret);
        }
    }
}

static void uac2_volume_query(struct usb_host_device *host_dev, UAC_INFO *uac_info,
                              const char *name, UAC_VOLUME *vol)
{
    for (int i = 0; i < 3; i++) {
        if (uac_info->controls[i] & BIT(0)) {
            //mute CUR is 1 byte in both versions
            usb_control_msg(host_dev,
                            UAC2_CS_CUR,
                            0xa1,
                            (0x01 << 8) | i,
                            (uac_info->feature_id << 8) | uac_info->ctrl_intr_num,
                            &vol[i].mute,
                            1);
        }

        if (uac_info->controls[i] & BIT(1)) {
            //UAC2 folds MIN/MAX/RES into one RANGE request: wNumSubRanges + n*(wMIN,wMAX,wRES)
            //volume usually has 1 subrange; take 2 for safety, extra data is simply ignored
            u8 range_buf[2 + 6 * 2];
            int ret = usb_control_msg(host_dev,
                                      UAC2_CS_RANGE,
                                      0xa1,
                                      (0x02 << 8) | i,
                                      (uac_info->feature_id << 8) | uac_info->ctrl_intr_num,
                                      range_buf,
                                      sizeof(range_buf));
            if (ret == DEV_ERR_NONE) {
                u16 num_sub = range_buf[0] | (range_buf[1] << 8);
                if (num_sub >= 1) {
                    const u8 *p = range_buf + 2;
                    vol[i].min = p[0] | (p[1] << 8);
                    vol[i].max = p[2] | (p[3] << 8);
                    vol[i].res = p[4] | (p[5] << 8);
                }
            }
            usb_control_msg(host_dev,
                            UAC2_CS_CUR,
                            0xa1,
                            (0x02 << 8) | i,
                            (uac_info->feature_id << 8) | uac_info->ctrl_intr_num,
                            &vol[i].cur,
                            2);
            log_info("%s vol[%d] cur %04x, min %04x, max %04x, res %04x",
                     name, i,
                     vol[i].cur,
                     vol[i].min,
                     vol[i].max,
                     vol[i].res);
        }
    }
}

static void uac_host_query_infomation(u32 usb_id)
{
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);

    UAC_VOLUME spk_vol[3] = {0};
    UAC_VOLUME mic_vol[3] = {0};



    if (uac.spk_info && uac.spk_info->intr_num) {
        if (uac.spk_info->uac_version == UAC_VERSION_2) {
            uac2_volume_query(host_dev, uac.spk_info, "spk", spk_vol);
        } else {
            for (int i = 0; i < 3; i++) {
                if (uac.spk_info->controls[i] & BIT(0)) {
                    usb_control_msg(host_dev,
                                    UAC_GET_CUR,
                                    0xa1,
                                    (0x01 << 8) | i,
                                    (uac.spk_info->feature_id << 8) | uac.spk_info->ctrl_intr_num,
                                    &spk_vol[i].mute,
                                    1);
                }

                if (uac.spk_info->controls[i] & BIT(1)) {
                    usb_control_msg(host_dev,
                                    UAC_GET_CUR,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.spk_info->feature_id << 8) | uac.spk_info->ctrl_intr_num,
                                    &spk_vol[i].cur,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_MIN,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.spk_info->feature_id << 8) | uac.spk_info->ctrl_intr_num,
                                    &spk_vol[i].min,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_MAX,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.spk_info->feature_id << 8) | uac.spk_info->ctrl_intr_num,
                                    &spk_vol[i].max,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_RES,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.spk_info->feature_id << 8) | uac.spk_info->ctrl_intr_num,
                                    &spk_vol[i].res,
                                    2);

                    log_info("spk vol[%d] cur %04x, min %04x, max %04x, res %04x",
                             i,
                             spk_vol[i].cur,
                             spk_vol[i].min,
                             spk_vol[i].max,
                             spk_vol[i].res);
                }
            }
        }
        usb_set_interface(host_dev, uac.spk_info->intr_num, 0);
    }
    if (uac.mic_info && uac.mic_info->intr_num) {
        if (uac.mic_info->uac_version == UAC_VERSION_2) {
            uac2_volume_query(host_dev, uac.mic_info, "mic", mic_vol);
        } else {
            for (int i = 0; i < 3; i++) {
                if (uac.mic_info->controls[i] & BIT(0)) {
                    usb_control_msg(host_dev,
                                    UAC_GET_CUR,
                                    0xa1,
                                    (0x01 << 8) | i,
                                    (uac.mic_info->feature_id << 8) | uac.mic_info->ctrl_intr_num,
                                    &mic_vol[i].mute,
                                    1);
                }

                if (uac.mic_info->controls[i] & BIT(1)) {
                    usb_control_msg(host_dev,
                                    UAC_GET_CUR,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.mic_info->feature_id << 8) | uac.mic_info->ctrl_intr_num,
                                    &mic_vol[i].cur,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_MIN,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.mic_info->feature_id << 8) | uac.mic_info->ctrl_intr_num,
                                    &mic_vol[i].min,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_MAX,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.mic_info->feature_id << 8) | uac.mic_info->ctrl_intr_num,
                                    &mic_vol[i].max,
                                    2);
                    usb_control_msg(host_dev,
                                    UAC_GET_RES,
                                    0xa1,
                                    (0x02 << 8) | i,
                                    (uac.mic_info->feature_id << 8) | uac.mic_info->ctrl_intr_num,
                                    &mic_vol[i].res,
                                    2);
                    log_info("mic vol[%d] cur %04x, min %04x, max %04x, res %04x",
                             i,
                             mic_vol[i].cur,
                             mic_vol[i].min,
                             mic_vol[i].max,
                             mic_vol[i].res);
                }
            }
        }
        usb_set_interface(host_dev, uac.mic_info->intr_num, 0);
    }
}

/* Populate UAC2 rate lists before selection. Restrict this bridge to 16-bit
 * PCM and <=48 kHz, which fits the existing full-speed driver packet buffer. */
static int uac_stream_supports(UAC_INFO *info, u32 rate, u8 channels)
{
    if (!info) {
        return 0;
    }
    for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
        struct audio_streaming_config *cfg = &info->as_cfg[alt];
        u8 bits = info->uac_version == UAC_VERSION_2 ? cfg->subslot_size * 8 : cfg->bit_res;
        if (cfg->ch != channels || bits != 16) {
            continue;
        }
        for (u8 i = 0; i < 6; i++) {
            if (cfg->sample_freq[i] == rate) {
                return 1;
            }
        }
    }
    return 0;
}

int uac_host_stream_format(usb_dev usb_id, u8 common_spk, u32 *rate, u8 *channels)
{
    if (!rate || !channels) {
        return -1;
    }
    static const u32 rates[] = {48000, 44100, 32000, 24000, 16000, 8000};
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (usb_id != 0 || !host_dev || !uac.mic_info) {
        return -1;
    }
    UAC_INFO *info[2] = {uac.mic_info, common_spk ? uac.spk_info : NULL};
    for (u8 n = 0; n < 2; n++) {
        if (info[n] && info[n]->uac_version == UAC_VERSION_2) {
            for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
                if (info[n]->as_cfg[alt].ch && !info[n]->as_cfg[alt].sample_freq[0]) {
                    uac2_clock_freq_range_get(host_dev, info[n], alt);
                }
            }
        }
    }
    for (u8 n = 0; n < ARRAY_SIZE(rates); n++) {
        for (u8 ch = 2; ch; ch--) {
            if (uac_stream_supports(uac.mic_info, rates[n], ch) &&
                (!common_spk || uac_stream_supports(uac.spk_info, rates[n], ch))) {
                *rate = rates[n];
                *channels = ch;
                return 0;
            }
        }
    }
    return -1;
}


static int uac_select_pcm_fmt(UAC_INFO *info, u32 fixed_rate, struct uac_host_pcm_fmt *fmt)
{
    static const u32 rates[] = {48000, 44100, 32000, 24000, 16000, 8000};
    for (u8 n = 0; n < ARRAY_SIZE(rates); n++) {
        if (fixed_rate && fixed_rate != rates[n]) {
            continue;
        }
        for (u8 ch = 2; ch; ch--) {
            if (uac_stream_supports(info, rates[n], ch)) {
                fmt->sample_rate = rates[n];
                fmt->channels = ch;
                return 0;
            }
        }
    }
    return -1;
}

int uac_host_duplex_format(usb_dev usb_id, struct uac_host_pcm_fmt *mic,
                           struct uac_host_pcm_fmt *spk)
{
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    UAC_INFO *info[2] = {uac.mic_info, uac.spk_info};
    if (usb_id != 0 || !host_dev || !mic || !spk || !info[0] || !info[1]) {
        return -1;
    }
    for (u8 n = 0; n < 2; n++) {
        if (info[n]->uac_version == UAC_VERSION_2) {
            for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
                if (info[n]->as_cfg[alt].ch && !info[n]->as_cfg[alt].sample_freq[0]) {
                    uac2_clock_freq_range_get(host_dev, info[n], alt);
                }
            }
        }
    }
    if (uac_select_pcm_fmt(info[0], 0, mic) || uac_select_pcm_fmt(info[1], 0, spk)) {
        return -1;
    }
    /* Separate endpoints may have different formats. A shared UAC2 Clock Source
     * is the exception: opening the second direction must not retune the first. */
    if (info[0]->uac_version == UAC_VERSION_2 && info[1]->uac_version == UAC_VERSION_2 &&
        info[0]->clock_id && info[0]->clock_id == info[1]->clock_id &&
        info[0]->ctrl_intr_num == info[1]->ctrl_intr_num && mic->sample_rate != spk->sample_rate) {
        static const u32 rates[] = {48000, 44100, 32000, 24000, 16000, 8000};
        for (u8 n = 0; n < ARRAY_SIZE(rates); n++) {
            if (!uac_select_pcm_fmt(info[0], rates[n], mic) &&
                !uac_select_pcm_fmt(info[1], rates[n], spk)) {
                return 0;
            }
        }
        return -1;
    }
    return 0;
}

void uac_host_mount(u32 usb_id)
{
    log_info("func:uac_host_mount, line:%d\n", __LINE__);
    /*解析阶段的临时结构, 数据已并入 spk_info/mic_info, 用完即释放并置 NULL;
     *正常流程已在 parser 入口的 _uac_state_reset() 清过, 这里是对
     *"枚举中断在 AC 解析之后、mount 之前"路径的兜底*/
    if (uac.spk_id) {
        free(uac.spk_id);
        uac.spk_id = NULL;
    }
    if (uac.mic_id) {
        free(uac.mic_id);
        uac.mic_id = NULL;
    }
    uac_host_query_infomation(usb_id);
    uac_host_info_dump();
#ifndef UAC_HOST_TEST_MODE
    usb_host_audio_device_event(usb_id, 1);
#endif
#ifdef UAC_HOST_TEST_MODE
    /* set handlers BEFORE open so isr_hanlder is valid when uac_tx_isr fires */
    uac_host_set_spk_hanlder(spk_isr_hanlder, NULL);
    uac_host_set_mic_hanlder(mic_isr_hanlder, NULL);

    /*mic 调通前先关 echo, 只验证 spk 正弦通路*/
    uac_test_echo = 0;
    u32 ret;
    ret = uac_host_open_spk(usb_id, 2, 48000, 16);
    if (ret != DEV_ERR_NONE) {
        uac_host_open_spk(usb_id, 1, 48000, 16);
    }
    if (uac.spk_info->cur_alterseting != 0) {
        /*正弦推spk: 预填一次并周期补入(每10ms灌满, 每ms消耗192B)*/
        log_info("uac test mode: sin wave to spk\n");
        uac_host_test_func();
        uac_test_timer_id = usr_timer_add(NULL, uac_host_test_func, 10, 1);
    }
    /*mic 开流暂缓, spk 验证通过后再恢复:
     *ret = uac_host_open_mic(usb_id, 1, 48000, 16);
     *if (ret != DEV_ERR_NONE) {
     *    uac_host_open_mic(usb_id, 2, 48000, 16);
     *}*/
#endif
}

void uac_host_unmount(u32 usb_id)
{
    log_info("func:uac_host_unmount, line:%d\n", __LINE__);
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);

#ifndef UAC_HOST_TEST_MODE
    usb_host_audio_device_event(usb_id, 0);
    /* 拔出后丢弃残留数据, 避免下次接入时先播旧数据 */
    cbuf_clear(&uac.spk_cbuf);
    cbuf_clear(&uac.mic_cbuf);
#endif
#ifdef UAC_HOST_TEST_MODE
    if (uac_test_timer_id) {
        usr_timer_del(uac_test_timer_id);
        uac_test_timer_id = 0;
    }
    uac_host_close_spk(usb_id);
    uac_host_close_mic(usb_id);
    /*拔出后丢弃残留数据, 避免下次接入时先播旧数据*/
    cbuf_clear(&uac.spk_cbuf);
    cbuf_clear(&uac.mic_cbuf);
#endif
}

//static void uac_host_event_handler(struct sys_event *event)
//{
//    log_info("func:uac_host_unmount, line:%d\n", __LINE__);
//    const char *audio = (const char *)event->u.dev.value;
//    switch (event->type) {
//    case SYS_DEVICE_EVENT:
//        if ((u32)event->arg == DEVICE_EVENT_FROM_USB_HOST) {
//            if (strncmp(audio, "audio", 5) == 0) {
//                if ((event->u.dev.event == DEVICE_EVENT_IN) ||
//                    (event->u.dev.event == DEVICE_EVENT_CHANGE)) {
//                    log_debug("uac_host IN %s", event->u.dev.value);
//                    uac_host_mount(audio[5] - '0');
//                    audio_usb_host_init(audio);
//                } else if (event->u.dev.event == DEVICE_EVENT_OUT) {
//                    log_debug("uac_host OUT %s", event->u.dev.value);
//                    uac_host_unmount(audio[5] - '0');
//                    audio_usb_host_release();
//                }
//            }
//            break;
//        }
//    }
//}

void uac_host_init()
{
    log_info("func:uac_host_init, line:%d\n", __LINE__);
    uac.spk_info = (UAC_INFO *)malloc(sizeof(UAC_INFO));
    uac.mic_info = (UAC_INFO *)malloc(sizeof(UAC_INFO));
    memset(uac.spk_info, 0, sizeof(UAC_INFO));
    memset(uac.mic_info, 0, sizeof(UAC_INFO));
    cbuf_init(&uac.spk_cbuf, uac.spk_buf, UAC_SPK_BUFFER_SIZE);
    cbuf_init(&uac.mic_cbuf, uac.mic_buf, UAC_MIC_BUFFER_SIZE);
    //register_sys_event_handler(SYS_DEVICE_EVENT, DEVICE_EVENT_FROM_USB_HOST, 2,
    //                           uac_host_event_handler);
}

void uac_host_deinit()
{
    log_info("func:uac_host_deinit, line:%d\n", __LINE__);
#ifndef UAC_HOST_TEST_MODE
    usb_host_audio_device_event(0, 0);
#endif
    free(uac.spk_info);
    uac.spk_info = NULL;
    free(uac.mic_info);
    uac.mic_info = NULL;
    //unregister_sys_event_handler(uac_host_event_handler);
}

static u32 vol_convert(u16 v)
{
    const u16 vol_table[] = {
        0xe3a0, 0xe461, 0xe519, 0xe5c8, 0xe670, 0xe711, 0xe7ac, 0xe840, 0xe8cf, 0xe959,
        0xe9df, 0xea60, 0xeadc, 0xeb55, 0xebca, 0xec3c, 0xecab, 0xed16, 0xed7f, 0xede5,
        0xee48, 0xeea9, 0xef08, 0xef64, 0xefbe, 0xf016, 0xf06c, 0xf0c0, 0xf113, 0xf164,
        0xf1b3, 0xf200, 0xf24c, 0xf297, 0xf2e0, 0xf328, 0xf36e, 0xf3b4, 0xf3f8, 0xf43a,
        0xf47c, 0xf4bd, 0xf4fc, 0xf53b, 0xf579, 0xf5b5, 0xf5f1, 0xf62c, 0xf666, 0xf69f,
        0xf6d7, 0xf70e, 0xf745, 0xf77b, 0xf7b0, 0xf7e5, 0xf818, 0xf84b, 0xf87e, 0xf8b0,
        0xf8e1, 0xf911, 0xf941, 0xf970, 0xf99f, 0xf9cd, 0xf9fb, 0xfa28, 0xfa55, 0xfa81,
        0xfaad, 0xfad8, 0xfb03, 0xfb2d, 0xfb56, 0xfb80, 0xfba9, 0xfbd1, 0xfbf9, 0xfc21,
        0xfc48, 0xfc6f, 0xfc95, 0xfcbb, 0xfce1, 0xfd06, 0xfd2b, 0xfd50, 0xfd74, 0xfd98,
        0xfdbc, 0xfddf, 0xfe02, 0xfe25, 0xfe47, 0xfe69, 0xfe8b, 0xfead, 0xfece, 0xfeef,
        0xff0f,
    };

    if (v <= 100) {
        return vol_table[v];
    }

    for (int i = 0; i < sizeof(vol_table) / 2; i++) {
        if (v <= vol_table[i]) {
            return i;
        }
    }

    return 0;
}

static int uac_set_volume(struct usb_host_device *host_dev, u8 intr_num, u8 feature_id, u16 volume)
{
    UAC_INFO *uac_info = NULL;
    if (feature_id == 0) {
        log_warn("uac Volume adjustment is not supported\n");
        return -1;
    }
    if (feature_id == uac.spk_info->feature_id) {
        uac_info = uac.spk_info;
    } else if (feature_id == uac.mic_info->feature_id) {
        uac_info = uac.mic_info;
    } else {
        return -1;
    }
    if (uac_info->controls[0] & BIT(1)) {
        usb_audio_volume_control(host_dev, intr_num, feature_id, 0, volume);
    }
    if (uac_info->controls[1] & BIT(1)) {
        usb_audio_volume_control(host_dev, intr_num, feature_id, 1, volume);
    }
    if (uac_info->controls[2] & BIT(1)) {
        usb_audio_volume_control(host_dev, intr_num, feature_id, 2, volume);
    }
    return 0;
}



/* The HUSB data API builds TXTYPE/RXTYPE from a per-endpoint speed cache.
 * On a direct connection EP0 already holds the enumerated device speed;
 * setting only FUNCADDR leaves the nonzero endpoint cache uninitialized. */
/* ISR collects only the first five 1000-packet windows. The bridge worker
 * prints snapshots, so the UART cannot block a USB interrupt. Counts describe
 * submitted PCM, not proof of playback at the remote speaker. */
struct uac_tx_diag_stats {
    u32 bytes;
    u32 packets;
    u32 under;
    u32 peak[2];
    u32 rate;
    u8 channels;
    u8 reports;
};
static struct uac_tx_diag_stats uac_tx_diag;
static DEFINE_SPINLOCK(uac_tx_diag_lock);

static void uac_host_tx_diag_reset(void)
{
    spin_lock(&uac_tx_diag_lock);
    memset(&uac_tx_diag, 0, sizeof(uac_tx_diag));
    spin_unlock(&uac_tx_diag_lock);
}

static void uac_host_tx_diag_record(const u8 *buf, u32 len, u8 under,
                                    const struct audio_streaming_config *cfg)
{
    spin_lock(&uac_tx_diag_lock);
    if (uac_tx_diag.reports >= 5 || uac_tx_diag.packets >= 1000 ||
        cfg->bit_res != 16 || !cfg->ch) {
        spin_unlock(&uac_tx_diag_lock);
        return;
    }
    for (u32 i = 0; i + 1 < len; i += 2) {
        int sample = (s16)((u16)buf[i] | ((u16)buf[i + 1] << 8));
        u32 peak = sample < 0 ? -sample : sample;
        u32 ch = (i / 2) % cfg->ch;
        if (ch < 2 && peak > uac_tx_diag.peak[ch]) {
            uac_tx_diag.peak[ch] = peak;
        }
    }
    uac_tx_diag.bytes += len;
    uac_tx_diag.packets++;
    uac_tx_diag.under += under;
    uac_tx_diag.rate = cfg->cur_sample_freq;
    uac_tx_diag.channels = cfg->ch;
    spin_unlock(&uac_tx_diag_lock);
}

void uac_host_spk_tx_diag_poll(void)
{
    struct uac_tx_diag_stats stats;
    spin_lock(&uac_tx_diag_lock);
    if (uac_tx_diag.packets < 1000) {
        spin_unlock(&uac_tx_diag_lock);
        return;
    }
    stats = uac_tx_diag;
    memset(&uac_tx_diag, 0, sizeof(uac_tx_diag));
    uac_tx_diag.reports = stats.reports + 1;
    spin_unlock(&uac_tx_diag_lock);
    printf("[USB_HOST_TX] TX bytes=%u pkts=%u under=%u peakL=%u peakR=%u fmt=%uHz/%uch\n",
           stats.bytes, stats.packets, stats.under, stats.peak[0], stats.peak[1],
           stats.rate, stats.channels);
}

static void uac_host_config_ep_route(struct usb_host_device *host_dev,
                                     u32 host_ep, u8 target_ep, u8 direction)
{
#ifdef USB_HW_20
    const usb_dev usb_id = host_device2id(host_dev);
#if USB_HUB
    const struct usb_hub_info *route = &host_dev->private_data.hub_info;
#else
    struct usb_hub_info direct = {0};
    direct.child_devnum = host_dev->private_data.devnum;
    /* Use OUT EP0: it is initialized by reset/enumeration for both speeds. */
    direct.speed = usb_h_get_ep_speed(usb_id, 0);
    const struct usb_hub_info *route = &direct;
#endif
    if (direction == USB_DIR_IN) {
        usb_hub_rxreg_set(usb_id, host_ep, target_ep & USB_ENDPOINT_NUMBER_MASK, route);
    } else {
        usb_hub_txreg_set(usb_id, host_ep, target_ep & USB_ENDPOINT_NUMBER_MASK, route);
    }
    log_info("UAC EP route dir=%s host_ep=%u target=0x%x speed=%u\n",
             direction == USB_DIR_IN ? "IN" : "OUT", host_ep, target_ep, route->speed);
#endif
}

static void uac_tx_isr(struct usb_host_device *priv, u32 ep)
{
    struct audio_streaming_config *as_cfg = &uac.spk_info->as_cfg[uac.spk_info->cur_alterseting];
    u32 spk_frame_len = as_cfg->cur_sample_freq * (as_cfg->bit_res / 8) * as_cfg->ch / 1000;
    u8 buf[288];
    if (uac.fill_pkt_len) {
        uac.fill_pkt_cnt++;
        if (uac.fill_pkt_cnt == 10) {
            spk_frame_len += uac.fill_pkt_len;
            uac.fill_pkt_cnt = 0;
        }
    }
    if (spk_frame_len > sizeof(buf)) {
        spk_frame_len = sizeof(buf);
    }
    u32 rlen = cbuf_read(&uac.spk_cbuf, buf, spk_frame_len);
    u8 under = (rlen != spk_frame_len);

    static u8 need_fade_in_flag = 0;
    static u32 need_fade_in_cnt = 0;
    if (rlen != spk_frame_len) { //读不到足够的长度的数据，补0
        need_fade_in_cnt++;
        /* putchar('r'); */
        memset(buf, 0x00, spk_frame_len);
        rlen = spk_frame_len;
    } else {
        need_fade_in_flag = 0;
        need_fade_in_cnt = 0;
    }
    if (need_fade_in_cnt >= 10 && need_fade_in_flag == 0) {
        need_fade_in_flag = 1;
        //TODO
        /* audio_host_spk_fade_in(); */
    }
    uac_host_tx_diag_record(buf, rlen, under, as_cfg);
    usb_h_ep_write_async(0, ep, as_cfg->max_packet_size, as_cfg->target_ep, buf, rlen, USB_ENDPOINT_XFER_ISOC, !rlen);

    if (uac.spk_info->isr_hanlder) {
        uac.spk_info->isr_hanlder(uac.spk_info->priv);
    }
}

u32 uac_host_open_spk(usb_dev usb_id, u32 ch, u32 sample_freq, u32 bit_res)
{
    if (uac.spk_info == NULL) {
        log_warn("func:uac_host_open_spk, line:%d, uac.spk_info not init\n", __LINE__);
        return -1;
    }
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (uac.spk_info->uac_version == UAC_VERSION_2) {
        //UAC2: 采样率列表不在描述符里, 先向 clock 实体查 RANGE
        for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
            if (uac.spk_info->as_cfg[alt].ch == 0) {
                continue;
            }
            if (uac.spk_info->as_cfg[alt].sample_freq[0] == 0) {
                uac2_clock_freq_range_get(host_dev, uac.spk_info, alt);
            }
        }
    }
    /* 复位当前配置, 避免多次调用(例如回退重试不同位宽)时复用上一次的残留状态 */
    uac.spk_info->cur_alterseting = 0;
    for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
        u8 bit_res_match = (uac.spk_info->as_cfg[alt].bit_res == bit_res);
        if (uac.spk_info->uac_version == UAC_VERSION_2) {
            //UAC2 的位宽按 bSubslotSize 匹配(bBitResolution 只是标称值)
            bit_res_match = (uac.spk_info->as_cfg[alt].subslot_size * 8 == bit_res);
        }
        if ((uac.spk_info->as_cfg[alt].ch == ch) && bit_res_match) {
            for (u8 i = 0; i < 6; i++) {
                if (uac.spk_info->as_cfg[alt].sample_freq[i] == sample_freq) {
                    log_info("find config\n");
                    uac.spk_info->cur_alterseting = alt;
                    uac.spk_info->as_cfg[alt].cur_sample_freq = sample_freq;
                    break;
                }
            }
        }
        if (uac.spk_info->cur_alterseting != 0) {
            break;
        }
    }
    if (uac.spk_info->cur_alterseting == 0) {
        log_warn("func:uac_host_open_spk, line:%d\n", __LINE__);
        log_warn("can not find Alternatesetting,please check bit_reso and sample_rate\n");
        return DEV_ERR_CONTROL;
    }
    u32 host_ep = usb_get_ep_num(usb_id, USB_DIR_OUT, USB_ENDPOINT_XFER_ISOC);
    ASSERT(host_ep != -1, "ep not enough");
    uac.spk_info->host_ep = (u8)host_ep;

    struct audio_streaming_config *as_cfg = &uac.spk_info->as_cfg[uac.spk_info->cur_alterseting];

    u32 spk_frame_len;
    spk_frame_len = as_cfg->cur_sample_freq * (as_cfg->bit_res / 8) * as_cfg->ch / 1000;
    spk_frame_len += (as_cfg->cur_sample_freq % 1000) ? (as_cfg->bit_res / 8) * as_cfg->ch : 0;
    uac_host_tx_diag_reset();
    uac.fill_pkt_cnt = 0;
    uac.fill_pkt_len = (as_cfg->cur_sample_freq % 1000) ? (as_cfg->bit_res / 8) * as_cfg->ch : 0;

    if (uac.ep_out_dma_buf == NULL) {
        uac.ep_out_dma_buf = usb_h_alloc_ep_buffer(usb_id, host_ep, spk_frame_len);
    }

    if (uac.spk_info->uac_version == UAC_VERSION_2) {
        /*UAC2: 先设clock采样率再SET_INTERFACE(alt>0)进流(Audio20 时钟模型:
         * 进流前clock必须已有效; 顺序反了设备端流状态机可能异常,
         * 实测先alt后clock会触发mic侧数秒后停止出数)*/
        u32 freq_cur = 0;
        uac2_clock_freq_set(host_dev, uac.spk_info, sample_freq);
        uac2_clock_freq_control(host_dev, uac.spk_info, UAC2_CS_CUR, &freq_cur, 4);
        if (freq_cur != sample_freq) {
            log_warn("uac2 spk clock freq set %d readback %d\n", sample_freq, freq_cur);
        }
        if (uac.spk_info->clock_bmcontrols & 0x0c) {
            u8 clock_valid = 0;
            usb_control_msg(host_dev, UAC2_CS_CUR, 0xa1,
                            (UAC2_CS_CONTROL_CLOCK_VALID << 8),
                            (uac.spk_info->clock_id << 8) | uac.spk_info->ctrl_intr_num,
                            &clock_valid, 1);
            log_info("uac2 spk clock %d valid %d\n", uac.spk_info->clock_id, clock_valid);
            if (clock_valid == 0) {
                log_warn("uac2 spk clock invalid after freq set\n");
                return DEV_ERR_CONTROL;
            }
        }
        /*回写FU volume(读出再写回), 与Windows行为一致, 触发设备打开模拟输出通路*/
        uac2_volume_kick(host_dev, uac.spk_info);
        usb_set_interface(host_dev, uac.spk_info->intr_num, uac.spk_info->cur_alterseting); //interface   Alternatesetting
    } else {
        int ret;
        log_info("UAC spk before SET_INTERFACE devctl=0x%x\n", usb_read_devctl(usb_id));
        ret = usb_set_interface(host_dev, uac.spk_info->intr_num, uac.spk_info->cur_alterseting);
        log_info("UAC spk SET_INTERFACE ret=%d devctl=0x%x\n", ret, usb_read_devctl(usb_id));
        if (ret) {
            return ret;
        }
        if (as_cfg->ep_attr & BIT(0)) {
            /* Control requests require the full endpoint address. */
            ret = usb_audio_sampling_frequency_control(host_dev, as_cfg->target_ep, sample_freq);
            log_info("UAC spk SET_RATE ret=%d devctl=0x%x\n", ret, usb_read_devctl(usb_id));
            if (ret) {
                return ret;
            }
        }
    }
    if (uac.spk_info->uac_version != UAC_VERSION_2) {
        uac1_volume_kick(host_dev, uac.spk_info);
    }

    usb_h_set_ep_isr(host_dev, host_ep, uac_tx_isr, NULL);
    uac_host_config_ep_route(host_dev, host_ep, as_cfg->target_ep, USB_DIR_OUT);
    usb_h_ep_config(usb_id, host_ep, USB_ENDPOINT_XFER_ISOC, 1, as_cfg->interval, uac.ep_out_dma_buf, spk_frame_len);
    log_info("UAC spk EP_CONFIG devctl=0x%x\n", usb_read_devctl(usb_id));
    if (!(usb_read_devctl(usb_id) & BIT(2))) {
        return -DEV_ERR_OFFLINE;
    }
    uac_tx_isr(NULL, host_ep);
    log_info("UAC spk FIRST_TX devctl=0x%x\n", usb_read_devctl(usb_id));
    if (!(usb_read_devctl(usb_id) & BIT(2))) {
        return -DEV_ERR_OFFLINE;
    }
    return DEV_ERR_NONE;
}
u32 uac_host_close_spk(usb_dev usb_id)
{
    if (uac.spk_info == NULL) {
        log_warn("func:uac_host_close_spk, line:%d, uac.spk_info not init\n", __LINE__);
        return -1;
    }
    if (uac.spk_info->cur_alterseting == 0) {
        log_warn("func:uac_host_close_spk, line:%d\n", __LINE__);
        return -1;
    }
    uac.spk_info->cur_alterseting = 0;
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (host_dev_status(host_dev) == 0) {
        /*设备已拔出: usb_host_unmount 已跑完(usb_var_release 把 usb_ep_addr 置 NULL,
         * SIE 已关), 不能再碰硬件端点表/发控制请求, 只做软件侧收尾*/
        log_info("uac_host_close_spk: host offline, soft cleanup only\n");
        if (uac.ep_out_dma_buf) {
            usb_h_free_ep_buffer(usb_id, uac.ep_out_dma_buf);
            uac.ep_out_dma_buf = NULL;
        }
        return DEV_ERR_NONE;
    }
    usb_h_set_ep_isr(host_dev, uac.spk_info->host_ep, NULL, NULL);
    usb_free_ep_num(usb_id, uac.spk_info->host_ep);
    usb_set_interface(host_dev, uac.spk_info->intr_num, uac.spk_info->cur_alterseting); //interface   Alternatesetting
    if (uac.ep_out_dma_buf) {
        usb_h_free_ep_buffer(usb_id, uac.ep_out_dma_buf);
        uac.ep_out_dma_buf = NULL;
    }
    return DEV_ERR_NONE;
}
int uac_host_set_spk_volume(usb_dev usb_id, u16 vol)
{
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (!host_dev) {
        return -1;
    }
    if (!(uac.spk_info && uac.spk_info->intr_num)) {
        return -1;
    }
    //vol的范围：0 ~ 100
    //设置音量，函数里面会根据uac耳机左右声道使能给每个声道发音量
    return uac_set_volume(host_dev, uac.spk_info->ctrl_intr_num, uac.spk_info->feature_id, vol_convert(vol));
}
u32 uac_host_write_spk_cbuf(u8 *buf, u32 len)
{
    if (uac.spk_info == NULL) {
        log_warn("func:uac_host_write_spk_cbuf, line:%d, uac.spk_info not init\n", __LINE__);
        return -1;
    }
    return cbuf_write(&uac.spk_cbuf, buf, len);
}
u32 uac_host_get_spk_cbuf_len() //获取spk_cbuf当前长度
{
    u32 cur_len = cbuf_get_data_size(&uac.spk_cbuf);
    return cur_len;
}
u32 uac_host_get_spk_cbuf_size() //获取spk_cbuf总长度
{
    return UAC_SPK_BUFFER_SIZE;
}
u32 uac_host_query_spk_info(u32 ch, u32 sample_freq, u32 bit_res) //查询spk是否支持该配置 0:支持, 1:不支持
{
    struct audio_streaming_config *as_cfg;
    for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
        as_cfg = &uac.spk_info->as_cfg[alt];
        if (as_cfg->ch == ch && as_cfg->bit_res == bit_res) {
            for (u8 i = 0; i < 6; i++) {
                if (as_cfg->sample_freq[i] == sample_freq) {
                    return 0;
                } else {
                    continue;
                }
            }
        } else {
            continue;
        }
    }
    return 1;
}
u32 uac_host_set_spk_hanlder(void (*isr_hanlder)(void *priv), void *priv) //设置spk回调函数
{
    if (uac.spk_info == NULL) {
        log_warn("func:uac_host_write_spk_cbuf, line:%d, uac.spk_info not init\n", __LINE__);
        return -1;
    }
    uac.spk_info->isr_hanlder = isr_hanlder;
    uac.spk_info->priv = priv;
    return 0;
}

static void uac_rx_isr(struct usb_host_device *priv, u32 ep)
{
    struct audio_streaming_config *as_cfg = &uac.mic_info->as_cfg[uac.mic_info->cur_alterseting];
    u32 mic_frame_len;
    u8 buf[288];
    int rlen = 0;
    u32 wlen = 0;

    mic_frame_len = as_cfg->cur_sample_freq * (as_cfg->bit_res / 8) * as_cfg->ch / 1000;
    mic_frame_len += (as_cfg->cur_sample_freq % 1000) ? (as_cfg->bit_res / 8) * as_cfg->ch : 0;
    if (mic_frame_len > sizeof(buf)) {
        mic_frame_len = sizeof(buf);
    }
    rlen = usb_h_ep_read_async(0, ep, as_cfg->target_ep & USB_ENDPOINT_NUMBER_MASK, buf, mic_frame_len, USB_ENDPOINT_XFER_ISOC, 0);
    if (rlen <= 0) {
        goto __kstart;
    }
#ifdef UAC_HOST_TEST_MODE
    if (uac_test_echo) {
        /*echo模式: mic数据回灌spk_cbuf(设备有mic时)。仅支持16bit且采样率与spk一致;
         * 1ch在buf内原地倒序展开成2ch(帧长减半防越界), 2ch直接透传。
         * mic本身不需要mic_cbuf, 测试正弦定时器也未启动, spk_cbuf唯一生产者在此*/
        u32 spk_frame_len = rlen;
        if (as_cfg->bit_res == 16 &&
            as_cfg->cur_sample_freq == uac.spk_info->as_cfg[uac.spk_info->cur_alterseting].cur_sample_freq) {
            if (as_cfg->ch == 1 && rlen <= sizeof(buf) / 2) {
                /*倒序原地展开: 每个样本复制一份, L/L 立体声*/
                for (u32 i = rlen / 2; i > 0; i--) {
                    buf[i * 4 - 1] = buf[i * 2 - 1];
                    buf[i * 4 - 2] = buf[i * 2 - 2];
                    buf[i * 4 - 3] = buf[i * 2 - 2];
                    buf[i * 4 - 4] = buf[i * 2 - 2];
                }
                spk_frame_len = rlen * 2;
            } else if (as_cfg->ch == 2) {
                //透传
            } else {
                spk_frame_len = 0;
            }
            if (spk_frame_len) {
                wlen = cbuf_write(&uac.spk_cbuf, buf, spk_frame_len);
            }
        }
        if (spk_frame_len == 0) {
            /*格式不匹配时退回mic_cbuf, 避免数据无声丢弃难以定位*/
            wlen = cbuf_write(&uac.mic_cbuf, buf, rlen);
        }
    } else
#endif
    {
        wlen = cbuf_write(&uac.mic_cbuf, buf, rlen);
    }
    if (wlen != rlen && wlen != (rlen * 2)) {
        /* putchar('w'); */
    }
    if (uac.mic_info->isr_hanlder) {
        uac.mic_info->isr_hanlder(uac.mic_info->priv);
    }

__kstart:
    usb_h_ep_read_async(0, ep, as_cfg->target_ep & USB_ENDPOINT_NUMBER_MASK, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1); //触发下一个接收中断
}
u32 uac_host_open_mic(usb_dev usb_id, u32 ch, u32 sample_freq, u32 bit_res)
{
    if (uac.mic_info == NULL) {
        log_warn("func:uac_host_open_mic, line:%d, uac.mic_info not init\n", __LINE__);
        return -1;
    }
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (uac.mic_info->uac_version == UAC_VERSION_2) {
        //UAC2: 采样率列表不在描述符里, 先向 clock 实体查 RANGE
        for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
            if (uac.mic_info->as_cfg[alt].ch == 0) {
                continue;
            }
            if (uac.mic_info->as_cfg[alt].sample_freq[0] == 0) {
                uac2_clock_freq_range_get(host_dev, uac.mic_info, alt);
            }
        }
    }
    uac.mic_info->cur_alterseting = 0;
    for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
        u8 bit_res_match = (uac.mic_info->as_cfg[alt].bit_res == bit_res);
        if (uac.mic_info->uac_version == UAC_VERSION_2) {
            //UAC2 的位宽按 bSubslotSize 匹配(bBitResolution 只是标称值)
            bit_res_match = (uac.mic_info->as_cfg[alt].subslot_size * 8 == bit_res);
        }
        if ((uac.mic_info->as_cfg[alt].ch == ch) && bit_res_match) {
            for (u8 i = 0; i < 6; i++) {
                if (uac.mic_info->as_cfg[alt].sample_freq[i] == sample_freq) {
                    log_info("find config\n");
                    uac.mic_info->cur_alterseting = alt;
                    uac.mic_info->as_cfg[alt].cur_sample_freq = sample_freq;
                    break;
                }
            }
        }
    }
    if (uac.mic_info->cur_alterseting == 0) {
        log_warn("func:uac_host_open_mic, line:%d\n", __LINE__);
        log_warn("can not find Alternatesetting,please check bit_reso and sample_rate\n");
        return DEV_ERR_CONTROL;
    }
    u32 host_ep = usb_get_ep_num(usb_id, USB_DIR_IN, USB_ENDPOINT_XFER_ISOC);
    ASSERT(host_ep != -1, "ep not enough");
    uac.mic_info->host_ep = (u8)host_ep;

    struct audio_streaming_config *as_cfg = &uac.mic_info->as_cfg[uac.mic_info->cur_alterseting];

    u32 mic_frame_len;
    mic_frame_len = as_cfg->cur_sample_freq * (as_cfg->bit_res / 8) * as_cfg->ch / 1000;
    mic_frame_len += (as_cfg->cur_sample_freq % 1000) ? (as_cfg->bit_res / 8) * as_cfg->ch : 0;
    if (uac.ep_in_dma_buf == NULL) {
        uac.ep_in_dma_buf = usb_h_alloc_ep_buffer(usb_id, host_ep | USB_DIR_IN, mic_frame_len);
    }

    if (uac.mic_info->uac_version == UAC_VERSION_2) {
        /*UAC2: 先设clock采样率再SET_INTERFACE(alt>0)进流, 与open_spk同理*/
        u32 freq_cur = 0;
        uac2_clock_freq_set(host_dev, uac.mic_info, sample_freq);
        uac2_clock_freq_control(host_dev, uac.mic_info, UAC2_CS_CUR, &freq_cur, 4);
        if (freq_cur != sample_freq) {
            log_warn("uac2 mic clock freq set %d readback %d\n", sample_freq, freq_cur);
        }
        if (uac.mic_info->clock_bmcontrols & 0x0c) {
            u8 clock_valid = 0;
            usb_control_msg(host_dev, UAC2_CS_CUR, 0xa1,
                            (UAC2_CS_CONTROL_CLOCK_VALID << 8),
                            (uac.mic_info->clock_id << 8) | uac.mic_info->ctrl_intr_num,
                            &clock_valid, 1);
            log_info("uac2 mic clock %d valid %d\n", uac.mic_info->clock_id, clock_valid);
            if (clock_valid == 0) {
                log_warn("uac2 mic clock invalid after freq set\n");
                return DEV_ERR_CONTROL;
            }
        }
        /*回写FU volume(读出再写回), 与Windows行为一致, 触发设备打开模拟采集通路*/
        uac2_volume_kick(host_dev, uac.mic_info);
        usb_set_interface(host_dev, uac.mic_info->intr_num, uac.mic_info->cur_alterseting); //interface   Alternatesetting
    } else {
        int ret;
        log_info("UAC mic before SET_INTERFACE devctl=0x%x\n", usb_read_devctl(usb_id));
        ret = usb_set_interface(host_dev, uac.mic_info->intr_num, uac.mic_info->cur_alterseting);
        log_info("UAC mic SET_INTERFACE ret=%d devctl=0x%x\n", ret, usb_read_devctl(usb_id));
        if (ret) {
            return ret;
        }
        if (as_cfg->ep_attr & BIT(0)) {
            /* Control requests require the full endpoint address. */
            ret = usb_audio_sampling_frequency_control(host_dev, as_cfg->target_ep, sample_freq);
            log_info("UAC mic SET_RATE ret=%d devctl=0x%x\n", ret, usb_read_devctl(usb_id));
            if (ret) {
                return ret;
            }
        }
    }
    //TODO
    //设置音量
    //uac_set_volume(host_dev, uac.mic_info->ctrl_intr_num, uac.mic_info->feature_id, vol_convert(100));
    usb_h_set_ep_isr(host_dev, host_ep | USB_DIR_IN, uac_rx_isr, NULL);
    uac_host_config_ep_route(host_dev, host_ep, as_cfg->target_ep, USB_DIR_IN);
    usb_h_ep_config(usb_id, host_ep | USB_DIR_IN, USB_ENDPOINT_XFER_ISOC, 1, as_cfg->interval, uac.ep_in_dma_buf, mic_frame_len);
    log_info("UAC mic EP_CONFIG devctl=0x%x\n", usb_read_devctl(usb_id));
    if (!(usb_read_devctl(usb_id) & BIT(2))) {
        return -DEV_ERR_OFFLINE;
    }
    /* The descriptor address keeps USB_DIR_IN for control requests. The
     * BR33 data API takes only the endpoint number; bit 7 would enter RXTYPE
     * and force the wrong target speed on a high-speed connection. */
    log_info("MIC RX addr=0x%x ep=%u host_ep=%u packet=%u interval=%u\n",
             as_cfg->target_ep, as_cfg->target_ep & USB_ENDPOINT_NUMBER_MASK,
             host_ep, mic_frame_len, as_cfg->interval);
    usb_h_ep_read_async(usb_id, host_ep, as_cfg->target_ep & USB_ENDPOINT_NUMBER_MASK, NULL, 0, USB_ENDPOINT_XFER_ISOC, 1);
    return DEV_ERR_NONE;
}
u32 uac_host_close_mic(usb_dev usb_id)
{
    if (uac.mic_info == NULL) {
        log_warn("func:uac_host_close_mic, line:%d, uac.mic_info not init\n", __LINE__);
        return -1;
    }
    if (uac.mic_info->cur_alterseting == 0) {
        log_warn("func:uac_host_close_mic, line:%d\n", __LINE__);
        return -1;
    }
    uac.mic_info->cur_alterseting = 0;
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (host_dev_status(host_dev) == 0) {
        /*设备已拔出: 同close_spk, 只做软件侧收尾*/
        log_info("uac_host_close_mic: host offline, soft cleanup only\n");
        if (uac.ep_in_dma_buf) {
            usb_h_free_ep_buffer(usb_id, uac.ep_in_dma_buf);
            uac.ep_in_dma_buf = NULL;
        }
        return DEV_ERR_NONE;
    }
    usb_h_set_ep_isr(host_dev, uac.mic_info->host_ep | USB_DIR_IN, NULL, NULL);
    usb_free_ep_num(usb_id, uac.mic_info->host_ep | USB_DIR_IN);
    usb_set_interface(host_dev, uac.mic_info->intr_num, uac.mic_info->cur_alterseting); //interface   Alternatesetting
    if (uac.ep_in_dma_buf) {
        usb_h_free_ep_buffer(usb_id, uac.ep_in_dma_buf);
        uac.ep_in_dma_buf = NULL;
    }
    return 0;
}
int uac_host_set_mic_volume(usb_dev usb_id, u16 vol)
{
    struct usb_host_device *host_dev = (struct usb_host_device *)host_id2device(usb_id);
    if (!host_dev) {
        return -1;
    }
    if (!(uac.mic_info && uac.mic_info->intr_num)) {
        return -1;
    }
    //vol的范围：0 ~ 100
    //设置音量，函数里面会根据uac耳机左右声道使能给每个声道发音量
    return uac_set_volume(host_dev, uac.mic_info->ctrl_intr_num, uac.mic_info->feature_id, vol_convert(vol));
}
u32 uac_host_read_mic_cbuf(u8 *buf, u32 len)
{
    if (uac.mic_info == NULL) {
        log_warn("func:uac_host_read_mic_cbuf, line:%d, uac.mic_info not init\n", __LINE__);
        return -1;
    }
    return cbuf_read(&uac.mic_cbuf, buf, len);
}
u32 uac_host_get_mic_cbuf_len()//获取mic_cbuf当前长度
{
    u32 cur_len = cbuf_get_data_size(&uac.mic_cbuf);
    return cur_len;
}
u32 uac_host_get_mic_cbuf_size() //获取mic_cbuf总长度
{
    return UAC_MIC_BUFFER_SIZE;
}
u32 uac_host_query_mic_info(u32 ch, u32 sample_freq, u32 bit_res) //查询mic是否支持该配置 0:支持, 1:不支持
{
    struct audio_streaming_config *as_cfg;
    for (u8 alt = 1; alt < UAC_MAX_CFG; alt++) {
        as_cfg = &uac.mic_info->as_cfg[alt];
        if (as_cfg->ch == ch && as_cfg->bit_res == bit_res) {
            for (u8 i = 0; i < 6; i++) {
                if (as_cfg->sample_freq[i] == sample_freq) {
                    return 0;
                } else {
                    continue;
                }
            }
        } else {
            continue;
        }
    }
    return 1;
}
u32 uac_host_set_mic_hanlder(void (*isr_hanlder)(void *priv), void *priv) //设置mic中断的回调函数
{
    if (uac.mic_info == NULL) {
        log_warn("func:uac_host_read_mic_cbuf, line:%d, uac.mic_info not init\n", __LINE__);
        return -1;
    }
    uac.mic_info->isr_hanlder = isr_hanlder;
    uac.mic_info->priv = priv;
    return 0;
}

static bool _usb_audio_match(const struct usb_device_descriptor *device_desc,
                             const struct usb_interface_descriptor *interface_desc,
                             const u8 *cfg_buf, u32 cfg_len)
{
    if (interface_desc->bInterfaceClass != USB_CLASS_AUDIO) {
        return false;
    }
    uac_cfg_begin = cfg_buf;
    uac_cfg_end = cfg_buf ? cfg_buf + cfg_len : NULL;
    return cfg_buf != NULL && cfg_len >= USB_DT_INTERFACE_SIZE;
}

USB_HOST_CLASS_REGISTER(_usb_audio_match, usb_audio_parser,
                        USB_CLASS_AUDIO, "audio%d");

#endif
