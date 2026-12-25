#include "app_config.h"

#if TCFG_EXT_WIFI_ENABLE
#include "system/includes.h"
#include "os/os_compat.h"
#include "device/device.h"
#include "wireless/wifi_dev.h"
#include "wireless/wifi_connect.h"
#include "wireless/wifi_def.h"
#include "lwip.h"
#include "lwip/netif.h"
#include "wifi_adapter.h"
#include "wifi_p2p_config.h"
#include <string.h>

#if TCFG_AIC8800D40_ENABLE
#include "wifi_api.h"
#include "wifi_port.h"
#include "netif_port.h"
#endif

#define LOG_TAG             "[WIFI_ADAPTER]"
#define LOG_ERROR_ENABLE
#define LOG_INFO_ENABLE
#include "debug.h"

#define AP_SSID             TCFG_EXT_WIFI_AP_SSID
#define AP_PWD              TCFG_EXT_WIFI_AP_PWD
#define STA_SSID            TCFG_EXT_WIFI_STA_SSID
#define STA_PWD             TCFG_EXT_WIFI_STA_PWD
#define P2P_SSID            TCFG_EXT_WIFI_P2P_SSID

#define WIFI_APP_ROLE_CYCLE_TEST       WIFI_ADAPTER_ROLE_CYCLE_TEST
#define WIFI_APP_ROLE_INTERVAL_MS      15000
#define WIFI_APP_STA_DHCP_TIMEOUT_MS   15000
#define WIFI_APP_SCAN_TEST_COUNT       3
#define WIFI_APP_MODULE_TIMEOUT_MS     15000
#define WIFI_APP_POWER_SETTLE_MS       2000
#define WIFI_APP_POWER_RETRY_MS        3000

static void *wifi_dev;
int wifi_work_flag;

extern int wifi_module_is_init(void);
extern const struct wifi_platform_data *get_wifi_platform_data(void);
#if TCFG_AIC8800D40_ENABLE
extern int ext_wifi_module_enter_ap_mode(char *ssid, char *pwd);
extern int ext_wifi_module_exit_ap_mode(void);
extern int ext_wifi_module_enter_p2p_mode(char role, const char *device_name);
extern int ext_wifi_module_exit_p2p_mode(void);
extern int ext_wifi_module_configure_p2p(const wifi_p2p_config_t *cfg);
extern int ext_wifi_module_get_p2p_runtime(uint8_t *band, uint8_t *channel,
        uint8_t ip[4]);
extern void wifi_module_set_user_cb(
    int (*cb)(void *, enum WIFI_EVENT, void *), void *priv);
extern int wifi_module_user_cb(void *priv, enum WIFI_EVENT event, void *arg);
extern int wlan_ap_is_running(void);
#endif

static OS_MUTEX wifi_adapter_role_mutex;
static u8 wifi_adapter_role_mutex_ready;
static volatile u8 wifi_adapter_sta_connected;
static u8 wifi_adapter_sta_active;
static u8 wifi_adapter_ap_running;
static u8 wifi_adapter_p2p_running;
static wifi_adapter_event_cb_t wifi_adapter_user_event_cb;
static wifi_p2p_config_t wifi_adapter_p2p_cfg;
static wifi_p2p_config_t wifi_adapter_p2p_active_cfg;
static u8 wifi_adapter_p2p_cfg_ready;
static u8 wifi_adapter_p2p_cfg_custom;

static int wifi_adapter_event_proxy(void *network_ctx,
                                    enum WIFI_EVENT event, void *priv)
{
    wifi_peer_info_t peer = {0};
    wifi_p2p_client_connected_cb connected_cb = NULL;
    wifi_p2p_client_disconnected_cb disconnected_cb = NULL;
    int ret = 0;

    /*
     * The generic Wi-Fi callback passes an AP peer address in network_ctx,
     * while the AIC event bridge passes it in priv.  Keep the application
     * callback ABI unchanged and normalize the AIC arguments here.
     */
    if (event == WIFI_EVENT_AP_ON_ASSOC ||
        event == WIFI_EVENT_AP_ON_DISCONNECTED ||
        event == WIFI_EVENT_P2P_GO_STA_CONNECTED ||
        event == WIFI_EVENT_P2P_GO_STA_DISCONNECTED) {
        if (!network_ctx) {
            network_ctx = priv;
        }
        if (!network_ctx) {
            log_error("AP peer event %d has no MAC address", event);
            return -1;
        }
    }

    if (event == WIFI_EVENT_P2P_GO_STA_CONNECTED && network_ctx) {
        memcpy(peer.mac, network_ctx, WIFI_MAC_LEN);
        connected_cb = wifi_adapter_p2p_active_cfg.on_client_connected;
    } else if (event == WIFI_EVENT_P2P_GO_STA_DISCONNECTED && network_ctx) {
        memcpy(peer.mac, network_ctx, WIFI_MAC_LEN);
        disconnected_cb = wifi_adapter_p2p_active_cfg.on_client_disconnected;
    }
    if (wifi_adapter_user_event_cb) {
        ret = wifi_adapter_user_event_cb(network_ctx, event, priv);
    }
    if (connected_cb) {
        connected_cb(&peer);
    }
    if (disconnected_cb) {
        disconnected_cb(&peer);
    }
    return ret;
}

/* Backend capability hooks used by the common role state machine. */
static int wifi_adapter_module_ready(void)
{
#if TCFG_AIC8800D40_ENABLE
    return wifi_module_is_init();
#else
    return wifi_work_flag;
#endif
}

static int wifi_adapter_ap_is_running(void)
{
#if TCFG_AIC8800D40_ENABLE
    return wlan_ap_is_running();
#else
    return wifi_adapter_ap_running;
#endif
}

static void wifi_adapter_msleep(unsigned int ms)
{
#if TCFG_AIC8800D40_ENABLE
    /* AIC wrapper feeds the watchdog across long waits. */
    aicwf_rtos_msleep(ms);
#else
    msleep(ms);
#endif
}

static int wifi_adapter_role_lock(void)
{
    if (!wifi_adapter_role_mutex_ready || !wifi_adapter_module_ready()) {
        log_error("wifi role request rejected: module/mutex not ready");
        return -1;
    }
    return os_mutex_pend(&wifi_adapter_role_mutex, 0);
}

