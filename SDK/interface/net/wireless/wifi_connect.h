#ifndef _EXT_WIFI_CONNECT_H_
#define _EXT_WIFI_CONNECT_H_

#include "generic/typedef.h"

#include "os/os_api.h"

#include "hsm_ext.h"
#include "wifi_module_event.h"
#include "wifi_connect.h"

enum WIFI_MODE {
    STA_MODE = 1,//STA_MODE位置必须为第一个
    AP_MODE,
    P2P_MODE,
    SMP_CFG_MODE,
    MP_TEST_MODE,
    NONE_MODE,
};

struct WIFI_INIT_INFO {
    enum WIFI_MODULE module;
    enum WIFI_MODE mode;
    u8 pwd[4][64];
    u8 ssid[4][33];
    u8 p2p_role;
} __attribute__((packed));

struct wifi_network_api_msg {
    int err;
    OS_SEM sem;
    u32 msg;
    union {
        struct WIFI_INIT_INFO vm_info;
    } ctx;
};

struct WIFI_CONNECT_T {
    HSM parent;
    // Child members
    void *parm;
};

enum WIFI_EVENT {
    WIFI_EVENT_MODULE_INIT,
    WIFI_EVENT_MODULE_START,
    WIFI_EVENT_MODULE_STOP,
    WIFI_EVENT_MODULE_START_ERR,

    WIFI_EVENT_AP_START,
    WIFI_EVENT_AP_STOP,
    WIFI_EVENT_STA_START,
    WIFI_EVENT_STA_STOP,
    WIFI_EVENT_STA_SCAN_COMPLETED,

    WIFI_EVENT_STA_CONNECT_SUCC,
    WIFI_EVENT_STA_CONNECT_TIMEOUT_NOT_FOUND_SSID,
    WIFI_EVENT_STA_CONNECT_ASSOCIAT_FAIL,
    WIFI_EVENT_STA_CONNECT_ASSOCIAT_TIMEOUT,
    WIFI_EVENT_STA_DISCONNECT,

    WIFI_EVENT_SMP_CFG_START,
    WIFI_EVENT_SMP_CFG_STOP,
    WIFI_EVENT_SMP_CFG_TIMEOUT,
    WIFI_EVENT_SMP_CFG_COMPLETED,

    WIFI_EVENT_STA_NETWORK_STACK_DHCP_SUCC,
    WIFI_EVENT_STA_NETWORK_STACK_DHCP_TIMEOUT,

    WIFI_EVENT_AP_ON_DISCONNECTED,
    WIFI_EVENT_AP_ON_ASSOC,

    WIFI_EVENT_MP_TEST_START,
    WIFI_EVENT_MP_TEST_STOP,

    WIFI_EVENT_P2P_START,
    WIFI_EVENT_P2P_STOP,
    WIFI_EVENT_P2P_GC_CONNECTED,
    WIFI_EVENT_P2P_GC_DISCONNECTED,
    WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_SUCC,
    WIFI_EVENT_P2P_GC_NETWORK_STACK_DHCP_TIMEOUT,
    WIFI_EVENT_P2P_GO_STA_CONNECTED,
    WIFI_EVENT_P2P_GO_STA_DISCONNECTED,
    WIFI_EVENT_P2P_WSC_OPERATION,
    WIFI_EVENT_PM_SUSPEND,
    WIFI_EVENT_PM_RESUME,
    WIFI_FORCE_MODE_TIMEOUT,
    WIFI_EVENT_STA_SCANNED_SSID,

    WIFI_EVENT_STA_IP_GOT_IPV6_SUCC,
};


/*
 * BL616 (lib_blwifi) P2P application API. All types and constants use the
 * bl616_p2p_ / BL616_P2P_ prefix so they are clearly BL616-only and cannot
 * collide with the AIC driver's wifi_p2p_* types (C struct/enum tags share
 * one namespace). The jieli_wifi_p2p_* function names stay unchanged because
 * they are exported by lib_blwifi.a.
 */
enum bl616_p2p_wps_method {
    BL616_P2P_WPS_PBC = 0,
    BL616_P2P_WPS_PIN_DISPLAY,
    BL616_P2P_WPS_PIN_KEYPAD,
};

/* WPS Config Methods bit values; unlike bl616_p2p_wps_method these combine. */
#define BL616_P2P_CONFIG_DISPLAY    0x0008U
#define BL616_P2P_CONFIG_PUSHBUTTON 0x0080U
#define BL616_P2P_CONFIG_KEYPAD     0x0100U

enum bl616_p2p_event {
    BL616_P2P_EVENT_DISCOVERY_STARTED,
    BL616_P2P_EVENT_PEER_FOUND,
    /* Emitted when runtime auto-authorization needs application fallback. */
    BL616_P2P_EVENT_GO_NEG_REQUEST,
    BL616_P2P_EVENT_GROUP_STARTED,
    BL616_P2P_EVENT_GROUP_FAILED,
    BL616_P2P_EVENT_PIN_READY,
    BL616_P2P_EVENT_PBC_REQUEST,
    BL616_P2P_EVENT_PIN_INPUT_REQUEST,
};

struct bl616_p2p_peer {
    unsigned char addr[6];
    unsigned short config_methods;
    char device_name[65];
};

struct bl616_p2p_go_neg_request {
    unsigned char addr[6];
    unsigned short dev_password_id;
    unsigned char go_intent;
};

struct bl616_p2p_pbc_request {
    unsigned char peer_addr[6];
    unsigned short config_methods;
};

struct bl616_p2p_group {
    unsigned char role;
    unsigned char ssid_len;
    unsigned char ssid[33];
    char passphrase[65];
};

