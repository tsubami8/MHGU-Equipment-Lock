// MHGU 1.4.0 (Windows Recomp, Forge): hunter equipment box locks.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uint16_t major, minor, patch; char name[64]; } ForgeInfo;
typedef struct { uint32_t words[6]; } ForgeHook;
typedef struct { float x, y; } Vec2;

extern uint32_t forge_mem_getMainTextAddr(void);
extern ForgeHook forge_hook_create(void *, void *, void **);
extern int forge_log(int, const char *, ...);
extern int forge_input_isDown(uint32_t);
extern int forge_input_isPressed(uint32_t);
extern int forge_input_isReleased(uint32_t);
extern int forge_input_getKeyPressed(char *, uint32_t);
extern int forge_input_getKeybind(const char *, char *, uint32_t);
extern int forge_input_getModKeybind(const char *, char *, uint32_t);
extern int forge_graphics_isMenuOpen(void);
extern int forge_fs_mountSaveData(void);
extern void forge_fs_unmountSaveData(void);
extern int forge_fs_fileExists(const char *);
extern int forge_fs_openFile(const char *, int, uint32_t *);
extern int forge_fs_closeFile(uint32_t);
extern int forge_fs_getFileSize(uint32_t, int64_t *);
extern int forge_fs_readFile(uint32_t, int64_t, void *, uint32_t);
extern uint32_t sdk_create(const char *, int64_t) __asm__("_ZN2nn2fs10CreateFileEPKcx");
extern uint32_t sdk_write(uint32_t, int64_t, const void *, uint32_t, const uint32_t *)
    __asm__("_ZN2nn2fs9WriteFileENS0_10FileHandleExPKvjRKNS0_11WriteOptionE");
extern uint32_t sdk_commit(const char *) __asm__("_ZN2nn2fs14CommitSaveDataEPKc");

extern bool igTreeNode_Str(const char *);
extern void igTreePop(void);
extern bool igCheckbox(const char *, bool *);
extern bool igCombo_Str(const char *, int *, const char *, int);
extern bool igButton(const char *, Vec2);
extern void igSameLine(float, float);
extern void igTextUnformatted(const char *, const char *);

#define READ32(address) (*(const volatile uint32_t *)(uintptr_t)(address))
#define READ16(address) (*(const volatile uint16_t *)(uintptr_t)(address))
#define READ8(address) (*(const volatile uint8_t *)(uintptr_t)(address))
#define WRITE16(address, value) (*(volatile uint16_t *)(uintptr_t)(address) = (value))
#define WRITE32(address, value) (*(volatile uint32_t *)(uintptr_t)(address) = (value))
#define LOG(...) forge_log(1, __VA_ARGS__)

enum {
    BOX_GLOBAL = 0x01a56fe8,
    HUNTER_SAVE = 0x01a85b58,
    INPUT_GLOBAL = 0x01a8c670,
    MELD_GLOBAL = 0x01a583a8,
    BOX_RECORDS = 0x1c,
    SORTED_RECORDS = 0x203bc,
    SORT_ORDER = 0x35b7c,
    RECORD_SIZE = 0x2c,
    RECORD_KIND = 4,
    RECORD_MARKER = 0x26,
    SLOT_COUNT = 2000,
    NO_SLOT = 0xffff,
    LOCK_SIGNATURE = 0xC74D,
    TALISMAN_KIND = 6,
    BUTTON_CONFIRM = 0x2000,
    BUTTON_CANCEL = 0x4000,
    NPAD_L3 = 4,
    NPAD_R3 = 5,
    NPAD_DIGITAL_BUTTONS = 16,
    MENU_SOUND = 0x74f260,
    SOUND_CONFIRM = 1,
    SOUND_CANCEL = 2,
    SOUND_UNAVAILABLE = 3,
    SELECTOR_BOX = 0x174,
    SELECTOR_TALISMAN = 0x24c,
    SELECTOR_X = 0x14,
    SELECTOR_Y = 0x15,
    SELECTOR_COLUMNS = 0x16,
    SELECTOR_ROWS = 0x17,
    SELECTOR_PAGE = 0x18,
    SELECTOR_PAGES = 0x1a,
};

typedef unsigned (*MenuUpdate)(uintptr_t);
typedef unsigned (*GearCheck)(uintptr_t, unsigned, unsigned);
typedef unsigned (*GearSwap)(uintptr_t, unsigned, unsigned, unsigned);
typedef unsigned (*SortCommit)(uintptr_t, unsigned);
typedef void (*SortPrepare)(uintptr_t);
typedef void (*GearIcon)(uintptr_t, unsigned, unsigned, uintptr_t, unsigned, unsigned, unsigned);
typedef void (*GearRecordIcon)(uintptr_t, unsigned, unsigned, uintptr_t, unsigned, unsigned);
typedef void (*PictureDraw)(uintptr_t, uintptr_t);
typedef void (*GearIdIcon)(uintptr_t, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
typedef uintptr_t (*GearDefinition)(uintptr_t, uintptr_t);

static MenuUpdate original_equip_menu, original_move, original_sell;
static GearCheck original_sell_status, original_talisman_status;
static GearSwap original_swap;
static SortCommit original_sort_commit;
static SortPrepare original_sort_prepare;
static GearIcon original_gear_icon;
static GearRecordIcon original_gear_record_icon;
static PictureDraw original_picture_draw;
static void (*original_picture_uv)(uintptr_t, const float *);
static void (*original_picture_destroy)(uintptr_t);
static GearIdIcon original_gear_id_icon;
static GearDefinition original_gear_definition;
static void (*original_charm_rows)(uintptr_t);
static void (*original_equipped_list)(uintptr_t, uintptr_t);
static void (*original_equipped_detail)(uintptr_t);
static MenuUpdate original_meld_materials;
static MenuUpdate original_meld_rewards, original_quest_rewards;
static void (*original_meld_reward_detail)(uintptr_t);
static void (*original_quest_reward_detail)(uintptr_t);
enum { BIND_L3, BIND_R3, BIND_KEYBOARD };
typedef struct {
    uint8_t pin_positions, binding;
    char keyboard[40];
    uint8_t meld_locked_last;
} Settings;

static Settings settings;
static bool ready, settings_loaded, settings_error, recording_keyboard;
static const char *binding_message;
static bool toggle_scope_seen, keyboard_handled;
static uintptr_t pressed_selector;
static unsigned pressed_slot;
static uintptr_t sale_selector;
static uintptr_t equipped_list, equipped_layout;
static uintptr_t detail_equipment;
static uintptr_t meld_ui, meld_grid, meld_layout;
static uintptr_t drawing_meld_rewards, drawing_quest_rewards;
static bool collection_icon_locked, selected_charm_locked;
static unsigned collection_kind, collection_id;

enum { ICON_BINDINGS = 1024 };
typedef struct { uintptr_t piece, record, reward; uint32_t tag; bool locked, dim; } IconBinding;
static IconBinding icon_bindings[ICON_BINDINGS];

static uintptr_t picture_node(uintptr_t widget, unsigned group, unsigned node) {
    // The same group and node lookup the game's gear icon setter uses.
    uintptr_t layout = READ32(widget + 0x24);
    if (!layout) return 0;
    unsigned count = READ32(layout + 0x298);
    uintptr_t groups = READ32(layout + (group < count ? 0xf8 : 0x294));
    if (!groups) return 0;
    uintptr_t parent = READ32(groups + 4 * (group < count ? group : group - count));
    uintptr_t nodes = parent ? READ32(parent + 0xd8) : 0;
    uintptr_t picture = nodes ? READ32(nodes + 4 * node) : 0;
    return picture && READ32(picture) == 0x198fcc8 ? picture : 0;
}

static IconBinding *icon_binding(uintptr_t piece, bool create) {
    // Open addressing with a short probe sequence. Don't let UI streaming grow a cache indefinitely.
    unsigned first = ((piece >> 4) ^ (piece >> 15)) & (ICON_BINDINGS - 1);
    IconBinding *free_slot = 0;
    for (unsigned i = 0; i < 12; ++i) {
        IconBinding *b = &icon_bindings[(first + i) & (ICON_BINDINGS - 1)];
        if (b->piece == piece) return b;
        if (b->piece <= 1 && !free_slot) free_slot = b;
        if (!b->piece) break;
    }
    return create ? (free_slot ? free_slot : &icon_bindings[first]) : 0;
}
static const char settings_path[] = "savedata:/equipment_lock_v3.cfg";
static const char v2_settings_path[] = "savedata:/equipment_lock_v2.cfg";
static const char legacy_settings_path[] = "savedata:/equipment_lock_v1.cfg";

typedef struct { uint32_t key, source; } SortEntry;
static SortEntry sorted_with_pins[SLOT_COUNT];
static bool seen_source[SLOT_COUNT];

typedef struct {
    unsigned columns, rows, page, cursor;
} Grid;

typedef const char *(*MessageLookup)(uintptr_t, unsigned, unsigned, unsigned);
static MessageLookup original_message_lookup;
typedef void (*BottomGuide)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, uintptr_t);
static BottomGuide original_bottom_guide;
enum { RECEIPT_NOTICE_ID = 0x454c4b01, SEND_NOTICE_ID = 0x454c4b02 };
static int receipt_notice = -1;
static bool appraisal_guide_hidden;

