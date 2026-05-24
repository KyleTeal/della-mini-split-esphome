# Della Motto Mini Split ESPHome Component
# Protocol: AUX HVAC (4800 8E1, 0xBB header, CRC16)
# Reference: https://github.com/GrKoR/AUX_HVAC_Protocol
#            https://github.com/GrKoR/esphome_aux_ac_component

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart, sensor, text_sensor, climate, switch, select, binary_sensor
from esphome.const import (
    CONF_ID,
    UNIT_CELSIUS,
    UNIT_PERCENT,
    ICON_THERMOMETER,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
)

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor", "text_sensor", "climate", "switch", "select", "binary_sensor"]
CODEOWNERS = ["@kyleteal"]

della_minisplit_ns = cg.esphome_ns.namespace("della_minisplit")
DellaMinisplit = della_minisplit_ns.class_("DellaMinisplit", climate.Climate, cg.Component, uart.UARTDevice)

DellaSwitch = della_minisplit_ns.class_("DellaSwitch", switch.Switch, cg.Component)
DellaSelect = della_minisplit_ns.class_("DellaSelect", select.Select, cg.Component)

# Config keys - Temperature sensors
CONF_INDOOR_TEMP = "indoor_temperature"
CONF_OUTDOOR_TEMP = "outdoor_temperature"
CONF_INBOUND_TEMP = "inbound_temperature"
CONF_OUTBOUND_TEMP = "outbound_temperature"
CONF_COMPRESSOR_TEMP = "compressor_temperature"

# Config keys - Other sensors
CONF_INVERTER_POWER = "inverter_power"
CONF_PACKETS_TX = "packets_tx"
CONF_PACKETS_RX = "packets_rx"

# Config keys - Binary sensors
CONF_DEFROST = "defrost_state"

# Config keys - Text sensors
CONF_POWER = "power"
CONF_MODE = "mode"
CONF_FAN = "fan"
CONF_VLOUVER = "vlouver"
CONF_HLOUVER = "hlouver"
CONF_SLEEP = "sleep"
CONF_DISPLAY = "display"
CONF_HEALTH = "health"
CONF_LAST_TX = "last_tx"
CONF_LAST_RX = "last_rx"

# Config keys - Switches
CONF_DISPLAY_SWITCH = "display_switch"
CONF_HEALTH_SWITCH = "health_switch"

# Config keys - Selects
CONF_VLOUVER_SELECT = "vlouver_select"
CONF_HLOUVER_SELECT = "hlouver_select"
CONF_SLEEP_SELECT = "sleep_select"

