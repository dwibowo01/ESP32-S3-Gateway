#pragma once

/**
 * eth_mgr.h
 *
 * W5500 Ethernet manager for the ESP32-S3 gateway.
 *
 * Drives the W5500 SPI Ethernet controller over the pins defined in defs.h:
 *   ETH_CS_PIN   = 10  (SPI chip-select)
 *   ETH_MOSI_PIN = 11
 *   ETH_MISO_PIN = 13
 *   ETH_SCK_PIN  = 12
 *   ETH_RST_PIN  =  9  (active-low hardware reset)
 *
 * IP addressing:
 *   If cfg.eth_ip is all-zero (default) DHCP is used.
 *   Otherwise the static IP / subnet / gateway / DNS from GatewayConfig
 *   are applied.
 *
 * The W5500 is used exclusively for Modbus TCP (port 502) and the periodic
 * UDP broadcast (port 1502).  WiFi remains active for the web config UI.
 */

#include <Arduino.h>

/**
 * Initialise the W5500 over SPI, obtain an IP address (DHCP or static),
 * and log the result to Serial.
 *
 * Call after config_load() and before modbus_tcp_init() / modbus_udp_init().
 *
 * @return true  if a link was established and an IP obtained.
 * @return false if the W5500 was not detected or DHCP timed out.
 */
bool   eth_init();

/** Returns true while the Ethernet link is up and an IP is assigned. */
bool   eth_is_up();

/** IP address string, or "0.0.0.0" if not yet up. */
String eth_get_ip();