static const char *message_lookup(uintptr_t manager, unsigned bank, unsigned file, unsigned id) {
    if (bank == 0 && file == 6 && id == RECEIPT_NOTICE_ID)
        return "装备箱已满，无法领取/上锁。";
    if (bank == 0 && file == 6 && id == SEND_NOTICE_ID)
        return original_message_lookup(manager, 4, 1, 0x89);
    return original_message_lookup(manager, bank, file, id);
}

static void show_receipt_message(void) {
    // cUIONotice owns the queue, central layout, animation and lifetime.
    // Do not queue another copy while ours is displaying or waiting its turn.
    if (receipt_notice >= 0 && ((unsigned (*)(int))0x85e0e8)(receipt_notice)) return;
    receipt_notice = ((int (*)(unsigned, unsigned, unsigned))0x85dd68)(0, RECEIPT_NOTICE_ID, 0);
}

static void bottom_guide(unsigned flags, unsigned bank, unsigned file, unsigned id,
                         unsigned variant, unsigned substitutions, uintptr_t args) {
    // Reserve this message for automatic receipt. Other guides still use the native widget.
    if (ready && (flags & 4) && bank == 4 && file == 1) {
        if (flags == 4 && id == 0x89 && !variant && !substitutions) {
            if (!appraisal_guide_hidden) ((void (*)(void))0x85d464)();
            appraisal_guide_hidden = true;
            return;
        }
        appraisal_guide_hidden = false;
    }
    original_bottom_guide(flags, bank, file, id, variant, substitutions, args);
}

static uintptr_t box_address(void) {
    return READ32(BOX_GLOBAL);
}

static unsigned equipment_space(void) {
    uintptr_t box = box_address();
    return box ? ((unsigned (*)(uintptr_t, unsigned))0x342a38)(box, 0) : 0;
}

static uintptr_t record_at(uintptr_t box, unsigned slot) {
    return box && slot < SLOT_COUNT ? box + BOX_RECORDS + slot * RECORD_SIZE : 0;
}

static unsigned record_kind(uintptr_t record) {
    return record ? READ16(record + RECORD_KIND) & 31 : 0;
}

static uintptr_t equipped_record(unsigned row) {
    // The same saved Hunter slots that the native "equipped" check compares.
    uintptr_t save = READ32(HUNTER_SAVE);
    return save && row < 7 ? record_at(box_address(), READ16(save + 0x84 + 2*row)) : 0;
}

static uintptr_t match_equipped_copy(uintptr_t record, uintptr_t kit) {
    uintptr_t first = kit ? kit + 0x18 : 0;
    if (!first || record < first || record >= first + 7*RECORD_SIZE || (record-first)%RECORD_SIZE)
        return 0;
    uintptr_t original = equipped_record((record-first)/RECORD_SIZE);
    // The comparison UI also runs in other modes. Keep an exact slot only if it is
    // the same gear as the local record being shown.
    return original && record_kind(original) == record_kind(record) &&
        READ16(original+6) == READ16(record+6) ? original : 0;
}

static uintptr_t equipped_source(uintptr_t record) {
    // In the comparison panel the native record may be the local player's live copy.
    if (!record) return 0;
    uintptr_t manager = READ32(HUNTER_SAVE);
    uintptr_t player = manager ? ((uintptr_t (*)(uintptr_t))0x476278)(manager) : 0;
    uintptr_t original = match_equipped_copy(record, player ? READ32(player + 0x13c4) : 0);
    if (!original && manager)
        original = match_equipped_copy(record, ((uintptr_t (*)(uintptr_t))0x475a30)(manager));
    return original ? original : record;
}

static void bind_equipped_list(uintptr_t widget, uintptr_t info) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (caller == 0x874728) {
        equipped_list = widget;
        equipped_layout = READ32(widget + 0x24);
    } else if (equipped_list == widget) {
        equipped_list = 0;
        equipped_layout = 0;
    }
    original_equipped_list(widget, info);
}

static void bind_equipped_detail(uintptr_t menu) {
    unsigned row = READ16(menu + 0x154)*READ8(menu + 0x152) + READ8(menu + 0x151);
    detail_equipment = equipped_record(row);
    original_equipped_detail(menu);
    detail_equipment = 0;
}

static bool lockable(uintptr_t record) {
    unsigned kind = record_kind(record);
    return kind >= 1 && kind <= 21;
}

static bool record_locked(uintptr_t record) {
    return lockable(record) && READ16(record + RECORD_MARKER) == LOCK_SIGNATURE;
}

static bool slot_locked(uintptr_t box, unsigned slot) {
    return record_locked(record_at(box, slot));
}

static void sound(unsigned id) {
    ((void (*)(unsigned, unsigned))MENU_SOUND)(0, id);
}

static bool read_grid(uintptr_t selector, Grid *grid) {
    unsigned columns = READ8(selector + SELECTOR_COLUMNS);
    unsigned rows = READ8(selector + SELECTOR_ROWS);
    unsigned x = READ8(selector + SELECTOR_X);
    unsigned y = READ8(selector + SELECTOR_Y);
    unsigned page = READ16(selector + SELECTOR_PAGE);
    unsigned pages = READ16(selector + SELECTOR_PAGES);
    if (!columns || columns > 10 || !rows || rows > 10 || x >= columns || y >= rows || page >= pages)
        return false;
    *grid = (Grid){columns, rows, page, y * columns + x};
    return true;
}

static bool read_talisman_list(uintptr_t selector, Grid *grid) {
    unsigned row = READ8(selector + 0x0d);
    unsigned rows = READ8(selector + 0x0e);
    unsigned page = READ16(selector + 0x10);
    unsigned pages = READ16(selector + 0x12);
    if (rows != 9 || row >= rows || page >= pages) return false;
    *grid = (Grid){1, rows, page, row};
    return true;
}

