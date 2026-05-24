# Della Motto Serial Protocol Reference

**CONFIRMED: Della Motto uses the AUX HVAC Protocol!**

Protocol documentation verified via Saleae Logic 2 captures (2026-04-19).

## Protocol Identification

The Della Motto mini-split uses the **AUX HVAC Protocol**, documented at:
- Protocol spec: https://github.com/GrKoR/AUX_HVAC_Protocol
- ESPHome component: https://github.com/GrKoR/esphome_aux_ac_component

This means **no custom ESPHome component is needed** - use the existing `aux_ac` component!

---

## Serial Config

```
Baud:   4800
Data:   8 bits
Parity: Even (8E1)
Stop:   1 bit
Logic:  3.3V TTL (module accepts 12V power, UART is 3.3V)
```

---

## Verification Evidence

### Ping Packet Match (Exact)
```
AUX documented: BB 00 01 00 00 00 00 00 43 FF
Della captured: BB 00 01 00 00 00 00 00 43 FF
              ✓ EXACT MATCH
```

### Header Structure Match
| Byte | AUX Protocol | Della Captured | Match |
|------|--------------|----------------|-------|
| 0 | START = 0xBB | 0xBB | ✓ |
| 1 | Always 0x00 | 0x00 | ✓ |
| 2 | TYPE (packet type) | 0x01, 0x06, 0x07 | ✓ |
| 3 | 0x80=WiFi→AC, 0x00=AC→WiFi | 0x80 / 0x00 | ✓ |
| 4 | 0x00 or 0x01 | 0x00 / 0x01 | ✓ |
| 5 | Always 0x00 | 0x00 | ✓ |
| 6 | LEN (body length) | Matches body | ✓ |
| 7 | Always 0x00 | 0x00 | ✓ |

### Packet Types Match
| Type | AUX Description | Della Observed |
|------|-----------------|----------------|
| 0x01 | Ping (bidirectional) | ✓ Ch4 & Ch5 |
| 0x06 | Command (WiFi → AC) | ✓ Ch5 |
| 0x07 | Status (AC → WiFi) | ✓ Ch4 |

---

## ESPHome Configuration

Use the existing `aux_ac` component:

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/GrKoR/esphome_aux_ac_component

uart:
  tx_pin: GPIO1  # Or your chosen pins
  rx_pin: GPIO3
  baud_rate: 4800
  data_bits: 8
  parity: EVEN
  stop_bits: 1

logger:
  baud_rate: 0  # Disable UART logging

climate:
  - platform: aux_ac
    name: "Della Motto"
    indoor_temperature:
      name: "Della Indoor Temp"
    outdoor_temperature:
      name: "Della Outdoor Temp"
    supported_modes:
      - HEAT_COOL
      - COOL
      - HEAT
      - DRY
      - FAN_ONLY
    supported_swing_modes:
      - VERTICAL
      - HORIZONTAL
      - BOTH
```

---

## Captured Packet Examples

### Channel 4: HVAC → WiFi Module

**Ping Response (10 bytes):**
```
BB 00 01 00 00 00 00 00 43 FF
│  │  │  │              └─┴─ CRC16
│  │  │  └───────────────── wifi=0x00 (from AC)
│  │  └──────────────────── TYPE=0x01 (Ping)
│  └─────────────────────── Always 0x00
└────────────────────────── START byte
```

**Status Response (25 bytes, TYPE=0x07, LEN=0x0F):**
```
BB 00 07 00 00 00 0F 00 01 10 50 0A 93 60 80 82 00 00 20 00 10 00 07 93 01
```

**Full Status (35 bytes, TYPE=0x07, LEN=0x19):**
```
BB 00 07 00 00 00 19 00 01 20 E0 9D 00 01 28 33 37 37 37 64 27 26 3F 39 00 00 52 7D 00 00 00 01 00 F3 93
```
- Contains ASCII "3777" at bytes 15-18 (model identifier)

### Channel 5: WiFi Module → HVAC

**Command Packets (12 bytes each, TYPE=0x06, LEN=0x02):**
```
BB 00 06 80 01 00 02 00 10 01 2B 7E  (CMD=0x10)
BB 00 06 80 00 00 02 00 20 01 1C 7E  (CMD=0x20)
```

**Ping Response (12 bytes, TYPE=0x01, LEN=0x02):**
```
BB 00 01 80 00 00 02 00 04 01 3D 7E
```

---

## Supported Brands (AUX OEM)

Della is likely manufactured by AUX or an AUX OEM partner. Known compatible brands:
- AUX, Ballu, Centek, Hyundai, IGC, Kentatsu
- LGen, Neoclima, Pioneer (pre-2016), Roda
- Rovex, Royal Clima, SAKATA, Timberk, Zanussi

---

## Comparison with Other Protocols

| Feature | AUX Protocol | GREE | Pioneer WYT |
|---------|--------------|------|-------------|
| Baud | **4800** | 4800 | 9600 |
| Header | **0xBB** | 0x7E 0x7E | 0xBB |
| Checksum | **CRC16** | Sum mod 256 | XOR |
| Della Match | **✓ YES** | ✗ No | ✗ No |

---

## References

- **AUX Protocol Documentation:** https://github.com/GrKoR/AUX_HVAC_Protocol
- **AUX ESPHome Component:** https://github.com/GrKoR/esphome_aux_ac_component
- **Telegram Chat:** https://t.me/aux_ac
- **Tested Models List:** https://github.com/GrKoR/esphome_aux_ac_component/blob/master/docs/TESTED_MODELS.md