static int wifi_p2p_config_lock(void)
{
    if (!wifi_adapter_role_mutex_ready || !wifi_adapter_p2p_cfg_ready) {
        return WIFI_P2P_ERR_NOT_READY;
    }
    return os_mutex_pend(&wifi_adapter_role_mutex, 0) == 0 ?
           WIFI_P2P_OK : WIFI_P2P_ERR_BUSY;
}

static void wifi_adapter_role_unlock(void)
{
    os_mutex_post(&wifi_adapter_role_mutex);
}

#if TCFG_AIC8800D40_ENABLE
static void wifi_adapter_sta_status_cb(aic_wifi_mac_status_e status)
{
    u8 was_connected = wifi_adapter_sta_connected;

    wifi_adapter_sta_connected = (status == WIFI_STA_STATUS_CONNECTED) ? 1 : 0;
    printf("[wifi-adapter][sta] link %s\n",
           wifi_adapter_sta_connected ? "connected" : "disconnected");

    if (wifi_adapter_sta_connected && !was_connected) {
        wifi_module_user_cb(NULL, WIFI_EVENT_STA_CONNECT_SUCC, NULL);
    } else if (!wifi_adapter_sta_connected && was_connected) {
        wifi_module_user_cb(NULL, WIFI_EVENT_STA_DISCONNECT, NULL);
    }
}

static int wifi_adapter_stop_sta_locked(void);

static int wifi_adapter_start_sta_locked(const char *ssid, const char *password)
{
    const char *sta_ssid = (ssid && ssid[0]) ? ssid : STA_SSID;
    const char *sta_password = password ? password : STA_PWD;
    net_if_t sta_netif;
    uint32_t ip = 0;
    int waited_ms;
    int ret;

    if (wifi_adapter_sta_active) {
        return 0;
    }
    if (wifi_adapter_ap_running || wifi_adapter_ap_is_running() || wifi_adapter_p2p_running) {
        log_error("stop AP/P2P before entering STA mode");
        return -1;
    }

    wifi_adapter_sta_connected = 0;
    aic_wifi_sta_status_cb_set(wifi_adapter_sta_status_cb);
    aic_wifi_mode_set(WIFI_MODE_STA);
    aicwf_wifi_dev.wifi_mode = WIFI_MODE_STA;

    printf("[wifi-adapter][sta] start ssid=%s\n", sta_ssid);
    ret = aic_wifi_start_sta((u8 *)sta_ssid, (u8 *)sta_password, 30000);
    if (ret != 0) {
        printf("[wifi-adapter][sta] association failed ret=%d\n", ret);
        wifi_module_user_cb(NULL, WIFI_EVENT_STA_CONNECT_ASSOCIAT_TIMEOUT,
                            NULL);
        aic_wifi_sta_status_cb_set(NULL);
        aic_wifi_mode_set(WIFI_MODE_UNKNOWN);
        aicwf_wifi_dev.wifi_mode = WIFI_MODE_UNKNOWN;
        return ret;
    }

    wifi_adapter_sta_active = 1;
    wifi_module_user_cb(NULL, WIFI_EVENT_STA_START, NULL);

    /* Full driver reinit reuses this lwIP netif after leaving its link down. */
    sta_netif = aicwf_net_if_get(0);
    if (sta_netif) {
        aicwf_net_if_down(sta_netif);
        aicwf_net_if_set_ip(sta_netif, 0, 0, 0);
        extern void aicwf_jieli_register_netif(struct netif * netif);
        lwip_register_ext_wireless_netif((struct netif *)sta_netif);
        aicwf_jieli_register_netif((struct netif *)sta_netif);
        aicwf_net_if_set_default(sta_netif);
        aicwf_net_if_up(sta_netif);
        netif_set_link_up((struct netif *)sta_netif);
    }
    aicwf_netif_mode_switch(1);

    for (waited_ms = 0; waited_ms < WIFI_APP_STA_DHCP_TIMEOUT_MS;
         waited_ms += 100) {
        if ((waited_ms % 1000) == 0) {
            extern int aic_jieli_p2p_dhcp_is_active(void);
            uint32_t dbg_ip, dbg_mask, dbg_gw;
            net_if_t dbg_nif = aicwf_net_if_get(0);
            if (dbg_nif) {
                (void)aicwf_net_if_get_ip(dbg_nif, &dbg_ip, &dbg_mask, &dbg_gw);
                printf("[wifi-adapter][sta][dhcp] t=%d p2p_active=%d ip=%u.%u.%u.%u\n",
                       waited_ms, aic_jieli_p2p_dhcp_is_active(),
                       ((u8 *)&dbg_ip)[0], ((u8 *)&dbg_ip)[1],
                       ((u8 *)&dbg_ip)[2], ((u8 *)&dbg_ip)[3]);
            } else {
                printf("[wifi-adapter][sta][dhcp] t=%d p2p_active=%d netif=NULL\n",
                       waited_ms, aic_jieli_p2p_dhcp_is_active());
            }
        }
        if (aicwf_net_if_dhcp_done(0)) {
            break;
        }
        aicwf_rtos_msleep(100);
    }

    if (waited_ms >= WIFI_APP_STA_DHCP_TIMEOUT_MS) {
        printf("[wifi-adapter][sta] DHCP timeout, link=%u\n",
               wifi_adapter_sta_connected);
        wifi_module_user_cb(NULL, WIFI_EVENT_STA_NETWORK_STACK_DHCP_TIMEOUT,
                            NULL);
        (void)wifi_adapter_stop_sta_locked();
        return -1;
    }

    sta_netif = aicwf_net_if_get(0);
    if (sta_netif) {
        (void)aicwf_net_if_get_ip(sta_netif, &ip, NULL, NULL);
    }
    printf("[wifi-adapter][sta] ready ip=%u.%u.%u.%u waited=%dms link=%u\n",
           ((u8 *)&ip)[0], ((u8 *)&ip)[1],
           ((u8 *)&ip)[2], ((u8 *)&ip)[3],
           waited_ms, wifi_adapter_sta_connected);
    wifi_module_user_cb(NULL, WIFI_EVENT_STA_NETWORK_STACK_DHCP_SUCC, NULL);
    return 0;
}

