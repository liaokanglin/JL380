#ifndef WATCH_WIFI_P2P_CONFIG_H
#define WATCH_WIFI_P2P_CONFIG_H

#include <stdint.h>

#ifndef WIFI_SSID_MAX_LEN
#define WIFI_SSID_MAX_LEN 33
#endif
#ifndef WIFI_PWD_MAX_LEN
#define WIFI_PWD_MAX_LEN 64
#endif
#ifndef WIFI_MAC_LEN
#define WIFI_MAC_LEN 6
#endif
#ifndef WIFI_IP_STR_LEN
#define WIFI_IP_STR_LEN 16
#endif
#ifndef WIFI_DEV_NAME_LEN
#define WIFI_DEV_NAME_LEN 32
#endif

typedef struct {
    uint8_t mac[WIFI_MAC_LEN];
    char ip[WIFI_IP_STR_LEN];
} wifi_peer_info_t;

typedef void (*wifi_p2p_go_started_cb)(void);
typedef void (*wifi_p2p_client_connected_cb)(const wifi_peer_info_t *peer);
typedef void (*wifi_p2p_client_disconnected_cb)(const wifi_peer_info_t *peer);
typedef void (*wifi_p2p_client_got_ip_cb)(const wifi_peer_info_t *peer);

typedef struct {
    char device_name[WIFI_DEV_NAME_LEN];
    char ssid[WIFI_SSID_MAX_LEN];
    char pwd[WIFI_PWD_MAX_LEN];
    uint8_t band;          /* 0: 2.4 GHz, 1: 5 GHz */
    uint8_t channel;       /* Fixed channel; 0 when ACS is enabled */
    uint8_t bandwidth;     /* 0: 20 MHz, 1: 40 MHz */
    uint8_t enable_he;     /* 802.11ax */
    uint8_t enable_acs;    /* Automatic channel selection */
    uint8_t max_clients;   /* Only 0 (driver default) is supported */
    char ip[WIFI_IP_STR_LEN];
    char netmask[WIFI_IP_STR_LEN];
    char gateway[WIFI_IP_STR_LEN];
    uint8_t dhcp_enable;   /* Currently only 1 is supported */
    char dhcp_start[WIFI_IP_STR_LEN];
    char dhcp_end[WIFI_IP_STR_LEN];
    wifi_p2p_go_started_cb on_go_started;
    wifi_p2p_client_connected_cb on_client_connected;
    wifi_p2p_client_disconnected_cb on_client_disconnected;
    wifi_p2p_client_got_ip_cb on_client_got_ip; /* Unsupported by driver */
} wifi_p2p_config_t;

typedef struct {
    uint8_t running;
    uint8_t band;
    uint8_t channel;
    char ip[WIFI_IP_STR_LEN];
} wifi_p2p_status_t;

enum {
    WIFI_P2P_OK = 0,
    WIFI_P2P_ERR_PARAM = -1,
    WIFI_P2P_ERR_NOT_READY = -2,
    WIFI_P2P_ERR_UNSUPPORTED = -3,
    WIFI_P2P_ERR_DRIVER = -4,
    WIFI_P2P_ERR_BUSY = -5,
};

/*
 * Public P2P configuration API, implemented in wifi_adapter.c.
 * All setters only update the pending configuration of a running GO; the new
 * settings take effect after wifi_p2p_restart_go(). They return WIFI_P2P_OK or
 * one of the WIFI_P2P_ERR_* codes above.
 */
int wifi_p2p_validate_config(const wifi_p2p_config_t *cfg);
int wifi_p2p_set_config(const wifi_p2p_config_t *cfg);
int wifi_p2p_apply_config(const wifi_p2p_config_t *cfg);
int wifi_p2p_set_radio(uint8_t band, uint8_t channel, uint8_t bandwidth,
                       uint8_t enable_he, uint8_t enable_acs);
int wifi_p2p_set_identity(const char *device_name, const char *ssid,
                          const char *password);
int wifi_p2p_set_ipv4(const char *ip, const char *netmask, const char *gateway,
                      uint8_t dhcp_enable, const char *dhcp_start,
                      const char *dhcp_end);
int wifi_p2p_get_config(wifi_p2p_config_t *cfg);
int wifi_p2p_get_status(wifi_p2p_status_t *status);
int wifi_p2p_start_go(void);
int wifi_p2p_stop_go(void);
int wifi_p2p_restart_go(void);

#endif
