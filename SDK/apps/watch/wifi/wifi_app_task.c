#include "app_config.h"

#if TCFG_EXT_WIFI_ENABLE
#include "system/includes.h"
#include "device/device.h"
#include "wireless/wifi_dev.h"
#include "wireless/wifi_connect.h"
#include "wireless/wifi_def.h"
#include "lwip.h"
#include "lwip/sockets.h"
#include "os/os_compat.h"
#include "server/server_core.h"
#include "server/ctp_server.h"
#include "event.h"
#include "http/http_server.h"
#include "dev_desc.h"
#include "screen_mirror.h"
#include "wifi_adapter.h"
#include "wifi_p2p_config.h"
#include "net_ctp_api.h"
#if TCFG_AIC8800D40_ENABLE
#include "sdio_port.h"
#include "sdio_def.h"
#include "asm/psram_api.h"
#endif
#include "clock_manager/clock_manager.h"
#include "clock.h"

#define LOG_TAG             "[EXT_WIFI]"
#define LOG_ERROR_ENABLE
#define LOG_DEBUG_ENABLE
#define LOG_INFO_ENABLE
#define LOG_DUMP_ENABLE
#define LOG_CLI_ENABLE
#include "debug.h"

#define AP_SSID TCFG_EXT_WIFI_AP_SSID
#define AP_PWD  TCFG_EXT_WIFI_AP_PWD

#define STA_SSID TCFG_EXT_WIFI_STA_SSID
#define STA_PWD  TCFG_EXT_WIFI_STA_PWD

#define P2P_SSID TCFG_EXT_WIFI_P2P_SSID

#define WIFI_APP_TASK_NAME "ext_wifi_app_task"

/*
 *	若启用wifi模块，最好先将IOVDD档位设置为3.3V，强驱等级设置为level 2，CONFIG_OS_AFFINITY_ENABLE置0
 *
 * */

enum WIFI_APP_MSG_CODE {
    WIFI_MSG_TICK_1_SEC,
    WIFI_MSG_SMP_CFG_COMPLETED,
    WIFI_MSG_STA_SCAN_COMPLETED,
    WIFI_MSG_STA_NETWORK_STACK_DHCP_SUCC,
};

#define AP_TEST_MODE       0
#define STA_TEST_MODE      1
#define P2P_TEST_MODE 	   2

#if (TCFG_EXT_WIFI_MODE & BIT(AP_TEST_MODE))
#define EXT_WIFI_TEST_MODE 		AP_TEST_MODE
#elif (TCFG_EXT_WIFI_MODE & BIT(STA_TEST_MODE))
#define EXT_WIFI_TEST_MODE 		STA_TEST_MODE
#elif (TCFG_EXT_WIFI_MODE & BIT(P2P_TEST_MODE))
#define EXT_WIFI_TEST_MODE 		P2P_TEST_MODE
#else
#error "TCFG_EXT_WIFI_MODE error "
#endif

#define WIFI_APP_P2P_WPS_METHODS (BL616_P2P_CONFIG_DISPLAY|BL616_P2P_CONFIG_PUSHBUTTON)


static void *wifi_dev = NULL;
extern unsigned int time_lapse(unsigned int *handle, unsigned int time_out);
extern u32 ext_wifi_get_upload_rate(void);
extern u32 ext_wifi_get_download_rate(void);
extern int wifi_module_is_init(void);

/*
 * TODO: replace with the public header shipped with lib_blwifi.a once it is
 * available.  These prototypes are inferred from the call sites.
 */
extern int jieli_wifi_p2p_set_event_callback(bl616_p2p_event_cb_t cb,
        void *ctx);
extern int jieli_wifi_p2p_authorize_pbc(const unsigned char peer_addr[6]);
extern int jieli_wifi_p2p_configure_wps(unsigned short methods);

__attribute__((weak)) int wifi_p2p_pbc_confirm(
    const struct bl616_p2p_pbc_request *request)
{
    (void)request;
    return 1;
}