static unsigned grid_slot(uintptr_t box, const Grid *grid, unsigned cell, bool filtered) {
    unsigned index = grid->page * grid->columns * grid->rows + cell;
    if (filtered)
        return box && index < SLOT_COUNT ? ((unsigned (*)(uintptr_t, unsigned))0x3488e8)(box, index) : NO_SLOT;
    return index;
}

static bool text_equal(const char *a, const char *b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static bool key_list_contains(const char *list, const char *key) {
    while (*list) {
        while (*list == ' ') ++list;
        const char *candidate = list, *match = key;
        while (*candidate && *candidate != ',' && *candidate == *match) {
            ++candidate;
            ++match;
        }
        if (!*match && (!*candidate || *candidate == ',')) return true;
        while (*list && *list != ',') ++list;
        if (*list) ++list;
    }
    return false;
}

static const char *game_key_using(const char *key) {
    static const char *const rows[] = {
        "MoveUp", "MoveDown", "MoveLeft", "MoveRight", "Walk", "A", "B", "X", "Y", "L", "R",
        "ZL", "ZR", "Plus", "Minus", "DpadUp", "DpadDown", "DpadLeft", "DpadRight",
        "LeftStickClick", "RightStickClick", "ItemLeft", "ItemRight",
    };
    char list[128];
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; ++i) {
        if (forge_input_getKeybind(rows[i], list, sizeof list) && key_list_contains(list, key)) return rows[i];
        if (forge_input_getModKeybind(rows[i], list, sizeof list) && key_list_contains(list, key)) return rows[i];
    }
    return 0;
}

static bool lock_key_pressed(uintptr_t selector, unsigned slot) {
    if (settings.binding == BIND_KEYBOARD) {
        char key[sizeof settings.keyboard];
        if (keyboard_handled || !forge_input_getKeyPressed(key, sizeof key) ||
            !text_equal(key, settings.keyboard)) return false;
        keyboard_handled = true;
        return !game_key_using(key);
    }

    unsigned button = settings.binding == BIND_R3 ? NPAD_R3 : NPAD_L3;
    bool pressed = forge_input_isPressed(button);
    if (!pressed && !pressed_selector) return false;
    // A stick click counts on release so another button can claim it as a chord in the meantime.
    for (unsigned other = 0; other < NPAD_DIGITAL_BUTTONS; ++other) {
        if (other != button && forge_input_isDown(other)) {
            pressed_selector = 0;
            return false;
        }
    }
    if (pressed) {
        pressed_selector = selector;
        pressed_slot = slot;
    }
    if (pressed_selector != selector || pressed_slot != slot) {
        pressed_selector = 0;
        return false;
    }
    if (!forge_input_isReleased(button)) return false;
    pressed_selector = 0;
    return true;
}

static bool toggle_locked(uintptr_t record) {
    if (!lockable(record)) {
        sound(SOUND_UNAVAILABLE);
        return false;
    }
    uint16_t marker = READ16(record + RECORD_MARKER);
    // Existing data in these reserved bytes belongs to its owner.
    if (marker != 0 && marker != LOCK_SIGNATURE) {
        sound(SOUND_UNAVAILABLE);
        return false;
    }
    bool lock = marker != LOCK_SIGNATURE;
    WRITE16(record + RECORD_MARKER, lock ? LOCK_SIGNATURE : 0);
    sound(lock ? SOUND_CONFIRM : SOUND_CANCEL);
    uintptr_t first = box_address() + BOX_RECORDS;
    if (record >= first && record < first + SLOT_COUNT * RECORD_SIZE)
        LOG("[equipment-lock] %s slot %u\n", lock ? "locked" : "unlocked",
            (unsigned)((record - first) / RECORD_SIZE));
    else
        LOG("[equipment-lock] %s pending equipment\n", lock ? "locked" : "unlocked");
    return true;
}

static void toggle_grid(uintptr_t selector, bool filtered) {
    uintptr_t box = box_address();
    Grid grid;
    if (!box || forge_graphics_isMenuOpen() ||
        !(filtered ? read_talisman_list(selector, &grid) : read_grid(selector, &grid))) return;
    toggle_scope_seen = true;
    unsigned slot = grid_slot(box, &grid, grid.cursor, filtered);
    if (lock_key_pressed(selector, slot)) toggle_locked(record_at(box, slot));
}

static unsigned equip_menu(uintptr_t ui) {
    unsigned section = READ32(ui + 0x58);
    if (ready && (section == 1 || section == 2) && READ32(ui + 0x84) == 5)
        sale_selector = ui + SELECTOR_BOX;
    unsigned result = original_equip_menu(ui);
    if (ready && result && READ32(ui + 0x58) == 2) {
        unsigned mode = READ32(ui + 0x84), state = READ32(ui + 0x88);
        // Choose equipment/talisman, choose the host for decorations/kinsect,
        // both ends of a move, and the sale grid. Submenus and dialogs are excluded.
        if ((mode <= 5 && state == 0) || (mode == 4 && state == 1))
            toggle_grid(ui + (mode == 1 ? SELECTOR_TALISMAN : SELECTOR_BOX), mode == 1);
    }
    return result;
}

// The box-order and rarity views append to one running count (ui+0x44).
// Filter before the native nine-row page window, keeping both rarity groups
// in native order within each pass. The first rarity call only starts the list.
static void (*original_append_materials)(uintptr_t, unsigned, unsigned, unsigned);
static void (*original_indexed_materials)(uintptr_t, unsigned);
enum { MELD_NORMAL, MELD_UNLOCKED, MELD_LOCKED };
static unsigned material_pass;
static bool refresh_materials;

static void append_materials(uintptr_t ui, unsigned page, unsigned eligible, unsigned box_order) {
    if (!ready || !settings.meld_locked_last) {
        original_append_materials(ui, page, eligible, box_order);
        return;
    }
    material_pass = MELD_UNLOCKED;
    original_append_materials(ui, page, eligible, box_order);
    if (box_order || !eligible) {
        material_pass = MELD_LOCKED;
        original_append_materials(ui, page, 1, box_order);
        if (!box_order) original_append_materials(ui, page, 0, 0);
    }
    material_pass = MELD_NORMAL;
}

// The four other views read a sorted array of 8-byte keys with a 16-bit
// source slot. Only the index is needed while rendering this page.
static void indexed_materials(uintptr_t ui, unsigned page) {
    uintptr_t box = box_address();
    if (!ready || !settings.meld_locked_last || !box) {
        original_indexed_materials(ui, page);
        return;
    }
    static uint16_t slots[SLOT_COUNT];
    uintptr_t index = box + 0x3a1cc;
    unsigned count = 0, unlocked = 0;
    for (; count < SLOT_COUNT; ++count) {
        unsigned slot = READ16(index + 8*count);
        if (slot == NO_SLOT) break;
        if (record_kind(record_at(box, slot)) != TALISMAN_KIND) {
            original_indexed_materials(ui, page);
            return;
        }
        slots[count] = slot;
        if (!slot_locked(box, slot)) ++unlocked;
    }
    unsigned front = 0, back = unlocked;
    for (unsigned i = 0; i < count; ++i) {
        unsigned dest = slot_locked(box, slots[i]) ? back++ : front++;
        WRITE16(index + 8*dest, slots[i]);
    }
    original_indexed_materials(ui, page);
    for (unsigned i = 0; i < count; ++i) WRITE16(index + 8*i, slots[i]);
}

static void redraw_materials(uintptr_t ui) {
    // Same invalidation as native material selection/removal, even on a stationary cursor.
    WRITE32(ui + 0x16c, READ32(ui + 0x16c) | 0x80u);
    ((void (*)(uintptr_t))0x8e03f8)(ui);
    ((void (*)(uintptr_t))0x8e04c0)(ui);
}

