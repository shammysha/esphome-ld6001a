import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import DEVICE_CLASS_DISTANCE, STATE_CLASS_MEASUREMENT, UNIT_METER

from . import CONF_LD6001A_ID, LD6001AComponent

DEPENDENCIES = ["ld6001a"]

MAX_TARGETS = 3

CONF_TARGET_COUNT = "target_count"
CONF_X = "x"
CONF_Y = "y"
CONF_Z = "z"


def _coord_schema():
    return sensor.sensor_schema(
        unit_of_measurement=UNIT_METER,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
        accuracy_decimals=2,
    )


def _target_schema():
    return cv.Schema(
        {
            cv.Optional(CONF_X): _coord_schema(),
            cv.Optional(CONF_Y): _coord_schema(),
            cv.Optional(CONF_Z): _coord_schema(),
        }
    )


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LD6001A_ID): cv.use_id(LD6001AComponent),
        cv.Optional(CONF_TARGET_COUNT): sensor.sensor_schema(
            icon="mdi:account-group",
            state_class=STATE_CLASS_MEASUREMENT,
        ),
    }
).extend({cv.Optional(f"target_{n + 1}"): _target_schema() for n in range(MAX_TARGETS)})


async def to_code(config):
    hub = await cg.get_variable(config[CONF_LD6001A_ID])

    if tc_config := config.get(CONF_TARGET_COUNT):
        sens = await sensor.new_sensor(tc_config)
        cg.add(hub.set_target_count_sensor(sens))

    for n in range(MAX_TARGETS):
        target_conf = config.get(f"target_{n + 1}")
        if not target_conf:
            continue
        if x_conf := target_conf.get(CONF_X):
            sens = await sensor.new_sensor(x_conf)
            cg.add(hub.set_target_x_sensor(n, sens))
        if y_conf := target_conf.get(CONF_Y):
            sens = await sensor.new_sensor(y_conf)
            cg.add(hub.set_target_y_sensor(n, sens))
        if z_conf := target_conf.get(CONF_Z):
            sens = await sensor.new_sensor(z_conf)
            cg.add(hub.set_target_z_sensor(n, sens))