static int wifi_adapter_stop_sta_locked(void)
{
    int ret;

    if (!wifi_adapter_sta_active) {
        return 0;
    }

    aicwf_netif_mode_switch(0);
    ret = aic_wifi_stop_sta();
    if (wifi_adapter_sta_connected) {
        /* Some driver revisions omit the final status callback on stop. */
        wifi_adapter_sta_connected = 0;
        wifi_module_user_cb(NULL, WIFI_EVENT_STA_DISCONNECT, NULL);
    }
    aic_wifi_sta_status_cb_set(NULL);
    wifi_adapter_sta_active = 0;
    wifi_adapter_sta_connected = 0;
    aic_wifi_mode_set(WIFI_MODE_UNKNOWN);
    aicwf_wifi_dev.wifi_mode = WIFI_MODE_UNKNOWN;
    printf("[wifi-adapter][sta] stop ret=%d\n", ret);
    wifi_module_user_cb(NULL, WIFI_EVENT_STA_STOP, NULL);
    return ret;
}

static int wifi_adapter_start_ap_locked(const char *ssid, const char *password)
{
    int ret;

    if (wifi_adapter_sta_active) {
        log_error("stop STA before entering AP mode");
        return -1;
    }
    if (wifi_adapter_ap_running || wifi_adapter_ap_is_running()) {
        wifi_adapter_ap_running = 1;
        return 0;
    }

    ret = ext_wifi_module_enter_ap_mode((char *)(ssid ? ssid : AP_SSID),
                                        (char *)(password ? password : AP_PWD));
    if (ret >= 0) {
        wifi_adapter_ap_running = 1;
        wifi_module_user_cb(NULL, WIFI_EVENT_AP_START, NULL);
    }
    printf("[wifi-adapter][role] AP start ret=%d running=%u\n",
           ret, wifi_adapter_ap_running);
    return ret;
}

static int wifi_adapter_stop_ap_locked(void)
{
    int ret;

    if (!wifi_adapter_ap_running && !wifi_adapter_ap_is_running()) {
        return 0;
    }

    ret = ext_wifi_module_exit_ap_mode();
    if (ret >= 0) {
        wifi_adapter_ap_running = 0;
        wifi_module_user_cb(NULL, WIFI_EVENT_AP_STOP, NULL);
    }
    printf("[wifi-adapter][role] AP stop ret=%d running=%u\n",
           ret, wifi_adapter_ap_running);
    return ret;
}

static int wifi_adapter_start_p2p_locked(const char *device_name)
{
    int ret;
    wifi_p2p_config_t cfg;

    if (wifi_adapter_sta_active) {
        log_error("stop STA before entering P2P mode");
        return -1;
    }
    if (wifi_adapter_p2p_running) {
        return 0;
    }

    cfg = wifi_adapter_p2p_cfg;
    if (!wifi_adapter_p2p_cfg_custom && device_name && device_name[0]) {
        if (strlen(device_name) >= sizeof(cfg.device_name)) {
            return WIFI_P2P_ERR_PARAM;
        }
        strcpy(cfg.device_name, device_name);
    }
    ret = ext_wifi_module_configure_p2p(&cfg);
    if (ret < 0) {
        return ret;
    }
    ret = ext_wifi_module_enter_p2p_mode(
              1, cfg.device_name);
    if (ret >= 0) {
        wifi_adapter_p2p_active_cfg = cfg;
        wifi_adapter_p2p_running = 1;
        wifi_module_user_cb(NULL, WIFI_EVENT_P2P_START, NULL);
    }
    printf("[wifi-adapter][role] P2P start ret=%d running=%u\n",
           ret, wifi_adapter_p2p_running);
    return ret;
}

static int wifi_adapter_stop_p2p_locked(void)
{
    int ret;

    if (!wifi_adapter_p2p_running) {
        return 0;
    }

    ret = ext_wifi_module_exit_p2p_mode();
    if (ret >= 0) {
        wifi_adapter_p2p_running = 0;
        wifi_module_user_cb(NULL, WIFI_EVENT_P2P_STOP, NULL);
    }
    printf("[wifi-adapter][role] P2P stop ret=%d running=%u\n",
           ret, wifi_adapter_p2p_running);
    return ret;
}

#else
/* Legacy wifi_dev backend: one active role, no per-role stop.  Starting a
 * role replaces the previous one, matching the pre-refactor behaviour. */
static int wifi_adapter_start_sta_locked(const char *ssid, const char *password)
{
    struct cfg_info info = {0};
    int ret;

    info.mode = STA_MODE;
    info.ssid = (char *)((ssid && ssid[0]) ? ssid : STA_SSID);
    info.pwd = (char *)(password ? password : STA_PWD);
    info.force_default_mode = 1;
    ret = dev_ioctl(wifi_dev, DEV_STA_MODE, (u32)&info);
    if (ret >= 0) {
        wifi_adapter_ap_running = 0;
        wifi_adapter_p2p_running = 0;
        wifi_adapter_sta_active = 1;
    }
    printf("[wifi-adapter][sta] start ret=%d active=%u\n", ret,
           wifi_adapter_sta_active);
    return ret;
}

static int wifi_adapter_start_ap_locked(const char *ssid, const char *password)
{
    struct cfg_info info = {0};
    int ret;

    info.mode = AP_MODE;
    info.ssid = (char *)((ssid && ssid[0]) ? ssid : AP_SSID);
    info.pwd = (char *)(password ? password : AP_PWD);
    info.force_default_mode = 0;
    ret = dev_ioctl(wifi_dev, DEV_AP_MODE, (u32)&info);
    if (ret >= 0) {
        wifi_adapter_sta_active = 0;
        wifi_adapter_p2p_running = 0;
        wifi_adapter_ap_running = 1;
    }
    printf("[wifi-adapter][role] AP start ret=%d running=%u\n",
           ret, wifi_adapter_ap_running);
    return ret;
}

