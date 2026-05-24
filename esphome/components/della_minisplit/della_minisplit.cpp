// Della Motto Mini Split ESPHome Component
// Protocol: AUX HVAC (4800 8E1, 0xBB header, CRC16)
// Reference: https://github.com/GrKoR/AUX_HVAC_Protocol
//            https://github.com/GrKoR/esphome_aux_ac_component

#include "della_minisplit.h"
#include "esphome/core/log.h"

namespace esphome {
namespace della_minisplit {

static const char *const TAG = "della_minisplit";

void DellaMinisplit::setup() {
  ESP_LOGI(TAG, "Della Motto Mini Split Controller Started");
  ESP_LOGI(TAG, "Protocol: AUX HVAC (4800 8E1, CRC16)");
  
  // Set initial state so entity appears in HA
  this->mode = climate::CLIMATE_MODE_OFF;
  this->target_temperature = 24;
  this->current_temperature = NAN;
  this->publish_state();
  
  // Initialize timing
  this->last_ping_ = millis();
  this->last_status_request_ = 0;  // Force immediate status request
  
  // Send initial ping and status request immediately
  this->send_ping_();
  delay(100);  // Small delay between packets
  this->send_status_request_();
}

void DellaMinisplit::dump_config() {
  ESP_LOGCONFIG(TAG, "Della Motto Mini Split:");
  ESP_LOGCONFIG(TAG, "  Protocol: AUX HVAC (4800 8E1, CRC16)");
  ESP_LOGCONFIG(TAG, "  Reference: https://github.com/GrKoR/AUX_HVAC_Protocol");
  this->check_uart_settings(4800, 1, uart::UART_CONFIG_PARITY_EVEN, 8);
  this->dump_traits_(TAG);
}

void DellaMinisplit::loop() {
  uint32_t now = millis();
  
  // Aggressive status requests until initial sync (every 500ms)
  if (!this->state_synced_) {
    if (now - this->last_status_request_ >= 500) {
      this->send_status_request_();
      this->last_status_request_ = now;
    }
  }
  
  // Send periodic ping to maintain communication
  if (now - this->last_ping_ >= PING_INTERVAL) {
    this->send_ping_();
    this->last_ping_ = now;
  }
  
  // Poll status every 5 seconds after sync (to catch remote control changes)
  if (this->state_synced_ && (now - this->last_status_request_ >= 5000)) {
    this->send_status_request_();
    this->last_status_request_ = now;
  }
  
  // Send pending command after cooldown
  if (this->command_pending_ && (now - this->last_command_) >= COMMAND_COOLDOWN) {
    this->send_command_();
    this->command_pending_ = false;
    this->last_command_ = now;
  }
  
  // Read incoming data
  while (this->available()) {
    uint8_t byte;
    this->read_byte(&byte);
    
    // Sync to start byte
    if (this->rx_index_ == 0 && byte != AUX_START_BYTE) {
      continue;
    }
    
    this->rx_buffer_[this->rx_index_++] = byte;
    this->last_rx_time_ = now;
    
    // Check if we have header
    if (this->rx_index_ >= AUX_HEADER_SIZE) {
      uint8_t body_len = this->rx_buffer_[6];
      size_t expected = AUX_HEADER_SIZE + body_len + AUX_CRC_SIZE;
      
      // Sanity check
      if (expected > sizeof(this->rx_buffer_)) {
        ESP_LOGW(TAG, "Invalid body length %d, resetting", body_len);
        this->rx_index_ = 0;
        continue;
      }
      
      // Complete packet received
      if (this->rx_index_ >= expected) {
        this->process_packet_(this->rx_buffer_, this->rx_index_);
        this->rx_index_ = 0;
      }
    }
    
    // Buffer overflow protection
    if (this->rx_index_ >= sizeof(this->rx_buffer_)) {
      ESP_LOGW(TAG, "RX buffer overflow");
      this->rx_index_ = 0;
    }
  }
  
  // Timeout handling
  if (this->rx_index_ > 0 && (now - this->last_rx_time_) > RX_TIMEOUT) {
    ESP_LOGD(TAG, "RX timeout, discarding %d bytes", this->rx_index_);
    this->rx_index_ = 0;
  }
}

uint16_t DellaMinisplit::calculate_crc16_(const uint8_t *data, size_t len) {
  // AUX CRC16: sum of 16-bit words, fold overflow, invert
  uint32_t crc = 0;
  for (size_t i = 0; i < len; i += 2) {
    uint16_t word = data[i] << 8;
    if (i + 1 < len) {
      word |= data[i + 1];
    }
    crc += word;
  }
  // Fold overflow
  while (crc > 0xFFFF) {
    crc = (crc & 0xFFFF) + (crc >> 16);
  }
  return (~crc) & 0xFFFF;
}

bool DellaMinisplit::verify_crc_(const uint8_t *data, size_t len) {
  if (len < AUX_CRC_SIZE) return false;
  uint16_t received = (data[len - 2] << 8) | data[len - 1];
  uint16_t calculated = this->calculate_crc16_(data, len - AUX_CRC_SIZE);
  return received == calculated;
}

std::string DellaMinisplit::hex_string_(uint8_t *buf, size_t len) {
  char hex[400];
  size_t pos = 0;
  for (size_t i = 0; i < len && pos < sizeof(hex) - 4; i++) {
    pos += snprintf(hex + pos, sizeof(hex) - pos, "%02X ", buf[i]);
  }
  return std::string(hex);
}

void DellaMinisplit::send_ping_() {
  // AUX Ping packet: BB 00 01 80 00 00 02 00 [body 2B] [CRC 2B]
  // Total 12 bytes
  uint8_t packet[12] = {
    AUX_START_BYTE,   // 0: Start
    0x00,             // 1: Always 0
    AUX_TYPE_PING,    // 2: Type = Ping
    AUX_DIR_TO_AC,    // 3: Direction = WiFi -> AC
    0x00,             // 4: ?
    0x00,             // 5: Always 0
    0x02,             // 6: Body length
    0x00,             // 7: Always 0
    0x04,             // 8: Body byte 0 (ping sub-cmd)
    0x01,             // 9: Body byte 1
    0x00,             // 10: CRC high
    0x00,             // 11: CRC low
  };
  
  uint16_t crc = this->calculate_crc16_(packet, 10);
  packet[10] = (crc >> 8) & 0xFF;
  packet[11] = crc & 0xFF;
  
  this->write_array(packet, sizeof(packet));
  this->flush();
  
  this->tx_count_++;
  if (this->packets_tx_sensor_) this->packets_tx_sensor_->publish_state(this->tx_count_);
  if (this->last_tx_sensor_) this->last_tx_sensor_->publish_state(this->hex_string_(packet, sizeof(packet)));
  
  ESP_LOGD(TAG, "Sent ping");
}

void DellaMinisplit::send_status_request_() {
  // AUX Status Request packet format (from reference esphome_aux_ac_component):
  // BB 00 06 80 00 00 02 00 [CMD] 01 [CRC 2B]
  // CMD = 0x11 for small status (has target temp, mode, fan)
  // CMD = 0x21 for big status (has indoor/outdoor temps, power state)
  // We alternate between them to get all data
  
  // Alternate between small (0x11) and big (0x21) status requests
  uint8_t cmd = this->status_request_toggle_ ? AUX_CMD_STATUS_SMALL : AUX_CMD_STATUS_BIG;
  this->status_request_toggle_ = !this->status_request_toggle_;
  
  uint8_t packet[12] = {
    AUX_START_BYTE,   // 0: Start (0xBB)
    0x00,             // 1: Always 0
    AUX_TYPE_COMMAND, // 2: Type = Command (0x06)
    AUX_DIR_TO_AC,    // 3: Direction = WiFi -> AC (0x80)
    0x00,             // 4: unused for command
    0x00,             // 5: Always 0
    0x02,             // 6: Body length = 2
    0x00,             // 7: Always 0
    cmd,              // 8: Body[0] = status request command (0x11 or 0x21)
    0x01,             // 9: Body[1] = always 0x01
    0x00,             // 10: CRC high
    0x00,             // 11: CRC low
  };
  
  uint16_t crc = this->calculate_crc16_(packet, 10);
  packet[10] = (crc >> 8) & 0xFF;
  packet[11] = crc & 0xFF;
  
  this->write_array(packet, sizeof(packet));
  this->flush();
  
  this->tx_count_++;
  if (this->packets_tx_sensor_) this->packets_tx_sensor_->publish_state(this->tx_count_);
  
  ESP_LOGD(TAG, "Sent status request (0x%02X): %s", cmd, this->hex_string_(packet, sizeof(packet)).c_str());
}

void DellaMinisplit::send_command_() {
  // AUX Set Command packet structure (from reference esphome_aux_ac_component):
  // Header: BB 00 06 80 00 00 0F 00 (8 bytes, body_length = 0x0F = 15)
  // Body: 15 bytes (indices 0-14, packet bytes 8-22)
  // CRC: 2 bytes
  // Total: 25 bytes
  //
  // Body layout:
  // body[0]  = 0x01 (AC_CMD_SET_PARAMS)
  // body[1]  = 0x01 (always)
  // body[2]  = vlouver (bits 0-2) | temp_int (bits 3-7, value = temp - 8)
  // body[3]  = hlouver
  // body[4]  = timer bits | temp_frac_flag (bit 7)
  // body[5]  = fan_speed
  // body[6]  = fan_turbo_mute
  // body[7]  = mode (bits 5-7) | sleep (bit 2) | temp_unit (bit 4)
  // body[8]  = 0x00
  // body[9]  = 0x00
  // body[10] = power (bit 5: 0x20=on) | health (bit 3) | clean (bit 2)
  // body[11] = 0x00
  // body[12] = display (bit 4) | beep (bit 5) | mildew (bit 0)
  // body[13] = power_limit
  // body[14] = temp_frac_decimal
  
  uint8_t packet[27] = {0};
  
  // Header
  packet[0] = AUX_START_BYTE;   // 0xBB
  packet[1] = 0x00;
  packet[2] = AUX_TYPE_COMMAND; // 0x06
  packet[3] = AUX_DIR_TO_AC;    // 0x80
  packet[4] = 0x00;
  packet[5] = 0x00;
  packet[6] = 0x0F;             // Body length = 15 bytes
  packet[7] = 0x00;
  
  // Body starts at packet[8]
  uint8_t *body = &packet[8];
  
  // body[0]: Command type
  body[0] = AUX_CMD_SET_PARAMS;  // 0x01
  
  // body[1]: Always 0x01
  body[1] = 0x01;
  
  // body[2]: vlouver (bits 0-2) | temp_int (bits 3-7)
  // temp_int = temp - 8, shifted to bits 3-7
  uint8_t temp_int = (this->pending_temp_ - 8) & 0x1F;
  body[2] = (this->pending_vlouver_ & 0x07) | (temp_int << 3);
  
  // body[3]: hlouver (bits 5-7, AC_LOUVERH_MASK = 0xE0)
  body[3] = this->pending_hlouver_ & 0xE0;
  
  // body[4]: timer | temp_frac_flag (bit 7 = 0.5 degree)
  body[4] = 0x00;  // No timer, no half-degree
  
  // body[5]: fan_speed (bits 5-7)
  // Fan speed values: 0x00=auto, 0x20=high, 0x40=mid, 0x60=low
  uint8_t fan_byte = 0;
  switch (this->pending_fan_) {
    case AUX_FAN_AUTO: fan_byte = 0x00; break;
    case AUX_FAN_HIGH: fan_byte = 0x20; break;
    case AUX_FAN_MID:  fan_byte = 0x40; break;
    case AUX_FAN_LOW:  fan_byte = 0x60; break;
    default: fan_byte = 0x00; break;
  }
  body[5] = fan_byte;
  
  // body[6]: fan_turbo (bit 6) | fan_mute (bit 7)
  uint8_t turbo_mute = 0;
  if (this->pending_fan_ == AUX_FAN_TURBO) {
    turbo_mute = 0x40;  // Turbo ON
    body[5] = 0x00;     // Set fan speed to auto when turbo
  } else if (this->pending_fan_ == AUX_FAN_MUTE) {
    turbo_mute = 0x80;  // Mute ON
    body[5] = 0x00;     // Set fan speed to auto when mute
  }
  body[6] = turbo_mute;
  
  // body[7]: mode (bits 5-7) | sleep (bit 2) | temp_unit (bit 1)
  // Mode values: 0x00=auto, 0x20=cool, 0x40=dry, 0x80=heat, 0xC0=fan
  // Temp unit: 0x00=Celsius, 0x02=Fahrenheit
  uint8_t mode_byte = 0;
  switch (this->pending_mode_) {
    case AUX_MODE_AUTO: mode_byte = 0x00; break;
    case AUX_MODE_COOL: mode_byte = 0x20; break;
    case AUX_MODE_DRY:  mode_byte = 0x40; break;
    case AUX_MODE_HEAT: mode_byte = 0x80; break;
    case AUX_MODE_FAN:  mode_byte = 0xC0; break;
  }
  if (this->pending_sleep_ > 0) {
    mode_byte |= 0x04;  // Sleep bit
  }
  mode_byte |= 0x02;  // Fahrenheit display (bit 1)
  body[7] = mode_byte;
  
  // body[8]: always 0
  body[8] = 0x00;
  
  // body[9]: always 0
  body[9] = 0x00;
  
  // body[10]: power (bit 5) | health (bit 3)
  uint8_t power_byte = 0;
  if (this->pending_power_) {
    power_byte |= 0x20;  // Power ON
  }
  if (this->pending_health_) {
    power_byte |= 0x08;  // Health/ionizer ON
  }
  body[10] = power_byte;
  
  // body[11]: always 0
  body[11] = 0x00;
  
  // body[12]: display (bit 4) | beep (bit 5)
  uint8_t display_byte = 0;
  if (this->pending_display_) {
    display_byte |= 0x10;  // Display ON
  }
  body[12] = display_byte;
  
  // body[13]: power limit (0 = no limit)
  body[13] = 0x00;
  
  // body[14]: temp_frac_decimal (0-9)
  body[14] = 0x00;
  
  // Calculate CRC for header + body = 8 + 15 = 23 bytes
  size_t data_len = 8 + 15;  // 23 bytes before CRC
  uint16_t crc = this->calculate_crc16_(packet, data_len);
  packet[data_len] = (crc >> 8) & 0xFF;
  packet[data_len + 1] = crc & 0xFF;
  
  size_t total_len = data_len + AUX_CRC_SIZE;  // 25 bytes total
  this->write_array(packet, total_len);
  this->flush();
  
  this->tx_count_++;
  if (this->packets_tx_sensor_) this->packets_tx_sensor_->publish_state(this->tx_count_);
  if (this->last_tx_sensor_) this->last_tx_sensor_->publish_state(this->hex_string_(packet, total_len));
  
  ESP_LOGI(TAG, "TX CMD: pwr=%d mode=%s temp=%d fan=%s",
           this->pending_power_, this->mode_str_(this->pending_mode_),
           this->pending_temp_, this->fan_str_(this->pending_fan_));
}

void DellaMinisplit::process_packet_(uint8_t *buf, size_t len) {
  bool crc_ok = this->verify_crc_(buf, len);
  uint8_t pkt_type = buf[2];
  uint8_t direction = buf[3];
  
  ESP_LOGD(TAG, "RX: %d bytes, type=0x%02X, dir=0x%02X, crc=%s",
           len, pkt_type, direction, crc_ok ? "OK" : "BAD");
  
  this->rx_count_++;
  if (this->packets_rx_sensor_) this->packets_rx_sensor_->publish_state(this->rx_count_);
  if (this->last_rx_sensor_) this->last_rx_sensor_->publish_state(this->hex_string_(buf, len));
  
  if (!crc_ok) {
    ESP_LOGW(TAG, "CRC mismatch, ignoring packet");
    return;
  }
  
  // Only process packets from AC (direction = 0x00)
  if (direction != AUX_DIR_FROM_AC) {
    return;
  }
  
  switch (pkt_type) {
    case AUX_TYPE_PING:
      ESP_LOGD(TAG, "Ping response received");
      break;
      
    case AUX_TYPE_STATUS:
      this->decode_status_packet_(buf, len);
      break;
      
    case AUX_TYPE_INIT:
      ESP_LOGD(TAG, "Init packet received");
      break;
      
    default:
      ESP_LOGD(TAG, "Unknown packet type 0x%02X", pkt_type);
      break;
  }
}

void DellaMinisplit::decode_status_packet_(uint8_t *buf, size_t len) {
  // Status packets have body starting at byte 8
  uint8_t body_len = buf[6];
  uint8_t *body = &buf[8];
  
  // Handle short ACK packets (body_len <= 4 means command acknowledgment)
  if (body_len <= 4) {
    ESP_LOGD(TAG, "Command ACK received (body_len=%d)", body_len);
    // After ACK, request fresh status if we're synced
    if (this->state_synced_) {
      this->send_status_request_();
    }
    return;
  }
  
  // body[0] should be 0x01, body[1] is the command type
  uint8_t cmd_type = body[1];
  ESP_LOGD(TAG, "Status cmd_type: 0x%02X, body_len: %d", cmd_type, body_len);
  
  bool power = false;
  uint8_t mode = 0;
  float target_temp = 24.0f;
  uint8_t vlouver = AUX_VLOUVER_OFF;
  uint8_t hlouver = AUX_HLOUVER_OFF;
  bool vlouver_swinging = false;
  bool hlouver_swinging = false;
  uint8_t sleep_mode = 0;
  bool display = this->pending_display_;  // Keep last known value
  bool display_valid = false;  // Only small status contains display info
  uint8_t fan = this->pending_fan_;  // Keep last known value
  bool fan_valid = false;  // Only small status has reliable fan mode
  bool temps_valid = false;  // Only big status has indoor/outdoor temps
  bool health = this->pending_health_;  // Keep last known value
  bool health_valid = false;  // Only small status has health
  bool defrost = false;
  float indoor_temp = 0;
  float outdoor_temp = 0;
  float inbound_temp = 0;
  float outbound_temp = 0;
  float compressor_temp = 0;
  uint8_t inverter_power = 0;
  
  // Big status packet (0x21) or periodic (0x2C): body_len = 0x18 (24) or 0x19 (25)
  // Reference: https://github.com/GrKoR/AUX_HVAC_Protocol#packet_cmd_21
  if ((cmd_type == AUX_CMD_STATUS_BIG || cmd_type == AUX_CMD_STATUS_PERIODIC) && body_len >= 0x18) {
    // body[3]: power (bit 0), sleep (bit 1), v_louver (bit 2), h_louver (bit 3), louvers_on (bit 4), mode (bits 5-7)
    uint8_t byte3 = body[3];
    power = (byte3 & 0x01) != 0;
    sleep_mode = (byte3 & 0x02) ? 1 : 0;
    // Big status only has swing flags, not actual positions
    vlouver_swinging = (byte3 & 0x04) != 0;
    hlouver_swinging = (byte3 & 0x08) != 0;
    // Use previous known positions, but update swing state
    vlouver = vlouver_swinging ? AUX_VLOUVER_SWING : this->pending_vlouver_;
    hlouver = hlouver_swinging ? AUX_HLOUVER_SWING : this->pending_hlouver_;
    
    // Mode is in bits 5-7 (but different encoding from command mode)
    // 0x20=cool(1), 0x40=dry(2), 0x80=heat(4), 0xC0=fan(6), 0x00=auto(0)
    uint8_t mode_bits = (byte3 >> 5) & 0x07;
    switch (mode_bits) {
      case 0: mode = AUX_MODE_AUTO; break;  // Auto
      case 1: mode = AUX_MODE_COOL; break;  // Cool
      case 2: mode = AUX_MODE_DRY; break;   // Dry
      case 4: mode = AUX_MODE_HEAT; break;  // Heat
      case 6: mode = AUX_MODE_FAN; break;   // Fan
      default: mode = AUX_MODE_AUTO; break;
    }
    
    // body[4]: defrost flags (bit 4 = needDefrost, bit 5 = defrostMode)
    defrost = (body[4] & 0x30) != 0;
    
    // body[5]: realFanSpeed - this is actual speed, not set mode
    // Don't use it for fan_mode - use small status (0x11) which has the set mode
    // fan_valid stays false, so we keep pending_fan_ value
    
    // body[7]: ambient_temperature_int (indoor temp = value - 0x20)
    indoor_temp = body[7] - 0x20;
    
    // body[9]: in_temperature_int (inbound pipe temp)
    inbound_temp = body[9] - 0x20;
    
    // body[12]: outdoor_temperature
    outdoor_temp = body[12] - 0x20;
    
    // body[13]: out_temperature_int (outbound pipe temp)
    outbound_temp = body[13] - 0x20;
    
    // body[14]: compressor_temperature_int
    compressor_temp = body[14];
    
    // body[16]: inverter_power (0-100%)
    if (body_len > 16) {
      inverter_power = body[16];
    }
    
    // body[23] bits 0-3: fractional part of indoor temp (if available)
    if (body_len >= 24) {
      indoor_temp += (body[23] & 0x0F) / 10.0f;
    }
    
    // Note: Big status doesn't contain target temp - we keep the last known value
    target_temp = this->pending_temp_;
    
    temps_valid = true;  // Only big status has temperature readings
    
    ESP_LOGD(TAG, "Big status: pwr=%d mode=%d indoor=%.1f outdoor=%.1f", 
             power, mode, indoor_temp, outdoor_temp);
  }
  // Small status packet (0x11): body_len = 0x0F (15)
  // Reference: https://github.com/GrKoR/AUX_HVAC_Protocol#packet_cmd_11
  else if (cmd_type == AUX_CMD_STATUS_SMALL && body_len >= 0x0F) {
    // body[2]: v_louver (bits 0-2), target_temp_int (bits 3-7)
    // target_temp = 8 + target_temp_int + (frac_dec / 10)
    vlouver = body[2] & 0x07;
    uint8_t temp_int = (body[2] >> 3) & 0x1F;
    target_temp = 8.0f + (float)temp_int;
    
    // body[3]: h_louver (bits 5-7, AC_LOUVERH_MASK = 0xE0)
    hlouver = body[3] & 0xE0;
    
    // Determine swing states from louver values
    vlouver_swinging = (vlouver == AUX_VLOUVER_SWING);
    hlouver_swinging = (hlouver == AUX_HLOUVER_SWING);
    
    // body[14]: target_temp_frac_dec (tenths of degree, 0-9)
    if (body[14] <= 9) {
      target_temp += body[14] / 10.0f;
    }
    
    ESP_LOGD(TAG, "Target temp parsed: int=%d, frac=%d, total=%.1f vlouver=%d hlouver=0x%02X", 
             temp_int, body[14], target_temp, vlouver, hlouver);
    
    // body[5]: fan_speed (bits 5-7)
    // 0x00=auto, 0x20=high, 0x40=mid, 0x60=low
    uint8_t fan_raw = (body[5] >> 5) & 0x07;
    switch (fan_raw) {
      case 0: fan = AUX_FAN_AUTO; break;
      case 1: fan = AUX_FAN_HIGH; break;
      case 2: fan = AUX_FAN_MID; break;
      case 3: fan = AUX_FAN_LOW; break;
      default: fan = AUX_FAN_AUTO; break;
    }
    
    // body[6]: turbo (bit 6) and mute (bit 7)
    if (body[6] & 0x40) fan = AUX_FAN_TURBO;
    if (body[6] & 0x80) fan = AUX_FAN_MUTE;
    fan_valid = true;  // Only small status has reliable fan mode
    
    // body[7]: mode (bits 5-7) | sleep (bit 2)
    // 0x00=auto, 0x20=cool, 0x40=dry, 0x80=heat, 0xC0=fan
    uint8_t mode_raw = (body[7] >> 5) & 0x07;
    switch (mode_raw) {
      case 0: mode = AUX_MODE_AUTO; break;
      case 1: mode = AUX_MODE_COOL; break;
      case 2: mode = AUX_MODE_DRY; break;
      case 4: mode = AUX_MODE_HEAT; break;
      case 6: mode = AUX_MODE_FAN; break;
      default: mode = AUX_MODE_AUTO; break;
    }
    sleep_mode = (body[7] & 0x04) ? 1 : 0;
    
    // body[10]: power (bit 5) | health (bit 3)
    power = (body[10] & 0x20) != 0;
    health = (body[10] & 0x08) != 0;
    health_valid = true;  // Only small status has health
    
    // body[12]: display (bit 4)
    display = (body[12] & 0x10) != 0;
    display_valid = true;  // Only small status has display info
    
    ESP_LOGD(TAG, "Small status: pwr=%d mode=%d temp=%.1f fan=%d", 
             power, mode, target_temp, fan);
  }
  else {
    ESP_LOGW(TAG, "Unknown status format: cmd=0x%02X len=%d", cmd_type, body_len);
    return;
  }
  
  ESP_LOGD(TAG, "Status: %s %s %.1f°C %s",
           power ? "ON" : "OFF", this->mode_str_(mode), target_temp, this->fan_str_(fan));
  
  // Publish to sensors - only from big status which has these values
  if (temps_valid) {
    if (this->indoor_temp_sensor_ && indoor_temp > -20 && indoor_temp < 60) {
      this->indoor_temp_sensor_->publish_state(indoor_temp);
    }
    if (this->outdoor_temp_sensor_ && outdoor_temp > -40 && outdoor_temp < 80) {
      this->outdoor_temp_sensor_->publish_state(outdoor_temp);
    }
    if (this->inbound_temp_sensor_ && inbound_temp > -40 && inbound_temp < 80) {
      this->inbound_temp_sensor_->publish_state(inbound_temp);
    }
    if (this->outbound_temp_sensor_ && outbound_temp > -40 && outbound_temp < 80) {
      this->outbound_temp_sensor_->publish_state(outbound_temp);
    }
    if (this->compressor_temp_sensor_ && compressor_temp > 0 && compressor_temp < 150) {
      this->compressor_temp_sensor_->publish_state(compressor_temp);
    }
    if (this->inverter_power_sensor_ && inverter_power <= 100) {
      this->inverter_power_sensor_->publish_state(inverter_power);
    }
    if (this->defrost_sensor_) {
      this->defrost_sensor_->publish_state(defrost);
    }
  }
  
  // Text sensors
  if (this->power_sensor_) this->power_sensor_->publish_state(power ? "ON" : "OFF");
  if (this->mode_sensor_) this->mode_sensor_->publish_state(this->mode_str_(mode));
  if (this->fan_sensor_) this->fan_sensor_->publish_state(this->fan_str_(fan));
  if (this->vlouver_sensor_) this->vlouver_sensor_->publish_state(this->vlouver_str_(vlouver));
  if (this->hlouver_sensor_) this->hlouver_sensor_->publish_state(this->hlouver_str_(hlouver));
  if (this->sleep_sensor_) this->sleep_sensor_->publish_state(this->sleep_str_(sleep_mode));
  if (this->display_sensor_ && display_valid) this->display_sensor_->publish_state(display ? "ON" : "OFF");
  if (this->health_sensor_ && health_valid) this->health_sensor_->publish_state(health ? "ON" : "OFF");
  
  // Update climate entity
  if (!power) {
    this->mode = climate::CLIMATE_MODE_OFF;
    this->action = climate::CLIMATE_ACTION_OFF;
  } else {
    switch (mode) {
      case AUX_MODE_AUTO:
        this->mode = climate::CLIMATE_MODE_HEAT_COOL;
        this->action = climate::CLIMATE_ACTION_IDLE;
        break;
      case AUX_MODE_COOL:
        this->mode = climate::CLIMATE_MODE_COOL;
        this->action = climate::CLIMATE_ACTION_COOLING;
        break;
      case AUX_MODE_DRY:
        this->mode = climate::CLIMATE_MODE_DRY;
        this->action = climate::CLIMATE_ACTION_DRYING;
        break;
      case AUX_MODE_HEAT:
        this->mode = climate::CLIMATE_MODE_HEAT;
        this->action = climate::CLIMATE_ACTION_HEATING;
        break;
      case AUX_MODE_FAN:
        this->mode = climate::CLIMATE_MODE_FAN_ONLY;
        this->action = climate::CLIMATE_ACTION_FAN;
        break;
      default:
        this->mode = climate::CLIMATE_MODE_OFF;
        break;
    }
  }
  
  // Fan mode - only update from small status which has reliable fan mode
  if (fan_valid) {
    switch (fan) {
      case AUX_FAN_AUTO: this->fan_mode = climate::CLIMATE_FAN_AUTO; break;
      case AUX_FAN_HIGH: this->fan_mode = climate::CLIMATE_FAN_HIGH; break;
      case AUX_FAN_MID: this->fan_mode = climate::CLIMATE_FAN_MEDIUM; break;
      case AUX_FAN_LOW: this->fan_mode = climate::CLIMATE_FAN_LOW; break;
      default: this->fan_mode = climate::CLIMATE_FAN_AUTO; break;
    }
    
    // Custom fan modes for Turbo/Mute
    if (fan == AUX_FAN_TURBO) {
      this->set_custom_fan_mode_("Turbo");
    } else if (fan == AUX_FAN_MUTE) {
      this->set_custom_fan_mode_("Mute");
    } else {
      this->clear_custom_fan_mode_();
    }
  }
  
  // Preset - always NONE (sleep is controlled via sleep_select)
  this->preset = climate::CLIMATE_PRESET_NONE;
  
  // Swing mode - based on both vertical and horizontal louver states
  if (vlouver_swinging && hlouver_swinging) {
    this->swing_mode = climate::CLIMATE_SWING_BOTH;
  } else if (vlouver_swinging) {
    this->swing_mode = climate::CLIMATE_SWING_VERTICAL;
  } else if (hlouver_swinging) {
    this->swing_mode = climate::CLIMATE_SWING_HORIZONTAL;
  } else {
    this->swing_mode = climate::CLIMATE_SWING_OFF;
  }
  
  this->target_temperature = target_temp;
  if (temps_valid && indoor_temp > 0) {
    this->current_temperature = indoor_temp;
  }
  this->publish_state();
  
  // Sync pending state from RX when no command pending
  if (!this->command_pending_) {
    this->pending_power_ = power;
    this->pending_mode_ = mode;
    this->pending_temp_ = (uint8_t)(target_temp + 0.5f);  // Round to nearest
    if (fan_valid) this->pending_fan_ = fan;  // Only update from small status
    this->pending_vlouver_ = vlouver;
    this->pending_hlouver_ = hlouver;
    this->pending_sleep_ = sleep_mode;
    if (display_valid) this->pending_display_ = display;  // Only update from small status
    if (health_valid) this->pending_health_ = health;  // Only update from small status
    
    if (!this->state_synced_) {
      ESP_LOGI(TAG, "Initial state synced - ready for commands!");
    }
    this->state_synced_ = true;
    
    // Update switch states (only publish from status types that have them)
    if (this->display_switch_ && display_valid) this->display_switch_->publish_state(display);
    if (this->health_switch_ && health_valid) this->health_switch_->publish_state(health);
    
    // Update select states
    if (this->vlouver_select_) this->vlouver_select_->publish_state(this->vlouver_str_(vlouver));
    if (this->hlouver_select_) this->hlouver_select_->publish_state(this->hlouver_str_(hlouver));
    if (this->sleep_select_) this->sleep_select_->publish_state(this->sleep_str_(sleep_mode));
  }
}

const char* DellaMinisplit::mode_str_(uint8_t mode) {
  switch (mode) {
    case AUX_MODE_AUTO: return "Auto";
    case AUX_MODE_COOL: return "Cool";
    case AUX_MODE_DRY: return "Dry";
    case AUX_MODE_HEAT: return "Heat";
    case AUX_MODE_FAN: return "Fan";
    default: return "Unknown";
  }
}

const char* DellaMinisplit::fan_str_(uint8_t fan) {
  switch (fan) {
    case AUX_FAN_AUTO: return "Auto";
    case AUX_FAN_HIGH: return "High";
    case AUX_FAN_MID: return "Medium";
    case AUX_FAN_LOW: return "Low";
    case AUX_FAN_TURBO: return "Turbo";
    case AUX_FAN_MUTE: return "Mute";
    default: return "Unknown";
  }
}

const char* DellaMinisplit::vlouver_str_(uint8_t vlouver) {
  switch (vlouver) {
    case AUX_VLOUVER_SWING: return "Swing";
    case AUX_VLOUVER_TOP: return "Top";
    case AUX_VLOUVER_UPPER: return "Upper";
    case AUX_VLOUVER_MIDDLE: return "Middle";
    case AUX_VLOUVER_LOWER: return "Lower";
    case AUX_VLOUVER_BOTTOM: return "Bottom";
    case AUX_VLOUVER_OFF: return "Off";
    default: return "Unknown";
  }
}

const char* DellaMinisplit::hlouver_str_(uint8_t hlouver) {
  switch (hlouver) {
    case AUX_HLOUVER_SWING: return "Swing";
    case AUX_HLOUVER_OFF: return "Off";
    default: return "Unknown";
  }
}

const char* DellaMinisplit::sleep_str_(uint8_t sleep) {
  switch (sleep) {
    case 0: return "Off";
    case 1: return "Normal";
    case 2: return "Elderly";
    case 3: return "Child";
    default: return "Unknown";
  }
}

void DellaMinisplit::control(const climate::ClimateCall &call) {
  if (!this->state_synced_) {
    ESP_LOGW(TAG, "Ignoring command - waiting for initial state sync");
    return;
  }
  
  if (call.get_mode().has_value()) {
    climate::ClimateMode new_mode = *call.get_mode();
    if (new_mode == climate::CLIMATE_MODE_OFF) {
      this->pending_power_ = false;
    } else {
      this->pending_power_ = true;
      switch (new_mode) {
        case climate::CLIMATE_MODE_COOL: this->pending_mode_ = AUX_MODE_COOL; break;
        case climate::CLIMATE_MODE_HEAT: this->pending_mode_ = AUX_MODE_HEAT; break;
        case climate::CLIMATE_MODE_DRY: this->pending_mode_ = AUX_MODE_DRY; break;
        case climate::CLIMATE_MODE_FAN_ONLY: this->pending_mode_ = AUX_MODE_FAN; break;
        case climate::CLIMATE_MODE_HEAT_COOL: this->pending_mode_ = AUX_MODE_AUTO; break;
        default: break;
      }
    }
    this->command_pending_ = true;
  }
  
  if (call.get_target_temperature().has_value()) {
    float temp = *call.get_target_temperature();
    if (temp < 16) temp = 16;
    if (temp > 32) temp = 32;
    this->pending_temp_ = (uint8_t)temp;
    this->command_pending_ = true;
  }
  
  // Standard fan modes - explicitly clear turbo/mute
  if (call.get_fan_mode().has_value()) {
    climate::ClimateFanMode fan = *call.get_fan_mode();
    // When switching to standard fan mode, clear any custom mode
    switch (fan) {
      case climate::CLIMATE_FAN_AUTO: this->pending_fan_ = AUX_FAN_AUTO; break;
      case climate::CLIMATE_FAN_LOW: this->pending_fan_ = AUX_FAN_LOW; break;
      case climate::CLIMATE_FAN_MEDIUM: this->pending_fan_ = AUX_FAN_MID; break;
      case climate::CLIMATE_FAN_HIGH: this->pending_fan_ = AUX_FAN_HIGH; break;
      default: break;
    }
    ESP_LOGD(TAG, "Fan mode set to %d (clearing turbo/mute)", this->pending_fan_);
    this->command_pending_ = true;
  }
  
  // Custom fan modes (Turbo, Mute)
  if (call.has_custom_fan_mode()) {
    auto custom_fan = call.get_custom_fan_mode();
    if (custom_fan == "Turbo") {
      this->pending_fan_ = AUX_FAN_TURBO;
      ESP_LOGD(TAG, "Turbo mode enabled");
    } else if (custom_fan == "Mute") {
      this->pending_fan_ = AUX_FAN_MUTE;
      ESP_LOGD(TAG, "Mute mode enabled");
    }
    this->command_pending_ = true;
  }
  
  // Sleep preset and swing mode removed from climate entity
  // Use sleep_select, vlouver_select, hlouver_select instead
  
  // Optimistic state update
  if (this->command_pending_) {
    if (!this->pending_power_) {
      this->mode = climate::CLIMATE_MODE_OFF;
      this->action = climate::CLIMATE_ACTION_OFF;
    } else {
      switch (this->pending_mode_) {
        case AUX_MODE_COOL: this->mode = climate::CLIMATE_MODE_COOL; break;
        case AUX_MODE_HEAT: this->mode = climate::CLIMATE_MODE_HEAT; break;
        case AUX_MODE_DRY: this->mode = climate::CLIMATE_MODE_DRY; break;
        case AUX_MODE_FAN: this->mode = climate::CLIMATE_MODE_FAN_ONLY; break;
        case AUX_MODE_AUTO: this->mode = climate::CLIMATE_MODE_HEAT_COOL; break;
      }
    }
    
    this->target_temperature = this->pending_temp_;
    
    // Handle fan mode - clear custom fan mode first for standard modes
    if (this->pending_fan_ == AUX_FAN_TURBO) {
      this->set_custom_fan_mode_("Turbo");
    } else if (this->pending_fan_ == AUX_FAN_MUTE) {
      this->set_custom_fan_mode_("Mute");
    } else {
      // Standard fan mode - clear any custom mode
      this->clear_custom_fan_mode_();
    }
    
    switch (this->pending_fan_) {
      case AUX_FAN_AUTO: this->fan_mode = climate::CLIMATE_FAN_AUTO; break;
      case AUX_FAN_LOW: this->fan_mode = climate::CLIMATE_FAN_LOW; break;
      case AUX_FAN_MID: this->fan_mode = climate::CLIMATE_FAN_MEDIUM; break;
      case AUX_FAN_HIGH: this->fan_mode = climate::CLIMATE_FAN_HIGH; break;
      default: break;  // Turbo/Mute handled above via set_custom_fan_mode_
    }
    
    this->preset = climate::CLIMATE_PRESET_NONE;
    
    this->publish_state();
  }
}

climate::ClimateTraits DellaMinisplit::traits() {
  auto traits = climate::ClimateTraits();
  traits.add_feature_flags(climate::CLIMATE_SUPPORTS_ACTION | climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  traits.set_visual_min_temperature(16);
  traits.set_visual_max_temperature(32);
  traits.set_visual_temperature_step(1);
  
  traits.set_supported_modes({
    climate::CLIMATE_MODE_OFF,
    climate::CLIMATE_MODE_COOL,
    climate::CLIMATE_MODE_HEAT,
    climate::CLIMATE_MODE_DRY,
    climate::CLIMATE_MODE_FAN_ONLY,
    climate::CLIMATE_MODE_HEAT_COOL
  });
  
  traits.set_supported_fan_modes({
    climate::CLIMATE_FAN_AUTO,
    climate::CLIMATE_FAN_LOW,
    climate::CLIMATE_FAN_MEDIUM,
    climate::CLIMATE_FAN_HIGH,
  });
  
  traits.set_supported_custom_fan_modes({"Turbo", "Mute"});
  
  // Swing modes removed - use vlouver_select and hlouver_select instead
  // (AUX protocol horizontal louver only supports swing/off, not fixed positions)
  
  traits.set_supported_presets({
    climate::CLIMATE_PRESET_NONE,
  });
  
  return traits;
}

void DellaSwitch::write_state(bool state) {
  if (this->parent_ == nullptr) return;
  this->parent_->set_feature(static_cast<SwitchType>(this->type_), state);
  this->publish_state(state);
}

void DellaSelect::control(const std::string &value) {
  if (this->parent_ == nullptr) return;
  this->parent_->set_select_value(static_cast<SelectType>(this->type_), value);
  this->publish_state(value);
}

void DellaMinisplit::set_feature(SwitchType type, bool state) {
  if (!this->state_synced_) {
    ESP_LOGW(TAG, "Ignoring switch - waiting for initial state sync");
    return;
  }
  
  switch (type) {
    case SWITCH_DISPLAY:
      this->pending_display_ = state;
      break;
    case SWITCH_HEALTH:
      this->pending_health_ = state;
      break;
  }
  this->command_pending_ = true;
}

void DellaMinisplit::set_select_value(SelectType type, const std::string &value) {
  if (!this->state_synced_) {
    ESP_LOGW(TAG, "Ignoring select - waiting for initial state sync");
    return;
  }
  
  if (type == SELECT_VLOUVER) {
    if (value == "Swing") this->pending_vlouver_ = AUX_VLOUVER_SWING;
    else if (value == "Off") this->pending_vlouver_ = AUX_VLOUVER_OFF;
    else if (value == "Top") this->pending_vlouver_ = AUX_VLOUVER_TOP;
    else if (value == "Upper") this->pending_vlouver_ = AUX_VLOUVER_UPPER;
    else if (value == "Middle") this->pending_vlouver_ = AUX_VLOUVER_MIDDLE;
    else if (value == "Lower") this->pending_vlouver_ = AUX_VLOUVER_LOWER;
    else if (value == "Bottom") this->pending_vlouver_ = AUX_VLOUVER_BOTTOM;
    // Update swing_mode based on both louvers
    if (this->pending_vlouver_ == AUX_VLOUVER_SWING && this->pending_hlouver_ == AUX_HLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_BOTH;
    } else if (this->pending_vlouver_ == AUX_VLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_VERTICAL;
    } else if (this->pending_hlouver_ == AUX_HLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_HORIZONTAL;
    } else {
      this->swing_mode = climate::CLIMATE_SWING_OFF;
    }
    this->publish_state();
  } else if (type == SELECT_HLOUVER) {
    if (value == "Swing") this->pending_hlouver_ = AUX_HLOUVER_SWING;
    else if (value == "Off") this->pending_hlouver_ = AUX_HLOUVER_OFF;
    // Update swing_mode based on both louvers
    if (this->pending_vlouver_ == AUX_VLOUVER_SWING && this->pending_hlouver_ == AUX_HLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_BOTH;
    } else if (this->pending_vlouver_ == AUX_VLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_VERTICAL;
    } else if (this->pending_hlouver_ == AUX_HLOUVER_SWING) {
      this->swing_mode = climate::CLIMATE_SWING_HORIZONTAL;
    } else {
      this->swing_mode = climate::CLIMATE_SWING_OFF;
    }
    this->publish_state();
  } else if (type == SELECT_SLEEP) {
    if (value == "Off") this->pending_sleep_ = 0;
    else if (value == "Normal") this->pending_sleep_ = 1;
    else if (value == "Elderly") this->pending_sleep_ = 2;
    else if (value == "Child") this->pending_sleep_ = 3;
  }
  this->command_pending_ = true;
}

}  // namespace della_minisplit
}  // namespace esphome
