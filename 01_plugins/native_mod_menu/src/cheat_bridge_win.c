#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "cheat_bridge.h"
#include "damage_settings.h"
#include "mod_switch.h"

/* Recomp engine module API 1, runtime/engine_module_api.h. */
typedef struct {
    uint32_t api;
    void (*log)(const char *, ...);
    bool (*setting)(const char *, char *, size_t);
    const char *module_dir;
    const char *port_version;
} MhguHost;
typedef struct { const char *name; void (*shutdown)(void); } MhguEngineModule;

/* Only the ARM argument/result registers at the start of Recomp's Cpu are used. */
typedef struct { uint32_t r[16]; } CpuRegisters;
typedef void (*GuestCall)(CpuRegisters *);

/* Module records from runtime/rt.h are owned by the stock loader. */
typedef struct {
    const char *name;
    uint32_t base, size;
    uint32_t text_off, text_size, ro_off, ro_size, data_off, data_size;
    uint32_t dynamic, init, fini, init_array, init_array_sz, fini_array, fini_array_sz;
    uint32_t symtab, strtab, strsz, nsyms;
    uint32_t tls_off, tls_size, bss_size, expected;
    const char *mod;
} Module;
_Static_assert(sizeof(Module) == 112, "unexpected module ABI");
static const Module *modules;
static const int *module_count, *exefs_count;
static uint32_t (*loader_module_symbol)(const Module *, const char *);
static const char *const *save_dir;

enum { MAX_CHEATS = 4096 };
static const uintptr_t guest_base = 0x10000000000ull;
static const MhguHost *host;
static uint32_t (*hle_register)(const char *, GuestCall);
static GuestCall (*hle_lookup_impl)(const char *);
static GuestCall menu_open;
static int (*cheats_count)(void);
static const char *(*cheats_name)(int);
static const char *(*cheats_file)(int);
static bool (*cheats_master)(int);
static bool (*cheats_on)(int);
static void (*cheats_rescan)(void);
static bool (*cheats_set)(const bool *, int, char *, size_t);

static uint32_t module_function(const Module *module, const char *symbol)
{
    uint32_t address = loader_module_symbol(module, symbol);
    uint32_t text_start = module->base + module->text_off;
    return !(address & 3) && address >= text_start && address - text_start < module->text_size
        ? address : 0;
}

static void mod_at(CpuRegisters *cpu)
{
    uint32_t index = cpu->r[0];
    uint32_t lookup = cpu->r[1];
    cpu->r[0] = 0;
    if (index == UINT32_MAX) {
        cpu->r[0] = MOD_DISCOVERY_VERSION;
        return;
    }
    int end = *module_count, first = *exefs_count;
    if (first < 2 || end < first || end > MOD_MAX_MODULES) {
        cpu->r[0] = UINT32_MAX;
        return;
    }
    if (lookup == SETTINGS_FOR_CONTROL) {
        for (int i = first; i < end; ++i) {
            const Module *m = &modules[i];
            if (index >= m->base && index - m->base < m->size) {
                cpu->r[0] = module_function(m, MOD_SETTINGS_SYMBOL);
                break;
            }
        }
        return;
    }
    if (index >= (unsigned)(end - first)) {
        cpu->r[0] = UINT32_MAX;
        return;
    }
    const Module *m = &modules[first + index];
    if (!loader_module_symbol(m, "forge_onLoad"))
        return;
    cpu->r[0] = module_function(m, lookup == LOOKUP_SETTINGS ? MOD_SETTINGS_SYMBOL : MOD_CONTROL_SYMBOL);
}

static void mod_at_v1(CpuRegisters *cpu)
{
    if (cpu->r[0] == UINT32_MAX) {
        cpu->r[0] = 0x47554d01u;
        return;
    }
    uint32_t saved = cpu->r[1];
    cpu->r[1] = LOOKUP_SWITCH;
    mod_at(cpu);
    cpu->r[1] = saved;
}

