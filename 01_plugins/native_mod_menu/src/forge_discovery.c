#include <stdbool.h>
#include <stdint.h>

#include "mod_switch.h"

typedef struct {
    uint64_t base, size;
    uint32_t type, attributes, permissions, ipc_refs, device_refs, padding;
} MemoryInfo;

typedef struct {
    uint32_t name, value, size;
    uint8_t info, other;
    uint16_t section;
} Symbol;

typedef struct {
    uint32_t control, settings;
    const char *legacy_caption;
} ModExports;

extern uint32_t menu_query_memory(MemoryInfo *, uint32_t, uint32_t);
extern void forge_log(int, const char *, ...);

static ModExports mods[MOD_MAX_MODULES];
static unsigned count;

static bool contains(uint32_t size, uint32_t offset, uint32_t length)
{
    return offset <= size && length <= size - offset;
}

static uint32_t word(uint32_t base, uint32_t offset)
{
    return *(const uint32_t *)(uintptr_t)(base + offset);
}

static uint32_t unaligned_word(uint32_t base, uint32_t offset)
{
    const uint8_t *p = (const uint8_t *)(uintptr_t)(base + offset);
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool mapped(uint32_t base, uint32_t length, uint32_t permissions)
{
    MemoryInfo info;
    return length && menu_query_memory(&info, 0, base) == 0 &&
        info.base == base && info.size >= length && info.permissions == permissions;
}

static bool named(const char *name, uint32_t length, const char *expected)
{
    for (uint32_t i = 0; i < length && name[i] == expected[i]; ++i)
        if (!name[i])
            return true;
    return false;
}

static void collect(uint32_t base, uint32_t text, uint32_t limit)
{
    static const struct { const char *symbol, *caption; } legacy[] = {
        {"gu_mod_control_hp", "怪物血条"},
        {"gu_mod_control_bow", "弓散射角度"},
        {"gu_mod_control_teleport", "大怪区域传送"},
    };
    if (text < 0x80 || word(base, 0x10) != 0x304f524e || word(base, 0x20) != 0 ||
        word(base, 0x24) != text)
        return;
    uint32_t ro = word(base, 0x28), ro_size = word(base, 0x2c);
    uint32_t data = word(base, 0x30), data_size = word(base, 0x34);
    if (ro != text || !contains(limit, ro, ro_size) || data != ro + ro_size ||
        !contains(limit, data, data_size) || !mapped(base + ro, ro_size, 1) ||
        !mapped(base + data, data_size, 3))
        return;
    uint32_t size = data + data_size;
    uint32_t mod0 = word(base, 4);
    if (!contains(size, mod0, 8) || unaligned_word(base, mod0) != 0x30444f4d)
        return;
    uint32_t dynamic = mod0 + unaligned_word(base, mod0 + 4);
    uint32_t symbols = 0, strings = 0, strings_size = 0, hash = 0;
    while (!(dynamic & 3) && contains(size, dynamic, 8)) {
        uint32_t tag = word(base, dynamic);
        if (!tag)
            break;
        uint32_t value = word(base, dynamic + 4);
        switch (tag) {
        case 4: hash = value; break;
        case 5: strings = value; break;
        case 6: symbols = value; break;
        case 10: strings_size = value; break;
        }
        dynamic += 8;
    }
    if (!hash || !symbols || !strings || ((hash | symbols) & 3) ||
        !contains(size, hash, 8) || !contains(size, strings, strings_size))
        return;
    uint32_t entries = word(base, hash + 4);
    if (entries > size / sizeof(Symbol) || !contains(size, symbols, entries * sizeof(Symbol)))
        return;
    const Symbol *table = (const Symbol *)(uintptr_t)(base + symbols);
    ModExports found = {0};
    for (uint32_t i = 1; i < entries; ++i) {
        const Symbol *sym = &table[i];
        if (!sym->section || (sym->info & 15) != 2 || !(sym->info >> 4) ||
            sym->value < 0x80 || sym->value >= text || sym->name >= strings_size)
            continue;
        const char *name = (const char *)(uintptr_t)(base + strings + sym->name);
        uint32_t length = strings_size - sym->name;
        if (named(name, length, MOD_CONTROL_SYMBOL)) {
            found.control = base + sym->value;
            found.legacy_caption = 0;
        } else if (named(name, length, MOD_SETTINGS_SYMBOL)) {
            found.settings = base + sym->value;
        } else if (!found.control) {
            for (unsigned j = 0; j < sizeof(legacy) / sizeof(*legacy); ++j) {
                if (named(name, length, legacy[j].symbol)) {
                    found.control = base + sym->value;
                    found.legacy_caption = legacy[j].caption;
                    break;
                }
            }
        }
    }
    if (found.control || found.settings)
        mods[count++] = found;
}

static void scan(uint32_t start, uint32_t end)
{
    for (uint32_t at = start; at < end && count < MOD_MAX_MODULES;) {
        MemoryInfo info;
        if (menu_query_memory(&info, 0, at) != 0 || info.base > at ||
            info.size > (UINT64_C(1) << 32) || info.base + info.size <= at)
            break;
        uint64_t next = info.base + info.size;
        if (info.base == at && info.type == 3 && info.permissions == 5 && next <= end)
            collect(at, (uint32_t)info.size, end - at);
        if (next >= end)
            break;
        at = (uint32_t)next;
    }
}

uint32_t menu_forge_mod_at(uint32_t index, uint32_t kind)
{
    if (index == UINT32_MAX) {
        count = 0;
        /* Recomp 0.20.9 reserves these regions for Forge NROs. QueryMemory
         * allows gaps and validates each mapping before any direct read. */
        scan(0x03200000, 0x03e00000);
        scan(0xf0100000, 0xf8100000);
        forge_log(1, "[native-mod-menu] discovered %u Forge module(s) with menu exports", count);
        return MOD_DISCOVERY_VERSION;
    }
    if (index >= count)
        return UINT32_MAX;
    ModExports *mod = &mods[index];
    if (kind == LOOKUP_SETTINGS)
        return mod->settings;
    if (kind == LOOKUP_CAPTION)
        return mod->legacy_caption ? (uint32_t)(uintptr_t)mod->legacy_caption :
            ((uint32_t (*)(uint32_t))(uintptr_t)mod->control)(GET_CAPTION);
    return mod->control;
}
