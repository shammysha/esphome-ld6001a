import esphome.codegen as cg
from esphome.components import uart
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_THROTTLE
from esphome import pins

DEPENDENCIES = ["uart"]
MULTI_CONF = True

ld6001a_ns = cg.esphome_ns.namespace("ld6001a")
LD6001AComponent = ld6001a_ns.class_("LD6001AComponent", cg.Component, uart.UARTDevice)

CONF_LD6001A_ID = "ld6001a_id"
CONF_RESET_PIN = "reset_pin"
CONF_GROUND_RADIUS_CM = "ground_radius_cm"
CONF_INSTALLATION_HEIGHT_CM = "installation_height_cm"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(LD6001AComponent),
        cv.Optional(CONF_THROTTLE, default="200ms"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(milliseconds=1)),
        ),
        cv.Optional(CONF_RESET_PIN): pins.internal_gpio_output_pin_schema,
        # заводской радиус обзора (0.5~8м) и высота монтажа — задаются один раз при
        # старте через AT+RANGE / AT+HEIGHTD, не runtime-настройка
        cv.Optional(CONF_GROUND_RADIUS_CM, default=600): cv.int_range(min=10, max=800),
        cv.Optional(CONF_INSTALLATION_HEIGHT_CM, default=270): cv.int_range(min=50, max=500),
    }
).extend(uart.UART_DEVICE_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    cg.add(var.set_throttle(config[CONF_THROTTLE]))
    cg.add(var.set_ground_radius_cm(config[CONF_GROUND_RADIUS_CM]))
    cg.add(var.set_installation_height_cm(config[CONF_INSTALLATION_HEIGHT_CM]))

    if CONF_RESET_PIN in config:
        reset_pin = await cg.gpio_pin_expression(config[CONF_RESET_PIN])
        cg.add(var.set_reset_pin(reset_pin))
