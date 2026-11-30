#pragma once
#include <stdint.h>

#define MOD_DISCOVERY_SYMBOL "gu_native_menu_mod_at_v2"
#define MOD_CONTROL_SYMBOL "gu_native_mod_switch_v1"
#define MOD_DAMAGE_DISPLAY_SYMBOL "gu_native_menu_damage_display_v1"
#define MOD_SETTINGS_SYMBOL "gu_native_mod_settings_v1"
#define MOD_DISCOVERY_VERSION 0x47554d02u
#define MOD_MAX_MODULES 128

enum ModCommand { QUERY, TURN_OFF, TURN_ON, GET_CAPTION };
enum ModLookup { LOOKUP_SWITCH, LOOKUP_SETTINGS, SETTINGS_FOR_CONTROL, LOOKUP_CAPTION };
enum SettingCommand { SETTINGS_COUNT, SETTINGS_DESCRIBE, SETTINGS_READ, SETTINGS_WRITE, SETTINGS_CAPTION };
enum SettingFormat { SETTING_BOOL = 4 };

typedef struct {
    const char *label;
    const char *unit;
    int32_t min, max, step;
    uint32_t format;
} Setting;

/* 0 means unavailable, TURN_OFF means off, TURN_ON means on. GET_CAPTION
 * returns a pointer to a static, NUL-terminated UTF-8 name (up to 60 bytes). */