static int wifi_adapter_start_p2p_locked(const char *device_name)
{
    struct cfg_info info = {0};
    int ret;

    info.p2p_role = 1;
    info.ssid = (char *)((device_name && device_name[0]) ? device_name : P2P_SSID);
    info.force_default_mode = 1;
    ret = dev_ioctl(wifi_dev, DEV_P2P_MODE, (u32)&info);
    if (ret >= 0) {
        wifi_adapter_sta_active = 0;
        wifi_adapter_ap_running = 0;
        wifi_adapter_p2p_running = 1;
    }
    printf("[wifi-adapter][role] P2P start ret=%d running=%u\n",
           ret, wifi_adapter_p2p_running);
    return ret;
}
#endif

static int wifi_backend_p2p_runtime(uint8_t *band, uint8_t *channel,
                                    uint8_t ip[4])
{
#if TCFG_AIC8800D40_ENABLE
    return ext_wifi_module_get_p2p_runtime(band, channel, ip);
#else
    (void)band;
    (void)channel;
    (void)ip;
    return -1;
#endif
}

int wifi_adapter_start_sta(const char *ssid, const char *password)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    ret = wifi_adapter_start_sta_locked(ssid, password);
    wifi_adapter_role_unlock();
    return ret;
}

#if TCFG_AIC8800D40_ENABLE
int wifi_adapter_stop_sta(void)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    ret = wifi_adapter_stop_sta_locked();
    wifi_adapter_role_unlock();
    return ret;
}
#endif

int wifi_adapter_start_ap(const char *ssid, const char *password)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    ret = wifi_adapter_start_ap_locked(ssid, password);
    wifi_adapter_role_unlock();
    return ret;
}

#if TCFG_AIC8800D40_ENABLE
int wifi_adapter_stop_ap(void)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    ret = wifi_adapter_stop_ap_locked();
    wifi_adapter_role_unlock();
    return ret;
}
#endif

int wifi_adapter_start_p2p(const char *device_name)
{
    wifi_p2p_go_started_cb started_cb = NULL;
    int was_running;
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    was_running = wifi_adapter_p2p_running;
    ret = wifi_adapter_start_p2p_locked(device_name);
    if (ret >= 0 && !was_running) {
        started_cb = wifi_adapter_p2p_active_cfg.on_go_started;
    }
    wifi_adapter_role_unlock();
    if (started_cb) {
        started_cb();
    }
    return ret;
}

#if TCFG_AIC8800D40_ENABLE
int wifi_adapter_stop_p2p(void)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }
    ret = wifi_adapter_stop_p2p_locked();
    wifi_adapter_role_unlock();
    return ret;
}

int wifi_adapter_start_ap_p2p(const char *ap_ssid, const char *ap_password,
                              const char *p2p_device_name)
{
    wifi_p2p_go_started_cb started_cb = NULL;
    int ap_started_here;
    int p2p_was_running;
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }

    ap_started_here = !wifi_adapter_ap_running && !wifi_adapter_ap_is_running();
    p2p_was_running = wifi_adapter_p2p_running;
    ret = wifi_adapter_start_ap_locked(ap_ssid, ap_password);
    if (ret >= 0) {
        ret = wifi_adapter_start_p2p_locked(p2p_device_name);
        if (ret >= 0 && !p2p_was_running) {
            started_cb = wifi_adapter_p2p_active_cfg.on_go_started;
        }
        if (ret < 0 && ap_started_here) {
            (void)wifi_adapter_stop_ap_locked();
        }
    }

    printf("[wifi-adapter][role] AP+P2P start ret=%d ap=%u p2p=%u\n",
           ret, wifi_adapter_ap_running, wifi_adapter_p2p_running);
    wifi_adapter_role_unlock();
    if (started_cb) {
        started_cb();
    }
    return ret;
}

int wifi_adapter_stop_ap_p2p(void)
{
    int p2p_ret;
    int ap_ret;

    if (wifi_adapter_role_lock() != 0) {
        return -1;
    }

    p2p_ret = wifi_adapter_stop_p2p_locked();
    ap_ret = wifi_adapter_stop_ap_locked();
    wifi_adapter_role_unlock();

    if (p2p_ret < 0) {
        return p2p_ret;
    }
    return ap_ret;
}
#endif

static int wifi_p2p_text_len(const char *value, size_t capacity)
{
    const char *end;

    if (!value) {
        return -1;
    }
    end = memchr(value, '\0', capacity);
    return end ? (int)(end - value) : -1;
}

static int wifi_p2p_parse_ipv4(const char *value, uint8_t out[4])
{
    unsigned int part = 0;
    unsigned int number = 0;
    unsigned int digits = 0;
    const char *p = value;

    if (!value || !value[0]) {
        return -1;
    }
    for (;;) {
        if (*p >= '0' && *p <= '9') {
            number = number * 10 + (*p - '0');
            if (++digits > 3 || number > 255) {
                return -1;
            }
        } else if (*p == '.' || *p == '\0') {
            if (!digits || part >= 4) {
                return -1;
            }
            out[part++] = (uint8_t)number;
            if (*p == '\0') {
                return part == 4 ? 0 : -1;
            }
            number = 0;
            digits = 0;
        } else {
            return -1;
        }
        ++p;
    }
}

static int wifi_p2p_same_subnet(const uint8_t a[4], const uint8_t b[4])
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

void wifi_p2p_config_defaults(wifi_p2p_config_t *cfg)
{
    if (!cfg) {
        return;
    }
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->device_name, sizeof(cfg->device_name), "%s", P2P_SSID);
    snprintf(cfg->ssid, sizeof(cfg->ssid), "%s", AP_SSID);
    snprintf(cfg->pwd, sizeof(cfg->pwd), "%s", AP_PWD);
    cfg->band = 1;
    cfg->channel = 149;
    cfg->bandwidth = 1;
    cfg->dhcp_enable = 1;
    snprintf(cfg->ip, sizeof(cfg->ip), "%u.%u.%u.%u",
             TCFG_EXT_WIFI_P2P_IP0, TCFG_EXT_WIFI_P2P_IP1,
             TCFG_EXT_WIFI_P2P_IP2, TCFG_EXT_WIFI_P2P_IP3);
    snprintf(cfg->netmask, sizeof(cfg->netmask), "255.255.255.0");
    snprintf(cfg->gateway, sizeof(cfg->gateway), "%s", cfg->ip);
    snprintf(cfg->dhcp_start, sizeof(cfg->dhcp_start), "%u.%u.%u.2",
             TCFG_EXT_WIFI_P2P_IP0, TCFG_EXT_WIFI_P2P_IP1,
             TCFG_EXT_WIFI_P2P_IP2);
    snprintf(cfg->dhcp_end, sizeof(cfg->dhcp_end), "%u.%u.%u.20",
             TCFG_EXT_WIFI_P2P_IP0, TCFG_EXT_WIFI_P2P_IP1,
             TCFG_EXT_WIFI_P2P_IP2);
}

