# ESP32-S3 Multi-Protocol Gateway

A firmware for the **ESP32-S3-DevKitM-1** that bridges **Modbus RTU** (RS-485) or **NMEA 0183** instruments to **Modbus TCP**, **Modbus UDP**, and **NMEA 2000 (CAN bus)**.  
A built-in web UI (served over WiFi) allows full runtime configuration without reflashing.

---

## Table of Contents

1. [Features](#features)
2. [Hardware Requirements](#hardware-requirements)
3. [Pin Assignments](#pin-assignments)
4. [First Boot & WiFi Setup](#first-boot--wifi-setup)
5. [Web Configuration UI](#web-configuration-ui)
6. [Configuration Reference](#configuration-reference)
   - [WiFi](#wifi)
   - [RS-485 Mode](#rs-485-mode)
   - [Modbus RTU Master](#modbus-rtu-master)
   - [NMEA 0183 Listener](#nmea-0183-listener)
   - [Modbus TCP Server](#modbus-tcp-server)
   - [UDP Broadcast](#udp-broadcast)
   - [NMEA 2000 Forwarding](#nmea-2000-forwarding)
   - [Ethernet (W5500)](#ethernet-w5500)
7. [Modbus TCP – Register Map](#modbus-tcp--register-map)
8. [UDP Broadcast – Payload Format](#udp-broadcast--payload-format)
9. [NMEA 2000 PGNs Transmitted](#nmea-2000-pgns-transmitted)
10. [Building & Flashing](#building--flashing)
11. [Serial Monitor & Diagnostics](#serial-monitor--diagnostics)
12. [Factory Reset](#factory-reset)

---

## Features

| Feature | Details |
|---------|---------|
| RS-485 input | Modbus RTU master **or** NMEA 0183 listener (selectable) |
| Modbus TCP server | FC 03 / FC 04 – up to 4 simultaneous clients via W5500 Ethernet |
| UDP broadcast | JSON register snapshot sent periodically via W5500 Ethernet |
| NMEA 2000 output | PGN 127250 (Heading), 128267 (Depth), 128259 (Speed), 129025 (Position) |
| Web UI | Full configuration + live register monitor at `http://<ip>/` |
| Persistent config | All settings stored in ESP32 NVS; survive power cycles |
| Dual network | WiFi for web monitoring, W5500 Ethernet for Modbus TCP/UDP |

---

## Hardware Requirements

- **ESP32-S3-DevKitM-1** (or compatible ESP32-S3 board)
- **W5500 SPI Ethernet module** – for Modbus TCP and UDP
- **ISO-1050 (or similar) CAN transceiver** – for NMEA 2000 output
- **RS-485 transceiver** – MAX485 or equivalent, with hardware-automatic DE/RE switching recommended

---

## Pin Assignments

### W5500 Ethernet (SPI)

| W5500 Pin | ESP32-S3 GPIO | Notes |
|-----------|---------------|-------|
| CS / SS   | GPIO **10**   | Chip select |
| MOSI      | GPIO **11**   | SPI data out |
| MISO      | GPIO **13**   | SPI data in |
| SCK       | GPIO **12**   | SPI clock |
| RST       | GPIO **9**    | Active-low reset |
| VCC       | 3.3 V         | |
| GND       | GND           | |

### CAN Bus / NMEA 2000 (TWAI)

| Signal | ESP32-S3 GPIO |
|--------|---------------|
| CAN TX | GPIO **17**   |
| CAN RX | GPIO **18**   |

Connect to an **ISO-1050** or equivalent isolated CAN transceiver (CANH / CANL to the NMEA 2000 backbone).

### RS-485 (UART1)

| Signal | ESP32-S3 GPIO | Notes |
|--------|---------------|-------|
| TX / DI | GPIO **39**  | To RS-485 transceiver DI |
| RX / RO | GPIO **40**  | From RS-485 transceiver RO |
| DE / RE | Hardware auto | No GPIO needed if transceiver handles switching automatically |

> **Note:** If your RS-485 transceiver requires a software-controlled DE/RE pin,  
> set `rtu_de_pin` to the GPIO number via the web UI (0–254).  
> The default value **255 (0xFF)** means "not wired / hardware automatic".

---

## First Boot & WiFi Setup

On first boot (or after a factory reset), no WiFi credentials are stored.  
The gateway starts a **soft access point**:

| Parameter | Value |
|-----------|-------|
| SSID      | `ESP32-Gateway` |
| Password  | `config1234` |
| Web UI    | `http://192.168.4.1` |

1. Connect your phone or laptop to the `ESP32-Gateway` WiFi network.
2. Open a browser and go to `http://192.168.4.1`.
3. Enter your WiFi SSID and password in the **WiFi** section and press **Save**.
4. The device will reboot and connect to your network. The new IP address will be printed on the serial monitor.

---

## Web Configuration UI

Access the UI at `http://<gateway-ip>/` (port 80).

The page is divided into sections matching each feature. After editing, press **Save & Apply** to persist the configuration to NVS. The device does **not** reboot automatically — settings take effect on the next power cycle or manual reboot, except WiFi which reconnects immediately.

A **live register monitor** at the bottom of the page shows the current values of all polled Modbus registers, updated every 2 seconds.

### REST API

The web server also exposes a JSON REST API:

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/config` | GET | Returns the full configuration as JSON |
| `/api/config` | POST | Accepts a JSON body to update configuration |
| `/api/regs` | GET | Returns a snapshot of all register values |
| `/api/reset` | POST | Resets configuration to factory defaults |

---

## Configuration Reference

All settings are stored in NVS and editable via the web UI.

### WiFi

| Field | Default | Description |
|-------|---------|-------------|
| `wifi_ssid` | _(blank)_ | SSID of the network to join. Blank = start soft-AP |
| `wifi_pass` | _(blank)_ | WiFi password |

### RS-485 Mode

| Field | Default | Description |
|-------|---------|-------------|
| `rs485_mode` | `0` | `0` = Modbus RTU master, `1` = NMEA 0183 listener |

Both modes share the same GPIO pins (TX=39, RX=40).

### Modbus RTU Master

Active when `rs485_mode = 0`.

| Field | Default | Description |
|-------|---------|-------------|
| `rtu_baud` | 9600 | Serial baud rate |
| `rtu_tx_pin` | 39 | UART TX GPIO |
| `rtu_rx_pin` | 40 | UART RX GPIO |
| `rtu_de_pin` | 255 | DE/RE GPIO; 255 = hardware automatic |
| `rtu_slave_ids` | `[1]` | Array of Modbus slave IDs to poll (max 8) |
| `rtu_slave_count` | 1 | Number of slaves in the array |
| `rtu_reg_start` | 0 | First holding-register address to read (0-based) |
| `rtu_reg_count` | 16 | Number of consecutive registers to read (max 64) |
| `rtu_poll_ms` | 1000 | Poll interval per slave (milliseconds) |

### NMEA 0183 Listener

Active when `rs485_mode = 1`. Reads NMEA 0183 sentences from the RS-485 port.

| Field | Default | Description |
|-------|---------|-------------|
| `nmea_baud` | 4800 | Serial baud rate |
| `nmea_udp_raw_enabled` | false | Broadcast raw NMEA sentences over UDP |
| `nmea_udp_raw_port` | 10110 | UDP port for raw NMEA sentences |

### Modbus TCP Server

Serves on the **W5500 Ethernet** interface (not WiFi).

| Field | Default | Description |
|-------|---------|-------------|
| `tcp_port` | 502 | Listening TCP port |

Supports up to **4 simultaneous clients**. Function codes **FC 03** and **FC 04** are supported (see [Register Map](#modbus-tcp--register-map)).

### UDP Broadcast

Sent periodically from the **W5500 Ethernet** interface to `255.255.255.255`.

| Field | Default | Description |
|-------|---------|-------------|
| `udp_port` | 1502 | Destination UDP port |
| `udp_interval_ms` | 2000 | Broadcast interval (milliseconds) |

### NMEA 2000 Forwarding

Reads values from the Modbus register map and transmits NMEA 2000 PGNs over the CAN bus.

| Field | Default | Description |
|-------|---------|-------------|
| `n2k_enabled` | true | Master enable |
| `n2k_src_slave` | 1 | Slave ID to read source data from |
| `n2k_heading_reg` | 0 | Register index for heading (unit: 0.1 °) |
| `n2k_depth_reg` | 1 | Register index for water depth (unit: cm) |
| `n2k_speed_reg` | 2 | Register index for speed (unit: 0.01 kn) |
| `n2k_lat_int_reg` | 3 | Register index for latitude integer degrees (signed) |
| `n2k_lat_frac_reg` | 4 | Register index for latitude fractional part × 10000 |
| `n2k_lon_int_reg` | 5 | Register index for longitude integer degrees (signed) |
| `n2k_lon_frac_reg` | 6 | Register index for longitude fractional part × 10000 |
| `n2k_interval_ms` | 1000 | NMEA 2000 transmit interval (milliseconds) |

**Register units:**
- Heading: raw value `×0.1` = degrees (e.g., `1234` → `123.4°`)
- Depth: raw value `×0.01` = metres (e.g., `550` → `5.50 m`)
- Speed: raw value `×0.01` = knots (e.g., `650` → `6.50 kn`)
- Position: `lat = lat_int + lat_frac / 10000` degrees (e.g., `lat_int=-6`, `lat_frac=1234` → `-6.1234°`)

### Ethernet (W5500)

| Field | Default | Description |
|-------|---------|-------------|
| `eth_ip` | `0.0.0.0` | Static IP address; all-zero = use DHCP |
| `eth_subnet` | `0.0.0.0` | Subnet mask (only used with static IP) |
| `eth_gateway` | `0.0.0.0` | Default gateway (only used with static IP) |
| `eth_dns` | `0.0.0.0` | DNS server (only used with static IP) |

> DHCP is used by default. To assign a static IP, set all four fields to non-zero values.

---

## Modbus TCP – Register Map

The gateway exposes a flat register space addressable by standard Modbus TCP clients.

### Addressing schemes

**Scheme 1 – Unit ID routing** (recommended):  
Set the Modbus Unit ID in your client to the RS-485 slave ID (1–8).  
The register address in the PDU is then a 0-based offset into that slave's block (0–63).

**Scheme 2 – Flat address space**:  
With Unit ID = `0x00` or `0xFF`, use a flat address:
```
address = (slave_id - 1) × 64 + register_index
```

### Supported Function Codes

| FC | Name | Behaviour |
|----|------|-----------|
| 03 | Read Holding Registers | Returns cached register values |
| 04 | Read Input Registers | Identical to FC 03 (same data) |

All other function codes return exception `0x01` (Illegal Function).

---

## UDP Broadcast – Payload Format

The gateway broadcasts a JSON payload to `255.255.255.255` on the configured UDP port:

```json
{
  "ts": 123456,
  "slaves": [
    {
      "id": 1,
      "valid": true,
      "regs": [1234, 550, 650, 0, 0, 0, 0, ...]
    },
    {
      "id": 2,
      "valid": false,
      "regs": [0, 0, 0, ...]
    }
  ]
}
```

| Field | Description |
|-------|-------------|
| `ts` | `millis()` timestamp on the ESP32 (ms since boot) |
| `slaves[].id` | Modbus slave ID |
| `slaves[].valid` | `true` if at least one successful poll has completed |
| `slaves[].regs` | Array of register values (length = `rtu_reg_count`) |

---

## NMEA 2000 PGNs Transmitted

| PGN | Name | Source register(s) |
|-----|------|--------------------|
| 127250 | Vessel Heading | `n2k_heading_reg` |
| 128267 | Water Depth | `n2k_depth_reg` |
| 128259 | Speed Through Water | `n2k_speed_reg` |
| 129025 | Position Rapid Update | `n2k_lat_int_reg`, `n2k_lat_frac_reg`, `n2k_lon_int_reg`, `n2k_lon_frac_reg` |

PGNs are only transmitted when the source slave data is **valid** (i.e., at least one successful poll).

---

## Building & Flashing

### Prerequisites

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)

### Build

```bash
cd ESP32-S3-GATEWAY
pio run
```

### Upload

Connect the ESP32-S3 via USB and run:

```bash
pio run --target upload
```

Or use the **PlatformIO: Upload** button in VS Code.

### Libraries (auto-installed by PlatformIO)

| Library | Purpose |
|---------|---------|
| `ttlappalainen/NMEA2000` | NMEA 2000 core |
| `sergei/NMEA2000_esp32_twai` | ESP32-S3 TWAI (CAN) driver |
| `eModbus/eModbus` | Modbus RTU master |
| `bblanchon/ArduinoJson` | JSON serialisation |
| `arduino-libraries/Ethernet` | W5500 SPI Ethernet |

---

## Serial Monitor & Diagnostics

Connect at **115200 baud**. The gateway logs each subsystem with a tag prefix:

| Prefix | Module |
|--------|--------|
| `[MAIN]` | Startup sequence |
| `[WIFI]` | WiFi connection / soft-AP |
| `[ETH]`  | W5500 Ethernet initialisation and IP |
| `[RTU]`  | Modbus RTU polling |
| `[TCP]`  | Modbus TCP client connections |
| `[UDP]`  | UDP broadcast |
| `[CAN]`  | CAN bus / NMEA 2000 receive |
| `[N2K-FWD]` | NMEA 2000 PGN transmit |
| `[CFG]`  | NVS configuration load/save |

Example startup output:
```
[MAIN] ESP32-S3 Modbus Gateway starting...
[CFG]  Loaded config from NVS
[WIFI] Connected  IP: 192.168.1.55
[ETH]  W5500 ready  IP: 192.168.1.56
[RTU]  Init  baud=9600  TX=GPIO39  RX=GPIO40  DE=auto (hardware)
[TCP]  Modbus TCP server listening on port 502
[UDP]  Broadcast on port 1502 every 2000 ms
[MAIN] Ready – web UI at http://192.168.1.55
[MAIN] Ethernet IP: 192.168.1.56
```

---

## Factory Reset

**Via web UI:** Open `http://<gateway-ip>/` and click **Reset to Defaults**.

**Via REST API:**
```bash
curl -X POST http://<gateway-ip>/api/reset
```

**Via hardware:** Hold the ESP32-S3 BOOT button during power-on — this does not reset NVS; use one of the methods above.

After a factory reset, all settings return to defaults and the device starts in soft-AP mode (`ESP32-Gateway` / `config1234`).