static void refresh_material_page(uintptr_t ui) {
    ((void (*)(uintptr_t, unsigned, unsigned))0x8e026c)(ui, READ16(ui + 0xd4), 0);
    redraw_materials(ui);
}

static unsigned meld_materials(uintptr_t ui) {
    if (ready && refresh_materials && READ8(ui + 5) == 1) {
        refresh_material_page(ui);
        refresh_materials = false;
    }
    unsigned result = original_meld_materials(ui);
    if (!ready || READ8(ui + 5) != 1) return result;
    uintptr_t box = box_address();
    if (!box) return result;
    unsigned row = READ8(ui + 0xd1);
    if (row < 9 && !forge_graphics_isMenuOpen()) {
        uintptr_t entry = ui + 0x174 + row * 0x18;
        unsigned slot = READ32(entry + 8);
        uintptr_t record = record_at(box, slot);
        toggle_scope_seen = true;
        if (lock_key_pressed(ui + 0xc4, slot)) {
            if (record_kind(record) != TALISMAN_KIND || slot == READ32(ui + 0x48) ||
                slot == READ32(ui + 0x4c) || slot == READ32(ui + 0x50)) {
                sound(SOUND_UNAVAILABLE);
            } else if (toggle_locked(record)) {
                if (settings.meld_locked_last) {
                    refresh_material_page(ui);
                    return result;
                }
                bool blocked = record_locked(record) || original_talisman_status(box, 0, slot) == 1;
                WRITE32(entry, (READ32(entry) & ~8u) | (blocked ? 8u : 0u));
                redraw_materials(ui);
            }
        }
    }
    return result;
}

static bool confirm_pressed(void) {
    uintptr_t input = READ32(INPUT_GLOBAL);
    return input && (READ32(input + 0x6bfc) & (BUTTON_CONFIRM | BUTTON_CANCEL)) == BUTTON_CONFIRM;
}

// Both reward views use the same native payload as the equipment box, after a type tag.
static uintptr_t reward_equipment(uintptr_t entry) {
    return entry && READ32(entry) == 2 ? entry + 8 : 0;
}

static uintptr_t melding_result(uintptr_t cell) {
    if (READ32(cell + 8) != 2) return 0;
    unsigned job = READ32(cell);
    unsigned result = READ32(cell + 4);
    uintptr_t manager = READ32(MELD_GLOBAL);
    if (!manager || job >= 10 || result >= 7) return 0;
    return reward_equipment(manager + 0x10c4 + job * 0x1f4 + result * 0x34);
}

static unsigned pending_lock_count(uintptr_t entries, unsigned count) {
    unsigned locked = 0;
    for (unsigned i = 0; i < count; ++i)
        if (record_locked(reward_equipment(entries + i * 0x34))) ++locked;
    return locked;
}

static unsigned melding_lock_count(uintptr_t ui) {
    unsigned locked = 0;
    for (unsigned i = 0; i < 70; ++i)
        if (record_locked(melding_result(ui + 0x440 + i * 0x3c))) ++locked;
    return locked;
}

static bool toggle_reward(uintptr_t record, unsigned locked) {
    // Unlocking stays available. Every new pending lock needs its own free box slot.
    if (lockable(record) && !record_locked(record) && equipment_space() <= locked) {
        sound(SOUND_UNAVAILABLE);
        show_receipt_message();
        LOG("[equipment-lock] rejected pending lock: insufficient equipment space\n");
        return false;
    }
    if (!toggle_locked(record)) return false;
    for (unsigned i = 0; i < ICON_BINDINGS; ++i) {
        IconBinding *binding = &icon_bindings[i];
        if (binding->piece > 1 && binding->reward == record) binding->locked = record_locked(record);
    }
    return true;
}

static unsigned meld_rewards(uintptr_t ui) {
    unsigned phase = READ8(ui + 5);
    uintptr_t selector = ui + 0x10c;
    Grid grid;
    if (ready && phase == 4 && confirm_pressed() && read_grid(selector, &grid)) {
        unsigned index = grid.page * grid.columns * grid.rows + grid.cursor;
        uintptr_t record = index < 70 ? melding_result(ui + 0x440 + index * 0x3c) : 0;
        unsigned space = equipment_space(), locked = melding_lock_count(ui);
        if (record && !space) show_receipt_message();
        if (record && !record_locked(record) && space && locked >= space) {
            sound(SOUND_UNAVAILABLE);
            show_receipt_message();
            return 0;
        }
    }
    if (ready && confirm_pressed()) {
        unsigned selected = NO_SLOT;
        bool selling = phase == 6 && READ8(ui + 0x3a) == 0;
        if (phase == 4 && read_grid(selector, &grid) && box_address() &&
            ((unsigned (*)(uintptr_t, unsigned))0x342a38)(box_address(), 0) == 1)
            selected = grid.page * grid.columns * grid.rows + grid.cursor;
        for (unsigned i = 0; (selling || selected != NO_SLOT) && i < 70; ++i) {
            if (i == selected || !record_locked(melding_result(ui + 0x440 + i * 0x3c))) continue;
            sound(SOUND_UNAVAILABLE);
            return 0;
        }
    }
    unsigned result = original_meld_rewards(ui);
    phase = READ8(ui + 5);
    if (!ready || (phase != 3 && phase != 4 && phase != 6)) {
        if (ui == meld_ui) meld_ui = meld_grid = meld_layout = 0;
        return result;
    }
    meld_ui = ui;
    meld_grid = ((uintptr_t (*)(uintptr_t,unsigned))0x85cb3c)(ui,9);
    meld_layout = meld_grid ? READ32(meld_grid + 0x24) : 0;
    if (!read_grid(selector, &grid) || grid.columns * grid.rows > 70) return result;
    unsigned first = grid.page * grid.columns * grid.rows;
    if (phase == 4 && !forge_graphics_isMenuOpen()) {
        unsigned index = first + grid.cursor;
        toggle_scope_seen = true;
        if (lock_key_pressed(selector, index)) {
            uintptr_t cell = index < 70 ? ui + 0x440 + index * 0x3c : 0;
            uintptr_t record = cell ? melding_result(cell) : 0;
            if (!record || record_kind(record) != TALISMAN_KIND) sound(SOUND_UNAVAILABLE);
            else if (toggle_reward(record, melding_lock_count(ui)))
                WRITE16(cell + 0x10 + RECORD_MARKER, READ16(record + RECORD_MARKER));
        }
    }
    return result;
}