int wifi_p2p_validate_config(const wifi_p2p_config_t *cfg)
{
    uint8_t ip[4], mask[4], gateway[4], first[4], last[4];
    int name_len, ssid_len, pwd_len;
    int channel_ok = 0;
    static const uint8_t channels_5g[] =
    {36, 40, 44, 48, 149, 153, 157, 161, 165};
    unsigned int i;

    if (!cfg) {
        return WIFI_P2P_ERR_PARAM;
    }
    name_len = wifi_p2p_text_len(cfg->device_name, sizeof(cfg->device_name));
    ssid_len = wifi_p2p_text_len(cfg->ssid, sizeof(cfg->ssid));
    pwd_len = wifi_p2p_text_len(cfg->pwd, sizeof(cfg->pwd));
    if (name_len < 1 || ssid_len < 1 || pwd_len < 8 || pwd_len > 63 ||
        wifi_p2p_text_len(cfg->ip, sizeof(cfg->ip)) < 0 ||
        wifi_p2p_text_len(cfg->netmask, sizeof(cfg->netmask)) < 0 ||
        wifi_p2p_text_len(cfg->gateway, sizeof(cfg->gateway)) < 0 ||
        wifi_p2p_text_len(cfg->dhcp_start, sizeof(cfg->dhcp_start)) < 0 ||
        wifi_p2p_text_len(cfg->dhcp_end, sizeof(cfg->dhcp_end)) < 0 ||
        cfg->band > 1 || cfg->bandwidth > 1 || cfg->enable_he > 1 ||
        cfg->enable_acs > 1 || cfg->dhcp_enable > 1) {
        return WIFI_P2P_ERR_PARAM;
    }
    if (cfg->max_clients || cfg->on_client_got_ip || !cfg->dhcp_enable) {
        return WIFI_P2P_ERR_UNSUPPORTED;
    }
    if (cfg->enable_acs) {
        channel_ok = cfg->channel == 0;
    } else if (cfg->band == 0) {
        channel_ok = cfg->channel >= 1 && cfg->channel <= 13;
    } else {
        for (i = 0; i < sizeof(channels_5g); ++i) {
            if (cfg->channel == channels_5g[i]) {
                channel_ok = 1;
                break;
            }
        }
        if (cfg->channel == 165 && cfg->bandwidth == 1) {
            channel_ok = 0;
        }
    }
    if (!channel_ok || wifi_p2p_parse_ipv4(cfg->ip, ip) != 0 ||
        wifi_p2p_parse_ipv4(cfg->netmask, mask) != 0 ||
        wifi_p2p_parse_ipv4(cfg->gateway, gateway) != 0 ||
        mask[0] != 255 || mask[1] != 255 || mask[2] != 255 || mask[3] != 0 ||
        ip[0] < 1 || ip[0] > 223 || ip[0] == 127 ||
        ip[3] < 1 || ip[3] > 254 || memcmp(ip, gateway, 4) != 0) {
        return WIFI_P2P_ERR_PARAM;
    }
    if (cfg->dhcp_enable) {
        if (wifi_p2p_parse_ipv4(cfg->dhcp_start, first) != 0 ||
            wifi_p2p_parse_ipv4(cfg->dhcp_end, last) != 0 ||
            !wifi_p2p_same_subnet(ip, first) ||
            !wifi_p2p_same_subnet(ip, last) ||
            first[3] < 1 || last[3] > 254 || first[3] > last[3] ||
            (ip[3] >= first[3] && ip[3] <= last[3])) {
            return WIFI_P2P_ERR_PARAM;
        }
    }
    return WIFI_P2P_OK;
}

static int wifi_p2p_copy_text(char *dest, size_t size, const char *source)
{
    size_t i;

    if (!source) {
        return WIFI_P2P_ERR_PARAM;
    }
    for (i = 0; i < size; ++i) {
        dest[i] = source[i];
        if (source[i] == '\0') {
            return WIFI_P2P_OK;
        }
    }
    return WIFI_P2P_ERR_PARAM;
}

/* Caller owns wifi_adapter_role_mutex. The running GO is never touched here. */
static int wifi_p2p_store_locked(const wifi_p2p_config_t *cfg)
{
    int ret = wifi_p2p_validate_config(cfg);

    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    wifi_adapter_p2p_cfg = *cfg;
    wifi_adapter_p2p_cfg_custom = 1;
    return WIFI_P2P_OK;
}

int wifi_p2p_set_config(const wifi_p2p_config_t *cfg)
{
    int ret = wifi_p2p_validate_config(cfg);

    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    ret = wifi_p2p_store_locked(cfg);
    wifi_adapter_role_unlock();
    return ret;
}

int wifi_p2p_apply_config(const wifi_p2p_config_t *cfg)
{
    return wifi_p2p_set_config(cfg);
}

int wifi_p2p_set_radio(uint8_t band, uint8_t channel, uint8_t bandwidth,
                       uint8_t enable_he, uint8_t enable_acs)
{
    wifi_p2p_config_t cfg;
    int ret;

    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    cfg = wifi_adapter_p2p_cfg;
    cfg.band = band;
    cfg.channel = channel;
    cfg.bandwidth = bandwidth;
    cfg.enable_he = enable_he;
    cfg.enable_acs = enable_acs;
    ret = wifi_p2p_store_locked(&cfg);
    wifi_adapter_role_unlock();
    return ret;
}

