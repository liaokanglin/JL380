#ifndef __AEC_NODE_H__
#define __AEC_NODE_H__

#include "system/includes.h"
#include "aec_core.h"

typedef aec_core_ch_cb_t aec_node_ch_cb_t;
int  aec_node_register_ch_callback(u8 ch, aec_node_ch_cb_t cb, void *priv);
void aec_node_unregister_ch_callback(u8 ch);
void *aec_node_probe(u8 ch, u8 module, void *priv);
int aec_node_update_config(const struct aec_node_cfg *cfg);

#endif /* __AEC_NODE_H__ */