static unsigned quest_rewards(uintptr_t ui) {
    uintptr_t entries = READ32(ui + 0x7c);
    unsigned count = READ32(ui + 0x80);
    unsigned phase = READ32(ui + 0x44);
    if (phase == 0) appraisal_guide_hidden = false;
    unsigned auto_received = 0;
    uintptr_t muted_input = 0;
    uint32_t saved_input = 0;
    if (ready && phase >= 3 && phase <= 6 && entries && count <= 200) {
        bool selling = phase == 6 && READ8(ui + 0x9c) == 0 && confirm_pressed();
        bool expired = *(const volatile float *)(ui + 0x154) <= 0.0f;
        uintptr_t box = box_address();
        for (unsigned i = 0; (selling || expired) && i < count; ++i) {
            uintptr_t entry = entries + i * 0x34;
            uintptr_t record = reward_equipment(entry);
            if (!record_locked(record)) continue;
            if (!expired) {
                sound(SOUND_UNAVAILABLE);
                return 0;
            }
            // The native deadline sells the remainder. Receive locked equipment first.
            if (box && ((unsigned (*)(uintptr_t, unsigned, uintptr_t))0x343160)(box, 0, record) != NO_SLOT) {
                WRITE32(entry, 0);
                ++auto_received;
            } else {
                // Defensive fallback for externally changed capacity. Never extend the deadline.
                WRITE16(record + RECORD_MARKER, 0);
                LOG("[equipment-lock] native deadline: no room, released pending lock\n");
            }
        }
        Grid grid;
        if (!expired && phase == 5 && confirm_pressed() && read_grid(ui + 0xc4, &grid)) {
            unsigned index = grid.page * grid.columns * grid.rows + grid.cursor;
            uintptr_t record = index < count ? reward_equipment(entries + index * 0x34) : 0;
            unsigned space = equipment_space(), locked = pending_lock_count(entries, count);
            if (record && !space) show_receipt_message();
            else if (record && space && !record_locked(record) && locked >= space) {
                sound(SOUND_UNAVAILABLE);
                show_receipt_message();
                muted_input = READ32(INPUT_GLOBAL) + 0x6bfc;
                saved_input = READ32(muted_input);
                WRITE32(muted_input, saved_input & ~BUTTON_CONFIRM);
            }
        }
    }
    unsigned result = original_quest_rewards(ui);
    if (muted_input) WRITE32(muted_input, saved_input);
    if (auto_received) {
        int notice = ((int (*)(unsigned, unsigned, unsigned))0x85dd68)(0, SEND_NOTICE_ID, 0);
        LOG("[equipment-lock] auto received %u; send notice %d\n", auto_received, notice);
    }
    phase = READ32(ui + 0x44);
    if (!ready || phase < 4 || phase > 6) return result;
    entries = READ32(ui + 0x7c);
    count = READ32(ui + 0x80);
    uintptr_t selector = ui + 0xc4;
    Grid grid;
    if (!entries || count > 200 || !read_grid(selector, &grid)) return result;
    unsigned first = grid.page * grid.columns * grid.rows;
    if (phase == 5 && !forge_graphics_isMenuOpen()) {
        unsigned index = first + grid.cursor;
        toggle_scope_seen = true;
        if (lock_key_pressed(selector, index))
            toggle_reward(index < count ? reward_equipment(entries + index * 0x34) : 0,
                          pending_lock_count(entries, count));
    }
    return result;
}

static unsigned move_menu(uintptr_t ui) {
    unsigned state = READ32(ui + 0x88);
    if (ready && settings.pin_positions && state <= 1) {
        uintptr_t input = READ32(INPUT_GLOBAL);
        uintptr_t box = box_address();
        Grid grid;
        if (input && (READ32(input + 0x6bfc) & (BUTTON_CONFIRM | BUTTON_CANCEL)) == BUTTON_CONFIRM &&
            read_grid(ui + SELECTOR_BOX, &grid) &&
            (slot_locked(box, grid_slot(box, &grid, grid.cursor, false)) ||
             (state == 1 && slot_locked(box, READ32(ui + 0x330))))) {
            sound(SOUND_UNAVAILABLE);
            return 1;
        }
    }
    return original_move(ui);
}

static unsigned sell_menu(uintptr_t ui) {
    if (ready) sale_selector = ui + SELECTOR_BOX;
    return original_sell(ui);
}

static void bind_picture(uintptr_t widget, unsigned group, unsigned node,
                         uintptr_t stable, uintptr_t reward, bool locked, bool dim) {
    uintptr_t picture = picture_node(widget, group, node);
    if (!picture) return;
    IconBinding *b = icon_binding(picture, locked || stable || reward);
    if (b) *b = (IconBinding){picture, stable, reward, READ32(picture + 0xc), locked, dim};
}

static void bind_charm_rows(uintptr_t widget) {
    original_charm_rows(widget);
    if (!ready) return;
    // The Change Talisman list and Melding Pot share this nine-row control.
    uintptr_t rows = READ32(widget+0x64), box = box_address();
    if (!rows || !box) return;
    for (unsigned i = 0; i < 9; ++i) {
        uintptr_t row = rows + 0x18*i;
        uintptr_t record = READ32(row+8) ? record_at(box, READ32(row+0x10)) : 0;
        bind_picture(widget, READ32(0x182f464 + 4*i), 1, record, 0, false, (READ32(row+8)&8) != 0);
    }
}

static uintptr_t observe_gear_definition(uintptr_t tables, uintptr_t record) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (caller == 0x8e1018 && material_pass != MELD_NORMAL &&
        record_locked(record) != (material_pass == MELD_LOCKED)) return 0;
    // These views convert a record to a definition before setting its icon.
    if (ready && caller == 0x7659ac) {
        collection_icon_locked = record_locked(record);
        collection_kind = record_kind(record);
        collection_id = record ? READ16(record + 6) : 0;
    }
    if (ready && caller == 0x767918) selected_charm_locked = record_locked(record);
    return original_gear_definition(tables, record);
}

static void draw_gear_icon(uintptr_t widget, unsigned group, unsigned node, uintptr_t item,
                          unsigned style, unsigned flags, unsigned rare) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (sale_selector && group == 12 && node >= 2 && node < 102 &&
        READ32(widget + 0x58) == sale_selector) {
        Grid grid;
        if (read_grid(sale_selector, &grid) && node - 2 < grid.columns * grid.rows) {
            uintptr_t box = box_address();
            if (slot_locked(box, grid_slot(box, &grid, node - 2, false))) flags = 0;
        }
    }
    original_gear_icon(widget, group, node, item, style, flags, rare);
    if (!ready) return;
    if (caller == 0x7659f0 || caller == 0x765aa4) {
        uintptr_t record = 0;
        if (widget == meld_grid && READ32(widget + 0x24) == meld_layout &&
            READ32(widget + 0x5c) == meld_ui + 0x10c) {
            unsigned cell = caller == 0x7659f0 && node >= 3
                ? ((node-3)/11)*10 + (node-3)%11 : READ32(widget + 0x54);
            if (cell < 70) record = melding_result(meld_ui + 0x440 + 0x3c*cell);
            if (record && (record_kind(record) != collection_kind || READ16(record+6) != collection_id)) record = 0;
        }
        bind_picture(widget, group, node, 0, record, record ? record_locked(record) : collection_icon_locked, !flags);
    }
    if (caller == 0x76795c)
        bind_picture(widget, group, node, 0, 0, selected_charm_locked, !flags);
}

static void meld_reward_detail(uintptr_t ui) {
    drawing_meld_rewards = ui;
    original_meld_reward_detail(ui);
    drawing_meld_rewards = 0;
}

static void quest_reward_detail(uintptr_t ui) {
    drawing_quest_rewards = ui;
    original_quest_reward_detail(ui);
    drawing_quest_rewards = 0;
}

static uintptr_t detail_reward(uintptr_t widget, uintptr_t record) {
    if (drawing_meld_rewards) {
        // Melding details pass the equipment copy embedded in the corresponding cell.
        uintptr_t first = drawing_meld_rewards + 0x450;
        if (record >= first && record < first + 70*0x3c && (record-first)%0x3c == 0)
            return melding_result(record - 0x10);
    }
    uintptr_t ui = drawing_quest_rewards;
    uintptr_t widgets = ui ? READ32(ui + 0x34) : 0;
    if (!widgets || widget != READ32(widgets + 3*4)) return 0;
    // Quest details pass a stack copy. The detail widget and native selector identify it.
    Grid grid;
    uintptr_t entries = READ32(ui + 0x7c);
    unsigned count = READ32(ui + 0x80);
    if (!entries || count > 200 || !read_grid(ui + 0xc4, &grid)) return 0;
    unsigned index = grid.page * grid.columns * grid.rows + grid.cursor;
    uintptr_t reward = index < count ? reward_equipment(entries + index * 0x34) : 0;
    return reward && record_kind(reward) == record_kind(record) &&
        READ16(reward+6) == READ16(record+6) ? reward : 0;
}