static void wifi_app_timer_func(void *p)
{
    os_taskq_post(WIFI_APP_TASK_NAME, 1, WIFI_MSG_TICK_1_SEC);
}

static int network_user_callback(void *network_ctx, enum WIFI_EVENT state, void *priv)
{
    struct cfg_info info = {0};

    switch (state) {

    case WIFI_EVENT_MODULE_INIT:
        log_info("ext_network_user_callback->WIFI_EVENT_MODULE_INIT");
#if 0
//#if !TCFG_AIC8800D40_ENABLE
//wifi module port seting
        info.port_status = 0;
        dev_ioctl(wifi_dev, DEV_SET_WIFI_POWER, (u32)&info);
        msleep(10);
        info.port_status = 1;
        dev_ioctl(wifi_dev, DEV_SET_WIFI_POWER, (u32)&info);

        info.port_status = 1;
        dev_ioctl(wifi_dev, DEV_SET_WIFI_CS, (u32)&info);

        info.port_status = 1;
        dev_ioctl(wifi_dev, DEV_SET_WIFI_WKUP, (u32)&info);

        msleep(100);

        info.mode = AP_MODE;
        info.ssid = AP_SSID;
        info.pwd  = AP_PWD;
        info.force_default_mode = 1;
        dev_ioctl(wifi_dev, DEV_SET_DEFAULT_MODE, (u32)&info);
#endif
        break;

    case WIFI_EVENT_MODULE_START:
        log_info("ext_network_user_callback->WIFI_EVENT_MODULE_START");
#if !TCFG_AIC8800D40_ENABLE && !TCFG_BL616CL_ENABLE
        info.mode = AP_MODE;
        info.ssid = AP_SSID;
        info.pwd  = AP_PWD;
        info.force_default_mode = 1;
        dev_ioctl(wifi_dev, DEV_SAVE_DEFAULT_MODE, (u32)&info);

        wpa_supplicant_set_connect_timeout(20);
#endif
        break;

    case WIFI_EVENT_MODULE_STOP:
        log_info("ext_network_user_callback->WIFI_EVENT_MODULE_STOP");
        break;

    case WIFI_EVENT_AP_START:
        log_info("ext_network_user_callback->WIFI_EVENT_AP_START");
        break;

    case WIFI_EVENT_AP_STOP:
        log_info("ext_network_user_callback->WIFI_EVENT_AP_STOP");
        break;

    case WIFI_EVENT_STA_START:
        log_info("ext_network_user_callback->WIFI_EVENT_STA_START");
        break;

    case WIFI_EVENT_MODULE_START_ERR:
        log_info("ext_network_user_callback->WIFI_EVENT_MODULE_START_ERR");
        break;

    case WIFI_EVENT_STA_STOP:
        log_info("ext_network_user_callback->WIFI_EVENT_STA_STOP");
        break;

    case WIFI_EVENT_STA_DISCONNECT:
        log_info("ext_network_user_callback->WIFI_STA_DISCONNECT");
        break;

    case WIFI_EVENT_STA_SCAN_COMPLETED:
        log_info("ext_network_user_callback->WIFI_STA_SCAN_COMPLETED");
        os_taskq_post(WIFI_APP_TASK_NAME, 1, WIFI_MSG_STA_SCAN_COMPLETED);
        break;

    case WIFI_EVENT_STA_CONNECT_SUCC:
        dev_ioctl(wifi_dev, DEV_GET_WIFI_CHANNEL, (u32)&info);
        log_info("ext_network_user_callback->WIFI_STA_CONNECT_SUCC,CH=%d", info.sta_channel);
        break;

    case WIFI_EVENT_MP_TEST_START:
        log_info("ext_network_user_callback->WIFI_EVENT_MP_TEST_START");
        break;

    case WIFI_EVENT_MP_TEST_STOP:
        log_info("ext_network_user_callback->WIFI_EVENT_MP_TEST_STOP");
        break;

    case WIFI_EVENT_STA_CONNECT_TIMEOUT_NOT_FOUND_SSID:
        log_info("ext_network_user_callback->WIFI_STA_CONNECT_TIMEOUT_NOT_FOUND_SSID");
        break;

    case WIFI_EVENT_STA_CONNECT_ASSOCIAT_TIMEOUT:
        log_info("ext_network_user_callback->WIFI_EVENT_STA_CONNECT_ASSOCIAT_TIMEOUT");
        break;

    case WIFI_EVENT_STA_NETWORK_STACK_DHCP_SUCC:
        log_info("ext_network_user_callback->WIFI_EVENT_STA_NETWPRK_STACK_DHCP_SUCC");
        os_taskq_post(WIFI_APP_TASK_NAME, 1, WIFI_MSG_STA_NETWORK_STACK_DHCP_SUCC);
        break;

    case WIFI_EVENT_STA_NETWORK_STACK_DHCP_TIMEOUT:
        log_info("ext_network_user_callback->WIFI_EVENT_STA_NETWPRK_STACK_DHCP_TIMEOUT");
        break;

    case WIFI_EVENT_P2P_START:
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_START");
        break;

    case WIFI_EVENT_P2P_STOP:
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_STOP");
        break;

    case WIFI_EVENT_P2P_GC_DISCONNECTED:
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_GC_DISCONNECTED");
#if TCFG_NET_SCR_ENABLE
        if (get_net_scr_status()) {
            int net_scr_stop(void);
            net_scr_stop();
        }
#endif
#if TCFG_AIC8800D40_ENABLE
        int wlan_enable_p2p(char fhost_vif_idx);
        wlan_enable_p2p(0);
#endif
        break;

    case WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_SUCC:
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_SUCC");
        break;

    case WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_TIMEOUT:
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_TIMEOUT");
        break;

    case WIFI_EVENT_SMP_CFG_TIMEOUT:
        log_info("ext_network_user_callback->WIFI_EVENT_SMP_CFG_TIMEOUT");
        break;

    case WIFI_EVENT_SMP_CFG_COMPLETED:
        log_info("ext_network_user_callback->WIFI_EVENT_SMP_CFG_COMPLETED");
        os_taskq_post(WIFI_APP_TASK_NAME, 1, WIFI_MSG_SMP_CFG_COMPLETED);
        break;

    case WIFI_EVENT_PM_SUSPEND:
        log_info("ext_network_user_callback->WIFI_EVENT_PM_SUSPEND");
        break;

    case WIFI_EVENT_PM_RESUME:
        log_info("ext_network_user_callback->WIFI_EVENT_PM_RESUME");
        break;


    case WIFI_EVENT_AP_ON_ASSOC:
        struct eth_addr *hwaddr = (struct eth_addr *)network_ctx;
        log_info("ext_network_user_callback->WIFI_EVENT_AP_ON_ASSOC hwaddr = %02x:%02x:%02x:%02x:%02x:%02x",
                 hwaddr->addr[0], hwaddr->addr[1], hwaddr->addr[2], hwaddr->addr[3], hwaddr->addr[4], hwaddr->addr[5]);
#if TCFG_LTE_PHY_ENABLE && IP_NAPT_EXT
        extern void check_dhcps_client_ipaddr(u8 * hwaddr);
        check_dhcps_client_ipaddr(hwaddr->addr);
#endif
        break;

    case WIFI_EVENT_AP_ON_DISCONNECTED:
        hwaddr = (struct eth_addr *)network_ctx;
        log_info("ext_network_user_callback->WIFI_EVENT_AP_ON_DISCONNECTED hwaddr = %02x:%02x:%02x:%02x:%02x:%02x",
                 hwaddr->addr[0], hwaddr->addr[1], hwaddr->addr[2], hwaddr->addr[3], hwaddr->addr[4], hwaddr->addr[5]);
        break;

#if !TCFG_AIC8800D40_ENABLE && !TCFG_BL616CL_ENABLE
    case WIFI_EVENT_P2P_WSC_OPERATION:
        PP2P_GO_STA_INFO sta_info = (PP2P_GO_STA_INFO)network_ctx;
        printf("WIFI_EVENT_P2P_WSC_OPERATION device name[%d] = %.*s, mac = %02x:%02x:%02x:%02x:%02x:%02x\n",
               sta_info->dev_name_len, sta_info->dev_name_len, sta_info->dev_name,
               sta_info->dev_addr[0], sta_info->dev_addr[1], sta_info->dev_addr[2], sta_info->dev_addr[3], sta_info->dev_addr[4], sta_info->dev_addr[5]);
        void ext_p2p_wsc_trigger(void);
        ext_p2p_wsc_trigger();
#endif
        break;

    case WIFI_EVENT_P2P_GO_STA_CONNECTED:
    case WIFI_EVENT_P2P_GO_STA_DISCONNECTED: {
        const char *peer_state = (state == WIFI_EVENT_P2P_GO_STA_CONNECTED) ?
                                 "connected" : "disconnected";
#if TCFG_AIC8800D40_ENABLE && !TCFG_BL616CL_ENABLE
        /* AIC passes a temporary peer MAC in priv, valid during this callback. */
        const struct eth_addr *peer_mac = (const struct eth_addr *)priv;

        if (peer_mac) {
            log_info("ext_network_user_callback->WIFI_EVENT_P2P_GO_STA %s, mac=%02x:%02x:%02x:%02x:%02x:%02x",
                     peer_state,
                     peer_mac->addr[0], peer_mac->addr[1], peer_mac->addr[2],
                     peer_mac->addr[3], peer_mac->addr[4], peer_mac->addr[5]);
        } else {
            log_info("ext_network_user_callback->WIFI_EVENT_P2P_GO_STA %s, mac=unavailable", peer_state);
        }
#else
        log_info("ext_network_user_callback->WIFI_EVENT_P2P_GO_STA %s", peer_state);
#endif
        break;
    }
    default:
        break;
    }

    return 0;
}