int wifi_p2p_set_identity(const char *device_name, const char *ssid,
                          const char *password)
{
    wifi_p2p_config_t cfg;
    int ret;

    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    cfg = wifi_adapter_p2p_cfg;
    ret = wifi_p2p_copy_text(cfg.device_name, sizeof(cfg.device_name), device_name);
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.ssid, sizeof(cfg.ssid), ssid);
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.pwd, sizeof(cfg.pwd), password);
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_store_locked(&cfg);
    }
    wifi_adapter_role_unlock();
    return ret;
}

int wifi_p2p_set_ipv4(const char *ip, const char *netmask, const char *gateway,
                      uint8_t dhcp_enable, const char *dhcp_start,
                      const char *dhcp_end)
{
    wifi_p2p_config_t cfg;
    int ret;

    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    cfg = wifi_adapter_p2p_cfg;
    ret = wifi_p2p_copy_text(cfg.ip, sizeof(cfg.ip), ip);
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.netmask, sizeof(cfg.netmask), netmask);
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.gateway, sizeof(cfg.gateway), gateway);
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.dhcp_start, sizeof(cfg.dhcp_start),
                                 dhcp_start ? dhcp_start : "");
    }
    if (ret == WIFI_P2P_OK) {
        ret = wifi_p2p_copy_text(cfg.dhcp_end, sizeof(cfg.dhcp_end),
                                 dhcp_end ? dhcp_end : "");
    }
    if (ret == WIFI_P2P_OK) {
        cfg.dhcp_enable = dhcp_enable;
        ret = wifi_p2p_store_locked(&cfg);
    }
    wifi_adapter_role_unlock();
    return ret;
}

int wifi_p2p_get_config(wifi_p2p_config_t *cfg)
{
    int ret;

    if (!cfg) {
        return WIFI_P2P_ERR_PARAM;
    }
    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    *cfg = wifi_adapter_p2p_cfg;
    wifi_adapter_role_unlock();
    return WIFI_P2P_OK;
}

int wifi_p2p_get_status(wifi_p2p_status_t *status)
{
    uint8_t ip[4] = {0};
    int ret;

    if (!status) {
        return WIFI_P2P_ERR_PARAM;
    }
    ret = wifi_p2p_config_lock();
    if (ret != WIFI_P2P_OK) {
        return ret;
    }
    memset(status, 0, sizeof(*status));
    status->running = wifi_adapter_p2p_running;
    if (status->running) {
        ret = wifi_backend_p2p_runtime(&status->band, &status->channel, ip);
        if (ret != 0) {
            wifi_adapter_role_unlock();
            return WIFI_P2P_ERR_DRIVER;
        }
        snprintf(status->ip, sizeof(status->ip), "%u.%u.%u.%u",
                 ip[0], ip[1], ip[2], ip[3]);
    }
    wifi_adapter_role_unlock();
    return WIFI_P2P_OK;
}

#if TCFG_AIC8800D40_ENABLE
int wifi_p2p_start_go(void)
{
    wifi_p2p_go_started_cb started_cb = NULL;
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return WIFI_P2P_ERR_NOT_READY;
    }
    if (wifi_adapter_p2p_running) {
        wifi_adapter_role_unlock();
        return WIFI_P2P_ERR_BUSY;
    }
    ret = wifi_adapter_start_p2p_locked(NULL);
    if (ret >= 0) {
        started_cb = wifi_adapter_p2p_active_cfg.on_go_started;
    }
    wifi_adapter_role_unlock();
    if (started_cb) {
        started_cb();
    }
    return ret < 0 ? WIFI_P2P_ERR_DRIVER : WIFI_P2P_OK;
}

int wifi_p2p_stop_go(void)
{
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return WIFI_P2P_ERR_NOT_READY;
    }
    ret = wifi_adapter_stop_p2p_locked();
    wifi_adapter_role_unlock();
    return ret < 0 ? WIFI_P2P_ERR_DRIVER : WIFI_P2P_OK;
}

int wifi_p2p_restart_go(void)
{
    wifi_p2p_go_started_cb started_cb = NULL;
    int ret;

    if (wifi_adapter_role_lock() != 0) {
        return WIFI_P2P_ERR_NOT_READY;
    }
    ret = wifi_adapter_stop_p2p_locked();
    if (ret >= 0) {
        ret = wifi_adapter_start_p2p_locked(NULL);
        if (ret >= 0) {
            started_cb = wifi_adapter_p2p_active_cfg.on_go_started;
        }
    }
    wifi_adapter_role_unlock();
    if (started_cb) {
        started_cb();
    }
    return ret < 0 ? WIFI_P2P_ERR_DRIVER : WIFI_P2P_OK;
}
#else
int wifi_p2p_start_go(void)
{
    /* The legacy backend has no per-role stop, so a GO could not be torn
     * down cleanly. Keep the P2P GO control API AIC-only. */
    return WIFI_P2P_ERR_UNSUPPORTED;
}

int wifi_p2p_stop_go(void)
{
    return WIFI_P2P_ERR_UNSUPPORTED;
}

int wifi_p2p_restart_go(void)
{
    return WIFI_P2P_ERR_UNSUPPORTED;
}
#endif

/* Shared by module power-off and the optional role/power cycle test. */
static int wifi_adapter_set_power_pin(int on)
{
    struct cfg_info info = {0};
    int ret;

    if (!wifi_dev) {
        printf("[wifi-cycle][power] wifi dev is not open\n");
        return -1;
    }

    info.port_status = on ? PORT_OUTPUT_LOW : PORT_OUTPUT_HIGH;
    ret = dev_ioctl(wifi_dev, DEV_SET_WIFI_POWER, (u32)&info);
    printf("[wifi-cycle][power] pin=%s ret=%d\n",
           on ? "ON (LOW)" : "OFF (HIGH)", ret);
    return ret;
}

static int wifi_adapter_wait_module_state(int expected_ready, unsigned int timeout_ms)
{
    unsigned int waited_ms;

    for (waited_ms = 0; waited_ms < timeout_ms; waited_ms += 100) {
        if (wifi_adapter_module_ready() == expected_ready) {
            return 0;
        }
        wifi_adapter_msleep(100);
    }

    printf("[wifi-cycle][power] wait module %s timeout=%ums current=%d\n",
           expected_ready ? "ready" : "down", timeout_ms,
           wifi_adapter_module_ready());
    return -1;
}

