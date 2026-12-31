#pragma once

// MicroLink's Kconfig options. CrossPoint's X4 Pro build uses the prebuilt
// Arduino core, so menuconfig is not available and the values are set here.
// Names and defaults come from MicroLink's Kconfig; differences are explained.
// Never put keys, passwords or network names in this file.

#include "sdkconfig.h"

#define CONFIG_ML_MAX_PEERS 16
#define CONFIG_ML_PRIORITY_PEER_IP ""
#define CONFIG_ML_H2_BUFFER_SIZE_KB 512
#define CONFIG_ML_JSON_BUFFER_SIZE_KB 512
#define CONFIG_ML_FILTER_MAX_ENTRIES 4096
#define CONFIG_ML_UDP_RX_TASK_PRIO 7
#define CONFIG_ML_STOP_TIMEOUT_MS 30000

#ifdef TAILSCALE_TEST_SERVER
// Written by scripts/test_connection.sh: the address and public key of the
// control server that runs on the test computer.
#include "microlink_test_server.h"
#else
#define CONFIG_ML_CTRL_HOST "controlplane.tailscale.com"
#define CONFIG_ML_CTRL_NOISE_PUBKEY_HEX ""  // Empty: Tailscale's built-in key
#endif

#define CONFIG_ML_DEVICE_NAME ""

// The relay region when the adapter gives none, which it always does: the user
// chooses it on the reader. See DEFAULT_RELAY_REGION in RelayRegion.h.
#define CONFIG_ML_DERP_REGION 11

// Security checks stay on.
#define CONFIG_ML_DERP_VERIFY_CERT 1
#define CONFIG_ML_PACKET_FILTER_ENFORCE 1

// Default is 64 peers (5.9 KB). CrossPoint's whole NVS partition is 20 KB and
// also holds Wi-Fi and Bluetooth data, so use the minimum (1.5 KB).
#define CONFIG_ML_NVS_MAX_PEERS 16

// CONFIG_ML_OTA_ROLLBACK is left out on purpose. The Arduino core enables
// bootloader rollback, and with this option MicroLink would restart the reader
// into the old firmware when Tailscale does not connect within 5 minutes.
//
// Cellular, network switching, subnet router, exit node and the web config
// server are also left out: this project does not use them.
