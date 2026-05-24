#pragma once

// Della Motto Mini Split ESPHome Component
// Protocol: AUX HVAC (4800 8E1, 0xBB header, CRC16)
// Reference: https://github.com/GrKoR/AUX_HVAC_Protocol
//            https://github.com/GrKoR/esphome_aux_ac_component

#include "esphome/core/component.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/select/select.h"
#include "esphome/components/binary_sensor/binary_sensor.h"

namespace esphome {
namespace della_minisplit {

class DellaMinisplit;

// AUX Protocol Constants
static const uint8_t AUX_START_BYTE = 0xBB;
static const uint8_t AUX_HEADER_SIZE = 8;
static const uint8_t AUX_CRC_SIZE = 2;

// Packet Types (byte 2)
static const uint8_t AUX_TYPE_PING = 0x01;
static const uint8_t AUX_TYPE_COMMAND = 0x06;
static const uint8_t AUX_TYPE_STATUS = 0x07;
static const uint8_t AUX_TYPE_INIT = 0x09;

// Direction byte (byte 3)
static const uint8_t AUX_DIR_TO_AC = 0x80;    // WiFi module -> AC
static const uint8_t AUX_DIR_FROM_AC = 0x00;  // AC -> WiFi module

// Command sub-types (body[0] for status request, body[1] for response)
// Reference: https://github.com/GrKoR/AUX_HVAC_Protocol#packet_type_cmd
static const uint8_t AUX_CMD_SET_PARAMS = 0x01;      // Set parameters command
static const uint8_t AUX_CMD_STATUS_SMALL = 0x11;   // Small status request/response
static const uint8_t AUX_CMD_STATUS_BIG = 0x21;     // Big status request/response
static const uint8_t AUX_CMD_STATUS_PERIODIC = 0x2C; // Periodic status (sent by AC every ~10 min)

// Mode values (from AUX protocol)
static const uint8_t AUX_MODE_AUTO = 0;
static const uint8_t AUX_MODE_COOL = 1;
static const uint8_t AUX_MODE_DRY = 2;
static const uint8_t AUX_MODE_HEAT = 3;
static const uint8_t AUX_MODE_FAN = 4;

// Fan values (from AUX protocol)
static const uint8_t AUX_FAN_AUTO = 0;
static const uint8_t AUX_FAN_HIGH = 1;
static const uint8_t AUX_FAN_MID = 2;
static const uint8_t AUX_FAN_LOW = 3;
static const uint8_t AUX_FAN_TURBO = 4;
static const uint8_t AUX_FAN_MUTE = 5;

// Vlouver positions (from AUX protocol)
// Reference: https://github.com/GrKoR/AUX_HVAC_Protocol
static const uint8_t AUX_VLOUVER_SWING = 0;      // Swing up-down
static const uint8_t AUX_VLOUVER_TOP = 1;        // Fixed top (was incorrectly STOP)
static const uint8_t AUX_VLOUVER_UPPER = 2;      // Fixed upper
static const uint8_t AUX_VLOUVER_MIDDLE = 3;     // Fixed middle
static const uint8_t AUX_VLOUVER_LOWER = 4;      // Fixed lower
static const uint8_t AUX_VLOUVER_BOTTOM = 5;     // Fixed bottom
static const uint8_t AUX_VLOUVER_OFF = 7;        // Stop/Off (bits 0-2 all set)

// Hlouver positions (horizontal) - bits 5-7 of body[3]
static const uint8_t AUX_HLOUVER_SWING = 0x00;   // Swing left-right
static const uint8_t AUX_HLOUVER_OFF = 0xE0;     // Stop/Off (bits 5-7 all set)

// Switch types
enum SwitchType : uint8_t {
  SWITCH_DISPLAY = 0,
  SWITCH_HEALTH = 1,
};

// Select types
enum SelectType : uint8_t {
  SELECT_VLOUVER = 0,
  SELECT_HLOUVER = 1,
  SELECT_SLEEP = 2,
};

class DellaSwitch : public switch_::Switch, public Component {
 public:
  void set_parent(DellaMinisplit *parent) { this->parent_ = parent; }
  void set_type(uint8_t type) { this->type_ = type; }
  void write_state(bool state) override;
 protected:
  DellaMinisplit *parent_{nullptr};
  uint8_t type_{0};
};

class DellaSelect : public select::Select, public Component {
 public:
  void set_parent(DellaMinisplit *parent) { this->parent_ = parent; }
  void set_type(uint8_t type) { this->type_ = type; }
  void control(const std::string &value) override;
 protected:
  DellaMinisplit *parent_{nullptr};
  uint8_t type_{0};
};

class DellaMinisplit : public climate::Climate, public Component, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  
  void control(const climate::ClimateCall &call) override;
  climate::ClimateTraits traits() override;

  void set_feature(SwitchType type, bool state);
  void set_select_value(SelectType type, const std::string &value);
  void queue_command() { this->command_pending_ = true; }

  // Switch setters
  void set_display_switch(DellaSwitch *sw) { this->display_switch_ = sw; }
  void set_health_switch(DellaSwitch *sw) { this->health_switch_ = sw; }

  // Select setters
  void set_vlouver_select(DellaSelect *sel) { this->vlouver_select_ = sel; }
  void set_hlouver_select(DellaSelect *sel) { this->hlouver_select_ = sel; }
  void set_sleep_select(DellaSelect *sel) { this->sleep_select_ = sel; }