/* AIC8800D40 role switching and power-cycle test. */
#if TCFG_AIC8800D40_ENABLE && WIFI_APP_ROLE_CYCLE_TEST

static wifi_ap_list_t wifi_adapter_scan_list;

static void wifi_adapter_role_interval(const char *next_role)
{
    printf("[wifi-cycle] keep current state for %u ms, next=%s\n",
           (unsigned)WIFI_APP_ROLE_INTERVAL_MS, next_role);
    aicwf_rtos_msleep(WIFI_APP_ROLE_INTERVAL_MS);
}

static int wifi_adapter_scan_once(unsigned int test_no)
{
    unsigned int count;
    unsigned int i;
    int ret;

    memset(&wifi_adapter_scan_list, 0, sizeof(wifi_adapter_scan_list));
    printf("[wifi-cycle][scan] %u/%u scan start\n", test_no,
           (unsigned)WIFI_APP_SCAN_TEST_COUNT);
    ret = aic_wifi_scan();
    if (ret != 0) {
        printf("[wifi-cycle][scan] %u/%u scan failed ret=%d\n", test_no,
               (unsigned)WIFI_APP_SCAN_TEST_COUNT, ret);
        return ret;
    }

    aic_wifi_getscan(&wifi_adapter_scan_list);
    count = wifi_adapter_scan_list.ap_count;
    if (count > MAX_AP_COUNT) {
        count = MAX_AP_COUNT;
    }
    printf("[wifi-cycle][scan] %u/%u getscan count=%u\n", test_no,
           (unsigned)WIFI_APP_SCAN_TEST_COUNT, count);
    for (i = 0; i < count; i++) {
        const wifi_ap_info_t *ap = &wifi_adapter_scan_list.ap_info[i];

        printf("[wifi-cycle][scan] %u/%u ap#%u rssi=%d ch=%u "
               "bssid=%02x:%02x:%02x:%02x:%02x:%02x ssid=%.*s\n",
               test_no, (unsigned)WIFI_APP_SCAN_TEST_COUNT, i + 1,
               (int)(int8_t)ap->rssi, ap->channel,
               ap->bssid[0], ap->bssid[1], ap->bssid[2],
               ap->bssid[3], ap->bssid[4], ap->bssid[5],
               (int)sizeof(ap->ssid), (const char *)ap->ssid);
    }
    return 0;
}

static void wifi_adapter_scan_test(void)
{
    unsigned int i;

    for (i = 1; i <= WIFI_APP_SCAN_TEST_COUNT; i++) {
        (void)wifi_adapter_scan_once(i);
        if (i != WIFI_APP_SCAN_TEST_COUNT) {
            aicwf_rtos_msleep(1000);
        }
    }
}

/* Kept for the cycle test; wifi_adapter_module_power_off() is the public entry. */
static int wifi_adapter_power_off(void)
{
    return wifi_adapter_module_power_off();
}

static int wifi_adapter_power_on(void)
{
    if (wifi_adapter_set_power_pin(1) != 0) {
        return -1;
    }

    aicwf_rtos_msleep(WIFI_APP_POWER_SETTLE_MS);
    printf("[wifi-cycle][power] SDIO/network/driver start\n");
    ext_wifi_on();
    return wifi_adapter_wait_module_state(1, WIFI_APP_MODULE_TIMEOUT_MS);
}

static void wifi_adapter_power_on_retry(void)
{
    unsigned int attempt = 0;

    while (wifi_adapter_power_on() != 0) {
        attempt++;
        printf("[wifi-cycle][power] start attempt=%u failed, retry in %ums\n",
               attempt, (unsigned)WIFI_APP_POWER_RETRY_MS);
        (void)wifi_adapter_power_off();
        aicwf_rtos_msleep(WIFI_APP_POWER_RETRY_MS);
    }

    printf("[wifi-cycle][power] module ready attempt=%u\n", attempt + 1);
}

static void wifi_adapter_round_memory_stats(unsigned int round)
{
    size_t ram_total = memory_get_size(P_MEMORY_TOTAL);
    size_t ram_used = memory_get_size(P_MEMORY_USED);
    size_t ram_free = memory_get_size(P_MEMORY_UNUSED);

    printf("[wifi-cycle][mem] ===== round %u after driver/SDIO unload and power-off =====\n",
           round);
    printf("[wifi-cycle][mem] RAM total=%u used=%u free=%u bytes\n",
           (unsigned)ram_total, (unsigned)ram_used, (unsigned)ram_free);
    mem_stats();

#if defined(TCFG_PSRAM_SIZE) && TCFG_PSRAM_SIZE
    printf("[wifi-cycle][mem] PSRAM configured=%u bytes\n",
           (unsigned)TCFG_PSRAM_SIZE);
    psram_heap_stats();
#else
    printf("[wifi-cycle][mem] PSRAM disabled\n");
#endif
    printf("[wifi-cycle][mem] ===== round %u memory stats end =====\n", round);
}

static int wifi_adapter_run_role_sequence(unsigned int round)
{
    int ret;

    /* Phase 1: STA association + DHCP, then three scan/getscan pairs. */
    ret = wifi_adapter_start_sta(STA_SSID, STA_PWD);
    printf("[wifi-cycle] round=%u STA start ret=%d\n", round, ret);
    if (ret != 0) {
        return ret < 0 ? ret : -1;
    }
    wifi_adapter_scan_test();
    wifi_adapter_role_interval("AP");
    ret = wifi_adapter_stop_sta();
    printf("[wifi-cycle] round=%u STA stop ret=%d\n", round, ret);
    if (ret != 0) {
        return ret < 0 ? ret : -1;
    }

    /* Phase 2: real SoftAP; cycle mode bypasses the shared-GO AP alias. */
    ret = wifi_adapter_start_ap(AP_SSID, AP_PWD);
    printf("[wifi-cycle] round=%u AP start ret=%d\n", round, ret);
    if (ret < 0) {
        return ret;
    }
    wifi_adapter_role_interval("P2P");
    ret = wifi_adapter_stop_ap();
    printf("[wifi-cycle] round=%u AP stop ret=%d\n", round, ret);
    if (ret < 0 || wlan_ap_is_running()) {
        printf("[wifi-cycle] round=%u AP teardown incomplete, abort P2P\n",
               round);
        return -1;
    }

    /* Phase 3: standalone P2P GO. */
    ret = wifi_adapter_start_p2p(P2P_SSID);
    printf("[wifi-cycle] round=%u P2P start ret=%d\n", round, ret);
    if (ret < 0) {
        return ret;
    }
    wifi_adapter_role_interval("P2P stop");
    ret = wifi_adapter_stop_p2p();
    printf("[wifi-cycle] round=%u P2P stop ret=%d ap_ready=%d\n",
           round, ret, wlan_ap_is_running());
    if (ret != 0 || wlan_ap_is_running()) {
        printf("[wifi-cycle] round=%u GO teardown incomplete, abort cycle\n",
               round);
        return -1;
    }
    return 0;
}

