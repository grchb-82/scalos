"""DODENA Smart Scale: Bestands- und Verbrauchserfassung einer Wägeplattform."""

from esphome import automation
import esphome.codegen as cg
from esphome.components import binary_sensor, number, sensor, text_sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ID,
    DEVICE_CLASS_PROBLEM,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
)

AUTO_LOAD = ["binary_sensor", "number", "sensor", "text_sensor"]
MULTI_CONF = True

dodena_scale_ns = cg.esphome_ns.namespace("dodena_scale")
DodenaScale = dodena_scale_ns.class_("DodenaScale", cg.PollingComponent)

CONF_ON_ACTIVITY = "on_activity"
CONF_ON_UPDATE = "on_update"
CONF_RAW_SENSOR = "raw_sensor"

# Einstellungen aus Home Assistant: Konfigurationsschlüssel = Name des C++-Setters
SETTINGS = ("bottle_tare", "density", "max_stock", "reorder_level", "default_dose")

SENSORS = {
    "stock_weight": {"unit_of_measurement": "g", "icon": "mdi:weight-gram"},
    "stock_volume": {"unit_of_measurement": "mL", "icon": "mdi:bottle-tonic"},
    "fill_level": {"unit_of_measurement": "%", "icon": "mdi:gauge"},
    "gross_weight": {
        "unit_of_measurement": "g",
        "icon": "mdi:scale",
        "entity_category": ENTITY_CATEGORY_DIAGNOSTIC,
    },
    "last_withdrawal": {"unit_of_measurement": "mL", "icon": "mdi:cup-water"},
    "total_consumption": {
        "unit_of_measurement": "mL",
        "icon": "mdi:chart-line",
        "state_class": STATE_CLASS_TOTAL_INCREASING,
    },
    "average_dose": {"unit_of_measurement": "mL", "icon": "mdi:beaker-outline"},
    "remaining_washes": {"icon": "mdi:washing-machine"},
}

BINARY_SENSORS = {
    "bottle_present": {"icon": "mdi:bottle-tonic-outline"},
    "reorder": {"device_class": DEVICE_CLASS_PROBLEM, "icon": "mdi:cart-arrow-down"},
}

TEXT_SENSORS = {
    "status": {"icon": "mdi:information-outline"},
    "event": {"icon": "mdi:history"},
}


def _sensor_schema(options):
    return sensor.sensor_schema(
        **{"accuracy_decimals": 0, "state_class": STATE_CLASS_MEASUREMENT, **options}
    )


CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(DodenaScale),
            cv.Required("storage_key"): cv.All(cv.string_strict, cv.Length(min=1)),
            cv.Required("label"): cv.string_strict,
            cv.Required(CONF_RAW_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional("bottle_slots", default=2): cv.int_range(min=1, max=6),
            cv.Optional("bottle_volume", default=1200): cv.float_range(min=100, max=10000),
            cv.Optional("max_withdrawal", default=150): cv.float_range(min=20, max=1000),
            cv.Optional("max_load", default=10000): cv.float_range(min=500, max=50000),
            cv.Optional(
                "removal_timeout", default="12h"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_ON_UPDATE): automation.validate_automation(single=True),
            cv.Optional(CONF_ON_ACTIVITY): automation.validate_automation(single=True),
        }
    )
    .extend({cv.Required(key): cv.use_id(number.Number) for key in SETTINGS})
    .extend({cv.Optional(key): _sensor_schema(o) for key, o in SENSORS.items()})
    .extend(
        {
            cv.Optional(key): binary_sensor.binary_sensor_schema(**options)
            for key, options in BINARY_SENSORS.items()
        }
    )
    .extend(
        {
            cv.Optional(key): text_sensor.text_sensor_schema(**options)
            for key, options in TEXT_SENSORS.items()
        }
    )
    .extend(cv.polling_component_schema("500ms"))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    for key in (
        "storage_key",
        "label",
        "bottle_slots",
        "bottle_volume",
        "max_withdrawal",
        "max_load",
        "removal_timeout",
    ):
        cg.add(getattr(var, f"set_{key}")(config[key]))

    for key in (CONF_RAW_SENSOR, *SETTINGS):
        cg.add(getattr(var, f"set_{key}")(await cg.get_variable(config[key])))

    for keys, create in (
        (SENSORS, sensor.new_sensor),
        (BINARY_SENSORS, binary_sensor.new_binary_sensor),
        (TEXT_SENSORS, text_sensor.new_text_sensor),
    ):
        for key in keys:
            if key in config:
                entity = await create(config[key])
                cg.add(getattr(var, f"set_{key}_sensor")(entity))

    if CONF_ON_UPDATE in config:
        await automation.build_automation(
            var.get_update_trigger(), [], config[CONF_ON_UPDATE]
        )
    if CONF_ON_ACTIVITY in config:
        await automation.build_automation(
            var.get_activity_trigger(), [], config[CONF_ON_ACTIVITY]
        )
