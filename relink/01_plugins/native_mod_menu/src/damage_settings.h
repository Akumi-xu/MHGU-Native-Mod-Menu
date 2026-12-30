#pragma once

#define DAMAGE_SETTINGS_SYMBOL "gu_native_menu_damage_settings_v1"

enum DamageSetting {
    DAMAGE_SIZE, DAMAGE_OUTLINE_WIDTH, DAMAGE_FULL_OPACITY, DAMAGE_LIFETIME,
    DAMAGE_HIGHLIGHT_R, DAMAGE_NORMAL_R = DAMAGE_HIGHLIGHT_R + 4,
    DAMAGE_OUTLINE_R = DAMAGE_NORMAL_R + 4, DAMAGE_SETTINGS_TOTAL = DAMAGE_OUTLINE_R + 4,
};
enum { DAMAGE_TIME_BOUND = 5, DAMAGE_RESTORE = 6 };

#ifndef __arm__
#include <stdbool.h>
#include <stddef.h>
typedef void (*DamagePrefReader)(void *context, const char *key, const char *value);
bool damage_save_value(const char *save_root, const char *key, const char *value);
void damage_read_values(const char *save_root, DamagePrefReader on_value, void *context);
#endif