  // Sensor setters
  void set_indoor_temp_sensor(sensor::Sensor *s) { indoor_temp_sensor_ = s; }
  void set_outdoor_temp_sensor(sensor::Sensor *s) { outdoor_temp_sensor_ = s; }
  void set_inbound_temp_sensor(sensor::Sensor *s) { inbound_temp_sensor_ = s; }
  void set_outbound_temp_sensor(sensor::Sensor *s) { outbound_temp_sensor_ = s; }
  void set_compressor_temp_sensor(sensor::Sensor *s) { compressor_temp_sensor_ = s; }
  void set_inverter_power_sensor(sensor::Sensor *s) { inverter_power_sensor_ = s; }
  void set_packets_tx_sensor(sensor::Sensor *s) { packets_tx_sensor_ = s; }
  void set_packets_rx_sensor(sensor::Sensor *s) { packets_rx_sensor_ = s; }

  // Binary sensor setters
  void set_defrost_sensor(binary_sensor::BinarySensor *s) { defrost_sensor_ = s; }

  // Text sensor setters
  void set_power_sensor(text_sensor::TextSensor *s) { power_sensor_ = s; }
  void set_mode_sensor(text_sensor::TextSensor *s) { mode_sensor_ = s; }
  void set_fan_sensor(text_sensor::TextSensor *s) { fan_sensor_ = s; }
  void set_vlouver_sensor(text_sensor::TextSensor *s) { vlouver_sensor_ = s; }
  void set_hlouver_sensor(text_sensor::TextSensor *s) { hlouver_sensor_ = s; }
  void set_sleep_sensor(text_sensor::TextSensor *s) { sleep_sensor_ = s; }
  void set_display_sensor(text_sensor::TextSensor *s) { display_sensor_ = s; }
  void set_health_sensor(text_sensor::TextSensor *s) { health_sensor_ = s; }
  void set_last_tx_sensor(text_sensor::TextSensor *s) { last_tx_sensor_ = s; }
  void set_last_rx_sensor(text_sensor::TextSensor *s) { last_rx_sensor_ = s; }

 protected:
  // Protocol methods
  void send_ping_();
  void send_status_request_();
  void send_command_();
  void process_packet_(uint8_t *buf, size_t len);
  void decode_status_packet_(uint8_t *buf, size_t len);
  uint16_t calculate_crc16_(const uint8_t *data, size_t len);
  bool verify_crc_(const uint8_t *data, size_t len);
  std::string hex_string_(uint8_t *buf, size_t len);
  
  // Helper methods
  const char* mode_str_(uint8_t mode);
  const char* fan_str_(uint8_t fan);
  const char* vlouver_str_(uint8_t vlouver);
  const char* hlouver_str_(uint8_t hlouver);
  const char* sleep_str_(uint8_t sleep);

  // Switches
  DellaSwitch *display_switch_{nullptr};
  DellaSwitch *health_switch_{nullptr};

  // Selects
  DellaSelect *vlouver_select_{nullptr};
  DellaSelect *hlouver_select_{nullptr};
  DellaSelect *sleep_select_{nullptr};

  // RX buffer
  uint8_t rx_buffer_[128];
  size_t rx_index_ = 0;
  uint32_t last_rx_time_ = 0;
  
  // Timing
  uint32_t last_ping_ = 0;
  uint32_t last_command_ = 0;
  uint32_t last_status_request_ = 0;
  bool command_pending_ = false;
  uint32_t tx_count_ = 0;
  uint32_t rx_count_ = 0;
  
  // Timing constants (based on AUX protocol)
  static const uint32_t PING_INTERVAL = 7000;      // 7 seconds (matches aux_ac)
  static const uint32_t RX_TIMEOUT = 150;          // 150ms packet timeout
  static const uint32_t COMMAND_COOLDOWN = 500;    // 500ms between commands

  // TX pending state
  bool pending_power_ = false;
  uint8_t pending_mode_ = AUX_MODE_COOL;
  uint8_t pending_fan_ = AUX_FAN_AUTO;
  uint8_t pending_temp_ = 24;
  uint8_t pending_vlouver_ = AUX_VLOUVER_SWING;
  uint8_t pending_hlouver_ = AUX_HLOUVER_OFF;
  bool pending_display_ = true;
  bool pending_health_ = false;
  uint8_t pending_sleep_ = 0;
  
  // State synced flag
  bool state_synced_ = false;
  
  // Toggle for alternating between small/big status requests
  bool status_request_toggle_ = false;
  
  // Display inversion flag (some units need it)
  bool display_inverted_ = false;

  // Sensors
  sensor::Sensor *indoor_temp_sensor_{nullptr};
  sensor::Sensor *outdoor_temp_sensor_{nullptr};
  sensor::Sensor *inbound_temp_sensor_{nullptr};
  sensor::Sensor *outbound_temp_sensor_{nullptr};
  sensor::Sensor *compressor_temp_sensor_{nullptr};
  sensor::Sensor *inverter_power_sensor_{nullptr};
  sensor::Sensor *packets_tx_sensor_{nullptr};
  sensor::Sensor *packets_rx_sensor_{nullptr};

  // Binary sensors
  binary_sensor::BinarySensor *defrost_sensor_{nullptr};

  // Text sensors
  text_sensor::TextSensor *power_sensor_{nullptr};
  text_sensor::TextSensor *mode_sensor_{nullptr};
  text_sensor::TextSensor *fan_sensor_{nullptr};
  text_sensor::TextSensor *vlouver_sensor_{nullptr};
  text_sensor::TextSensor *hlouver_sensor_{nullptr};
  text_sensor::TextSensor *sleep_sensor_{nullptr};
  text_sensor::TextSensor *display_sensor_{nullptr};
  text_sensor::TextSensor *health_sensor_{nullptr};
  text_sensor::TextSensor *last_tx_sensor_{nullptr};
  text_sensor::TextSensor *last_rx_sensor_{nullptr};
};

}  // namespace della_minisplit
}  // namespace esphome