/* Attack Damage Display v0.5: the Forge editor, saved snapshot and render copy. */
enum {
    DAMAGE_EDIT = 0x14050, DAMAGE_SAVED = 0x14130, DAMAGE_LIVE = 0x14ed0,
    DAMAGE_EDIT_LOCK = 0x14210, DAMAGE_LIVE_LOCK = 0x14fb0, DAMAGE_ENABLED = 0x160c4,
};

static uint8_t *find_damage_display(void)
{
    static uint8_t *cached;
    if (cached)
        return cached;
    const unsigned hook_original = 0x160c0;
    if (*exefs_count < 2 || *module_count > MOD_MAX_MODULES)
        return NULL;
    for (int i = *exefs_count; i < *module_count; ++i) {
        const Module *m = &modules[i];
        if (!m->name || strcmp(m->name, "attack_damage_display.nro") ||
            m->size != 0x17000 || m->text_size != 0xd000 || m->data_off != 0x14000 ||
            loader_module_symbol(m, "forge_onImGuiRender") != m->base + 0x3704)
            continue;
        uint8_t *guest = (uint8_t *)(guest_base + m->base);
        uint32_t original;
        memcpy(&original, guest + hook_original, sizeof(original));
        if (original < 0x03e00000 || original >= 0x03f00000 ||
            memcmp(guest + 0xd113, "Show attack damage", sizeof("Show attack damage")) ||
            memcmp(guest + 0xe40e, "mhgu-attack-damage-display v0.5",
                   sizeof("mhgu-attack-damage-display v0.5") - 1))
            return NULL;
        const struct { unsigned address; uint32_t instruction; } checks[] = {
            {0x37b4, 0xe28a10e5}, {0x3758, 0xe28a9f72}, {0x3fa0, 0xe5da90e5},
            {0x40b0, 0xe5ca9bf5}, {0x2f6c, 0xe5d2303f},
            {0x0e1c, 0xe5d20000}, {0x1044, 0x000152d4},
            {0x37c8, 0xe28a6008}, {0x37e4, 0xe28a8018},
            {0x382c, 0xe28a100c}, {0x383c, 0xe28a1010}, {0x384c, 0xe28a1014},
            {0x3e48, 0xe3a020e0}, {0x4058, 0xe28a1eb3}, {0x407c, 0xe3001b18},
        };
        for (unsigned k = 0; k < sizeof(checks) / sizeof(checks[0]); ++k) {
            uint32_t instruction;
            memcpy(&instruction, guest + checks[k].address, sizeof(instruction));
            if (instruction != checks[k].instruction)
                return NULL;
        }
        cached = guest;
        return cached;
    }
    return NULL;
}

static void damage_display(CpuRegisters *cpu)
{
    uint32_t command = cpu->r[0];
    cpu->r[0] = 0;
    if (command > TURN_ON)
        return;
    uint8_t *guest = find_damage_display();
    if (!guest)
        return;
    const unsigned config_enabled = 0x1412d, live_enabled = 0x14fad;
    if (command != QUERY) {
        uint8_t *edit = guest + DAMAGE_EDIT_LOCK, *live = guest + DAMAGE_LIVE_LOCK;
        if (__atomic_test_and_set(edit, __ATOMIC_ACQUIRE))
            return;
        if (!__atomic_test_and_set(live, __ATOMIC_ACQUIRE)) {
            uint8_t enabled = command == TURN_ON;
            guest[config_enabled] = enabled;
            guest[live_enabled] = enabled;
            __atomic_store_n(guest + DAMAGE_ENABLED, enabled, __ATOMIC_RELAXED);
            if (command == TURN_OFF)
                for (unsigned slot = 0; slot < 64; ++slot)
                    guest[0x143b8 + slot * 44 + 63] = 0;
            __atomic_clear(live, __ATOMIC_RELEASE);
        }
        __atomic_clear(edit, __ATOMIC_RELEASE);
    }
    cpu->r[0] = __atomic_load_n(guest + DAMAGE_ENABLED, __ATOMIC_RELAXED) ? TURN_ON : TURN_OFF;
}

