#ifndef IIS_LOOPBACK_DEMO_H
#define IIS_LOOPBACK_DEMO_H

#include "generic/typedef.h"

#define IIS_LOOPBACK_START_VOLUME 80

/*
 * Physical IIS loopback, pipeline 0xF32A:
 *   ADC -> Gain -> Channel Expander -> SRC -> IIS1_TX (master)
 *     -> physical jumpers -> IIS0_RX (slave)
 *   IIS0_RX (slave) -> Channel Merge -> SRC -> Vol_IISMusic -> MIXER -> DAC
 *   Sink tone / Sink BT_music -> MIXER; per-path control: audio_path_volume.h.
 *
 * Dashboard jumpers (IIS1 -> IIS0), 16 kHz stereo, 16-bit PCM:
 *   MCLK: PA9 -> PG1; BCLK: PA10 -> PG2;
 *   LRCLK: PA11 -> PA8; DATA0: PA12 -> PG3.
 * open() starts the TX master before the RX slave; close() stops RX before TX.
 * Call open/close from app_core; repeated calls are harmless.
 */
int iis_loopback_demo_open(void);
void iis_loopback_demo_close(void);
bool iis_loopback_demo_is_running(void);

/* Queue an open/close request to app_core. Return 0 means queued, not started. */
int iis_loopback_demo_start(void);
int iis_loopback_demo_stop(void);
/* Toggle in app_core, so queued requests use the actual player state. */
int iis_loopback_demo_toggle(void);

#endif
