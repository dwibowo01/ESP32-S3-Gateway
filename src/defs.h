#pragma once

/**
 * defs.h
 *
 * Shared compile-time constants used across all gateway modules.
 * Change these values here; every module picks them up automatically.
 */

// Maximum number of Modbus RTU slave devices the gateway can poll.
#define GATEWAY_MAX_SLAVES      8

// Number of holding registers cached per slave (0-based index 0..63).
#define GATEWAY_REGS_PER_SLAVE  64

// RS-485 operating mode (GatewayConfig::rs485_mode)
#define RS485_MODE_MODBUS_RTU   0   ///< Modbus RTU master (default)
#define RS485_MODE_NMEA0183     1   ///< NMEA 0183 listener

// W5500 Ethernet SPI pin assignments
// Wiring: W5500 module → ESP32-S3 GPIO
#ifndef ETH_CS_PIN
#define ETH_CS_PIN    10   ///< SPI chip-select (SS)
#endif
#ifndef ETH_MOSI_PIN
#define ETH_MOSI_PIN  11   ///< SPI MOSI
#endif
#ifndef ETH_MISO_PIN
#define ETH_MISO_PIN  13   ///< SPI MISO
#endif
#ifndef ETH_SCK_PIN
#define ETH_SCK_PIN   12   ///< SPI clock
#endif
#ifndef ETH_RST_PIN
#define ETH_RST_PIN    9   ///< Active-low hardware reset (-1 = not wired)
#endif