static void bind_gear_record(uintptr_t widget, unsigned group, unsigned node,
                             uintptr_t record, unsigned style, unsigned flags) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    original_gear_record_icon(widget, group, node, record, style, flags);
    if (!ready) return;
    if (widget == equipped_list && READ32(widget + 0x24) == equipped_layout &&
        (caller == 0x789cf0 || caller == 0x789e44) &&
        record >= widget+0x50 && record < widget+0x50+7*RECORD_SIZE)
        record = equipped_record((record - widget - 0x50) / RECORD_SIZE);
    uintptr_t reward = caller == 0x7856d0 && record ? detail_reward(widget, record) : 0;
    if (reward) record = reward;
    else if (caller == 0x7856d0) record = detail_equipment ? detail_equipment : equipped_source(record);
    bool locked = record_locked(record);
    uintptr_t box = box_address();
    uintptr_t stable = 0;
    if (record && box) {
        uintptr_t first = box + BOX_RECORDS, sorted = box + SORTED_RECORDS;
        if ((record >= first && record < first + SLOT_COUNT * RECORD_SIZE && (record - first) % RECORD_SIZE == 0) ||
            (record >= sorted && record < sorted + SLOT_COUNT * RECORD_SIZE && (record - sorted) % RECORD_SIZE == 0))
            stable = record;
    }
    bind_picture(widget, group, node, stable, reward, locked, !flags);
}

static void bind_gear_id(uintptr_t widget, unsigned group, unsigned node, unsigned type,
                         unsigned id, unsigned style, unsigned flags, unsigned rare) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    original_gear_id_icon(widget, group, node, type, id, style, flags, rare);
    if (!ready || caller != 0x7b9a98 || group != 12 || node < 2 || node >= 102) return;
    // Quest appraisal grid: the native table knows the exact reward at this page and cell.
    uintptr_t selector = READ32(widget + 0x58);
    if (!selector) return;
    unsigned cell = node - 2, page = READ16(selector + SELECTOR_PAGE);
    uintptr_t entry = ((uintptr_t (*)(unsigned, unsigned, unsigned))0x58d630)(page,cell%10,cell/10);
    uintptr_t record = reward_equipment(entry);
    bind_picture(widget, group, node, 0, record, record_locked(record), !flags);
}

static void forget_picture(uintptr_t picture) {
    IconBinding *binding = icon_binding(picture, false);
    if (binding) binding->piece = 1;
}

static void picture_uv(uintptr_t picture, const float *uv) {
    forget_picture(picture);
    original_picture_uv(picture, uv);
}

static void picture_destroy(uintptr_t picture) {
    forget_picture(picture);
    original_picture_destroy(picture);
}

typedef union { uint32_t words[0x100 / 4]; float floats[0x100 / 4]; } DrawPiece;
static _Alignas(16) DrawPiece lock_quad[4];

static void draw_native_lock(uintptr_t picture, uintptr_t context, bool dim) {
    static const struct { unsigned x,y,w,h,color; } shape[] = {
        {2,0,7,2,0}, {2,2,2,4,0}, {7,2,2,4,0}, {0,5,11,7,0},
        {3,1,5,1,1}, {3,2,1,3,1}, {7,2,1,3,1}, {1,6,9,5,1}, {5,8,1,2,0},
    };
    float width = *(const float *)(picture + 0xb4), height = *(const float *)(picture + 0xb8);
    if (!(width >= 8 && width <= 96 && height >= 8 && height <= 96)) return;
    unsigned pivot = READ32(picture + 0xa0);
    float right = width * (1.f - 0.5f * (pivot & 3));
    float top = -height * (0.5f * ((pivot >> 2) & 3));
    float scale = (width < height ? width : height) * 0.37f / 11.f;
    const float *from = (const float *)(picture + 0x10);
    for (unsigned i = 0; i < sizeof shape / sizeof *shape; ++i) {
        DrawPiece *quad = &lock_quad[2 * dim + shape[i].color];
        // Native solid-colour picture: cached unit geometry; transform is local to this icon.
        quad->words[0xa0/4] = 0;
        quad->words[0x54/4] = READ32(picture + 0x54) & 0x00ffffff;
        quad->words[0xcc/4] = READ32(picture + 0xcc) & 0xff0;
        quad->floats[0xb4/4] = quad->floats[0xb8/4] = 1.f;
        uint32_t color = shape[i].color ? (dim ? 0xff266a7f : 0xff4dd7ff) : 0xff2b1816;
        for (unsigned j = 0; j < 4; ++j) quad->words[0xa4/4+j] = color;
        float x = right + (shape[i].x - 10.f)*scale, y = top + (shape[i].y + 0.5f)*scale;
        for (unsigned j = 0; j < 4; ++j) {
            quad->floats[4+j] = from[j]*shape[i].w*scale;
            quad->floats[8+j] = from[4+j]*shape[i].h*scale;
            quad->floats[12+j] = from[8+j];
            quad->floats[16+j] = from[12+j] + x*from[j] + y*from[4+j];
        }
        ((PictureDraw)0xc4e7b4)((uintptr_t)quad, context);
    }
}

static void draw_picture_with_lock(uintptr_t picture, uintptr_t context) {
    original_picture_draw(picture, context);
    if (!ready) return;
    const IconBinding *binding = icon_binding(picture, false);
    if (binding && binding->tag == READ32(picture + 0xc) &&
        (binding->record ? record_locked(binding->record) : binding->locked))
        draw_native_lock(picture, context, binding->dim);
}

static unsigned check_sell_status(uintptr_t box, unsigned family, unsigned slot) {
    // Status 3 uses the stock unavailable selection without the "currently equipped" message.
    if (ready && family == 0 && box == box_address() && slot_locked(box, slot)) return 3;
    return original_sell_status(box, family, slot);
}

static unsigned check_talisman_status(uintptr_t box, unsigned family, unsigned slot) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    // The first caller is the quick-sell shortcut in the Change Talisman list.
    // The others build and update the Melding Pot's list with its stock unavailable flag.
    if (ready && (caller == 0x9210c4 || caller == 0x8e1110 || caller == 0x8e1640) &&
        family == 0 && box == box_address()) {
        uintptr_t record = record_at(box, slot);
        if (record_kind(record) == TALISMAN_KIND && record_locked(record)) return 1;
    }
    return original_talisman_status(box, family, slot);
}

static unsigned swap_slots(uintptr_t box, unsigned family, unsigned from, unsigned to) {
    if (ready && settings.pin_positions && family == 0 && box == box_address() &&
        (slot_locked(box, from) || slot_locked(box, to))) return 0;
    return original_swap(box, family, from, to);
}

static void copy_record(uintptr_t destination, uintptr_t source) {
    // Native staging clones only the equipment payload, preserving the object's vtable and skill cache.
    ((void (*)(uintptr_t, uintptr_t))0x2dadf0)(destination, source);
}

