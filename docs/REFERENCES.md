# References & Resources

## Primary References (CONFIRMED MATCH)

### AUX HVAC Protocol - DELLA USES THIS!
- **Protocol Specification:** https://github.com/GrKoR/AUX_HVAC_Protocol
- **ESPHome Component:** https://github.com/GrKoR/esphome_aux_ac_component
- **Tested Models:** https://github.com/GrKoR/esphome_aux_ac_component/blob/master/docs/TESTED_MODELS.md
- **Telegram Support:** https://t.me/aux_ac

Della Motto was verified to use the AUX protocol on 2026-04-19 via Saleae Logic 2 captures.
The ping packet `BB 00 01 00 00 00 00 00 43 FF` is an **exact match**.

## Related Protocols (Not Used by Della)

### Pioneer WYT / TCL Protocol
- https://github.com/SwiCago/HeatPump
- https://github.com/esphome/esphome/tree/dev/esphome/components/mitsubishi_itp
- Uses 0xBB header but at 9600 baud with XOR checksum

### GREE Protocol
- https://github.com/GrKoR/gree-hvac-protocol
- https://github.com/bekmansurov/gree-hvac-protocol
- https://github.com/tomikaa87/gree-remote
- Uses 0x7E 0x7E header at 4800 baud

## ESPHome Documentation

- **External Components:** https://esphome.io/components/external_components.html
- **UART Component:** https://esphome.io/components/uart.html
- **Climate Component:** https://esphome.io/components/climate/index.html

## Tuya / TYAUX Module

The Della Motto comes with a TYAUX_J module which:
- Accepts 12V power input
- Outputs 3.3V TTL UART
- Can be replaced with ESP8266/ESP32 running ESPHome + aux_ac

## Capture Tools

- **Saleae Logic 2:** https://www.saleae.com/
- **Async Serial Decoder Settings:** 4800 baud, 8E1, non-inverted

## OEM Relationships

Della appears to be an OEM product from the AUX manufacturing ecosystem. 
Other brands using the same protocol include:
AUX, Ballu, Centek, Hyundai, IGC, Kentatsu, LGen, Neoclima, 
Pioneer (pre-2016), Roda, Rovex, Royal Clima, SAKATA, Timberk, Zanussi
