/**
 * modbus_rtu.cpp
 *
 * Modbus RTU master implementation using the eModbus library.
 *
 * Polling strategy
 * ----------------
 * Each call to modbus_rtu_update() checks the poll schedule.  When no
 * transaction is in-flight and the poll interval has elapsed, we queue a
 * FC03 (Read Holding Registers) request for the next slave in round-robin
 * order.  The eModbus library handles the exchange in a FreeRTOS background
 * task and invokes the registered data/error callbacks asynchronously.
 *
 * Address mapping
 * ---------------
 * rtu_reg_start  – first Modbus register address polled from every slave
 * rtu_reg_count  – how many consecutive registers to read
 * The results are stored at reg_map indices 0 .. (rtu_reg_count-1).
 */

#include "modbus_rtu.h"
#include "../config/config.h"
#include "../reg_map/reg_map.h"
#include "../defs.h"
#include "ModbusClientRTU.h"
#include <Arduino.h>

// Allocated at init time once the DE/RE pin is known from config.
static ModbusClientRTU *s_rtu = nullptr;

// s_pending is set by the main-loop task and cleared by the eModbus
// FreeRTOS callback task, so mark it volatile.
static volatile bool s_pending   = false;
static uint8_t       s_slave_idx = 0;   // index into cfg.rtu_slave_ids[]
static uint32_t      s_last_poll = 0;

// Encode the Modbus slave address in the upper 16 bits of the token so the
// callback can identify which slave the response belongs to without needing
// shared state.
static inline uint32_t make_token(uint8_t slave_addr)
{
    return (uint32_t)slave_addr << 16;
}

static inline uint8_t token_slave(uint32_t token)
{
    return (uint8_t)(token >> 16);
}

// ---------------------------------------------------------------------------
// eModbus response callbacks  (invoked from the eModbus FreeRTOS task)
// ---------------------------------------------------------------------------

static void on_rtu_data(ModbusMessage response, uint32_t token)
{
    GatewayConfig &cfg = config_get();
    uint8_t slave_addr = token_slave(token);

    uint16_t count = min((uint16_t)cfg.rtu_reg_count,
                         (uint16_t)GATEWAY_REGS_PER_SLAVE);

    // FC03 response layout: [serverID][funcCode][byteCount][data ...]
    // Each holding register occupies 2 bytes (big-endian), first at offset 3.
    uint16_t offs = 3;
    for (uint16_t i = 0; i < count; i++) {
        uint16_t val = 0;
        offs = response.get(offs, val);
        reg_map_set(slave_addr, i, val);
    }
    reg_map_mark_valid(slave_addr);
    Serial.printf("[RTU] Slave %u: %u regs from addr %u OK\n",
                  slave_addr, count, cfg.rtu_reg_start);

    s_pending = false;
}

static void on_rtu_error(Error error, uint32_t token)
{
    uint8_t slave_addr = token_slave(token);
    reg_map_invalidate(slave_addr);

    ModbusError me(error);
    Serial.printf("[RTU] Slave %u: error 0x%02X - %s\n",
                  slave_addr, (int)me, (const char *)me);

    s_pending = false;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

bool modbus_rtu_init()
{
    GatewayConfig &cfg = config_get();

    if (cfg.rs485_mode != RS485_MODE_MODBUS_RTU) {
        Serial.println("[RTU] Skipped – RS-485 mode is NMEA 0183");
        return false;
    }

    // 0xFF means DE/RE is handled automatically by hardware; pass -1 to eModbus.
    int8_t de_pin = (cfg.rtu_de_pin == 0xFF) ? -1 : (int8_t)cfg.rtu_de_pin;
    s_rtu = new ModbusClientRTU(de_pin);
    s_rtu->onDataHandler(&on_rtu_data);
    s_rtu->onErrorHandler(&on_rtu_error);
    s_rtu->setTimeout(2000);

    Serial1.begin(cfg.rtu_baud, SERIAL_8N1,
                  cfg.rtu_rx_pin, cfg.rtu_tx_pin);
    s_rtu->begin(Serial1);

    s_slave_idx = 0;
    s_pending   = false;
    s_last_poll = 0;

    if (de_pin < 0) {
        Serial.printf("[RTU] Init  baud=%u  TX=GPIO%u  RX=GPIO%u  DE=auto (hardware)\n",
                      cfg.rtu_baud, cfg.rtu_tx_pin, cfg.rtu_rx_pin);
    } else {
        Serial.printf("[RTU] Init  baud=%u  TX=GPIO%u  RX=GPIO%u  DE=GPIO%u\n",
                      cfg.rtu_baud, cfg.rtu_tx_pin, cfg.rtu_rx_pin, cfg.rtu_de_pin);
    }
    return true;
}

void modbus_rtu_update()
{
    GatewayConfig &cfg = config_get();
    if (cfg.rs485_mode != RS485_MODE_MODBUS_RTU) return;
    if (!s_rtu) return;

    // eModbus runs its own FreeRTOS task — no task() call needed here.

    if (s_pending) return;
    if (cfg.rtu_slave_count == 0) return;

    uint32_t now = millis();
    if (now - s_last_poll < cfg.rtu_poll_ms) return;

    // Advance to next slave in round-robin.
    s_slave_idx = (s_slave_idx + 1) % cfg.rtu_slave_count;
    uint8_t slave_addr = cfg.rtu_slave_ids[s_slave_idx];

    uint16_t count = min((uint16_t)cfg.rtu_reg_count,
                         (uint16_t)GATEWAY_REGS_PER_SLAVE);

    uint32_t token = make_token(slave_addr);
    Error err = s_rtu->addRequest(token, slave_addr,
                                  READ_HOLD_REGISTER,
                                  cfg.rtu_reg_start, count);
    if (err == SUCCESS) {
        s_pending   = true;
        s_last_poll = now;
    } else {
        ModbusError me(err);
        Serial.printf("[RTU] Failed to queue poll for slave %u: %s\n",
                      slave_addr, (const char *)me);
    }
}