#if TCFG_NETWORK_ENABLE
int ctp_cmd_analysis(const char *topic, char *content, void *priv);
int net_event_handler(void *e)
{
    struct net_event *event = (struct net_event *)e;
    struct ctp_arg *event_arg = (struct ctp_arg *)event->arg;
    /* struct net_event *net = &event->u.net; */

    switch (event->event) {
    case NET_EVENT_CMD:
        log_info("IN NET_EVENT_CMD\n");
        ctp_cmd_analysis(event_arg->topic, event_arg->content, event_arg->cli);

        if (event_arg->content) {
            free(event_arg->content);
        }
        event_arg->content = NULL;
        if (event_arg) {
            free(event_arg);
        }
        event_arg = NULL;
        return true;
        break;
    case NET_EVENT_DATA:
        break;
    }
    return false;
}
#endif

void wifi_app_event_handler(struct sys_event *event)
{

    int type = event->type;
    switch (type) {
    case SYS_NET_EVENT:
#if TCFG_NETWORK_ENABLE
        net_event_handler((void *)event->payload);
#endif
        break;
    default:
        ASSERT(0, "unknow event type: %s\n", __func__);
        break;
    }
}

// 启动测试
int wifi_test(void)
{
    struct cfg_info info = {0};
    int ret;

    wifi_dev = wifi_adapter_open();
    if (wifi_dev == NULL) {
        log_error("wifi dev open failed");
        return -1;
    }

    ret = wifi_adapter_set_event_callback(network_user_callback);
    if (ret < 0) {
        log_error("wifi set event callback failed: %d", ret);
        return -1;
    }

    info.port_status = PORT_OUTPUT_LOW;
    ret = dev_ioctl(wifi_dev, DEV_SET_WIFI_POWER, (u32)&info);
    if (ret < 0) {
        log_error("wifi power on failed: %d", ret);
        return ret;
    }

    /* 等待模组上电启动完成, 否则断电后重新上电时 SDIO 枚举会失败 */
    os_time_dly(200);

    ext_wifi_on();

    ret = wifi_adapter_start_p2p(NULL);   /* NULL: 使用配置的默认 P2P 设备名 */
    if (ret < 0) {
        log_error("wifi p2p start failed: %d", ret);
        wifi_adapter_module_power_off();
        return ret;
    }
    return 0;
}