struct bl616_p2p_pin {
    unsigned char peer_addr[6];
    char pin[9];
};

struct bl616_p2p_pin_request {
    unsigned char peer_addr[6];
};

enum bl616_p2p_start_role {
    BL616_P2P_START_GC = 0,
    BL616_P2P_START_PERSISTENT_GO = 1,
    BL616_P2P_START_AUTONOMOUS_GO = 2,
    BL616_P2P_START_AUTO_NEGOTIATE = 3,
};

typedef void (*bl616_p2p_event_cb_t)(void *ctx,
                                     enum bl616_p2p_event event,
                                     const void *data);

enum WIFI_HSM_EVENTS {
    HSM_WIFI_OPEN = (HSME_START),
    HSM_WIFI_CLOSE,
    HSM_WIFI_SMP_CFG_SUCC,
    HSM_WIFI_SMP_CFG_TIMEOUT,
    HSM_WIFI_START_SMP_CFG,
    HSM_WIFI_STA_CONNECT_SUCC,
    HSM_WIFI_STA_CONNECT_FAIL_NOT_FOUND_SSID,
    HSM_WIFI_STA_CONNECT_FAIL_ASSOCIAT_FAIL,
    HSM_WIFI_STA_DISCONNECTED,
    HSM_WIFI_STA_DHCP_BOUND_SUCC,
    HSM_WIFI_STA_DHCP_BOUND_TIMEOUT,

    HSM_WIFI_STA_REQ_SCAN,
    HSM_WIFI_STA_REQ_SCAN_COMPLETED,
    HSM_WIFI_STA_REQ_CONNECT,

    HSM_WIFI_ENTER_AP,

    //WIFI_NET_API_MSG
    MSG_SAVE_WIFI_VM_INFO,

    HSM_WIFI_ENTER_MP_TEST,

    HSM_WIFI_ENTER_P2P,
    HSM_WIFI_P2P_GC_DISCONNECTED,
    HSM_WIFI_P2P_GC_DHCP_BOUND_SUCC,
    HSM_WIFI_P2P_GC_DHCP_BOUND_TIMEOUT,
};


enum wifi_sta_connect_state {
    WIFI_STA_DISCONNECT,
    WIFI_STA_CONNECTING,
    WIFI_STA_CONNECT_SUCC,
    WIFI_STA_CONNECT_TIMEOUT_NOT_FOUND_SSID,
    WIFI_STA_CONNECT_ASSOCIAT_FAIL,
    WIFI_STA_CONNECT_ASSOCIAT_TIMEOUT,
    WIFI_STA_NETWORK_STACK_DHCP_SUCC,
    WIFI_STA_NETWORK_STACK_DHCP_TIMEOUT,
    WIFI_STA_IP_GOT_IPV6_SUCC,
};

enum SMP_CFG_TYPE {
    PRIV_SMP_CFG1 = 1,
    PRIV_SMP_CFG2,
    AIRKISS_SMP_CFG,
};

struct smp_cfg_result {
    enum SMP_CFG_TYPE type;
    unsigned int ssid_crc;
    unsigned int random_val;
    char ssid[32];
    char passphrase[64];
};


int network_init(enum WIFI_MODULE module);
int network_stop(void);
int network_start(void);

struct WIFI_INIT_INFO *get_default_wifi_vm_info(void);
struct WIFI_INIT_INFO *ext_get_cur_wifi_info(void);
enum WIFI_MODE ext_get_cur_wifi_mode(void);

int wifi_network_enter_hostapd(char *ap_ssid, char *ap_pwd);
int wifi_network_enter_mp_test(void);
int wifi_network_enter_p2p(char role, const unsigned char *device_name);

void wpa_supplicant_set_connect_timeout(int sec);
void wpa_supplicant_set_connect_block(int block);
int wifi_network_sta_connect(char *sta_ssid, char *sta_pwd);

struct netdev_ssid_info *wifi_network_get_scan_ssid(u32 *ssid_cnt);
int wifi_network_req_scan(void);

int get_cur_connect_sta(char sta_ssid[33], char sta_pwd[64]);
int wifi_network_save_wifi_vm_info(enum WIFI_MODE mode, char *ssid, char *pwd);
int wifi_network_set_default_mode(enum WIFI_MODE mode, char *ssid, char *pwd, char force);
//int wifi_network_save_default_mode(enum WIFI_MODE mode, char *ssid, char *pwd, enum P2P_ROLE p2p_role, char force);

void network_set_cb(int (*cb)(void *, enum WIFI_EVENT, void *), void *priv);

//int wifi_network_start_smp_cfg(void);
//void set_smp_cfg_timeout(int sec);
//int get_monitor_result(struct smp_cfg_result *smp_cfg);

enum wifi_module_state {
    WIFI_MODULE_STOP,
    WIFI_MODULE_START,
    WIFI_MODULE_ERROR,
};
enum wifi_module_state get_wifi_module_state(void);

//enum wifi_sta_connect_state {
//    WIFI_STA_DISCONNECT,
//    WIFI_STA_CONNECT_SUCC,
//    WIFI_STA_CONNECT_TIMEOUT_NOT_FOUND_SSID,
//    WIFI_STA_CONNECT_TIMEOUT_ASSOCIAT_FAIL,
//    WIFI_STA_NETWORK_STACK_DHCP_SUCC,
//    WIFI_STA_NETWORK_STACK_DHCP_TIMEOUT,
//};
enum wifi_sta_connect_state get_wifi_sta_connect_state(void);
unsigned int wlan_if_getscan_netdev_ssid_info(struct netdev_ssid_info *ssid_info, unsigned int max_num);
void wifi_network_scan_complete(void);

#endif  //_WIFI_CONNECT_H_