CONFIG_SCHEMA = climate._CLIMATE_SCHEMA.extend({
    cv.GenerateID(): cv.declare_id(DellaMinisplit),
    
    # Temperature sensors (like aux_ac)
    cv.Optional(CONF_INDOOR_TEMP): sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        icon=ICON_THERMOMETER,
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    cv.Optional(CONF_OUTDOOR_TEMP): sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        icon="mdi:thermometer",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    cv.Optional(CONF_INBOUND_TEMP): sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        icon="mdi:thermometer-water",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    cv.Optional(CONF_OUTBOUND_TEMP): sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        icon="mdi:thermometer-water",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    cv.Optional(CONF_COMPRESSOR_TEMP): sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        icon="mdi:thermometer-high",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    
    # Other sensors
    cv.Optional(CONF_INVERTER_POWER): sensor.sensor_schema(
        unit_of_measurement=UNIT_PERCENT,
        icon="mdi:flash",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    cv.Optional(CONF_PACKETS_TX): sensor.sensor_schema(
        icon="mdi:arrow-right-bold",
        accuracy_decimals=0,
    ),
    cv.Optional(CONF_PACKETS_RX): sensor.sensor_schema(
        icon="mdi:arrow-left-bold",
        accuracy_decimals=0,
    ),
    
    # Binary sensors
    cv.Optional(CONF_DEFROST): binary_sensor.binary_sensor_schema(
        icon="mdi:snowflake-melt",
    ),
    
    # Text sensors
    cv.Optional(CONF_POWER): text_sensor.text_sensor_schema(icon="mdi:power"),
    cv.Optional(CONF_MODE): text_sensor.text_sensor_schema(icon="mdi:air-conditioner"),
    cv.Optional(CONF_FAN): text_sensor.text_sensor_schema(icon="mdi:fan"),
    cv.Optional(CONF_VLOUVER): text_sensor.text_sensor_schema(icon="mdi:arrow-up-down"),
    cv.Optional(CONF_HLOUVER): text_sensor.text_sensor_schema(icon="mdi:arrow-left-right"),
    cv.Optional(CONF_SLEEP): text_sensor.text_sensor_schema(icon="mdi:sleep"),
    cv.Optional(CONF_DISPLAY): text_sensor.text_sensor_schema(icon="mdi:monitor"),
    cv.Optional(CONF_HEALTH): text_sensor.text_sensor_schema(icon="mdi:hospital-box"),
    cv.Optional(CONF_LAST_TX): text_sensor.text_sensor_schema(icon="mdi:console"),
    cv.Optional(CONF_LAST_RX): text_sensor.text_sensor_schema(icon="mdi:console"),
    
    # Control switches
    cv.Optional(CONF_DISPLAY_SWITCH): switch.switch_schema(DellaSwitch, icon="mdi:monitor"),
    cv.Optional(CONF_HEALTH_SWITCH): switch.switch_schema(DellaSwitch, icon="mdi:hospital-box"),
    
    # Selects
    cv.Optional(CONF_VLOUVER_SELECT): select.select_schema(DellaSelect, icon="mdi:arrow-up-down"),
    cv.Optional(CONF_HLOUVER_SELECT): select.select_schema(DellaSelect, icon="mdi:arrow-left-right"),
    cv.Optional(CONF_SLEEP_SELECT): select.select_schema(DellaSelect, icon="mdi:sleep"),
}).extend(cv.COMPONENT_SCHEMA).extend(uart.UART_DEVICE_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    await climate.register_climate(var, config)
    
    # Temperature sensors
    if CONF_INDOOR_TEMP in config:
        sens = await sensor.new_sensor(config[CONF_INDOOR_TEMP])
        cg.add(var.set_indoor_temp_sensor(sens))
    if CONF_OUTDOOR_TEMP in config:
        sens = await sensor.new_sensor(config[CONF_OUTDOOR_TEMP])
        cg.add(var.set_outdoor_temp_sensor(sens))
    if CONF_INBOUND_TEMP in config:
        sens = await sensor.new_sensor(config[CONF_INBOUND_TEMP])
        cg.add(var.set_inbound_temp_sensor(sens))
    if CONF_OUTBOUND_TEMP in config:
        sens = await sensor.new_sensor(config[CONF_OUTBOUND_TEMP])
        cg.add(var.set_outbound_temp_sensor(sens))
    if CONF_COMPRESSOR_TEMP in config:
        sens = await sensor.new_sensor(config[CONF_COMPRESSOR_TEMP])
        cg.add(var.set_compressor_temp_sensor(sens))
    
    # Other sensors
    if CONF_INVERTER_POWER in config:
        sens = await sensor.new_sensor(config[CONF_INVERTER_POWER])
        cg.add(var.set_inverter_power_sensor(sens))
    if CONF_PACKETS_TX in config:
        sens = await sensor.new_sensor(config[CONF_PACKETS_TX])
        cg.add(var.set_packets_tx_sensor(sens))
    if CONF_PACKETS_RX in config:
        sens = await sensor.new_sensor(config[CONF_PACKETS_RX])
        cg.add(var.set_packets_rx_sensor(sens))
    
    # Binary sensors
    if CONF_DEFROST in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_DEFROST])
        cg.add(var.set_defrost_sensor(sens))
    
    # Text sensors
    if CONF_POWER in config:
        sens = await text_sensor.new_text_sensor(config[CONF_POWER])
        cg.add(var.set_power_sensor(sens))
    if CONF_MODE in config:
        sens = await text_sensor.new_text_sensor(config[CONF_MODE])
        cg.add(var.set_mode_sensor(sens))
    if CONF_FAN in config:
        sens = await text_sensor.new_text_sensor(config[CONF_FAN])
        cg.add(var.set_fan_sensor(sens))
    if CONF_VLOUVER in config:
        sens = await text_sensor.new_text_sensor(config[CONF_VLOUVER])
        cg.add(var.set_vlouver_sensor(sens))
    if CONF_HLOUVER in config:
        sens = await text_sensor.new_text_sensor(config[CONF_HLOUVER])
        cg.add(var.set_hlouver_sensor(sens))
    if CONF_SLEEP in config:
        sens = await text_sensor.new_text_sensor(config[CONF_SLEEP])
        cg.add(var.set_sleep_sensor(sens))
    if CONF_DISPLAY in config:
        sens = await text_sensor.new_text_sensor(config[CONF_DISPLAY])
        cg.add(var.set_display_sensor(sens))
    if CONF_HEALTH in config:
        sens = await text_sensor.new_text_sensor(config[CONF_HEALTH])
        cg.add(var.set_health_sensor(sens))
    if CONF_LAST_TX in config:
        sens = await text_sensor.new_text_sensor(config[CONF_LAST_TX])
        cg.add(var.set_last_tx_sensor(sens))
    if CONF_LAST_RX in config:
        sens = await text_sensor.new_text_sensor(config[CONF_LAST_RX])
        cg.add(var.set_last_rx_sensor(sens))
    
    # Control switches
    if CONF_DISPLAY_SWITCH in config:
        sw = await switch.new_switch(config[CONF_DISPLAY_SWITCH])
        cg.add(var.set_display_switch(sw))
        cg.add(sw.set_parent(var))
        cg.add(sw.set_type(0))  # SWITCH_DISPLAY
    if CONF_HEALTH_SWITCH in config:
        sw = await switch.new_switch(config[CONF_HEALTH_SWITCH])
        cg.add(var.set_health_switch(sw))
        cg.add(sw.set_parent(var))
        cg.add(sw.set_type(1))  # SWITCH_HEALTH
    
    # Selects
    if CONF_VLOUVER_SELECT in config:
        sel = await select.new_select(config[CONF_VLOUVER_SELECT], options=[
            "Swing", "Off", "Top", "Upper", "Middle", "Lower", "Bottom"
        ])
        cg.add(var.set_vlouver_select(sel))
        cg.add(sel.set_parent(var))
        cg.add(sel.set_type(0))  # SELECT_VLOUVER
    if CONF_HLOUVER_SELECT in config:
        sel = await select.new_select(config[CONF_HLOUVER_SELECT], options=[
            "Swing", "Off"
        ])
        cg.add(var.set_hlouver_select(sel))
        cg.add(sel.set_parent(var))
        cg.add(sel.set_type(1))  # SELECT_HLOUVER
    if CONF_SLEEP_SELECT in config:
        sel = await select.new_select(config[CONF_SLEEP_SELECT], options=[
            "Off", "Normal", "Elderly", "Child"
        ])
        cg.add(var.set_sleep_select(sel))
        cg.add(sel.set_parent(var))
        cg.add(sel.set_type(2))  # SELECT_SLEEP
