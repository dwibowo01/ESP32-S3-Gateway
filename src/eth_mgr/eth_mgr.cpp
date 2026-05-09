/**
 * eth_mgr.cpp
 *
 * Initialises the W5500 Ethernet controller over a dedicated SPI bus.
 *
 * The arduino-libraries/Ethernet library is used.  Its Ethernet.init()
 * call sets the chip-select pin; the SPI bus itself is configured via
 * SPI.begin() with explicit pin assignments for the ESP32-S3.
 *
 * DHCP is used by default (cfg.eth_ip all-zero).  Set cfg.eth_ip to a
 * non-zero value to use a static address instead.
 */

#include "eth_mgr.h"
#include "../config/config.h"
#include "../defs.h"
#include <SPI.h>
#include <Ethernet.h>

// ---------------------------------------------------------------------------
// MAC address – unique per device in production; change the last byte if
// deploying multiple units on the same LAN.
// ---------------------------------------------------------------------------
static const uint8_t k_mac[6] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };

static bool s_up = false;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

/** Toggle the W5500 RST pin low then high to perform a hardware reset. */
static void hw_reset()
{
#if ETH_RST_PIN >= 0
    pinMode(ETH_RST_PIN, OUTPUT);
    digitalWrite(ETH_RST_PIN, LOW);
    delay(10);
    digitalWrite(ETH_RST_PIN, HIGH);
    delay(150);   // W5500 datasheet: min 150 ms after reset before SPI access
#endif
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

bool eth_init()
{
    GatewayConfig &cfg = config_get();

    // Hardware reset the W5500
    hw_reset();

    // Bring up SPI on the custom ESP32-S3 pins
    SPI.begin(ETH_SCK_PIN, ETH_MISO_PIN, ETH_MOSI_PIN, ETH_CS_PIN);

    // Tell the Ethernet library which pin is chip-select
    Ethernet.init(ETH_CS_PIN);

    // Check whether the W5500 is present (returns non-zero hardware version)
    if (Ethernet.hardwareStatus() == EthernetNoHardware) {
        Serial.println("[ETH] ERROR: W5500 not found – check SPI wiring");
        s_up = false;
        return false;
    }

    // Determine if a static IP is configured (any non-zero byte = static)
    bool use_dhcp = (cfg.eth_ip[0] == 0 && cfg.eth_ip[1] == 0 &&
                     cfg.eth_ip[2] == 0 && cfg.eth_ip[3] == 0);

    if (use_dhcp) {
        Serial.println("[ETH] Starting DHCP...");
        int result = Ethernet.begin(const_cast<uint8_t *>(k_mac), 10000, 4000);
        if (result == 0) {
            Serial.println("[ETH] DHCP failed");
            // Try with link-local fallback (169.254.x.x) if the chip answered
            if (Ethernet.linkStatus() == LinkON) {
                Serial.println("[ETH] Link up but no DHCP – check DHCP server");
            }
            s_up = false;
            return false;
        }
    } else {
        IPAddress ip     (cfg.eth_ip[0],      cfg.eth_ip[1],      cfg.eth_ip[2],      cfg.eth_ip[3]);
        IPAddress subnet (cfg.eth_subnet[0],  cfg.eth_subnet[1],  cfg.eth_subnet[2],  cfg.eth_subnet[3]);
        IPAddress gateway(cfg.eth_gateway[0], cfg.eth_gateway[1], cfg.eth_gateway[2], cfg.eth_gateway[3]);
        IPAddress dns    (cfg.eth_dns[0],     cfg.eth_dns[1],     cfg.eth_dns[2],     cfg.eth_dns[3]);
        Ethernet.begin(const_cast<uint8_t *>(k_mac), ip, dns, gateway, subnet);
    }

    s_up = true;
    Serial.printf("[ETH] W5500 ready  IP: %s\n",
                  Ethernet.localIP().toString().c_str());
    return true;
}

bool eth_is_up()
{
    return s_up;
}

String eth_get_ip()
{
    if (!s_up) return "0.0.0.0";
    return Ethernet.localIP().toString();
}