void wifi_adapter_run_cycle_test(void)
{
    unsigned int round = 0;
    int ret;
    int sequence_ret;

    printf("[wifi-cycle] ===== application role/power cycle test start =====\n");
    printf("[wifi-cycle] sequence: STA -> AP -> P2P; interval=%ums\n",
           (unsigned)WIFI_APP_ROLE_INTERVAL_MS);

    wifi_adapter_power_on_retry();

    while (1) {
        round++;
        printf("[wifi-cycle] ===== round %u START =====\n", round);

        sequence_ret = wifi_adapter_run_role_sequence(round);

        /* Each phase stops its own role. Network stop handles failed phases. */
        ret = wifi_adapter_power_off();
        printf("[wifi-cycle] ===== round %u END power-off ret=%d ready=%d =====\n",
               round, ret, wifi_adapter_module_ready());
        wifi_adapter_round_memory_stats(round);

        if (sequence_ret < 0 || ret < 0) {
            printf("[wifi-cycle] abort after round=%u sequence=%d power=%d\n",
                   round, sequence_ret, ret);
            return;
        }

        /* Keep the module physically off between complete test rounds. */
        aicwf_rtos_msleep(WIFI_APP_ROLE_INTERVAL_MS);
        wifi_adapter_power_on_retry();
    }
}
#endif
void ext_wifi_on(void)
{
    if (wifi_dev) {
        dev_ioctl(wifi_dev, DEV_NETWORK_START, 0);
        wifi_work_flag = 1;
    }
}

void ext_wifi_off(void)
{
    if (wifi_dev) {
        dev_ioctl(wifi_dev, DEV_NETWORK_STOP, 0);
        wifi_work_flag = 0;
    }
}

int ext_wifi_work(void)
{
    return wifi_work_flag;
}

/*
 * Push the board-level SDIO config (pin group, drive level, clock encoding)
 * down into the SDIO host driver before the wifi device is opened.  The SDIO
 * host driver only exposes sdc_sdio_host_set_port() and must not reach up
 * into the wifi layer itself.  Idempotent: it only caches the config.
 */
void wifi_adapter_sdio_board_cfg_load(void)
{
    const struct wifi_platform_data *pdata = get_wifi_platform_data();
    u32 port[6];
    u8 i;

    if (!pdata) {
        return;
    }

    for (i = 0; i < 6; i++) {
        port[i] = (u32)pdata->port[i];
    }
    sdc_sdio_host_set_port(port, (u8)pdata->hd_level, pdata->sdio_parm);
}

void *wifi_adapter_open(void)
{
    if (!wifi_dev) {
        wifi_adapter_sdio_board_cfg_load();
        wifi_dev = dev_open("wifi", NULL);
        if (!wifi_dev) {
            printf("[wifi-adapter] dev_open(wifi) failed\n");
            return NULL;
        }
    }
    return wifi_dev;
}

int wifi_adapter_set_event_callback(wifi_adapter_event_cb_t event_cb)
{
    struct cfg_info info = {0};
    int ret;

    if (!wifi_dev || !event_cb) {
        return -1;
    }
#if TCFG_AIC8800D40_ENABLE
    wifi_adapter_user_event_cb = event_cb;
    info.cb = wifi_adapter_event_proxy;
#else
    info.cb = event_cb;
#endif
    info.net_priv = NULL;
    ret = dev_ioctl(wifi_dev, DEV_SET_CB_FUNC, (u32)&info);

    if (!wifi_adapter_role_mutex_ready) {
        os_mutex_create(&wifi_adapter_role_mutex);
        wifi_adapter_role_mutex_ready = 1;
    }
    if (!wifi_adapter_p2p_cfg_ready) {
        wifi_p2p_config_defaults(&wifi_adapter_p2p_cfg);
        wifi_adapter_p2p_cfg_ready = 1;
    }
#if TCFG_AIC8800D40_ENABLE
    wifi_module_set_user_cb(wifi_adapter_event_proxy, NULL);
#endif
    return ret;
}

int wifi_adapter_module_power_on(void)
{
    struct cfg_info info = {0};
    int ret;

    info.port_status = PORT_OUTPUT_LOW;
    ret = dev_ioctl(wifi_dev, DEV_SET_WIFI_POWER, (u32)&info);
    if (ret < 0) {
        return ret;
    }
    ext_wifi_on();
    return ret;
}

int wifi_adapter_module_power_off(void)
{
    int ret = 0;

    if (!wifi_dev) {
        printf("[wifi-cycle][power] wifi dev is not open\n");
        return -1;
    }

    /* Stop the driver first so the SDIO teardown completes before power is cut. */
    printf("[wifi-cycle][power] network/driver/SDIO stop\n");
    ext_wifi_off();

    ret = wifi_adapter_wait_module_state(0, WIFI_APP_MODULE_TIMEOUT_MS);
    if (wifi_adapter_module_ready() == 0) {
        wifi_adapter_sta_active = 0;
        wifi_adapter_sta_connected = 0;
        wifi_adapter_ap_running = 0;
        wifi_adapter_p2p_running = 0;
    }

    /* Give the module time to finish its internal shutdown before power off. */
    wifi_adapter_msleep(WIFI_APP_POWER_SETTLE_MS);

    /* The module power pin is active low, drive it high to power off. */
    if (wifi_adapter_set_power_pin(0) != 0) {
        ret = -1;
    }

    return ret;
}
#endif /* TCFG_EXT_WIFI_ENABLE */