static bool pin_staged_sort(uintptr_t box) {
    bool has_pins = false;
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) {
        if (slot_locked(box, slot)) { has_pins = true; break; }
    }
    if (!has_pins) return true;

    SortEntry *order = (SortEntry *)(box + SORT_ORDER);
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) seen_source[slot] = false;
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) {
        unsigned source = order[slot].source;
        if (source == NO_SLOT) continue;
        if (source >= SLOT_COUNT || seen_source[source]) return false;
        seen_source[source] = true;
        if (slot_locked(box, source)) sorted_with_pins[source] = order[slot];
    }
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) {
        if (slot_locked(box, slot) && !seen_source[slot]) return false;
    }

    unsigned next = 0;
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) {
        if (slot_locked(box, slot)) continue;
        while (next < SLOT_COUNT && slot_locked(box, order[next].source)) ++next;
        if (next == SLOT_COUNT) return false;
        sorted_with_pins[slot] = order[next++];
    }
    for (unsigned slot = 0; slot < SLOT_COUNT; ++slot) {
        unsigned source = sorted_with_pins[slot].source;
        uintptr_t destination = box + SORTED_RECORDS + slot * RECORD_SIZE;
        if (source != NO_SLOT) copy_record(destination, record_at(box, source));
        else ((void (*)(uintptr_t))0x2dac14)(destination);
        order[slot] = sorted_with_pins[slot];
    }
    LOG("[equipment-lock] prepared sort with pinned equipment\n");
    return true;
}

static void prepare_sort(uintptr_t box) {
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    original_sort_prepare(box);
    // The Melding Pot uses this sorter to build its private list of materials.
    if (ready && settings.pin_positions && box == box_address() && caller != 0x8e0cd8 &&
        caller != 0x341ee4 && !pin_staged_sort(box))
        LOG("[equipment-lock] could not pin the sort preview\n");
}

static unsigned commit_sort(uintptr_t box, unsigned family) {
    // Melding and other views also prepare sorted copies. Only adjust a sort that commits to the box.
    if (ready && settings.pin_positions && family == 0 && box == box_address() && !pin_staged_sort(box)) {
        LOG("[equipment-lock] cancelled equipment sort: incomplete slot map\n");
        return 0;
    }
    return original_sort_commit(box, family);
}

static bool read_setting_file(const char *path, void *data, uint32_t length) {
    uint32_t handle;
    if (!forge_fs_openFile(path, 1, &handle)) return false;
    int64_t size;
    bool loaded = forge_fs_getFileSize(handle, &size) && size == length &&
        forge_fs_readFile(handle, 0, data, length);
    forge_fs_closeFile(handle);
    return loaded;
}

static void load_settings(void) {
    if (settings_loaded || !forge_fs_mountSaveData()) return;
    settings_loaded = true;
    bool current = forge_fs_fileExists(settings_path);
    if (current || forge_fs_fileExists(v2_settings_path)) {
        Settings loaded = {0};
        bool valid = read_setting_file(current ? settings_path : v2_settings_path, &loaded,
            current ? sizeof loaded : offsetof(Settings, meld_locked_last)) &&
            loaded.meld_locked_last <= 1 &&
            loaded.pin_positions <= 1 && loaded.binding <= BIND_KEYBOARD &&
            loaded.keyboard[sizeof loaded.keyboard - 1] == 0 &&
            (loaded.binding != BIND_KEYBOARD || loaded.keyboard[0] != 0);
        if (valid) settings = loaded;
        settings_error = !valid;
    } else if (forge_fs_fileExists(legacy_settings_path)) {
        uint8_t pin;
        if (read_setting_file(legacy_settings_path, &pin, sizeof pin) && pin <= 1)
            settings.pin_positions = pin;
    }
    forge_fs_unmountSaveData();
}

static bool save_settings(const Settings *updated) {
    if (!forge_fs_mountSaveData()) { settings_error = true; return false; }
    uint32_t handle;
    bool saved = false;
    if ((forge_fs_fileExists(settings_path) || sdk_create(settings_path, sizeof *updated) == 0) &&
        forge_fs_openFile(settings_path, 2, &handle)) {
        const uint32_t flush = 1;
        int64_t size;
        saved = forge_fs_getFileSize(handle, &size) && size == sizeof *updated &&
            sdk_write(handle, 0, updated, sizeof *updated, &flush) == 0;
        forge_fs_closeFile(handle);
    }
    if (saved) saved = sdk_commit("savedata") == 0;
    forge_fs_unmountSaveData();
    settings_error = !saved;
    if (saved) {
        settings = *updated;
        pressed_selector = 0;
    }
    return saved;
}

void forge_onImGuiFreeRender(void) {
    sale_selector = 0;
    if (!toggle_scope_seen) pressed_selector = 0;
    toggle_scope_seen = false;
    keyboard_handled = false;
    if (recording_keyboard && !forge_graphics_isMenuOpen()) recording_keyboard = false;
}

static bool keyboard_only(const char *key) {
    return key[0] != '\0' && !text_equal(key, "Pause") &&
        !text_equal(key, "Wheel Up") && !text_equal(key, "Wheel Down") &&
        !(key[0] == 'M' && key[1] == 'o' && key[2] == 'u' && key[3] == 's' && key[4] == 'e' && key[5] == ' ');
}

static void render_binding_setting(void) {
    bool started = false;
    int binding = settings.binding;
    if (igCombo_Str("锁定键位", &binding, "手柄 L3\0手柄 R3\0键盘\0", -1)) {
        binding_message = 0;
        if (binding == BIND_KEYBOARD) {
            started = recording_keyboard = true;
        } else {
            recording_keyboard = false;
            Settings updated = settings;
            updated.binding = (uint8_t)binding;
            if (save_settings(&updated)) LOG("[equipment-lock] binding %s\n", binding == BIND_L3 ? "L3" : "R3");
        }
    }

    if (settings.binding == BIND_KEYBOARD && !recording_keyboard) {
        igTextUnformatted(settings.keyboard, 0);
        igSameLine(0, 12);
        if (igButton("更改键盘键", (Vec2){0, 0})) {
            binding_message = 0;
            started = recording_keyboard = true;
        }
    }

    if (recording_keyboard) {
        igTextUnformatted("按下一个键盘键。Esc 取消。", 0);
        char key[sizeof settings.keyboard] = {0};
        if (!started && forge_input_getKeyPressed(key, sizeof key)) {
            if (text_equal(key, "Escape")) {
                recording_keyboard = false;
                binding_message = 0;
            } else if (!keyboard_only(key)) {
                binding_message = "请选择键盘上的可用按键。";
            } else if (game_key_using(key)) {
                binding_message = "该键已绑定游戏操作，请选另一个。";
            } else {
                Settings updated = settings;
                updated.binding = BIND_KEYBOARD;
                for (unsigned i = 0; i < sizeof updated.keyboard; ++i) updated.keyboard[i] = key[i];
                if (save_settings(&updated)) {
                    recording_keyboard = false;
                    binding_message = 0;
                    LOG("[equipment-lock] binding keyboard %s\n", key);
                }
            }
        }
    }
    if (binding_message) igTextUnformatted(binding_message, 0);
}

void forge_onImGuiRender(void) {
    if (!igTreeNode_Str("装备锁##EquipmentLock")) return;
    if (!ready) {
        igTextUnformatted("装备锁未启用。请查看游戏日志。", 0);
    } else {
        load_settings();
        render_binding_setting();
        bool value = settings.pin_positions;
        if (igCheckbox("锁定装备不可移动位置", &value)) {
            Settings updated = settings;
            updated.pin_positions = value;
            save_settings(&updated);
        }
        value = settings.meld_locked_last;
        if (igCheckbox("锁定的护石排到护石炼金列表最后", &value)) {
            Settings updated = settings;
            updated.meld_locked_last = value;
            if (save_settings(&updated)) refresh_materials = true;
        }
        if (settings_error) igTextUnformatted("无法读取或保存装备锁设置。", 0);
    }
    igTreePop();
}

void forge_onLoad(ForgeInfo *info) {
    const char name[] = "Equipment Lock";
    info->major = 2;
    info->minor = 0;
    info->patch = 0;
    for (unsigned i = 0; i < sizeof name; ++i) info->name[i] = name[i];
}