/* Example P2P event callbacks, invoked from the wifi adapter event path. */
#if TCFG_AIC8800D40_ENABLE
static void wifi_p2p_example_print_peer(const char *tag,
                                        const wifi_peer_info_t *peer)
{
    printf("[p2p-example] %s %02x:%02x:%02x:%02x:%02x:%02x\n", tag,
           peer->mac[0], peer->mac[1], peer->mac[2],
           peer->mac[3], peer->mac[4], peer->mac[5]);
}

static void wifi_p2p_example_go_started(void)
{
    printf("[p2p-example] GO started\n");
}

static void wifi_p2p_example_client_connected(const wifi_peer_info_t *peer)
{
    wifi_p2p_example_print_peer("client connected", peer);
}

static void wifi_p2p_example_client_disconnected(const wifi_peer_info_t *peer)
{
    wifi_p2p_example_print_peer("client disconnected", peer);
}

/* Called while GO is running. Setters only update the pending configuration. */
static int wifi_p2p_example_stage_config(void)
{
    wifi_p2p_config_t cfg;
    int ret;

    ret = wifi_p2p_get_config(&cfg);
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    cfg.on_go_started = wifi_p2p_example_go_started;
    cfg.on_client_connected = wifi_p2p_example_client_connected;
    cfg.on_client_disconnected = wifi_p2p_example_client_disconnected;
    cfg.on_client_got_ip = NULL; /* No corresponding driver event. */

    ret = wifi_p2p_validate_config(&cfg);
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_apply_config(&cfg); /* Save callbacks, no restart. */
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_set_identity("DIRECT-JL380N-TEST",
                                    "JL380N-P2P-TEST", "12345678");
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_set_radio(1, 153, 1, 0, 0); /* 5 GHz, 153, 40 MHz. */
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_set_ipv4("192.168.7.1", "255.255.255.0",
                                "192.168.7.1", 1,
                                "192.168.7.2", "192.168.7.20");
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_get_config(&cfg);
    }
    if (ret == WIFI_P2P_OK) {
        printf("[p2p-example] pending ssid=%s band=%u channel=%u HE=%u ip=%s\n",
               cfg.ssid, cfg.band, cfg.channel, cfg.enable_he, cfg.ip);
    } else {
        printf("[p2p-example] stage failed ret=%d\n", ret);
    }
    return ret;
}
#endif /* TCFG_AIC8800D40_ENABLE */