static const struct { const char *key; unsigned offset, scale; int min, max; } damage_number[] = {
    {"font_size", 0, 10, 80, 1280}, {"outline_width", 16, 10, 0, 100},
    {"full_opacity", 20, 100, 1, 5999}, {"lifetime", 24, 100, 2, 6000},
};
static const char *const damage_palette[] = {"highlight_color", "normal_color", "outline_color"};

static float get_damage_float(const uint8_t *p)
{
    float value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static int time_bound(const uint8_t *guest, unsigned index)
{
    const unsigned other = index == DAMAGE_FULL_OPACITY ? DAMAGE_LIFETIME : DAMAGE_FULL_OPACITY;
    unsigned offset = damage_number[other].offset;
    float in_use = get_damage_float(guest + DAMAGE_LIVE + offset);
    float saved = get_damage_float(guest + DAMAGE_SAVED + offset);
    float limit = index == DAMAGE_FULL_OPACITY
        ? (in_use < saved ? in_use : saved) : (in_use > saved ? in_use : saved);
    if (!(limit > 0.0f && limit <= 60.0f))
        return index == DAMAGE_FULL_OPACITY ? 1 : 6000;
    int rounded = (int)(limit * 100.0f);
    if (index == DAMAGE_FULL_OPACITY)
        return rounded / 100.0f < limit ? rounded : rounded - 1;
    return rounded / 100.0f > limit ? rounded : rounded + 1;
}

static bool apply_damage_setting(uint8_t *guest, unsigned index, int value)
{
    unsigned offset;
    char text[24];
    uint8_t bytes[4];
    const char *key;
    if (index < DAMAGE_HIGHLIGHT_R) {
        int min = damage_number[index].min, max = damage_number[index].max;
        if (index == DAMAGE_FULL_OPACITY)
            max = time_bound(guest, index);
        if (index == DAMAGE_LIFETIME)
            min = time_bound(guest, index);
        if (value < min || value > max)
            return false;
        unsigned scale = damage_number[index].scale;
        float result = (float)value / scale;
        offset = damage_number[index].offset;
        key = damage_number[index].key;
        memcpy(bytes, &result, sizeof(result));
        snprintf(text, sizeof(text), "%u.%0*u", (unsigned)value / scale, scale == 10 ? 1 : 2,
                 (unsigned)value % scale);
    } else {
        if (value < 0 || value > 255)
            return false;
        unsigned palette = (index - DAMAGE_HIGHLIGHT_R) / 4;
        offset = (palette + 1) * 4;
        key = damage_palette[palette];
        memcpy(bytes, guest + DAMAGE_LIVE + offset, sizeof(bytes));
        bytes[(index - DAMAGE_HIGHLIGHT_R) % 4] = (uint8_t)value;
        snprintf(text, sizeof(text), "#%02X%02X%02X%02X", bytes[0], bytes[1], bytes[2], bytes[3]);
    }
    if (!damage_save_value(*save_dir, key, text)) {
        host->log("[native mod menu] could not save gu_damage_settings.ini (%s)\n", key);
        return false;
    }
    memcpy(guest + DAMAGE_EDIT + offset, bytes, sizeof(bytes));
    memcpy(guest + DAMAGE_SAVED + offset, bytes, sizeof(bytes));
    memcpy(guest + DAMAGE_LIVE + offset, bytes, sizeof(bytes));
    return true;
}

typedef struct {
    float numbers[4];
    uint32_t palettes[3];
    bool has_number[4], has_palette[3];
} DamagePrefs;

static void read_damage_value(void *context, const char *key, const char *text)
{
    DamagePrefs *prefs = context;
    for (unsigned i = 0; i < 4; ++i) {
        if (strcmp(key, damage_number[i].key))
            continue;
        char *end;
        float number = strtof(text, &end);
        unsigned scale = damage_number[i].scale;
        if (end != text && !*end && number >= (float)damage_number[i].min / scale &&
            number <= (float)damage_number[i].max / scale) {
            prefs->numbers[i] = number;
            prefs->has_number[i] = true;
        }
        return;
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (strcmp(key, damage_palette[i]))
            continue;
        static const char hex[] = "0123456789ABCDEFabcdef";
        if (*text == '#' && strlen(text + 1) == 8 && strspn(text + 1, hex) == 8) {
            uint32_t n = (uint32_t)strtoul(text + 1, NULL, 16);
            prefs->palettes[i] = (n >> 24) | ((n >> 8) & 0xff00u) |
                ((n << 8) & 0xff0000u) | (n << 24);
            prefs->has_palette[i] = true;
        }
        return;
    }
}

static void restore_damage_settings(uint8_t *guest)
{
    DamagePrefs prefs = {0};
    damage_read_values(*save_dir, read_damage_value, &prefs);
    float full = prefs.has_number[DAMAGE_FULL_OPACITY] ? prefs.numbers[DAMAGE_FULL_OPACITY]
        : get_damage_float(guest + DAMAGE_LIVE + damage_number[DAMAGE_FULL_OPACITY].offset);
    float life = prefs.has_number[DAMAGE_LIFETIME] ? prefs.numbers[DAMAGE_LIFETIME]
        : get_damage_float(guest + DAMAGE_LIVE + damage_number[DAMAGE_LIFETIME].offset);
    if (!(full > 0 && full < life))
        prefs.has_number[DAMAGE_FULL_OPACITY] = prefs.has_number[DAMAGE_LIFETIME] = false;
    for (unsigned i = 0; i < 4; ++i) {
        if (prefs.has_number[i]) {
            unsigned off = damage_number[i].offset;
            memcpy(guest + DAMAGE_EDIT + off, &prefs.numbers[i], 4);
            memcpy(guest + DAMAGE_SAVED + off, &prefs.numbers[i], 4);
            memcpy(guest + DAMAGE_LIVE + off, &prefs.numbers[i], 4);
        }
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (prefs.has_palette[i]) {
            unsigned off = (i + 1) * 4;
            memcpy(guest + DAMAGE_EDIT + off, &prefs.palettes[i], 4);
            memcpy(guest + DAMAGE_SAVED + off, &prefs.palettes[i], 4);
            memcpy(guest + DAMAGE_LIVE + off, &prefs.palettes[i], 4);
        }
    }
}

static void damage_settings(CpuRegisters *cpu)
{
    unsigned command = cpu->r[0], index = cpu->r[1];
    int value = (int32_t)cpu->r[2];
    cpu->r[0] = 0;
    uint8_t *guest = find_damage_display();
    if (!guest || !save_dir) {
        if (command == DAMAGE_RESTORE)
            cpu->r[0] = 1;
        return;
    }
    if (command == SETTINGS_COUNT) {
        cpu->r[0] = DAMAGE_SETTINGS_TOTAL;
        return;
    }
    if (index >= DAMAGE_SETTINGS_TOTAL)
        return;
    if (command == DAMAGE_RESTORE || command == SETTINGS_WRITE) {
        CpuRegisters overlay = {0};
        menu_open(&overlay);
        uint8_t *edit = guest + DAMAGE_EDIT_LOCK, *live = guest + DAMAGE_LIVE_LOCK;
        if (overlay.r[0] || __atomic_test_and_set(edit, __ATOMIC_ACQUIRE))
            return;
        if (!__atomic_test_and_set(live, __ATOMIC_ACQUIRE)) {
            if (command == DAMAGE_RESTORE) {
                restore_damage_settings(guest);
                cpu->r[0] = 1;
            } else {
                cpu->r[0] = apply_damage_setting(guest, index, value);
            }
            __atomic_clear(live, __ATOMIC_RELEASE);
        }
        __atomic_clear(edit, __ATOMIC_RELEASE);
    } else if (command == DAMAGE_TIME_BOUND && (index == DAMAGE_FULL_OPACITY || index == DAMAGE_LIFETIME)) {
        cpu->r[0] = time_bound(guest, index);
    } else if (command == SETTINGS_READ) {
        if (index >= DAMAGE_HIGHLIGHT_R)
            cpu->r[0] = guest[DAMAGE_LIVE + 4 + index - DAMAGE_HIGHLIGHT_R];
        else {
            float current = get_damage_float(guest + DAMAGE_LIVE + damage_number[index].offset);
            if (current >= 0.0f && current <= 128.0f)
                cpu->r[0] = (unsigned)(current * damage_number[index].scale + 0.5f);
        }
    }
}

static CheatRow *guest_row(uint32_t address, uint32_t size)
{
    if (!address || size != sizeof(CheatRow) || (address & 3))
        return NULL;
    uintptr_t start = guest_base + address;
    MEMORY_BASIC_INFORMATION region;
    if (!VirtualQuery((void *)start, &region, sizeof(region)) ||
        region.State != MEM_COMMIT || (region.Protect & PAGE_GUARD) ||
        (region.Protect & 0xff) != PAGE_READWRITE)
        return NULL;
    uintptr_t end = (uintptr_t)region.BaseAddress + region.RegionSize;
    if (end - start < size || (uint64_t)address + size > UINT64_C(0x100000000))
        return NULL;
    return (CheatRow *)start;
}

static void make_caption(char out[96], const char *name)
{
    char heading[96];
    snprintf(heading, sizeof(heading), "%s", name);
    char *end = strstr(heading, "//");
    if (!end)
        end = heading + strlen(heading);
    while (end > heading && end[-1] == ' ')
        --end;
    *end = 0;

    wchar_t text[96];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, heading, -1, text, 96) &&
        !MultiByteToWideChar(54936, MB_ERR_INVALID_CHARS, heading, -1, text, 96)) {
        strcpy(out, "Cheat");
        return;
    }
    unsigned width = 0, position = 0;
    while (text[position]) {
        unsigned character = text[position];
        if (character < 32 || character == '<' || character == '>')
            character = text[position] = ' ';
        if (character >= 0xd800 && character <= 0xdfff) {
            text[position] = 0x2026;
            ++position;
            break;
        }
        width += character < 0x100 ? 1 : 2;
        if (width > 22 && text[position + 1]) {
            text[position++] = 0x2026;
            break;
        }
        ++position;
    }
    text[position] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, text, -1, out, 96, NULL, NULL) || !out[0])
        strcpy(out, "Cheat");
}

