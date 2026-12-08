"""SwitchRoo helpers: the named backlight colours, the buzzer tune table and
the addressable LED effects that SwitchRoo's packages call from lambdas.

`switchroo:` takes no settings and creates nothing at run time. Loading it
puts switchroo.h in every lambda's scope (as switchroo::...).
"""

import esphome.codegen as cg
import esphome.config_validation as cv

DEPENDENCIES = ["light"]

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    cg.add_define("USE_SWITCHROO")