static void wifi_p2p_event_handler(void *ctx, enum bl616_p2p_event event,
                                   const void *data)
{
    (void)ctx;

    switch (event) {
    case BL616_P2P_EVENT_GROUP_STARTED: {
        const struct bl616_p2p_group *group = data;

        if (group != NULL) {
            printf("P2P group started role=%u ssid=%.*s, pwd=%s\n",
                   (unsigned int)group->role,
                   (int)group->ssid_len,
                   (const char *)group->ssid,
                   group->passphrase);
        }

        break;
    }

    case BL616_P2P_EVENT_PIN_READY: {
        const struct bl616_p2p_pin *pin = data;

        if (pin != NULL) {
            printf("P2P PIN for %02x:%02x:%02x:%02x:%02x:%02x: %s\n",
                   pin->peer_addr[0], pin->peer_addr[1],
                   pin->peer_addr[2], pin->peer_addr[3],
                   pin->peer_addr[4], pin->peer_addr[5], pin->pin);
        }
        break;
    }
    case BL616_P2P_EVENT_PIN_INPUT_REQUEST: {
        const struct bl616_p2p_pin_request *request = data;

        if (request != NULL) {
            printf("P2P PIN input required for %02x:%02x:%02x:%02x:%02x:%02x;\n",
                   request->peer_addr[0], request->peer_addr[1],
                   request->peer_addr[2], request->peer_addr[3],
                   request->peer_addr[4], request->peer_addr[5]);

            //用户异步输入pin，不得阻塞当前上下文。输入pin后，call jieli_wifi_p2p_provide_pin()
            //未测试，未支持，没keypad
        }
        break;
    }
    case BL616_P2P_EVENT_PBC_REQUEST: {
        const struct bl616_p2p_pbc_request *request = data;

        if (request != NULL) {
            /*
            需要异步进行，让用户确认，不得阻塞当前上下文。当前模拟直接confirm，无需用户确认。
            逐 GC 确认，建议维护按 P2P Device 地址索引、带超时的请求状态。首次请求通知应用一次；
            同一 GC 的重发合并，不重复弹窗；同时来的其他 GC拒绝，各GC串行。
             */
            if (wifi_p2p_pbc_confirm(request)) {
                int ret = jieli_wifi_p2p_authorize_pbc(request->peer_addr);

                printf("P2P PBC request from %02x:%02x:%02x:%02x:%02x:%02x authorized ret=%d\n",
                       request->peer_addr[0], request->peer_addr[1],
                       request->peer_addr[2], request->peer_addr[3],
                       request->peer_addr[4], request->peer_addr[5], ret);
            } else {
                printf("P2P PBC request denied by application\n");
            }
        }
        break;
    }
    default:
        printf("default to handle event:%d\n", event);
        break;
    }
}

