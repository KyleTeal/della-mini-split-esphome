# Della Motto Hardware Reference

## Stock WiFi Module

**Model:** TYAUX_J  
**FCC ID:** 2ANDL-TYAUX-J  
**Form Factor:** USB-A mechanical shell (NOT actual USB!)

### CRITICAL WARNING

The Della "USB" port uses **12V power**, not 5V:

- **DO NOT** plug the stock dongle into a regular USB host (5V will undervolt it)
- **DO NOT** plug regular USB devices into the Della's port (12V will destroy them)

### Pinout

| Pin | Function | Voltage |
|-----|----------|---------|
| VIN | Power | 12V DC |
| GND | Ground | - |
| TX | UART TX | 3.3V TTL |
| RX | UART RX | 3.3V TTL |

---

## UART Protocol

**Confirmed via Saleae Logic 2 captures (2026-04-19)**

| Parameter | Value |
|-----------|-------|
| **Baud Rate** | 4800 |
| **Data Bits** | 8 |
| **Parity** | Even |
| **Stop Bits** | 1 |
| **Logic Level** | 3.3V TTL |
| **Protocol** | AUX HVAC |

### Saleae Logic 2 Settings

```
Analyzer: Async Serial
Input Channel: CH4 (or CH5)
Bit Rate: 4800
Bits per Frame: 8
Stop Bits: 1
Parity: Even
Significant Bit: LSB
Signal Inversion: Non-inverted
```

---

## ESP32 Wiring

### Recommended GPIO Pins

| ESP32 | Della Port | Notes |
|-------|------------|-------|
| GND | GND | Common ground |
| GPIO16 | TX (3.3V) | ESP RX ← Della TX |
| GPIO17 | RX (3.3V) | ESP TX → Della RX |
| VIN | - | Power ESP separately |

### Power Options

1. **Separate 5V supply** (recommended for development)
2. **12V→5V buck converter** from Della VIN pad (production)

**DO NOT** connect ESP32 directly to 12V VIN pad!

---

## PCB Reference

The stock TYAUX_J dongle contains:
- Tuya MCU (likely BK7231)
- 12V to 3.3V regulator
- Status LEDs
- USB-A mechanical connector (for power/UART passthrough)

For replacement, use any ESP8266/ESP32 with:
- 3.3V UART
- Separate power (5V or regulated from 12V)

---

## Protocol Reference

The Della Motto uses the **AUX HVAC Protocol**:
- https://github.com/GrKoR/AUX_HVAC_Protocol
- https://github.com/GrKoR/esphome_aux_ac_component

### Ping Packet (verified)

```
TX: BB 00 01 80 00 00 02 00 04 01 [CRC16]
RX: BB 00 01 00 00 00 00 00 43 FF
```

Both captured packets match the AUX protocol exactly.