static bool toggle(int index, int count, const CheatRow *row)
{
    /* A refresh in F1 may have moved this row since it was drawn. */
    if (cheats_master(index) || strncmp(row->name, cheats_name(index), sizeof(row->name)) ||
        strncmp(row->file, cheats_file(index), sizeof(row->file)))
        return false;
    bool enabled[MAX_CHEATS];
    for (int i = 0; i < count; ++i)
        enabled[i] = cheats_on(i);
    enabled[index] = !enabled[index];
    char error[512];
    if (!cheats_set(enabled, count, error, sizeof(error))) {
        host->log("[native cheat menu] %s\n", error);
        return false;
    }
    return true;
}

static void service(CpuRegisters *cpu)
{
    uint32_t command = cpu->r[0];
    cpu->r[0] = 0;
    if (command == CHEAT_PROBE) {
        cpu->r[0] = CHEAT_BRIDGE_VERSION;
        return;
    }
    /* Like F1's settings operations, this runs on the game's thread. The
     * cheat engine coordinates rescans with its separate per-frame VM. */
    CpuRegisters overlay = {0};
    menu_open(&overlay);
    if (overlay.r[0]) {
        cpu->r[0] = CHEAT_BUSY;
        return;
    }
    if (command == CHEAT_RESCAN)
        cheats_rescan();
    int count = cheats_count();
    if (count < 0 || count > MAX_CHEATS)
        return;
    if (command == CHEAT_COUNT || command == CHEAT_RESCAN) {
        cpu->r[0] = count;
        return;
    }
    if (cpu->r[1] >= (uint32_t)count || (command != CHEAT_READ && command != CHEAT_TOGGLE))
        return;
    int index = (int)cpu->r[1];
    CheatRow *row = guest_row(cpu->r[2], cpu->r[3]);
    if (!row)
        return;
    if (command == CHEAT_TOGGLE) {
        cpu->r[0] = toggle(index, count, row);
    } else {
        row->state = cheats_master(index) ? CHEAT_MASTER : cheats_on(index) ? CHEAT_ON : CHEAT_OFF;
        snprintf(row->name, sizeof(row->name), "%s", cheats_name(index));
        snprintf(row->file, sizeof(row->file), "%s", cheats_file(index));
        make_caption(row->caption, row->name);
        cpu->r[0] = 1;
    }
}