static void ext_wifi_app_task(void *priv)
{
    int msg[32];
    int res;
    unsigned int timehdl = 0;
    struct cfg_info info = {0};

    os_time_dly(100);

#if !TCFG_DASHBOARD_HARDWARE_TEST_ENABLE
    wifi_dev = wifi_adapter_open();

    info.cb = network_user_callback;
    info.net_priv = NULL;
    wifi_adapter_set_event_callback(info.cb);

#if TCFG_AIC8800D40_ENABLE && WIFI_ADAPTER_ROLE_CYCLE_TEST && \
    !WIFI_APP_SDIO_PSRAM_DMA_TEST
    wifi_adapter_run_cycle_test();
    return;
#endif

#if defined(TCFG_EXT_WIFI_RST_PIN)&&(TCFG_EXT_WIFI_RST_PIN != NO_CONFIG_PORT)
    gpio_set_mode(IO_PORT_SPILT(TCFG_EXT_WIFI_RST_PIN), PORT_OUTPUT_LOW);
    os_time_dly(5);
    gpio_hw_set_spl(IO_PORT_SPILT(TCFG_EXT_WIFI_RST_PIN), 1);//根据模组规格书配复位时序
    gpio_set_mode(IO_PORT_SPILT(TCFG_EXT_WIFI_RST_PIN), PORT_OUTPUT_HIGH);
    os_time_dly(100);
    wifi_adapter_module_power_on();
#else

    wifi_adapter_module_power_on();

#endif

#if (EXT_WIFI_TEST_MODE == AP_TEST_MODE)
#if TCFG_AIC8800D40_ENABLE
    wifi_adapter_start_ap(info.ssid, info.pwd);
#else
    info.mode = AP_MODE;
    info.ssid = AP_SSID;
    info.pwd  = AP_PWD;
    info.force_default_mode = 0;
    dev_ioctl(wifi_dev, DEV_AP_MODE, (u32)&info);
#endif
#elif (EXT_WIFI_TEST_MODE == STA_TEST_MODE)
#if TCFG_AIC8800D40_ENABLE
    wifi_adapter_start_sta(info.ssid, info.pwd);
#else
    info.mode = STA_MODE;
    info.ssid = STA_SSID;
    info.pwd  = STA_PWD;
    info.force_default_mode = 1;
    dev_ioctl(wifi_dev, DEV_STA_MODE, (u32)&info);
#endif
#elif (EXT_WIFI_TEST_MODE == P2P_TEST_MODE)
#if TCFG_AIC8800D40_ENABLE
    wifi_adapter_start_p2p(P2P_SSID);
#elif TCFG_BL616CL_ENABLE
    info.mode = P2P_MODE;
    /*
    GC, 0,  //NOT SUPPORT ON THIS SDK YET
    PERSISTENT_GO, 1,  //TESTED
    */
    info.p2p_role = 1;
    //不是真实SSID，只是手机搜索显示的设备名
    info.ssid = P2P_SSID;
    info.pwd  = STA_PWD;
    info.sta_channel = 13;
    if (jieli_wifi_p2p_set_event_callback(wifi_p2p_event_handler, NULL) != 0) {
        printf("register P2P event callback failed\n");
    }

    /* 默认就是 PIN display | PBC；此调用可省略。
    * 若选择 PBC，必须在 dev_ioctl(DEV_P2P_MODE) 前设置。
    */
    if (jieli_wifi_p2p_configure_wps(WIFI_APP_P2P_WPS_METHODS) == 0) {
        dev_ioctl(wifi_dev, DEV_P2P_MODE, (u32)&info);
    } else {
        printf("configure P2P WPS PBC failed\n");
    }
#else
    info.p2p_role = 1;
    info.ssid = P2P_SSID;
    info.force_default_mode = 1;
    dev_ioctl(wifi_dev, DEV_P2P_MODE, (u32)&info);
#endif
#endif

#if TCFG_BL616CL_ENABLE
    lwip_set_default_netif(EXT_WIFI_NETIF);
#endif
    void iperf_test(void);
    iperf_test();


    int ctp_init(u8 use_alive);
    ctp_init(1);

    extern int http_virfile_reg(const char *path, const char *contents, unsigned long len);
    http_virfile_reg(DEV_DESC_PATH, DEV_DESC_CONTENT, strlen(DEV_DESC_CONTENT)); //注册虚拟文件描述文档,可在dev_desc.h修改
    http_get_server_init(8080); //8080

#if defined(TCFG_NET_CAMERA_REC_ENABLE) && TCFG_NET_CAMERA_REC_ENABLE
    net_ctp_init();
#endif
#endif /* !TCFG_DASHBOARD_HARDWARE_TEST_ENABLE */

    /* 硬件测试工程不使用 preview/playback，且此时 lwIP 可能还没初始化，
     * preview_init 里的 sock_reg 会失败并留下未初始化的 preview_info */
#if !TCFG_DASHBOARD_HARDWARE_TEST_ENABLE
#ifdef CONFIG_ENABLE_VLIST
    int preview_init(u16 port, int callback(void *priv, u8 * data, size_t len));
    int playback_init(u16 port, int callback(void *priv, u8 * data, size_t len));
    preview_init(VIDEO_PREVIEW_PORT, NULL); //2226
    playback_init(VIDEO_PLAYBACK_PORT, NULL);
#endif
#endif


    while (1) {
        //printf("==check sys alive==\n");
        // 添加消息队列接收
        res = os_taskq_pend(NULL, msg, ARRAY_SIZE(msg));
        if (res != OS_TASKQ) {
            continue;
        }
    }
}

static int ext_wireless_net_init(void)//主要是create wifi 线程的
{
    log_info("wifi early init");

#if TCFG_BL616CL_ENABLE
    clock_force_lock("wifi_fix_clk", 240 * 1000000UL);
#endif

    return os_task_create(ext_wifi_app_task, NULL, 10, 1024, 64, WIFI_APP_TASK_NAME);
    //return os_task_create(WIFI_APP_TASK_NAME, 10, 0x1000, 64, 0, ext_wifi_app_task, NULL);
    //return thread_fork(WIFI_APP_TASK_NAME, 10, 0x1000, 64, 0, ext_wifi_app_task, NULL);
}
late_initcall(ext_wireless_net_init);

#endif