static bool forge_jump(uint32_t entry, uint32_t target) {
    return entry == 0xe51ff004 && !(target & 3) &&
        ((target >= 0x03200000 && target < 0x03e00000) || (target >= 0xf0100000 && target < 0xf8100000));
}

void forge_onInit(void) {
    static const struct { uintptr_t address; uint32_t first, second; } sites[] = {
        {0x918084, 0xe92d4830, 0xe1a05000}, // Equipment box: Change/Sell equipment submenu
        {0x8e0c44, 0xe92d4ff0, 0xe24dd094}, // Append materials in box or rarity order
        {0x8e1368, 0xe92d4ff0, 0xe24dd08c}, // Indexed material sort modes
        {0x8ddf38, 0xe92d4ff0, 0xe24dd00c}, // Melding Pot material selection
        {0x8df3e8, 0xe92d47f0, 0xe24dd010}, // Collect appraised charms from the Melding Pot
        {0x75bac0, 0xe92d4070, 0xe1a04003}, // Native notification message lookup
        {0x85e5bc, 0xe92d41f0, 0xe24dd010}, // Bottom appraisal operation guide
        {0x5850b0, 0xe92d4ff0, 0xe24dd00c}, // Appraised quest rewards
        {0x58701c, 0xe92d4bf0, 0xe24dd040}, // Quest reward detail draws a copy of the selected record
        {0x8e05a0, 0xe92d41f0, 0xe24dd010}, // Melding reward detail draws the record in the selected cell
        {0x924c7c, 0xe92d48f0, 0xe24dd008}, // Move state and native error sound
        {0x9254ac, 0xe92d4bf0, 0xe24dd010}, // Sale grid visibility
        {0x342268, 0xe92d4ff0, 0xe24dd004}, // Prepare the native Hunter sort preview
        {0x3424ec, 0xe92d4ff0, 0xe24dd00c}, // Commit native Hunter sort and remap equipment sets
        {0x343a14, 0xe92d48f0, 0xe1a04003}, // Commit manual swap
        {0x34426c, 0xe92d4bf0, 0xe59f0224}, // Native sale eligibility
        {0x3444b4, 0xe92d41f0, 0xe59f00c8}, // Native talisman sale and melding material eligibility
        {0x76eb24, 0xe92d4ff0, 0xe24dd01c}, // Native equipment icon color (below the Transmog hook)
        {0x76ea38, 0xe92d4bf0, 0xe24dd010}, // Native equipment icon record
        {0xc4fc9c, 0xe92d4ff0, 0xe24dd008}, // Draw a textured picture
        {0x789d50, 0xe92d4ff0, 0xe24dd014}, // Equipped gear list
        {0x874880, 0xe92d4bf0, 0xe24dde57}, // Pause menu's equipped gear detail
        {0x76eab8, 0xe92d4070, 0xe24dd010}, // Reward picture rendered by kind/id
        {0xc4fb58, 0xe92d4010, 0xe1a04000}, // Retire binding when the same picture changes content
        {0xc4f77c, 0xe92d4070, 0xe1a04000}, // Retire binding before a picture is freed
        {0x767358, 0xe92d4ff0, 0xe24dd064}, // Charm lists
        {0x33f03c, 0xe1d120b4, 0xe202301f}, // Exact charm record behind a type-only icon
    };
    if (forge_mem_getMainTextAddr() != 0x200000) return;
    if (READ32(0xc4e7b4) != 0xe92d4ff0 || READ32(0xc4e7b8) != 0xe24dd004) {
        LOG("[equipment-lock] native badge drawing is unavailable\n");
        return;
    }
    for (unsigned i = 0; i < sizeof sites / sizeof *sites; ++i) {
        uintptr_t address = sites[i].address;
        uint32_t first = READ32(address), second = READ32(address + 4);
        if (first == sites[i].first && second == sites[i].second) continue;
        if (forge_jump(first, second)) {
            uint32_t third = READ32(address + 8), fourth = READ32(address + 12);
            if ((address == 0x75bac0 && third == 0xe1a06002 && fourth == 0xe1a05000) ||
                (address == 0x76ea38 && third == 0xe1a09002 && fourth == 0xe1a05001) ||
                (address == 0xc4fc9c && third == 0xe1a05000 && fourth == 0xe1a04001)) {
                LOG("[equipment-lock] chaining existing Forge hook at %08x\n", (unsigned)address);
                continue;
            }
        }
        LOG("[equipment-lock] incompatible or occupied hook at %08x (%08x %08x)\n",
            (unsigned)address, first, second);
        return;
    }
#define HOOK(address, detour, original) forge_hook_create((void *)(address), (void *)(detour), (void **)&(original))
    HOOK(0x75bac0, message_lookup, original_message_lookup);
    if (!original_message_lookup) {
        LOG("[equipment-lock] could not install the Forge message hook\n");
        return;
    }
    HOOK(0x85e5bc, bottom_guide, original_bottom_guide);
    HOOK(0x918084, equip_menu, original_equip_menu);
    HOOK(0x8e0c44, append_materials, original_append_materials);
    HOOK(0x8e1368, indexed_materials, original_indexed_materials);
    HOOK(0x8ddf38, meld_materials, original_meld_materials);
    HOOK(0x8df3e8, meld_rewards, original_meld_rewards);
    HOOK(0x5850b0, quest_rewards, original_quest_rewards);
    HOOK(0x58701c, quest_reward_detail, original_quest_reward_detail);
    HOOK(0x8e05a0, meld_reward_detail, original_meld_reward_detail);
    HOOK(0x924c7c, move_menu, original_move);
    HOOK(0x9254ac, sell_menu, original_sell);
    HOOK(0x342268, prepare_sort, original_sort_prepare);
    HOOK(0x3424ec, commit_sort, original_sort_commit);
    HOOK(0x343a14, swap_slots, original_swap);
    HOOK(0x34426c, check_sell_status, original_sell_status);
    HOOK(0x3444b4, check_talisman_status, original_talisman_status);
    HOOK(0x76eb24, draw_gear_icon, original_gear_icon);
    HOOK(0x76ea38, bind_gear_record, original_gear_record_icon);
    HOOK(0xc4fc9c, draw_picture_with_lock, original_picture_draw);
    HOOK(0x789d50, bind_equipped_list, original_equipped_list);
    HOOK(0x874880, bind_equipped_detail, original_equipped_detail);
    HOOK(0x76eab8, bind_gear_id, original_gear_id_icon);
    HOOK(0xc4fb58, picture_uv, original_picture_uv);
    HOOK(0xc4f77c, picture_destroy, original_picture_destroy);
    HOOK(0x767358, bind_charm_rows, original_charm_rows);
    HOOK(0x33f03c, observe_gear_definition, original_gear_definition);
#undef HOOK
    ready = original_bottom_guide && original_message_lookup && original_equip_menu && original_move && original_sell && original_sort_prepare && original_sort_commit &&
        original_swap && original_sell_status && original_talisman_status && original_gear_icon &&
        original_append_materials && original_indexed_materials &&
        original_meld_materials && original_meld_rewards && original_quest_rewards &&
        original_meld_reward_detail && original_quest_reward_detail &&
        original_gear_record_icon && original_picture_draw && original_equipped_list && original_equipped_detail &&
        original_gear_id_icon && original_picture_uv && original_picture_destroy && original_charm_rows && original_gear_definition;
    LOG("[equipment-lock] MHGU 1.4.0 hooks %s\n", ready ? "ready" : "incomplete");
    if (ready) load_settings();
}