__declspec(dllexport) const uint32_t mhgu_engine_module_api = 1;

__declspec(dllexport) bool mhgu_engine_module_entry(const MhguHost *api, MhguEngineModule *out)
{
    if (api->api != mhgu_engine_module_api ||
        (strcmp(api->port_version, "0.18.1") != 0 && strcmp(api->port_version, "0.21.1") != 0
        && strcmp(api->port_version, "0.21.7") != 0 && strcmp(api->port_version, "0.22.2") != 0
        && strcmp(api->port_version, "0.23.4") != 0)) {
        api->log("[native cheat menu] requires Recomp 0.18.1, 0.21.1, 0.21.7, 0.22.2 or 0.23.4 with module API 1\n");
        return false;
    }
    HMODULE exe = GetModuleHandleW(NULL);
#define BIND(symbol) do { \
        FARPROC address = GetProcAddress(exe, #symbol); \
        memcpy(&symbol, &address, sizeof(symbol)); \
        if (!symbol) { api->log("[native cheat menu] missing %s\n", #symbol); return false; } \
    } while (0)
    BIND(hle_register);
    BIND(hle_lookup_impl);
    BIND(cheats_count);
    BIND(cheats_name);
    BIND(cheats_file);
    BIND(cheats_master);
    BIND(cheats_on);
    BIND(cheats_rescan);
    BIND(cheats_set);
    BIND(loader_module_symbol);
#undef BIND
    modules = (const Module *)(uintptr_t)GetProcAddress(exe, "g_modules");
    module_count = (const int *)(uintptr_t)GetProcAddress(exe, "g_nmodules");
    exefs_count = (const int *)(uintptr_t)GetProcAddress(exe, "g_nexefs");
    save_dir = (const char *const *)(uintptr_t)GetProcAddress(exe, "g_save_dir");
    menu_open = hle_lookup_impl("forge_graphics_isMenuOpen");
    if (!menu_open) {
        api->log("[native cheat menu] missing Forge overlay state\n");
        return false;
    }
    host = api;
    /* NRO import fallback finds an existing HLE slot with this same name. */
    hle_register(CHEAT_BRIDGE_SYMBOL, service);
    if (modules && module_count && exefs_count) {
        hle_register("gu_native_menu_mod_at_v1", mod_at_v1);
        hle_register(MOD_DISCOVERY_SYMBOL, mod_at);
        hle_register(MOD_DAMAGE_DISPLAY_SYMBOL, damage_display);
        hle_register(DAMAGE_SETTINGS_SYMBOL, damage_settings);
    }
    out->name = "GU Native Cheat Menu";
    api->log("[native cheat menu] bridge ready\n");
    return true;
}
