#pragma once
#include <stdint.h>

#define CHEAT_BRIDGE_SYMBOL "gu_native_menu_cheats_v1"
#define CHEAT_BRIDGE_VERSION 0x47554301u
#define CHEAT_BUSY UINT32_MAX

enum CheatCommand { CHEAT_PROBE, CHEAT_COUNT, CHEAT_RESCAN, CHEAT_READ, CHEAT_TOGGLE };
enum CheatState { CHEAT_OFF = 1, CHEAT_ON, CHEAT_MASTER };

typedef struct {
    uint32_t state;
    char name[96];
    char file[64];
    char caption[96];
} CheatRow;
