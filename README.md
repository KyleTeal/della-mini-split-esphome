# Della Motto ESPHome Integration

ESPHome custom component for Della Motto Series mini split heat pumps using the AUX HVAC protocol.

## Features

- Full climate control (heat, cool, dry, fan, auto)
- Fan speeds: auto, low, medium, high, turbo, mute
- Temperature: 16-32°C
- Vertical louver (swing + 6 fixed positions)
- Horizontal louver (swing/off)
- Display on/off
- Health/ionizer on/off
- Sleep modes (normal, elderly, child)
- Temperature sensors (indoor, outdoor, pipe temps, compressor)
- Inverter power percentage
- Defrost state

## Hardware

**ESP32-S3** (Waveshare ESP32-S3-Zero or similar)

### Wiring

| ESP32-S3 | Della "USB" Port | Notes |
|----------|------------------|-------|
| GND | GND | Common ground |
| GPIO43 | D- (TX) | ESP TX → AC RX |
| GPIO44 | D+ (RX) | AC TX → ESP RX |
| 5V | - | Power via buck converter from 12V |

**Warning:** The Della "USB" port provides **12V**, not 5V. Use a buck converter.

See [docs/HARDWARE.md](docs/HARDWARE.md) for detailed wiring and PCB info.

## Installation

1. Copy the `esphome/components/della_minisplit` folder to your ESPHome config directory
2. Copy `esphome/example.yaml` and customize for your setup
3. Create `secrets.yaml` with your WiFi credentials (see `secrets.yaml.example`)
4. Flash to your ESP32-S3

### Example Configuration

```yaml
external_components:
  - source:
      type: local
      path: components

uart:
  tx_pin: GPIO43
  rx_pin: GPIO44
  baud_rate: 4800
  parity: EVEN

della_minisplit:
  name: "Della Mini Split"
  indoor_temperature:
    name: "Indoor Temp"
  outdoor_temperature:
    name: "Outdoor Temp"
  display_switch:
    name: "Display"
  vlouver_select:
    name: "Vertical Louver"
```

See `esphome/example.yaml` for a complete configuration.

## Protocol

| Parameter | Value |
|-----------|-------|
| Baud Rate | 4800 |
| Data Bits | 8 |
| Parity | Even |
| Stop Bits | 1 |
| Header | 0xBB |
| Checksum | CRC16 |

Based on the [AUX HVAC Protocol](https://github.com/GrKoR/AUX_HVAC_Protocol).

## Files

```
esphome/
├── components/della_minisplit/   # Custom component
│   ├── __init__.py               # ESPHome schema
│   ├── della_minisplit.h         # Header
│   └── della_minisplit.cpp       # Implementation
├── example.yaml                  # Basic example config
├── example-debug.yaml            # Debug config (all sensors)
├── uart-sniffer.yaml             # UART sniffer tool
└── secrets.yaml.example          # Secrets template
docs/
├── HARDWARE.md                   # Hardware/wiring details
├── PROTOCOL.md                   # Protocol documentation
└── REFERENCES.md                 # Reference links
images/                           # Photos and diagrams
tools/                            # Utilities
```

## Target Unit

- **Model:** Della Motto Series, 12,000 BTU, 115V
- **Protocol:** AUX HVAC (4800 8E1)
- **Stock WiFi:** TYAUX_J (Tuya-based)

## Credits

- [GrKoR](https://github.com/GrKoR) - AUX HVAC Protocol documentation
- [esphome_aux_ac_component](https://github.com/GrKoR/esphome_aux_ac_component) - Reference implementation

---

<a href="https://www.buymeacoffee.com/kyleteal" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me A Coffee" style="height: 60px !important;width: 217px !important;" ></a>
