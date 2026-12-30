#include <stdbool.h>
#include <stdint.h>

#include "cheat_bridge.h"
#include "damage_settings.h"
#include "mod_switch.h"

typedef uint32_t Word;
typedef Word (*Call)(Word, Word, Word, Word);
typedef Word (*Control)(Word);
typedef Word (*Settings)(Word, Word, Word);
typedef struct { uint16_t major, minor, patch; char name[64]; } PluginInitParam;
typedef struct { void *target, *detour, *original, *context; void **cell; bool has_context; } Hook;
extern Word forge_mem_getMainTextAddr(void);
extern Hook forge_hook_create(void *, void *, void **);
extern void forge_log(int, const char *, ...);
#ifdef MENU_ANDROID
extern Word menu_forge_mod_at(Word, Word);
#define gu_native_menu_mod_at_v2 menu_forge_mod_at
static Word gu_native_menu_cheats_v1(Word a, Word b, Word c, Word d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
static Word gu_native_menu_damage_display_v1(Word command)
{
    (void)command;
    return 0;
}
static Word gu_native_menu_damage_settings_v1(Word command, Word index, Word value)
{
    (void)command; (void)index; (void)value;
    return 0;
}
#else
extern Word gu_mod_control_hp(Word) __attribute__((weak));
extern Word gu_mod_control_bow(Word) __attribute__((weak));
extern Word gu_mod_control_teleport(Word) __attribute__((weak));
extern Word gu_native_menu_mod_at_v2(Word, Word);
extern Word gu_native_menu_cheats_v1(Word, Word, Word, Word);
extern Word gu_native_menu_damage_display_v1(Word);
extern Word gu_native_menu_damage_settings_v1(Word, Word, Word);
#endif

#define EXPORT __attribute__((visibility("default")))
#define FIELD(type, object, offset) (*(type *)(uintptr_t)((object) + (offset)))

enum {
    TOP_UPDATE = 0x66f0a8, TOP_INPUT = 0x66f868, TOP_PAINT = 0x62d1ac,
    TOWN_START_VTABLE = 0x177e424, QUEST_START_VTABLE = 0x177aeb8,
    SELECTOR = 0xd8, ROW = 0x0d, PER_PAGE = 0x0e, PAGE = 0x10, PAGES = 0x12, TOTAL = 0x14,
    MENU_PAD = 0x2126888, PRESSED = 0x6bfc, REPEATED = 0x6c34,
    ACCEPT = 0x2000, CANCEL = 0x4000, REFRESH = 0x1000,
    UP = 0x10, DOWN = 0x40, UP_DOWN = UP | DOWN,
    PAGE_LEFT = 0x80, PAGE_RIGHT = 0x20, PAGE_MOVE = PAGE_LEFT | PAGE_RIGHT,
    MOD_PAGE = 2, MAX_ROWS_PER_PAGE = 8,
    MAX_SETTINGS = 128,
};

typedef struct {
    Control control;
    const char *name;
    Settings settings;
} Mod;

enum MenuView { ENTRIES, MODS, CHEATS, PARAMETERS };

static Word base, owner, cursor;
static Call original_update, original_input, original_paint;
static bool installed, cheat_bridge, mod_discovery, toggle_failed;
static enum MenuView view;
static Mod mods[MOD_MAX_MODULES];
static unsigned count, mod_page, stock_count, page_start, entry_row, cheat_count, cheat_page;
static unsigned mod_row, settings_count, settings_page;
static Settings settings;
/* Native description entries are 12 bytes. 0xff in byte 4 skips the stock lookup. */
static Word descriptions[(MOD_PAGE + 1) * MAX_ROWS_PER_PAGE][3];
static CheatRow cheat_rows[MAX_ROWS_PER_PAGE];
static char labels[MAX_ROWS_PER_PAGE][112];

static Word native(Word off, Word a, Word b, Word c, Word d)
{
    return ((Call)(uintptr_t)(base + off))(a, b, c, d);
}

static void sound(Word id)
{
    native(0x54f260, 0, id, 0, 0);
}

static void set_text(Word ui, Word node, Word part, const char *text)
{
    native(0x56ea08, ui, node, part, (Word)(uintptr_t)text);
}

static void add_mod(Control control, const char *name, Settings options)
{
    if ((!control && !options) || !name || !*name || count == MOD_MAX_MODULES)
        return;
    unsigned length = 0;
    while (length <= 60 && name[length])
        ++length;
    if (length <= 60)
        mods[count++] = (Mod){control, name, options};
}

static unsigned get_settings_count(Settings options)
{
    Word items = options ? options(SETTINGS_COUNT, 0, 0) : 0;
    return items <= MAX_SETTINGS ? items : 0;
}

#ifndef MENU_ANDROID
static void add_legacy(Control control, const char *name)
{
    if (!control || !control(QUERY))
        return;
    Settings options = mod_discovery
        ? (Settings)(uintptr_t)gu_native_menu_mod_at_v2((Word)(uintptr_t)control, SETTINGS_FOR_CONTROL)
        : 0;
    add_mod(control, name, get_settings_count(options) ? options : 0);
}
#endif

static Word damage_options(Word command, Word index, Word value)
{
    static const Setting params[DAMAGE_SETTINGS_TOTAL] = {
        {"字号", "", 80, 1280, 10, 1},
        {"描边宽度", "", 0, 100, 5, 1},
        {"完全不透明时长", "s", 1, 5999, 5, 2},
        {"总显示时长", "s", 2, 6000, 5, 2},
        {"高亮红", "", 0, 255, 5, 0}, {"高亮绿", "", 0, 255, 5, 0},
        {"高亮蓝", "", 0, 255, 5, 0}, {"高亮不透明度", "", 0, 255, 5, 0},
        {"普通红", "", 0, 255, 5, 0}, {"普通绿", "", 0, 255, 5, 0},
        {"普通蓝", "", 0, 255, 5, 0}, {"普通不透明度", "", 0, 255, 5, 0},
        {"描边红", "", 0, 255, 5, 0}, {"描边绿", "", 0, 255, 5, 0},
        {"描边蓝", "", 0, 255, 5, 0}, {"描边不透明度", "", 0, 255, 5, 0},
    };
    if (command != SETTINGS_DESCRIBE)
        return gu_native_menu_damage_settings_v1(command, index, value);
    if (index >= DAMAGE_SETTINGS_TOTAL)
        return 0;
    if (index == DAMAGE_FULL_OPACITY || index == DAMAGE_LIFETIME) {
        static Setting time;
        time = params[index];
        int bound = (int32_t)gu_native_menu_damage_settings_v1(DAMAGE_TIME_BOUND, index, 0);
        if (index == DAMAGE_FULL_OPACITY)
            time.max = bound;
        else
            time.min = bound;
        return (Word)(uintptr_t)&time;
    }
    return (Word)(uintptr_t)&params[index];
}

static void discover_mods(void)
{
    count = 0;
#ifndef MENU_ANDROID
    /* Older versions of the three original adapters expose individual names. */
    add_legacy(gu_mod_control_hp, "怪物血条");
    add_legacy(gu_mod_control_bow, "弓散射角度");
    add_legacy(gu_mod_control_teleport, "大怪区域传送");
#endif
    if (!mod_discovery)
        return;
    for (unsigned i = 0; i < MOD_MAX_MODULES; ++i) {
        Word address = gu_native_menu_mod_at_v2(i, LOOKUP_SWITCH);
        if (address == UINT32_MAX)
            break;
        Settings options = (Settings)(uintptr_t)gu_native_menu_mod_at_v2(i, LOOKUP_SETTINGS);
        if (!get_settings_count(options))
            options = 0;
        if (!address && !options)
            continue;
        Control control = (Control)(uintptr_t)address;
        Word state = control ? control(QUERY) : 0;
        if (state != TURN_ON && state != TURN_OFF)
            control = 0;
        bool present = false;
        for (unsigned j = 0; j < count; ++j)
            if (options && mods[j].settings == options)
                present = true;
        if (present)
            continue;
        if (control)
#ifdef MENU_ANDROID
            add_mod(control, (const char *)(uintptr_t)menu_forge_mod_at(i, LOOKUP_CAPTION), options);
#else
            add_mod(control, (const char *)(uintptr_t)control(GET_CAPTION), options);
#endif
        else if (options)
            add_mod(0, (const char *)(uintptr_t)options(SETTINGS_CAPTION, 0, 0), options);
    }
    if (gu_native_menu_damage_display_v1(QUERY))
        add_mod(gu_native_menu_damage_display_v1, "显伤",
                get_settings_count(damage_options) ? damage_options : 0);
}

static unsigned page_capacity(void)
{
    return FIELD(uint8_t, cursor, PER_PAGE);
}

static unsigned entries(void)
{
    return (count != 0) + cheat_bridge;
}

static unsigned list_pages(unsigned items)
{
    return items ? (items + page_capacity() - 1) / page_capacity() : 1;
}

static unsigned visible_rows(void)
{
    if (view == ENTRIES)
        return entries();
    unsigned remaining = view == MODS ? count - mod_page * page_capacity()
        : view == PARAMETERS ? settings_count - settings_page * page_capacity()
        : cheat_count - cheat_page * page_capacity();
    return remaining > page_capacity() ? page_capacity() : remaining ? remaining : 1;
}

static void resize_view(unsigned row)
{
    unsigned rows = visible_rows();
    FIELD(uint8_t, cursor, ROW) = row < rows ? row : rows - 1;
    FIELD(uint16_t, cursor, TOTAL) = page_start + rows;
}

static void clear_cheat_rows(void)
{
    for (unsigned i = 0; i < MAX_ROWS_PER_PAGE; ++i)
        cheat_rows[i].state = 0;
}

static void refresh_cheats(enum CheatCommand command)
{
    Word total = gu_native_menu_cheats_v1(command, 0, 0, 0);
    if (total == CHEAT_BUSY)
        return;
    cheat_count = total;
    if (cheat_page >= list_pages(cheat_count))
        cheat_page = list_pages(cheat_count) - 1;
    resize_view(FIELD(uint8_t, cursor, ROW));
}

static void select_view(enum MenuView next)
{
    view = next;
    toggle_failed = false;
    mod_page = 0;
    if (view == CHEATS) {
        cheat_count = cheat_page = 0;
        clear_cheat_rows();
        refresh_cheats(CHEAT_RESCAN);
    }
    resize_view(view == ENTRIES ? entry_row : 0);
}

static const Setting *get_setting(unsigned index)
{
    const Setting *item = (const Setting *)(uintptr_t)settings(SETTINGS_DESCRIBE, index, 0);
    if (!item || !item->label || !item->unit || item->min < -999999 || item->max > 999999 ||
        item->min > item->max || item->step <= 0 || item->step > 1999998 ||
        item->format > SETTING_BOOL)
        return 0;
    return item;
}

static void update_parameters(Word pressed, Word move, unsigned row)
{
    if (pressed & PAGE_MOVE) {
        unsigned index = settings_page * page_capacity() + row;
        const Setting *item = get_setting(index);
        if (!item)
            return;
        int32_t value = (int32_t)settings(SETTINGS_READ, index, 0);
        int32_t next = value < item->min ? item->min : value > item->max ? item->max : value;
        next += pressed & PAGE_RIGHT ? item->step : -item->step;
        next = next < item->min ? item->min : next > item->max ? item->max : next;
        if (next != value) {
            toggle_failed = settings(SETTINGS_WRITE, index, (Word)next) != 1;
            sound(toggle_failed ? 3 : 6);
        }
        return;
    }
    if (!(move & UP_DOWN))
        return;
    unsigned rows = visible_rows();
    if ((move & DOWN) && row == rows - 1 && settings_page + 1 < list_pages(settings_count)) {
        ++settings_page;
        resize_view(0);
        sound(6);
    } else if ((move & UP) && row == 0 && settings_page > 0) {
        --settings_page;
        resize_view(visible_rows() - 1);
        sound(6);
    } else {
        native(0x54ee98, cursor, move & UP_DOWN, 0, 0);
    }
}

/* The original update reads description metadata after navigation, including the
 * frame that first enters page three. Lend it a larger table for this call. */
static Word update(Word menu, Word mode, Word c, Word d)
{
    Word table = FIELD(Word, menu, 0xc0);
    Word type = FIELD(Word, menu, 0);
    Word sel = menu + SELECTOR;
    unsigned total = FIELD(uint16_t, sel, TOTAL);
    unsigned per_page = FIELD(uint8_t, sel, PER_PAGE);
    unsigned pages = FIELD(uint16_t, sel, PAGES);
    unsigned native_count = FIELD(Word, menu, 0xac);
    if (!installed || !table || FIELD(Word, menu, 0x48) != 0 ||
        (type != base + TOWN_START_VTABLE && type != base + QUEST_START_VTABLE) ||
        (per_page != 7 && per_page != MAX_ROWS_PER_PAGE) ||
        native_count <= per_page || native_count > MOD_PAGE * per_page)
        return original_update(menu, mode, c, d);

    if (pages == MOD_PAGE && total == native_count) {
        owner = menu;
        cursor = sel;
        stock_count = native_count;
        page_start = MOD_PAGE * per_page;
        discover_mods();
        if (!entries()) {
            cursor = 0;
            return original_update(menu, mode, c, d);
        }
        view = ENTRIES;
        FIELD(uint16_t, cursor, TOTAL) = page_start + entries();
        FIELD(uint16_t, cursor, PAGES) = MOD_PAGE + 1;
    } else if (!cursor || owner != menu || pages != MOD_PAGE + 1 ||
               total <= page_start || total > page_start + per_page) {
        return original_update(menu, mode, c, d);
    }

    Word *native_rows = (Word *)(uintptr_t)table;
    for (unsigned i = 0; i < stock_count; ++i)
        for (unsigned j = 0; j < 3; ++j)
            descriptions[i][j] = native_rows[i * 3 + j];
    for (unsigned i = stock_count; i < page_start; ++i)
        descriptions[i][1] = 0xff;
    for (unsigned i = page_start; i < page_start + per_page; ++i) {
        /* The stock help text for settings is available in every GU language. */
        descriptions[i][1] = 9u << 16;
        descriptions[i][2] = 0xffff007c;
    }
    FIELD(Word, menu, 0xc0) = (Word)(uintptr_t)descriptions;
    Word result = original_update(menu, mode, c, d);
    FIELD(Word, menu, 0xc0) = table;
    for (unsigned i = 0; i < stock_count; ++i)
        for (unsigned j = 0; j < 3; ++j)
            native_rows[i * 3 + j] = descriptions[i][j];
    return result;
}

static Word input(Word menu, Word b, Word c, Word d)
{
    if (!cursor || menu != owner || FIELD(uint16_t, cursor, PAGES) != MOD_PAGE + 1)
        return original_input(menu, b, c, d);

    Word pad = FIELD(Word, base, MENU_PAD);
    if (!pad)
        return original_input(menu, b, c, d);
    Word pressed = FIELD(Word, pad, PRESSED);
    Word move = pressed | FIELD(Word, pad, REPEATED);
    unsigned page = FIELD(uint16_t, cursor, PAGE);
    if (page != MOD_PAGE) {
        if (page != MOD_PAGE - 1 || stock_count == page_start ||
            ((move & PAGE_MOVE) && !(pressed & (ACCEPT | CANCEL))))
            return original_input(menu, b, c, d);

        /* The quest menu's second page has six stock rows. Keep the native
         * selectable count while it handles vertical movement or confirmation. */
        unsigned total = FIELD(uint16_t, cursor, TOTAL);
        FIELD(uint16_t, cursor, PAGES) = MOD_PAGE;
        FIELD(uint16_t, cursor, TOTAL) = stock_count;
        Word result = original_input(menu, b, c, d);
        FIELD(uint16_t, cursor, TOTAL) = total;
        FIELD(uint16_t, cursor, PAGES) = MOD_PAGE + 1;
        return result;
    }
    if (pressed & CANCEL) {
        if (view == ENTRIES)
            return 4;  /* original top menu's close result */
        if (view == PARAMETERS) {
            view = MODS;
            toggle_failed = false;
            resize_view(mod_row);
        } else {
            select_view(ENTRIES);
        }
        sound(2);
    } else if (view == PARAMETERS) {
        update_parameters(pressed, move, FIELD(uint8_t, cursor, ROW));
    } else if (view == MODS && (pressed & REFRESH)) {
        unsigned row = FIELD(uint8_t, cursor, ROW);
        unsigned index = mod_page * page_capacity() + row;
        Settings options = index < count ? mods[index].settings : 0;
        unsigned items = get_settings_count(options);
        if (items) {
            mod_row = row;
            settings = options;
            settings_count = items;
            settings_page = 0;
            view = PARAMETERS;
            toggle_failed = false;
            resize_view(0);
            sound(1);
        }
    } else if (pressed & ACCEPT) {
        unsigned row = FIELD(uint8_t, cursor, ROW);
        if (view == ENTRIES) {
            entry_row = row;
            select_view(count && row == 0 ? MODS : CHEATS);
        } else if (view == MODS) {
            unsigned index = mod_page * page_capacity() + row;
            if (index < count) {
                Control control = mods[index].control;
                Word state = control ? control(QUERY) : 0;
                if (!control)
                    return 0;
                Word target = state == TURN_ON ? TURN_OFF : TURN_ON;
                toggle_failed = (state != TURN_ON && state != TURN_OFF) || control(target) != target;
                if (toggle_failed) {
                    sound(3);
                    return 0;
                }
            }
        } else {
            unsigned index = cheat_page * page_capacity() + row;
            if (row >= page_capacity() || index >= cheat_count ||
                cheat_rows[row].state == 0 || cheat_rows[row].state == CHEAT_MASTER) {
                sound(3);
                return 0;
            }
            CheatRow *selected = &cheat_rows[row];
            toggle_failed = gu_native_menu_cheats_v1(CHEAT_TOGGLE, index,
                (Word)(uintptr_t)selected, sizeof(*selected)) != 1;
            if (toggle_failed) {
                sound(3);
                return 0;
            }
        }
        sound(1);
    } else {
        if (view == MODS && (pressed & PAGE_MOVE)) {
            unsigned pages = list_pages(count);
            if (pages > 1) {
                mod_page = (mod_page + ((pressed & PAGE_RIGHT) ? 1 : pages - 1)) % pages;
                resize_view(0);
                toggle_failed = false;
                sound(6);
            }
        } else if (view == CHEATS) {
            if (pressed & REFRESH) {
                clear_cheat_rows();
                refresh_cheats(CHEAT_RESCAN);
                toggle_failed = false;
                sound(1);
            } else if (pressed & PAGE_MOVE) {
                unsigned pages = list_pages(cheat_count);
                if (pages > 1) {
                    cheat_page = (cheat_page + ((pressed & PAGE_RIGHT) ? 1 : pages - 1)) % pages;
                    clear_cheat_rows();
                    resize_view(0);
                    toggle_failed = false;
                    sound(6);
                }
            } else {
                refresh_cheats(CHEAT_COUNT);
            }
        }
        native(0x54ee98, cursor, move & (view == ENTRIES ? UP_DOWN | PAGE_MOVE : UP_DOWN), 0, 0);
    }
    return 0;
}

static char *copy_text(char *out, const char *text, unsigned max)
{
    while (max-- && *text)
        *out++ = *text++;
    return out;
}

static char *append_number(char *out, unsigned number)
{
    char digits[10];
    unsigned n = 0;
    do {
        digits[n++] = '0' + number % 10;
        number /= 10;
    } while (number);
    while (n)
        *out++ = digits[--n];
    return out;
}

static bool same_text(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

/* Enhanced v1.4.21 publishes the sheathe choices as ordinary bools.
 * Match its exported labels so reordered or absent rows remain safe. */
static const char *world_sheathe_label(const char *label)
{
    const Mod *mod = &mods[mod_page * page_capacity() + mod_row];
    if (!same_text(mod->name, "世界风格太刀"))
        return 0;
    if (same_text(label, "红书 R与B 神威居合"))
        return "红书纳刀";
    if (same_text(label, "蓝书 R与B 神威居合"))
        return "蓝书纳刀";
    return 0;
}

static void format_setting(unsigned row)
{
    unsigned index = settings_page * page_capacity() + row;
    const Setting *item = get_setting(index);
    if (!item) {
        *copy_text(labels[row], "参数不可用", 30) = 0;
        return;
    }
    int32_t value = (int32_t)settings(SETTINGS_READ, index, 0);
    const char *sheathe = item->format == SETTING_BOOL ? world_sheathe_label(item->label) : 0;
    char *out = copy_text(labels[row], sheathe ? sheathe : item->label, 60);
    out = copy_text(out, "　", 3);
    if (item->format == SETTING_BOOL) {
        const char *choice = sheathe ? (value ? "神威居合" : "特殊纳刀") : (value ? "开" : "关");
        *copy_text(out, choice, 12) = 0;
        return;
    }
    if (value < 0)
        *out++ = '-';
    unsigned magnitude = value < 0 ? 0u - (unsigned)value : (unsigned)value;
    unsigned scale = 1;
    for (unsigned i = 0; i < item->format; ++i)
        scale *= 10;
    out = append_number(out, magnitude / scale);
    if (scale > 1) {
        *out++ = '.';
        for (unsigned place = scale / 10; place; place /= 10)
            *out++ = '0' + (magnitude / place) % 10;
    }
    *copy_text(out, item->unit, 12) = 0;
}

static void draw_row(Word ui, unsigned node, unsigned row)
{
    if (view == ENTRIES) {
        set_text(ui, node, 1, count && row == 0 ? "MOD 开关" : "金手指开关");
        return;
    }
    if (view == MODS) {
        const Mod *mod = &mods[mod_page * page_capacity() + row];
        Word state = mod->control ? mod->control(QUERY) : 0;
        char *out = copy_text(labels[row], mod->name, 60);
        out = copy_text(out, state == TURN_ON ? "　开" : state == TURN_OFF ? "　关" : "", 6);
        *copy_text(out, mod->settings ? "　[X]" : "", 6) = 0;
    } else if (view == PARAMETERS) {
        format_setting(row);
    } else if (!cheat_count) {
        set_text(ui, node, 1, "暂无金手指");
        return;
    } else {
        CheatRow *item = &cheat_rows[row];
        unsigned index = cheat_page * page_capacity() + row;
        Word result = gu_native_menu_cheats_v1(CHEAT_READ, index, (Word)(uintptr_t)item, sizeof(*item));
        if (!result)
            item->state = 0;
        const char *state = item->state == CHEAT_MASTER ? " 常开" : item->state == CHEAT_ON ? " 开" : " 关";
        char *out = copy_text(labels[row], item->state ? item->caption : "…", 95);
        *copy_text(out, item->state ? state : "", 7) = 0;
    }
    set_text(ui, node, 1, labels[row]);
}

static const char *title(void)
{
    if (view == ENTRIES)
        return "菜单";
    if (toggle_failed)
        return view == PARAMETERS ? "参数：保存失败" : view == MODS ? "MOD：切换失败" : "金手指：切换失败";
    if (view == PARAMETERS && list_pages(settings_count) == 1)
        return "参数　左右调整";
    if (view == MODS && list_pages(count) == 1)
        return "MOD 开关";
    static char header[48];
    const char *prefix = view == PARAMETERS ? "参数 " : view == MODS ? "MOD 开关 " : "金手指开关 ";
    char *out = header;
    while (*prefix)
        *out++ = *prefix++;
    out = append_number(out, (view == PARAMETERS ? settings_page : view == MODS ? mod_page : cheat_page) + 1);
    *out++ = '/';
    out = append_number(out, list_pages(view == PARAMETERS ? settings_count : view == MODS ? count : cheat_count));
    *out = 0;
    return header;
}

static Word paint(Word ui, Word b, Word c, Word d)
{
    if (!cursor || FIELD(Word, ui, 0x4c) != cursor ||
        FIELD(uint16_t, cursor, PAGES) != MOD_PAGE + 1)
        return original_paint(ui, b, c, d);

    unsigned page = FIELD(uint16_t, cursor, PAGE);
    unsigned total = FIELD(uint16_t, cursor, TOTAL);
    if (page != MOD_PAGE) {
        if (page != MOD_PAGE - 1 || stock_count == page_start)
            return original_paint(ui, b, c, d);
        FIELD(uint16_t, cursor, TOTAL) = stock_count;
        FIELD(uint16_t, cursor, PAGES) = MOD_PAGE;
        Word result = original_paint(ui, b, c, d);
        FIELD(uint16_t, cursor, TOTAL) = total;
        FIELD(uint16_t, cursor, PAGES) = MOD_PAGE + 1;
        return result;
    }

    /* Borrow the first page's native layout and highlight, then supply our text.
     * Restoring the selector keeps the page counter and the native input in sync. */
    unsigned visible = visible_rows();
    FIELD(uint16_t, cursor, PAGE) = 0;
    FIELD(uint16_t, cursor, PAGES) = 1;
    FIELD(uint16_t, cursor, TOTAL) = visible;
    Word result = original_paint(ui, b, c, d);
    FIELD(uint16_t, cursor, TOTAL) = total;
    FIELD(uint16_t, cursor, PAGES) = MOD_PAGE + 1;
    FIELD(uint16_t, cursor, PAGE) = MOD_PAGE;
    set_text(ui, 0x0e, 3, title());
    const Word *nodes = (const Word *)(uintptr_t)(base + 0x1638f88);
    for (unsigned row = 0; row < visible; ++row) {
        draw_row(ui, nodes[row], row);
        bool selectable = view != CHEATS ||
            (cheat_count && cheat_rows[row].state && cheat_rows[row].state != CHEAT_MASTER);
        Word color = native(0x550354, selectable, row == FIELD(uint8_t, cursor, ROW), 0, 0);
        native(0x56e6fc, ui, nodes[row], 1, color);
    }
    return result;
}

static bool hook(Word offset, Word first, Word second, Call replacement, Call *original)
{
    Word entry = FIELD(Word, base, offset);
    Word target = FIELD(Word, base, offset + 4);
    bool stock = entry == first && target == second;
    // The Frontier SDK hooks the pause-menu update for its manual.
    bool chained_update = offset == TOP_UPDATE && entry == 0xe51ff004 && target && !(target & 3)
        && FIELD(Word, base, offset + 8) == 0xe24dd008
        && FIELD(Word, base, offset + 12) == 0xe1a05001;
    if (!stock && !chained_update)
        return false;
    forge_hook_create((void *)(uintptr_t)(base + offset), (void *)replacement, (void **)original);
    return *original != 0;
}

EXPORT void forge_onLoad(PluginInitParam *params)
{
    params->major = 2;
    params->minor = 0;
    params->patch = 0;
    const char name[] = "GU Native MOD Menu";
    for (unsigned i = 0; i < sizeof(name); ++i)
        params->name[i] = name[i];
}

EXPORT void forge_onInit(void)
{
    base = forge_mem_getMainTextAddr();
    cheat_bridge = gu_native_menu_cheats_v1(CHEAT_PROBE, 0, 0, 0) == CHEAT_BRIDGE_VERSION;
    mod_discovery = gu_native_menu_mod_at_v2(UINT32_MAX, LOOKUP_SWITCH) == MOD_DISCOVERY_VERSION;
    installed = hook(TOP_PAINT, 0xe92d4010, 0xe24dd008, paint, &original_paint)
        && hook(TOP_INPUT, 0xe92d48f0, 0xe1a04000, input, &original_input)
        && hook(TOP_UPDATE, 0xe92d41f0, 0xed2d8b02, update, &original_update);
    forge_log(installed ? 1 : 3, "[native-mod-menu] %s", installed ? "ready" : "native menu signature differs");
}

EXPORT void forge_onUpdate(float dt)
{
    (void)dt;
    static bool damage_restored;
    if (installed && mod_discovery && !damage_restored)
        damage_restored = gu_native_menu_damage_settings_v1(DAMAGE_RESTORE, 0, 0) != 0;
}
