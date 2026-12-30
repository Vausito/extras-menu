// Extras Menu: a native "Extras" row in the game's pause menu. Selecting it opens the game's own Settings screen, filled with
// tabs of ours: the settings of Vausito's mods (on/off, numbers, keys and buttons), kept in each mod's own .txt. The game's Settings row still opens the normal Settings. VISE plugin (.asi) for GTA VI 1.0.2.1.
// The row and the texts go through VISE (MIT). What the Settings functions take was learned from ViceHook (MIT, Ethan Aldrich), then
// read again in the game.
#include <windows.h>
#include <atomic>
#include <mutex>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vise/game_ui.hpp"

static const char NAME[] = "Extras Menu", VERSION[] = "1.0.2", AUTHOR[] = "Vausito", ROW[] = "Extras";
static const double ASK_AGAIN_SECONDS = 5.0;   // between two tries to add the row
static const uint64_t PRESS_MS = 5000;         // a press on our row opens the screen within this time, or is forgotten

#ifndef BENCH
#define BENCH 0  // 1: built for the off-game bench, whose functions are stand-ins
#endif
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
static const vise_host_api_v1* g_host = nullptr;
static vise_handle_t g_row{}, g_tick{};
static double g_ask_in = 0;
static int g_row_tries = 0;
static u32 g_row_flags = 1;                    // VISE 0.9.8 on: 1 keeps the row in the pause menu itself, not in "VISE Plugins". Older ones only take 0
static bool g_ready = false;                   // every game function is the one we know, and the hooks are in
static char g_log[MAX_PATH] = "", g_dir[MAX_PATH] = "";  // our log; the folder of the plugins, with its last \

// ---- the words we show. VISE gives each one a number, which the game then uses like its own.
enum { T_EXTRAS, T_EMPTY, T_SAVED_TAB, T_SAVED, T_RENAME, T_RENAME_HELP, T_PLACES, T_PLACES_HELP, T_TRUNK_TAB, T_TRUNK, T_OUTFITS, T_OUTFITS_HELP, T_ITEMS, T_ITEMS_HELP, T_ASK, T_YES, T_NO, T_HAIR_TAB, T_HAIR, T_FOOT_KEY, T_FOOT_PAD, T_FOOT_HELP, T_WHEEL_KEY, T_WHEEL_PAD, T_WHEEL_HELP, T_SAME, T_NONE, T_CTRL, T_CIRCLE, T_FILE, T_TWICE, T_BOTH, T_BACK, T_ALL, T_ALL_YES, T_ALL_NO, T_PRESS_KEY, T_PRESS_PAD, T_CANCEL, TEXTS };
static const char* const WORDS[TEXTS] = {ROW, "No supported mod found",
    "Saved Outfits", "More Saved Outfits and Rename",
    "Rename with any name", "On: type any name for a saved outfit. Off: pick one from the game's own list. Restart the game to apply.",
    "Saved outfits per character", "From 10 to 31. Raising it is safe. Lowering it deletes the outfits in the places you remove. Restart the game to apply.",
    "Vehicle Trunk", "Extended Trunk Outfits",
    "Outfits in the trunk", "From 5 to 200. Lowering it deletes nothing: the extra outfits are only hidden. Restart the game to apply.",
    "Hats, masks and glasses", "How many of each the trunk holds, from 3 to 30. Before lowering it, take the extra ones out of the trunk. Restart the game to apply.",
    "Lower the number of saved outfits?", "Yes, lower it", "No, keep my outfits",
    "Hair Control", "Hair Control",
    "On foot: key", "On foot: pad button", "Ties or unties the hair anywhere on foot. The game still gets this button too. Space or A: pick it by pressing it. Restart the game to apply.",
    "Outfits wheel: key", "Outfits wheel: pad button", "Ties or unties the hair in the wheel, on the Outfits prompt. It starts on the game's own button. Space or A: pick it by pressing it. Restart the game to apply.",
    "Used twice: on foot and in the Outfits wheel. That works: one press changes the hair once. Restart the game to apply.",
    "None", "Ctrl", "B / Circle", "Set in the file",
    "Use the same button twice?", "Yes, use it for both", "No, put the old one back", "Restore all the buttons?", "Yes, restore them", "No, keep my buttons",
    "Press the key you want", "Press the pad button you want", "Cancel"};
static const char ASK[] = "The outfits in the places you remove are deleted for good the next time you play and the game saves. Nothing is changed until you say yes.";
static u32 g_text[TEXTS];

// The keys and buttons Hair Control knows: what its .txt says, and what we show. The first of each list is "none".
struct Word { char file[10], shown[16]; };
static const int KEYS = 65, PADS = 17, WHEEL_PADS = PADS - 1, ALL_WORDS = KEYS + PADS + WHEEL_PADS;
static Word g_word[ALL_WORDS]; static u32 g_word_text[ALL_WORDS];  // the wheel has its pad buttons apart: there "none" is B already
struct List { int from, count, first, none; };              // where its words are; how many; the number the row has for the first one; what "none" is called
enum { NOT_A_LIST, KEY, PAD, WHEEL_KEY, WHEEL_PAD };        // the row's numbers are ones nothing else in the game uses, and small enough for a float to be exact
static const List LIST[] = {{0, 0, 0, 0}, {0, KEYS, 6194176, T_NONE}, {KEYS, PADS, 6194432, T_NONE}, {0, KEYS, 6194688, T_CTRL}, {KEYS + PADS, WHEEL_PADS, 6194944, T_CIRCLE}};
static void make_words() {
    Word* w = g_word; auto add = [&](const char* file, const char* shown) { snprintf(w->file, sizeof w->file, "%s", file); snprintf(w->shown, sizeof w->shown, "%s", shown); w++; };
    char f[8], t[16]; add("none", "");
    for (char c = 'A'; c <= 'Z'; c++) { f[0] = c; f[1] = 0; add(f, f); }
    for (char c = '0'; c <= '9'; c++) { f[0] = c; f[1] = 0; add(f, f); }
    for (int n = 1; n <= 12; n++) { snprintf(f, sizeof f, "F%d", n); add(f, f); }
    for (int n = 0; n <= 9; n++) { snprintf(f, sizeof f, "NUM%d", n); snprintf(t, sizeof t, "Numpad %d", n); add(f, t); }
    add("INSERT", "Insert"); add("DELETE", "Delete"); add("HOME", "Home"); add("END", "End"); add("PAGEUP", "Page Up"); add("PAGEDOWN", "Page Down");
    add("none", ""); add("A", "A / Cross"); add("B", "B / Circle"); add("X", "X / Square"); add("Y", "Y / Triangle"); add("LB", "LB / L1"); add("RB", "RB / R1"); add("LT", "LT / L2"); add("RT", "RT / R2");
    add("L3", "L3"); add("R3", "R3"); add("UP", "D-pad Up"); add("DOWN", "D-pad Down"); add("LEFT", "D-pad Left"); add("RIGHT", "D-pad Right"); add("MENU", "Menu / Options"); add("VIEW", "View / Share");
    for (int n = 0; n < PADS; n++) if (strcmp(g_word[KEYS + n].file, "B")) *w++ = g_word[KEYS + n];
}
static const char* const OTHER_NAME[][2] = {{"CROSS", "A"}, {"CIRCLE", "B"}, {"SQUARE", "X"}, {"TRIANGLE", "Y"}, {"L1", "LB"}, {"R1", "RB"}, {"L2", "LT"}, {"R2", "RT"}, {"OPTIONS", "MENU"}, {"SHARE", "VIEW"}};
static std::atomic<bool> g_texts{false};       // all of them are known

static void say(const char* f, ...) {
    char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    if (FILE* o = g_log[0] ? fopen(g_log, "a") : nullptr) { fprintf(o, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, b); fclose(o); }
}
static bool peek(u64 from, void* to, size_t n) { SIZE_T k = 0; return from && ReadProcessMemory(GetCurrentProcess(), (void*)from, to, n, &k) && k == n; }
template <class T> static T get(u64 from) { T v{}; peek(from, &v, sizeof v); return v; }

// ---- the game (1.0.2.1): addresses, and the first bytes each function must have
static u64 g_game = 0;
struct Site { u32 rva; const char* what; u8 bytes[16]; };
enum { FILL_TABS, FILL_ROWS, PRESS_A, ROW_MESSAGE, CHANGED, ANSWER, RESTORE_ALL, RESTORE_ONE, TO_TEXT, UPDATE, HOOKS, CLEAR_TABS = HOOKS, BIND_WITH, BIND, ADD_TAB, GROUP, ADD_ROW, GROUP_SHOWN, ROWS_COUNT, ROWS_CHANGED, ROW_AT, AS_PANEL, TEXT, MAKE_ROW, GROW, ALERTS, ALERT_PUSH, ALERT_REMOVE, TELL, TELL_NUMBER, SITES };
static const Site SITE[SITES] = {
    {0x23A5590, "fill tabs",     {0x56, 0x57, 0x48, 0x83, 0xEC, 0x58, 0x48, 0x89, 0xCE, 0x48, 0x81, 0xC1, 0xD8, 0x0E, 0x00, 0x00}},  // void(screen), each time the Settings screen opens
    {0x239D470, "fill rows",     {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xB8}},  // void(rows, const u32* tab), each time a tab is shown
    {0x23ACCD0, "press A",       {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x8D, 0x7C, 0x24, 0x24, 0x48, 0x81}},  // void(screen)
    {0x0591190, "row message",   {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0x02, 0x48, 0x8D, 0x5C, 0x24, 0x34}},  // void(widget, message): "you have the focus" goes through here
    {0x23A3420, "value changed", {0x56, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8D, 0x7C, 0x24, 0x30, 0x48, 0x89, 0xCE, 0x48, 0x8D}},  // void(void* value), after a row wrote its value
    {0x23585B0, "alert answered",{0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0x7C, 0x24, 0x20, 0x48, 0x89, 0xCE, 0x48, 0x89}},  // void(event), when a button of an alert is pressed
    {0x23A6F10, "restore all",   {0x56, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x89, 0xCE, 0x48, 0x8D, 0x4C, 0x24, 0x28, 0x4C, 0x8D, 0x44}},  // void(screen): every row of the tab gets its default
    {0x23A70B0, "restore one",   {0x56, 0x57, 0x48, 0x83, 0xEC, 0x58, 0x48, 0x8D, 0x44, 0x24, 0x28, 0x4C, 0x8D, 0x44, 0x24, 0x38}},  // void(screen): the row with the focus gets its default
    {0x22EAF80, "to text",       {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x88}},  // void(list, ...): the word a list has for a number
    {0x23A5BF0, "update",        {0x56, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x8C, 0x1B, 0x00, 0x00, 0x01, 0x48, 0x89, 0xCE, 0x75}},  // void(screen), at each picture while the Settings screen is open
    {0x5999FC0, "clear tabs",    {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0x01, 0x48, 0x89, 0xCE, 0xFF}},
    {0x0787A40, "bind with",     {0x48, 0x8B, 0x05, 0x61, 0xD3, 0x69, 0x09, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
    {0x038AB60, "bind",          {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x44, 0x24, 0x70, 0x89, 0x11, 0x4C, 0x89}},
    {0x23A5790, "add tab",       {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B}},
    {0x239E120, "group",         {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x85, 0xD2, 0x74, 0x0B, 0x48, 0x89, 0xD0, 0x8B}},
    {0x239E1F0, "add row",       {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0x48, 0x8B, 0x0D}},
    {0x239C710, "group shown",   {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x59, 0x04, 0x48, 0x89}},
    {0x230F020, "rows count",    {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x89, 0xD6, 0x48, 0x89, 0xCF, 0xE8, 0x4F, 0xAA, 0x89}},
    {0x5A0ECA0, "rows changed",  {0xE9, 0x0B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
    {0x23ACD20, "row at",        {0x56, 0x57, 0x48, 0x83, 0xEC, 0x68, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0x41, 0xC7, 0x00, 0x00, 0x00}},
    {0x0593240, "as panel",      {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0x7C, 0x24, 0x24, 0x48, 0x89, 0xCE, 0x48, 0x89}},
    {0x375D280, "text",          {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x45, 0x31, 0xC9, 0x31, 0xF6, 0xE8, 0x3F, 0xAE, 0xFF}},  // const char*(table, number, exact)
    {0x23A1050, "make row",      {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x89, 0xCE, 0x48, 0x85, 0xC0}},  // row*(const Ref*)
    {0x22BE480, "grow group",    {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x4C, 0x8D, 0x74, 0x24, 0x20, 0x89, 0xD3}},  // void(group, room)
    {0x53D54B0, "alerts",        {0x48, 0x8B, 0x05, 0x41, 0xF9, 0xA4, 0x04, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},  // void*(): what holds the game's alerts
    {0x23598B0, "show alert",    {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x40, 0x8A}},  // u64 handle(alerts, title, const char* body, const Buttons*, u8 priority, u32 art)
    {0x2358900, "remove alert",  {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB1, 0x08, 0x02}},  // void(alerts, u64 handle)
    {0x239EEE0, "tell",          {0x48, 0x83, 0xEC, 0x38, 0x4C, 0x89, 0xC0, 0x4C, 0x8B, 0x05, 0xBA, 0x5E, 0xA8, 0x07, 0x88, 0x54}},  // void(u8* flag, u8 value, where, u32 name): writes a yes/no of a row and shows it
    {0x23A38E0, "tell number",   {0x48, 0x83, 0xEC, 0x38, 0x4C, 0x89, 0xC0, 0x4C, 0x8B, 0x05, 0xBA, 0x14, 0xA8, 0x07, 0x89, 0x54}},  // void(u32* number, u32 value, where, u32 name): the same for a number
};
template <class F> static F fn(int site) { return (F)(g_game + SITE[site].rva); }
static void (*o_fill_tabs)(void*); static void (*o_fill_rows)(void*, const u32*); static void (*o_press)(void*); static void (*o_message)(void*, void*); static void (*o_changed)(void*); static void (*o_answer)(void*); static void (*o_restore_all)(void*); static void (*o_restore_one)(void*);
static void (*o_update)(void*);
static void (*o_to_text)(void*, void*, u64, u32, void*, const void*, u64, u8, void*);

static const u32 OUR_KIND = 0x45585431;                             // the kind of our lines of text (the game's own are small numbers)
struct Tab { u32 key; int name, group; };                           // the key is ours; the name of the tab; the title above its rows
static const Tab TAB[] = {{0x45585430, T_SAVED_TAB, T_SAVED}, {0x45585440, T_TRUNK_TAB, T_TRUNK}, {0x45585450, T_HAIR_TAB, T_HAIR}};
static const int TABS = sizeof TAB / sizeof *TAB;
static int our_tab(u32 key) { for (int t = 0; t < TABS; t++) if (TAB[t].key == key) return t; return -1; }
static const u32 TAB_TOKEN = 0x1723E64B, TAB_STYLE = 0xE4DF46D5;     // what the game's Gameplay tab is made with
static const u32 GAME_TAB[] = {0x8CB118F1, 0xBD09C566, 0xE1FAE40B, 0xB2A81841, 0x85556C49};  // the game's Display tab, then others: where we learn how its rows are made
static const u32 IS_SWITCH = 0x61CAE80, IS_INT = 0x61CACA0, IS_FLOAT = 0x61CAE20;            // its rows: on/off, whole number, number
static const u32 CURRENT_KEY = 0xB565DA65;                           // the name the screen's "current tab" number is known by
static const u32 S_TABS = 0xED8, S_CURRENT = 0x1B6C, S_BIND = 0xE00, S_ROWS = 0x1008, S_ROWS_TAB = 0x1234, S_FOCUS = 0x1B70, S_REDRAW = 0x1B8C;

// ---- which row of the pause menu has the focus. VISE 0.9.7 can lose a press (mouse, or after a visit to Settings): the press then
// opens the plain Settings. The game itself tells each row when it gets the focus, whatever moved it: we listen to that.
static const u32 VT_ROW = 0x6310470, VT_TEXT = 0x61A2C90, VT_TEXT2 = 0x61A38E0, VT_GAINED = 0x6317300, VT_LOST = 0x6317340;
static const u32 W_CHILDREN = 0x16C, W_CHILD = 0x170, W_LABEL = 0x198;
static const u32 VISE_TEXTS = 0x4C415251, VISE_TEXTS_N = 256, VISE_LABELS = 0x4C41424D, VISE_LABELS_N = 1024;  // the text numbers VISE gives out
static std::atomic<u64> g_focus{0}, g_lost{0}, g_press{0};  // our row's widget while it has the focus; when it lost it; when VISE told us of a press
static std::atomic<u32> g_label{0}, g_seen{0};              // the text number of our row, once known; the one of the row that has the focus

static bool vise_text(u32 h) { return h - VISE_TEXTS < VISE_TEXTS_N || h - VISE_LABELS < VISE_LABELS_N; }
static bool our_label(u32 h) {
    if (const u32 known = g_label.load()) return h == known;
    if (!vise_text(h)) return false;  // the game's own rows
    u64 table = 0xFFFFFFFF00000000;   // as the game asks it: any table
    const u64 text = (u64)fn<const char* (*)(void*, u32, u8)>(TEXT)(&table, h, 1);  // the words themselves
    char t[sizeof ROW]{};
    if (!peek(text, t, sizeof t) || memcmp(t, ROW, sizeof ROW)) return false;
    g_label = h; return true;
}
static u32 row_label(u64 w, int depth, int& budget) {  // the text number a row shows; VISE's, if it has several
    if (!w || depth > 8 || --budget < 0) return 0;
    const u64 vt = get<u64>(w) - g_game;
    if (vt == VT_TEXT || vt == VT_TEXT2) return get<u32>(w + W_LABEL);
    const u64 p = (u64)fn<void* (*)(void*)>(AS_PANEL)((void*)w); if (!p) return 0;
    const u32 n = get<u32>(p + W_CHILDREN); const u64 kids = get<u64>(p + W_CHILD); if (n > 64) return 0;
    u32 best = 0;
    for (u32 i = 0; i < n && !vise_text(best); i++) if (const u32 l = row_label(get<u64>(kids + i * 8ull), depth + 1, budget)) if (!best || vise_text(l)) best = l;
    return best;
}
static void focus_moved(u64 w, bool gained) {
    static int lines = 0;
    if (!gained) { if (g_focus == w) g_lost = GetTickCount64(); return; }
    int budget = 200; const u32 label = row_label(w, 0, budget); const bool us = our_label(label);
    g_seen = label; g_focus = us ? w : 0; g_lost = 0;
    if (lines < 300) { lines++; say("focus: text %08X%s", label, us ? " (Extras)" : ""); }
}
static void message(void* widget, void* msg) {
    __try {
        const u64 m = *(u64*)msg - g_game;
        if ((m == VT_GAINED || m == VT_LOST) && *(u64*)widget - g_game == VT_ROW) focus_moved((u64)widget, m == VT_GAINED);
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_focus = 0; }
    o_message(widget, msg);
}

// ---- the settings of the mods. Each mod's .txt is the only boss: read when our tab is shown, and only the value is written back.
struct Setting { const char* mod; const char* file; const char* name; int tab, label, help, low, high, normal; bool ask; int list; };  // low = high: on/off, or a list; normal: what the mod comes with (for a list, how far down it is); ask: lowering it needs a yes
static const Setting SETTING[] = {
    {"saved_outfits.asi", "saved_outfits.txt", "rename", 0, T_RENAME, T_RENAME_HELP, 0, 0, 1, false, NOT_A_LIST},
    {"saved_outfits.asi", "saved_outfits.txt", "saved_outfits", 0, T_PLACES, T_PLACES_HELP, 10, 31, 20, true, NOT_A_LIST},
    {"trunk_outfits.asi", "trunk_outfits.txt", "trunk_outfits", 1, T_OUTFITS, T_OUTFITS_HELP, 5, 200, 10, false, NOT_A_LIST},
    {"trunk_outfits.asi", "trunk_outfits.txt", "trunk_accessories", 1, T_ITEMS, T_ITEMS_HELP, 3, 30, 10, false, NOT_A_LIST},
    {"tie_up_hair.asi", "tie_up_hair.txt", "key", 2, T_FOOT_KEY, T_FOOT_HELP, 0, 0, 1 + 'L' - 'A', false, KEY},
    {"tie_up_hair.asi", "tie_up_hair.txt", "pad", 2, T_FOOT_PAD, T_FOOT_HELP, 0, 0, 0, false, PAD},
    {"tie_up_hair.asi", "tie_up_hair.txt", "wheel_key", 2, T_WHEEL_KEY, T_WHEEL_HELP, 0, 0, 0, false, WHEEL_KEY},
    {"tie_up_hair.asi", "tie_up_hair.txt", "wheel_pad", 2, T_WHEEL_PAD, T_WHEEL_HELP, 0, 0, 0, false, WHEEL_PAD},
};
static const int SETTINGS = sizeof SETTING / sizeof *SETTING;
static int g_value[SETTINGS], g_filed[SETTINGS];  // what the rows show and change (on/off: the first byte); what the file says
static float g_real[SETTINGS];                    // the same number, for a row of the kind that wants it that way
static bool is_number(int i) { return SETTING[i].low != SETTING[i].high; }
static void set(int i, int v) { g_value[i] = v; g_real[i] = (float)v; }
// A list has one more place at its end when the file says something the list does not have (R3+DOWN): shown as such, and never lost.
static char g_own[SETTINGS][64];
static const List& list_of(int i) { return LIST[SETTING[i].list]; }
static bool is_pad(int i) { return list_of(i).from >= KEYS; }
static int lowest(int i) { return SETTING[i].list ? list_of(i).first : SETTING[i].low; }
static int highest(int i) { return SETTING[i].list ? list_of(i).first + list_of(i).count - !g_own[i][0] : SETTING[i].high; }
static int normal(int i) { return SETTING[i].list ? list_of(i).first + SETTING[i].normal : SETTING[i].normal; }
static const char* word(int i, int v) { const int n = v - list_of(i).first; return n < list_of(i).count ? g_word[list_of(i).from + n].file : g_own[i]; }
static const char* shown_as(int i, int v, char (&b)[16]) { if (SETTING[i].list) return word(i, v); snprintf(b, sizeof b, "%d", v); return b; }
static u32 word_text(int v) {  // the text number for one of the numbers of our lists, 0: not one of them
    for (const List& l : LIST) if (v >= l.first && v <= l.first + l.count && l.count) return v == l.first ? g_text[l.none] : v == l.first + l.count ? g_text[T_FILE] : g_word_text[l.from + v - l.first];
    return 0;
}
static int kept(int i, int v) { const Setting& s = SETTING[i]; if (s.list) return v < lowest(i) ? lowest(i) : v > highest(i) ? highest(i) : v; return !is_number(i) ? v != 0 : v < s.low ? s.low : v > s.high ? s.high : v; }
static const DWORD FILE_MAX = 64 * 1024;

static void in_folder(char (&to)[MAX_PATH + 32], const char* name, const char* end = "") { snprintf(to, sizeof to, "%s%s%s", g_dir, name, end); }
static DWORD read_file(const char* path, char* b, DWORD room) {  // its size, 0: missing, empty or too big
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER size{}; DWORD n = 0; const bool ok = GetFileSizeEx(h, &size) && size.QuadPart < room && ReadFile(h, b, (DWORD)size.QuadPart, &n, nullptr) && n == size.QuadPart;
    CloseHandle(h); b[ok ? n : 0] = 0; return ok ? n : 0;
}
// Where the number of the line "name = number" starts and ends. The last such line counts, as for the mods.
static bool find_value(const char* b, const char* name, size_t& from, size_t& to) {
    bool found = false; const size_t len = strlen(name);
    for (const char* l = b; l; l = strchr(l, '\n'), l = l ? l + 1 : nullptr) {
        const char* p = l + strspn(l, " \t"); if (strncmp(p, name, len)) continue;
        p += len; p += strspn(p, " \t"); if (*p++ != '=') continue;
        p += strspn(p, " \t"); const char* e = p + (*p == '-' || *p == '+'); const size_t digits = strspn(e, "0123456789"); if (!digits) continue;
        from = p - b; to = e + digits - b; found = true;
    }
    return found;
}
// The same for a word: Hair Control takes names and words in small or capital letters, spaces anywhere, and "#" ends a line.
static bool find_word(const char* b, const char* name, size_t& from, size_t& to) {
    bool found = false; const size_t len = strlen(name);
    for (const char* l = b; l; l = strchr(l, '\n'), l = l ? l + 1 : nullptr) {
        const char* p = l + strspn(l, " \t"); if (_strnicmp(p, name, len)) continue;
        p += len; p += strspn(p, " \t"); if (*p++ != '=') continue;
        p += strspn(p, " \t"); const char* e = p + strcspn(p, "#\r\n"); while (e > p && strchr(" \t", e[-1])) e--;
        from = p - b; to = e - b; found = true;
    }
    return found;
}
static bool find(const char* b, int i, size_t& from, size_t& to) { return SETTING[i].list ? find_word(b, SETTING[i].name, from, to) : find_value(b, SETTING[i].name, from, to); }
static int read_word(int i, const char* w, size_t len) {  // where the file's word is in our list
    char t[64]; size_t n = 0; for (size_t k = 0; k < len && n < sizeof t - 1; k++) if (!strchr(" \t", w[k])) t[n++] = w[k];
    t[n] = 0; const char* x = n ? t : "none"; const List& l = list_of(i); if (is_pad(i)) for (auto& o : OTHER_NAME) if (!_stricmp(x, o[0])) x = o[1];
    if (SETTING[i].list == WHEEL_PAD && !_stricmp(x, "B")) x = "none";  // the same button
    for (int k = 0; k < l.count; k++) if (!_stricmp(x, g_word[l.from + k].file)) return l.first + k;
    strcpy(g_own[i], t); return l.first + l.count;
}
static char g_buf[FILE_MAX + 1];  // only used by the game's menu thread
static bool load(int i) {
    const Setting& s = SETTING[i]; char f[MAX_PATH + 32]; size_t a, z;
    in_folder(f, s.mod); if (GetFileAttributesA(f) == INVALID_FILE_ATTRIBUTES) { say("%s is not here", s.mod); return false; }
    in_folder(f, s.file); if (!read_file(f, g_buf, FILE_MAX)) { say("%s cannot be read", s.file); return false; }
    if (!find(g_buf, i, a, z)) { say("%s has no line %s=", s.file, s.name); return false; }
    set(i, g_filed[i] = s.list ? read_word(i, g_buf + a, z - a) : kept(i, atoi(g_buf + a))); return true;
}
static bool store(int i) {  // a new file next to the old one, then swapped: a crash leaves one or the other, whole
    const Setting& s = SETTING[i]; char f[MAX_PATH + 32], fresh[MAX_PATH + 32], first[MAX_PATH + 32]; size_t a, z; DWORD k = 0; bool ok = true;
    in_folder(f, s.file); in_folder(fresh, s.file, ".new"); in_folder(first, s.file, ".before-extras");
    const DWORD n = read_file(f, g_buf, FILE_MAX); if (!n || !find(g_buf, i, a, z)) return false;
    if (!CopyFileA(f, first, TRUE) && GetLastError() != ERROR_FILE_EXISTS) return false;  // the player's own file, kept once
    HANDLE h = CreateFileA(fresh, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    char number[16]; const char* const v = shown_as(i, g_value[i], number); const DWORD len = (DWORD)strlen(v);
    ok = WriteFile(h, g_buf, (DWORD)a, &k, nullptr) && k == a && WriteFile(h, v, len, &k, nullptr) && k == len && WriteFile(h, g_buf + z, n - (DWORD)z, &k, nullptr) && k == n - z && FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && MoveFileExA(fresh, f, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileA(fresh); return false;
}
static bool g_have[SETTINGS];   // the settings whose mod is here
static u8* g_screen = nullptr;  // the Settings screen, while it is ours
static void redraw() {          // the rows read their values again: what the game does after each change
    const u64 s = (u64)g_screen; if (!s || our_tab(get<u32>(s + S_ROWS_TAB)) < 0) return;
    __try { g_screen[S_REDRAW] = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { g_screen = nullptr; }
}
static void put(int i) {
    const bool ok = store(i); char b[16];
    say("%s: %s=%s %s", SETTING[i].file, SETTING[i].name, shown_as(i, g_value[i], b), ok ? "written" : "NOT written, the file is as before");
    if (ok) g_filed[i] = g_value[i]; else set(i, g_filed[i]);
}

// ---- the question before lowering a number that costs outfits: the game's own alert, with two buttons. No yes, nothing written.
struct Buttons { u32 text[5]; u8 hold, pad[3]; };
static const u32 PRESSED_A = 0xBECD815A, PRESSED_B = 0x946F81F8;
static const u32 ART = 0x9E2894F1;  // the picture behind most of the game's own alerts; without one the page is white, like its text
static u64 g_alert = 0;     // the alert on screen
static int g_asked = -1;    // the setting it is about
enum { LOWER, TWICE, ALL, WAIT }; static int g_question = LOWER;
static int g_start[SETTINGS]; static u64 g_moved[SETTINGS];  // lists: the last choice the player stopped on; when it moved since, 0: it has not
static bool g_yes = false;  // said once: good until the screen is closed
static u64 g_closed = 0;    // when the last alert went away: the press that answered it is not for the row behind
static int g_wait = -1;     // the row that listens for a key, -1: none
static void close_alert() {
    const u64 h = g_alert; g_alert = 0; if (!h) return;
    g_closed = GetTickCount64();
    __try { if (void* const all = fn<void* (*)()>(ALERTS)()) fn<void (*)(void*, u64)>(ALERT_REMOVE)(all, h); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static bool other_alert() {  // the game has an alert of its own on screen (not one of ours): number at +0x14, list at +0x18, 0x58 bytes each, handle first
    __try {
        void* const all = fn<void* (*)()>(ALERTS)(); if (!all) return false;
        const u32 n = get<u32>((u64)all + 0x14); const u64 list = get<u64>((u64)all + 0x18);
        if (!list || n > 32) return false;
        for (u32 i = 0; i < n; i++) if (get<u64>(list + i * 0x58ull) != g_alert) return true;
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool ask(int question, int i, const char* body) {
    static const int TEXT[][3] = {{T_ASK, T_YES, T_NO}, {T_TWICE, T_BOTH, T_BACK}, {T_ALL, T_ALL_YES, T_ALL_NO}, {T_PRESS_KEY, -1, T_CANCEL}}; const int* const t = TEXT[question];
    if (g_alert) close_alert();  // one alert of ours on screen at a time
    if (g_wait >= 0 && question != WAIT) { say("%s: cancelled", SETTING[g_wait].name); g_wait = -1; }
    const u32 title = g_text[question == WAIT && is_pad(i) ? T_PRESS_PAD : t[0]];
    const Buttons b{{t[1] < 0 ? 0 : g_text[t[1]], g_text[t[2]]}, 0, {}}; g_question = question; g_asked = i; g_alert = 0;
    __try { if (void* const all = fn<void* (*)()>(ALERTS)()) g_alert = fn<u64 (*)(void*, u32, const char*, const void*, u8, u32)>(ALERT_PUSH)(all, title, body, &b, 0, ART); } __except (EXCEPTION_EXECUTE_HANDLER) { g_alert = 0; }
    return g_alert != 0;
}
static void put_back_all(); static void wait_over(const char* why);
static void settled() { for (int k = 0; k < SETTINGS; k++) if (SETTING[k].list) g_start[k] = g_value[k], g_moved[k] = 0; }
static void answered(bool yes) {
    if (g_question == WAIT) return wait_over("cancelled");
    const int i = g_asked; close_alert(); say("answer: %s", yes ? "yes" : "no");
    if (g_question == ALL) { if (yes) put_back_all(); }
    else if (g_question == TWICE) { if (!yes) { set(i, g_start[i]); put(i); g_moved[i] = 0; } else settled(); }
    else if (yes) { g_yes = true; put(i); } else { set(i, g_filed[i]); say("%s: %s stays %d", SETTING[i].file, SETTING[i].name, g_value[i]); }
    redraw();
}
static void answer(void* event) {
    const u64 h = g_alert, about = h ? get<u64>((u64)event + 0x18) : 0; u32 button = 0;
    if (about && get<u64>(about + 8) == h) button = get<u32>(about + 0x10);
    o_answer(event);
    if (button == PRESSED_A || button == PRESSED_B) answered(button == PRESSED_A);
}
static void moved(int i) {  // the setting has a new value: keep it, ask, or take it back
    char b[16];
    if (g_alert) { say("a question is on screen: %s waits", SETTING[i].name); if (g_question != LOWER || i != g_asked) set(i, g_filed[i]); }
    else if (g_value[i] == g_filed[i]) say("%s: %s stays %s", SETTING[i].file, SETTING[i].name, shown_as(i, g_value[i], b));
    else if (SETTING[i].ask && !g_yes && g_value[i] < g_filed[i]) {
        const bool shown = ask(LOWER, i, ASK); say("%s: %s from %d to %d? %s", SETTING[i].file, SETTING[i].name, g_filed[i], g_value[i], shown ? "asked" : "the question could not be shown: nothing changes");
        if (!shown) set(i, g_filed[i]);
    } else { put(i); if (SETTING[i].list) g_moved[i] = GetTickCount64(); }
    redraw();
}
static void changed(void* value) {  // a row of the Settings screen wrote its value
    const u64 whole = (u64)value - (u64)g_value, real = (u64)value - (u64)g_real; int i;
    if (whole < sizeof g_value && whole % 4 == 0) i = (int)(whole / 4), set(i, kept(i, g_value[i]));
    else if (real < sizeof g_real && real % 4 == 0) i = (int)(real / 4), set(i, kept(i, (int)(g_real[i] + .5f)));
    else return o_changed(value);
    moved(i);  // ours: the game has nothing to do with it
}
static bool twice(int i) {  // the same key, or button, in another row of the tab
    const auto button = [](int k) { const int n = g_value[k] - lowest(k); return n == list_of(k).count ? "" : n ? word(k, g_value[k]) : SETTING[k].list == WHEEL_PAD ? "B" : ""; };
    const char* const mine = button(i); if (!*mine) return false;
    for (int k = 0; k < SETTINGS; k++) if (k != i && g_have[k] && SETTING[k].list && SETTING[k].tab == SETTING[i].tab && is_pad(k) == is_pad(i) && !strcmp(button(k), mine)) return true;
    return false;
}
static const char* shown_word(int i, int v) { const List& l = list_of(i); const int n = v - l.first; return !n ? WORDS[l.none] : n == l.count ? g_own[i] : g_word[l.from + n].shown; }
// "Restore default" and "Restore all": the game would show the default of the row we learned from, and tell nobody.
static int g_rows[SETTINGS], g_shown = 0;  // the settings of the tab on screen, from top to bottom
static bool ours(void* screen) { return screen == g_screen && our_tab(get<u32>((u64)screen + S_ROWS_TAB)) >= 0; }
static void restore(int i) { if (!g_alert) { say("restore %s", SETTING[i].name); set(i, normal(i)); moved(i); } }
static void put_back_all() { for (int k = 0; k < g_shown; k++) restore(g_rows[k]); }
static void restore_all(void* screen) {  // the game asks first, with its own alert, then calls us: remettre, sans nouvelle question
    if (!ours(screen)) return o_restore_all(screen);
    if (g_alert) return;
    say("restore all"); put_back_all();
}
// The same button in two rows: asked once the player stops on it (going past it must not stop them), or leaves the row.
static const u64 STOPS_MS = 800;
// ---- picking a button by pressing it: an alert keeps the game's menu away from the press, and we listen.
static bool in_front() { if (BENCH) return true; DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }
#if BENCH
static bool down(int vk) { typedef bool (*F)(int); static const F f = (F)GetProcAddress(GetModuleHandleA(nullptr), "touche"); return f && f(vk); }
#else
static bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
#endif
static int key_of(int n) {  // Windows' number for the n-th key of our list
    static const int LAST[] = {VK_INSERT, VK_DELETE, VK_HOME, VK_END, VK_PRIOR, VK_NEXT};
    return n <= 26 ? 'A' + n - 1 : n <= 36 ? '0' + n - 27 : n <= 48 ? VK_F1 + n - 37 : n <= 58 ? VK_NUMPAD0 + n - 49 : LAST[n - 59];
}
static bool any_key() { for (int k = 1; k < 0xFF; k++) if ((k < 0xC3 || k > 0xDA) && down(k)) return true; return false; }  // mouse too; C3 to DA: pads, for Windows
// The game's own pads (as in Hair Control): whatever the layer reads, a DualSense too, ends up there. Keys as well: the layers turn them into pad buttons.
static const u64 PADS_AT = 0x9AB1CE0, PAD_KIND = 0x65F1CC0, PAD_SIZE = 0x4B0;
static u32 pad_buttons() {  // bit n: the n-th button of our list
    static const u8 BIT[PADS] = {0, 6, 5, 7, 4, 2, 3, 0, 0, 9, 10, 12, 14, 15, 13, 11, 8}; u32 o = 0;
    for (int i = 0; i < 4; i++) {
        const u64 p = g_game + PADS_AT + i * PAD_SIZE; if (get<u64>(p) != g_game + PAD_KIND || !get<u8>(p + 0x45C)) continue;
        const u32 b = get<u32>(p + 0x4A8); const float l = get<float>(p + 0x48), h = get<float>(p + 0x4C);
        for (int n = 1; n < PADS; n++) if (BIT[n] && b >> BIT[n] & 1) o |= 1u << n;
        if (l > .5f && l < 1.1f) o |= 1u << 7;
        if (h > .5f && h < 1.1f) o |= 1u << 8;
    }
    return o;
}
static const int PAD_A = 1, PAD_B = 2, ESC = -1;
static const u64 WAIT_MS = BENCH ? 4000 : 10000, QUIET_MS = 200;
static std::recursive_mutex g_wait_lock;
static int g_heard = 0; static bool g_armed = false;       // what was pressed; everything let go since the alert came
static u64 g_wait_from = 0, g_key_at = 0, g_pad_from = 0, g_heard_at = 0, g_updated = 0;  // last time a key was down (its pad button may linger); since when a pad button is down
static void wait_over(const char* why) {
    std::lock_guard<std::recursive_mutex> l(g_wait_lock); const int i = g_wait; g_wait = -1; close_alert(); if (i < 0) return;
    const int n = g_heard - (SETTING[i].list == WHEEL_PAD && g_heard > PAD_B);  // that list has no B
    if (why) { say("%s: %s", SETTING[i].name, why); return; }
    say("%s: heard %s", SETTING[i].name, word(i, lowest(i) + n)); set(i, lowest(i) + n); moved(i); if (g_moved[i]) g_moved[i] = 1;  // no need to stop on it: asked at once if it is there twice
}
static void wait_for(int i) {
    static char body[200]; const bool pad = is_pad(i); std::lock_guard<std::recursive_mutex> l(g_wait_lock);
    snprintf(body, sizeof body, pad ? "%s. B or Circle cancels. So does waiting 10 seconds." : "%s. A letter, a number, F1 to F12, the numpad... Esc cancels. So does waiting 10 seconds.", WORDS[SETTING[i].label]);
    if (!ask(WAIT, i, body)) { say("%s: the alert could not be shown, no listening", SETTING[i].name); return; }
    g_wait = i; g_heard = 0; g_armed = false; g_pad_from = g_heard_at = 0; g_wait_from = g_key_at = GetTickCount64(); say("%s: listening", SETTING[i].name);
}
static void listen(const char* who) {
    std::unique_lock<std::recursive_mutex> l(g_wait_lock, std::try_to_lock); const int i = g_wait; if (!l || i < 0) return;
    if (!g_alert) { g_wait = -1; return; }
    const u64 now = GetTickCount64(); const bool pad = is_pad(i), front = in_front(), keys = front && any_key(); const u32 b = pad_buttons(); if (keys) g_key_at = now;
    if (g_heard) {  // taken once it is let go: the menu behind must not see it
        const bool esc = g_heard == ESC, held = esc ? front && down(VK_ESCAPE) : pad ? b >> g_heard & 1 : front && down(key_of(g_heard));
        if (!held || now - g_heard_at > 1500) wait_over(esc ? "cancelled with Esc" : nullptr);
        return;
    }
    if (now - g_wait_from > WAIT_MS) return wait_over("nothing pressed");
    if (!g_armed) { if (!keys && !b && now - g_wait_from > 100) { g_armed = true; say("ready to hear (%s)", who); } return; }
    if (front && down(VK_ESCAPE)) { g_heard = ESC; g_heard_at = now; return; }
    if (!pad) { for (int n = 1; n < KEYS && front && !g_heard; n++) if (down(key_of(n))) g_heard = n, g_heard_at = now; return; }
    const u32 mine = now - g_key_at < QUIET_MS ? 0 : b & ~(1u << PAD_B); if (!mine) { g_pad_from = 0; return; }  // B: the alert's own Cancel
    if (!g_pad_from) { g_pad_from = now; return; }
    if (now - g_pad_from >= 30) for (int n = 1; n < PADS && !g_heard; n++) if (mine >> n & 1) g_heard = n, g_heard_at = now;
}
static bool g_accept = true;  // Space, Enter or A is down
static u64 g_other = 0;       // when an alert of the game (not ours) was last seen on screen
static void start_listening(u32 at) {
    static u64 click = 0; const u64 now = GetTickCount64(); const bool front = in_front(); if (front && down(VK_LBUTTON)) click = now;  // a click on an arrow is no "A"
    const bool other = other_alert(); if (other) g_other = now;
    const bool is = front && (down(VK_SPACE) || down(VK_RETURN) || pad_buttons() >> PAD_A & 1), edge = is && !g_accept; g_accept = is;
    if (edge && !g_alert && !other && now - g_closed > 300 && now - g_other > 300 && now - click > 300 && at < (u32)g_shown && SETTING[g_rows[at]].list) wait_for(g_rows[at]);
}
static void update(void* screen) {
    o_update(screen); g_updated = GetTickCount64(); listen("screen"); if (!ours(screen)) return;
    start_listening(get<u32>((u64)screen + S_FOCUS)); if (g_alert) return;
    const int tab = our_tab(get<u32>((u64)screen + S_ROWS_TAB)); const u32 at = get<u32>((u64)screen + S_FOCUS); const u64 now = GetTickCount64();
    for (int i = 0; i < SETTINGS && !g_alert; i++) {
        if (!g_moved[i]) continue;
        const bool left = SETTING[i].tab == tab && at < (u32)g_shown && g_rows[at] != i; if (!left && now - g_moved[i] < STOPS_MS) continue;
        g_moved[i] = 0; if (g_value[i] == g_start[i]) continue;
        if (!twice(i)) { g_start[i] = g_value[i]; continue; }
        static char body[200]; snprintf(body, sizeof body, "%s is now set twice: on foot and in the Outfits wheel. It works: one press changes the hair once.", shown_word(i, g_value[i]));
        const bool shown = ask(TWICE, i, body); say("%s: %s is %s twice: %s", SETTING[i].file, SETTING[i].name, word(i, g_value[i]), shown ? "asked" : "the question could not be shown, kept");
        if (!shown) g_start[i] = g_value[i];
    }
}
static void restore_one(void* screen) {
    if (!ours(screen)) return o_restore_one(screen);
    const u32 k = get<u32>((u64)screen + S_FOCUS); if (k < (u32)g_shown) restore(g_rows[k]);
}

// ---- the screen
static bool wanted() {  // is the Settings screen being opened from our row?
    const u64 now = GetTickCount64(), press = g_press.exchange(0), focus = g_focus, lost = g_lost;
    const bool by_vise = press && now - press < PRESS_MS, by_focus = focus && (!lost || now - lost < PRESS_MS);
    say("the Settings screen opens: %s (VISE saw the press: %s, focus on Extras: %s, text %08X, lost %llu ms ago)", by_vise || by_focus ? "ours" : "the game's",
        by_vise ? "yes" : "no", focus ? "yes" : "no", g_seen.load(), lost ? now - lost : 0ull);
    return by_vise || by_focus;
}
static bool g_any = false;
static bool in_tab(int t) { for (int i = 0; i < SETTINGS; i++) if (g_have[i] && SETTING[i].tab == t) return true; return false; }
static bool our_tabs(u8* s) {
    __try {  // as the game's own function does, with our tabs in place of its eight
        u32 key = CURRENT_KEY;
        fn<void (*)(void*)>(CLEAR_TABS)(s + S_TABS);
        void* with = fn<void* (*)()>(BIND_WITH)();
        fn<void (*)(void*, int, void*, void*, u32*)>(BIND)(s + S_CURRENT, -1, with, s + S_BIND, &key);
        for (int t = 0; t < TABS; t++) if (g_any ? in_tab(t) : !t) { u32 tab = TAB[t].key; fn<void (*)(void*, const u32*, u32, u32, u32)>(ADD_TAB)(s, &tab, TAB_TOKEN, g_text[g_any ? TAB[t].name : T_EXTRAS], TAB_STYLE); }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static void fill_tabs(void* screen) {
    wait_over("the screen opened again"); g_screen = nullptr; g_yes = false; g_accept = true; close_alert();
    if (!wanted()) return o_fill_tabs(screen);
    if (!g_texts) { say("our texts are not ready: the game's Settings open"); return o_fill_tabs(screen); }
    g_any = false; for (int i = 0; i < SETTINGS; i++) { g_any |= g_have[i] = load(i); if (g_moved[i]) g_moved[i] = GetTickCount64(); else g_start[i] = g_value[i]; }  // moved: the screen was closed before the question
    if (our_tabs((u8*)screen)) { g_screen = (u8*)screen; say("our tabs are in"); }
    else { say("our tabs failed: the game's Settings open"); o_fill_tabs(screen); }
}
// What a row is bound to: a field of the game's settings (its rules: shown, usable, default) and where the value is.
struct Ref { void* field; void* type; void* value; };
struct Models { Ref on_off, number; u32 number_vt; bool have_on_off, have_number; };
static void find_models(u8* rows, Models& m) {  // rows of the tab on screen that are shown and usable: ours follow the same rules
    static int lines = 0;
    __try {
        const u32 n = *(u32*)(rows + 0x21C); u8* const groups = *(u8**)(rows + 0x220); if (!groups || n > 512) return;
        for (u32 i = 0; i < n; i++) {
            u8* const g = groups + i * 0x20ull; const u32 count = *(u32*)(g + 4); u8** const list = *(u8***)(g + 8); if (!list || count > 512) continue;
            for (u32 k = 0; k < count; k++) {
                u8* const w = list[k]; if (!w) continue;
                const u64 vt = *(u64*)w - g_game; const bool good = !w[0x38] && !w[0x3A]; const Ref r = {*(void**)(w + 0x40), *(void**)(w + 0x48), nullptr};
                if (vt == IS_SWITCH && good && w[0x6A] && !m.have_on_off) { m.on_off = r; m.have_on_off = true; }
                if (vt != IS_INT && vt != IS_FLOAT) continue;
                if (lines < 40) {
                    lines++; const int* const v = (int*)(w + 0x68); const float* const f = (float*)v; const u32 name = *(u32*)(w + 0x1C), look = *(u32*)(w + 0x34), style = *(u32*)(w + 0x58);
                    if (vt == IS_INT) say("the game's number %08X: whole, look %08X/%08X, %d in %d..%d by %d%s", name, look, style, v[0], v[1], v[2], v[3], good ? "" : ", not usable");
                    else say("the game's number %08X: real, look %08X/%08X, %g in %g..%g by %g%s", name, look, style, f[0], f[1], f[2], f[3], good ? "" : ", not usable");
                }
                if (good && (!m.have_number || (vt == IS_INT && m.number_vt == IS_FLOAT))) { m.number = r; m.number_vt = (u32)vt; m.have_number = true; }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
// Our rows are the game's, but for one function: the one that shows them again. It also says if the value is the default, which
// lights "Restore default"; the game would compare with the default of the row we learned from.
static const u32 NOT_DEFAULT = 0x654F7DF1; static const int TABLE = 12, SHOW = 9;  // the game gives each kind of row 12 functions
static void* g_table[3][TABLE]; static void (*o_show[3])(void*, void*);  // on/off, whole number, real number
static int setting_of(void* w) {
    const u64 v = *(u64*)((u8*)w + 0x50), whole = v - (u64)g_value, real = v - (u64)g_real;
    return whole < sizeof g_value ? (int)(whole / 4) : real < sizeof g_real ? (int)(real / 4) : -1;
}
template <int K> static void show(void* w, void* where) {
    o_show[K](w, where);
    __try { const int i = setting_of(w); if (i >= 0) fn<void (*)(void*, u8, void*, u32)>(TELL)((u8*)w + 0x3A, g_value[i] != normal(i), where, NOT_DEFAULT); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void own_table(u8* w, int k) {
    void** const f = *(void***)w; if (!o_show[k]) { memcpy(g_table[k], f, sizeof g_table[k]); o_show[k] = (void (*)(void*, void*))f[SHOW]; g_table[k][SHOW] = k == 0 ? (void*)show<0> : k == 1 ? (void*)show<1> : (void*)show<2>; }
    *(void***)w = g_table[k];
}
// A list row: the game's whole-number row (same size as the others) with the look of its own lists. The number goes to TO_TEXT, which
// answers with our word. Three functions are ours: nothing is read from the setting we learned from, and the value goes straight to us.
static const u32 LIST_LOOK = 0xE87016BD, LIST_WORDS = 0xFF1C2A78, ENABLED = 0x769B5CD3, VALUE = 0xF4E53011, ALONG = 0x3DBCF2F4, LENGTH = 0x3790F4F2, HELP = 0x2A6B6DFE;
static const int READ = 7, PART = 10, WRITTEN = 11; static void* g_list_table[TABLE];  // PART: where the table of the row's second part starts
static u32 help_of(int i) { return g_text[SETTING[i].list && twice(i) ? T_SAME : SETTING[i].help]; }
static void list_read(void*) {}
static void list_show(void* row, void* where) {
    __try {
        u8* const w = (u8*)row; const int i = setting_of(w); if (i < 0) return;
        const auto flag = fn<void (*)(void*, u8, void*, u32)>(TELL); const auto number = fn<void (*)(void*, u32, void*, u32)>(TELL_NUMBER); const int v = g_value[i];
        flag(w + 0x3A, v != normal(i), where, NOT_DEFAULT); flag(w + 0x39, w[0x38] != 1, where, ENABLED);
        number(w + 0x68, v, where, VALUE); number(w + 0x78, v - lowest(i), where, ALONG); number(w + 0x7C, highest(i) - lowest(i), where, LENGTH); number(w + 0x20, help_of(i), where, HELP);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void list_written(void* part) {
    int i = -1;
    __try { u8* const w = (u8*)part - 0x60; i = setting_of(w); if (i >= 0) set(i, kept(i, *(int*)(w + 0x68))); } __except (EXCEPTION_EXECUTE_HANDLER) { i = -1; }
    if (i >= 0) moved(i);
}
static void as_list(u8* w, int i) {
    if (!g_list_table[0]) { memcpy(g_list_table, (void*)(g_game + IS_INT), sizeof g_list_table); g_list_table[READ] = (void*)list_read; g_list_table[SHOW] = (void*)list_show; g_list_table[WRITTEN] = (void*)list_written; }
    int* const n = (int*)(w + 0x68); n[0] = g_value[i]; n[1] = lowest(i); n[2] = highest(i); n[3] = 1; n[4] = n[0] - n[1]; n[5] = n[2] - n[1];
    *(u32*)(w + 0x20) = help_of(i); *(u32*)(w + 0x34) = LIST_LOOK; *(u32*)(w + 0x58) = LIST_WORDS; *(u32*)(w + 0x5C) = 0;
    *(void***)w = g_list_table; *(void***)(w + 0x60) = g_list_table + PART;
}
// The game's lists of words, for any screen. A number of ours: the game does the work on an empty list whose word for "not found" is ours.
struct Words { void* table; u64 unused; u8 has_other, pad[3]; u32 other, count, pad2; void* list; };
static void to_text(void* list, void* to, u64 size, u32 type, void* rule, const void* from, u64 from_size, u8 from_type, void* from_rule) {
    static std::atomic<int> lines{0}; u32 v = 0, t = 0;
    if (from_size == 4 && peek((u64)from, &v, 4)) t = word_text((int)v);
    if (!t) return o_to_text(list, to, size, type, rule, from, from_size, from_type, from_rule);
    if (lines < 5) { lines++; say("the game asks for the word of %u (type %u): text %08X", v, from_type, t); }
    Words w{get<void*>((u64)list), 0, 1, {}, t, 0, 0, nullptr}; o_to_text(&w, to, size, type, rule, from, from_size, from_type, from_rule);
}
static u8* make_row(u8* g, Ref r, u32 vt, void* value, int i) {
    r.value = value;
    u8* const w = (u8*)fn<void* (*)(const Ref*)>(MAKE_ROW)(&r);
    if (!w || *(u64*)w != g_game + vt || *(void**)(w + 0x50) != value) return nullptr;  // never a row bound to a value of the game
    void** const f = *(void***)w; ((void (*)(void*))f[7])(w); ((bool (*)(void*))f[8])(w);  // reads the value; shown or not
    *(u32*)(w + 0x18) = SETTINGS - i; *(u32*)(w + 0x1C) = g_text[SETTING[i].label]; *(u32*)(w + 0x20) = g_text[SETTING[i].help]; *(u32*)(w + 0x24) = 0;  // order, name, help, no side panel
    if (vt == IS_INT) { int* const n = (int*)(w + 0x68); n[0] = g_value[i]; n[1] = SETTING[i].low; n[2] = SETTING[i].high; n[3] = 1; n[4] = n[0] - n[1]; n[5] = n[2] - n[1]; }  // value, lowest, highest, step, how far along, how long
    if (vt == IS_FLOAT) { float* const n = (float*)(w + 0x68); n[0] = g_real[i]; n[1] = (float)SETTING[i].low; n[2] = (float)SETTING[i].high; n[3] = 1; n[4] = n[0] - n[1]; n[5] = n[2] - n[1]; }
    const u32 n = *(u32*)(g + 4); if (n == *(u32*)g) fn<void (*)(void*, u32)>(GROW)(g, n + 4);
    u8** const list = *(u8***)(g + 8); if (!list || n >= *(u32*)g) return nullptr;
    w[0x3A] = g_value[i] != normal(i); if (SETTING[i].list) as_list(w, i); else own_table(w, vt == IS_SWITCH ? 0 : vt == IS_INT ? 1 : 2);
    list[n] = w; *(u32*)(g + 4) = n + 1; g_rows[g_shown++] = i; return w;
}
static bool add_setting(u8* g, const Models& m, int i) {
    if (!is_number(i) && !SETTING[i].list) return m.have_on_off && make_row(g, m.on_off, IS_SWITCH, &g_value[i], i);
    return m.have_number && make_row(g, m.number, m.number_vt, m.number_vt == IS_INT ? (void*)&g_value[i] : (void*)&g_real[i], i);
}
static bool add_note(u8* g, u32 label) {  // a plain line of text
    fn<void (*)(void*, u32, u32, u32)>(ADD_ROW)(g, label, 0, 0);
    const u32 n = *(u32*)(g + 4); u8** const list = *(u8***)(g + 8);
    if (!n || !list || *(u32*)(list[n - 1] + 0x1C) != label) return false;
    *(u32*)(list[n - 1] + 0x24) = 0;         // no side panel
    *(u32*)(list[n - 1] + 0x48) = OUR_KIND;  // was 1: "A opens the controller page"
    *(u32*)(list[n - 1] + 0x4C) = 0; return true;
}
static int our_rows(u8* rows, int tab, const Models* m) {  // how many rows show, -1: failed
    __try {
        const u32 key[2] = {g_text[m ? TAB[tab].group : T_EXTRAS], 0};
        u8* g = (u8*)fn<void* (*)(void*, const u32*)>(GROUP)(rows, key); if (!g) return -1;
        bool any = false; g_shown = 0; for (int i = 0; m && i < SETTINGS; i++) if (g_have[i] && SETTING[i].tab == tab) { const bool in = add_setting(g, *m, i); any |= in; if (!in) say("no row for %s", SETTING[i].name); }
        const bool filled = any || add_note(g, g_text[T_EMPTY]);
        const u32 shown = fn<u32 (*)(void*)>(GROUP_SHOWN)(g);
        fn<void (*)(void*, u32)>(ROWS_COUNT)(rows, shown + 1);
        fn<void (*)(void*, u32, u32)>(ROWS_CHANGED)(rows + 0x228, shown, 0);
        return filled && (any || !m) ? (int)shown : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static bool game_rows(void* rows, const u32* tab) { __try { o_fill_rows(rows, tab); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void fill_rows(void* rows, const u32* tab) {
    const int t = tab ? our_tab(*tab) : -1; if (t < 0) return o_fill_rows(rows, tab);
    // The game fills its own tabs first: we note how one of its on/off rows and one of its numbers are made. Our tab then replaces
    // them, before anything is drawn.
    Models m{}; bool on_off = false, number = false;
    for (int i = 0; i < SETTINGS; i++) if (g_have[i] && SETTING[i].tab == t && (g_have[i] = load(i))) (is_number(i) || SETTING[i].list ? number : on_off) = true;
    for (const u32& game : GAME_TAB) { if ((!on_off || m.have_on_off) && (!number || (m.have_number && m.number_vt == IS_INT))) break; if (!game_rows(rows, &game)) break; find_models((u8*)rows, m); }
    if (on_off && !m.have_on_off) say("no on/off row to learn from");
    if (number && !m.have_number) say("no number row to learn from");
    o_fill_rows(rows, tab);
    say("our tab %d is shown: %d row(s)%s", t, our_rows((u8*)rows, t, on_off || number ? &m : nullptr), !number || !m.have_number ? "" : m.number_vt == IS_INT ? ", whole numbers" : ", real numbers");
}
static int64_t pressed(u8* s) {  // the number of our row that has the focus, -1: not ours
    __try {
        u32 kind = 0, value = 0;
        fn<void (*)(void*, u32, u32*, u32*)>(ROW_AT)(s + S_ROWS, *(u32*)(s + S_FOCUS), &kind, &value);
        return kind == OUR_KIND ? (int64_t)value : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static void press_a(void* screen) {
    const int64_t r = pressed((u8*)screen);
    if (r < 0) { if (our_tab(get<u32>((u64)screen + S_ROWS_TAB)) >= 0) say("A on row %u of our tab", get<u32>((u64)screen + S_FOCUS)); return o_press(screen); }
    say("A on a line of text: nothing to do");
}

// The 8 functions VISE 1.2 uses for its settings pages, and the 2 it leaves free. VISE 1.2 hooks its 8 before it loads
// the mods, so at init the 8 functions would no longer look like the ones we know. VISE calls vise_plugin_start_early
// before its own hooks: there we put ours in first, with vise_core_early_register_hook_v1 (VISE 1.1.0 and later).
// VISE then keeps our hooks behind its own. Older VISE has no such function: the hooks go in at init, as before.
static const bool EARLY[HOOKS] = {true, true, true, false, true, false, true, true, true, true};
static void* const HOOK_TO[HOOKS] = {(void*)fill_tabs, (void*)fill_rows, (void*)press_a, (void*)message, (void*)changed, (void*)answer, (void*)restore_all, (void*)restore_one, (void*)to_text, (void*)update};
static void** const HOOK_FROM[HOOKS] = {(void**)&o_fill_tabs, (void**)&o_fill_rows, (void**)&o_press, (void**)&o_message, (void**)&o_changed, (void**)&o_answer, (void**)&o_restore_all, (void**)&o_restore_one, (void**)&o_to_text, (void**)&o_update};
static u32 g_early_id[HOOKS];
static bool g_early_done = false;   // our 8 hooks are in, before VISE's own
static bool g_log_open = false;
typedef struct vise_early_hook_desc_v1 {   // as in VISE's core_dll.cpp, not in its public header
    uint32_t size, flags; uint64_t target_rva; void* detour; void** original; const uint8_t* expected; uint32_t expected_len, reserved;
} vise_early_hook_desc_v1;
typedef int (VISE_CALL * early_register_fn)(const vise_early_hook_desc_v1*, uint32_t*);
typedef int (VISE_CALL * early_unregister_fn)(uint32_t);
static void open_log() {   // the log of the game before goes to .old, once
    if (g_log_open) return; g_log_open = true;
    if (g_log[0]) { char old[MAX_PATH + 8]; snprintf(old, sizeof old, "%s.old", g_log); MoveFileExA(g_log, old, MOVEFILE_REPLACE_EXISTING); }
}
static void early_remove() {
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const auto un = core ? (early_unregister_fn)GetProcAddress(core, "vise_core_early_unregister_hook_v1") : nullptr;
    for (int k = 0; k < HOOKS; k++) if (g_early_id[k]) { if (un) un(g_early_id[k]); g_early_id[k] = 0; }
    g_early_done = false;
}
static bool bytes_are(u64 base, int k) { u8 b[16]; return peek(base + SITE[k].rva, b, 16) && !memcmp(b, SITE[k].bytes, 16); }
#define VISE_PLUGIN_START_EARLY VISE_PLUGIN_ENTRY_LINKAGE VISE_PLUGIN_EXPORT void VISE_CALL vise_plugin_start_early
VISE_PLUGIN_START_EARLY(const vise_target_image_info_v1* image) {
    if (!image || !image->base_address || image->image_size < 16) return;
    open_log();
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const auto reg = core ? (early_register_fn)GetProcAddress(core, "vise_core_early_register_hook_v1") : nullptr;
    if (!reg) return;   // VISE before 1.1.0: the hooks go in at init, as before
    g_game = image->base_address;   // the hooks may run before init: the addresses of the game are already at hand
    for (int k = 0; k < HOOKS; k++) if (EARLY[k] && !bytes_are(g_game, k)) { say("early hooks not used: %s is not the game function we know", SITE[k].what); return; }
    for (int k = 0; k < HOOKS; k++) if (EARLY[k]) {
        vise_early_hook_desc_v1 d{}; d.size = sizeof d; d.target_rva = SITE[k].rva; d.detour = HOOK_TO[k]; d.original = HOOK_FROM[k]; d.expected = SITE[k].bytes; d.expected_len = 16;
        const int s = reg(&d, &g_early_id[k]);
        if (s == VISE_OK && g_early_id[k]) continue;
        g_early_id[k] = 0; say("early hook refused (%s): %s", SITE[k].what, vise_status_name((vise_status_t)s));
        early_remove(); return;
    }
    g_early_done = true; say("branches posed before VISE (8 functions)");
}

// All or nothing: with one unknown function or one refused hook, no row is added and the game stays as it is.
static bool prepare() {
    int32_t hooks = 0; vise_target_image_info_v1 i{}; i.size = sizeof i;
    if (g_host->target_image(g_host->ctx, &i) != VISE_OK || !i.base_address) { say("game not recognised by VISE"); return false; }
    g_game = i.base_address;
    for (int k = 0; k < SITES; k++) {
        if (k < HOOKS && EARLY[k] && g_early_done) continue;  // already in before VISE, and VISE keeps them behind it
#if BENCH
        if (k >= HOOKS) continue;                              // the bench stand-ins for the functions we only call
#endif
        const Site& s = SITE[k]; u8 b[16]; const bool read = peek(g_game + s.rva, b, 16);
        if (read && !memcmp(b, s.bytes, 16)) continue;
        say(read && b[0] == 0xE9 ? "VISE already uses this function (%s)" : "not the game version this mod knows (%s)", s.what);
        return false;
    }
    if (g_host->query_capability(g_host->ctx, {"hooks", 5}, &hooks) != VISE_OK || !hooks) { say("this VISE has no hooks to give"); return false; }
    vise_handle_t handle[HOOKS], done[HOOKS]; int nd = 0;
    for (int k = 0; k < HOOKS; k++) {
        if (EARLY[k] && g_early_done) continue;
        vise_hook_desc_v1 d{}; d.size = sizeof d; d.target_rva = SITE[k].rva; d.detour = HOOK_TO[k]; d.original = HOOK_FROM[k]; d.expected = SITE[k].bytes; d.expected_len = 16;
        const vise_status_t s = g_host->register_hook(g_host->ctx, &d, &handle[k]);
        if (s == VISE_OK) { done[nd++] = handle[k]; continue; }
        say("hook refused (%s): %s", SITE[k].what, vise_status_name(s));
        while (nd-- > 0) g_host->unregister_hook(g_host->ctx, done[nd]);
        if (g_early_done) early_remove();  // all or nothing
        return false;
    }
    say("game known, hooks in"); return true;
}

// The player pressed A (or clicked) on our row. 0: the game goes on and opens its Settings screen, with its sound; fill_tabs fills it.
static int32_t VISE_CALL on_select(void*, vise_handle_t) {
    const u32 seen = g_seen; g_press = GetTickCount64(); say("row selected (text %08X)", seen);
    if (!g_label && vise_text(seen)) { g_label = seen; say("row learned from this press"); }  // the row with the focus is ours: VISE says so
    return 0;
}

static void add_row() {
    vise_pause_entry_desc_v1 d{};
    d.size = sizeof d; d.label = {ROW, sizeof ROW - 1}; d.on_select = on_select; d.flags = g_row_flags; d.icon_kind = VISE_PAUSE_ICON_DEFAULT;
    vise_status_t s = g_host->register_pause_entry(g_host->ctx, &d, &g_row);
    if (s == VISE_ERR_INVALID_ARG && g_row_flags) { d.flags = g_row_flags = 0; s = g_host->register_pause_entry(g_host->ctx, &d, &g_row); }
    if (s == VISE_OK) { say("row \"%s\" added to the pause menu (flags %u)", ROW, g_row_flags); return; }
    g_row = {}; g_ask_in = ASK_AGAIN_SECONDS;
    if (g_row_tries++ == 0) say("row not added yet: %s", vise_status_name(s));
}

static void texts() {  // on VISE's script thread, while playing: before the pause menu can open
    static vise_status_t before = VISE_OK;
    typedef int(VISE_CALL * Get)(void*, uint32_t);
    HMODULE core = GetModuleHandleW(L"vise_core.dll"); Get g = core ? (Get)GetProcAddress(core, "vise_core_get_gameui_api") : nullptr;
    vise_gameui_api_v1 u{};
    if (!g || !g(&u, sizeof u) || !u.available || u.size < offsetof(vise_gameui_api_v1, text_key) + sizeof u.text_key || !u.text_key) return;
    vise_status_t s = VISE_OK; int n = 0;
    while (n < TEXTS && s == VISE_OK) { if (!g_text[n]) s = u.text_key(u.ctx, WORDS[n], &g_text[n]); if (g_text[n]) n++; else break; }
    for (int k = 0; k < ALL_WORDS && n == TEXTS && s == VISE_OK; k++) {
        if (g_word_text[k] || !g_word[k].shown[0]) continue;  // "none" has its own texts
        s = u.text_key(u.ctx, g_word[k].shown, &g_word_text[k]); if (!g_word_text[k]) n = 0;
    }
    if (n == TEXTS) { g_texts = true; say("texts ready"); return; }
    if (s != before) { before = s; say("texts not ready yet: %s", vise_status_name(s)); }
}

// The pause menu's state (1 while playing, 2 on screen), in the log each time it changes. Back in the game: no row has the focus any more.
static void watch_menu(double dt) {
    static u32 before = ~0u; static int lines = 0; static u64 where = 0; static double playing = 0;
    if (!where) {
        const u64 list = get<u64>(g_game + 0x999ABD8), at = get<u64>(list + 0x20); const uint16_t n = get<uint16_t>(list + 0x28);
        for (int i = 0; i < n && n <= 512 && !where; i++) if (get<u32>(at + i * 16ull) == 0x01C46AD2) where = get<u64>(at + i * 16ull + 8);
        if (!where) return;
    }
    const u8 state = get<u8>(where + 0x3A);
    playing = state == 1 ? playing + dt : 0; if (playing > 2) g_focus = 0;
    if (state == before || lines >= 400) return;
    before = state; lines++; say("pause menu: state %u%s", state, state == 2 ? " (on screen)" : state == 1 ? " (playing)" : "");
}

static void VISE_CALL on_tick(void*, double dt) {
    static double texts_in = 0;
    watch_menu(dt);
    if (g_wait >= 0 && GetTickCount64() - g_updated > 200) listen("tick");  // the screen sleeps behind its alert: we do not
    if (!g_texts && (texts_in -= dt) <= 0) { texts_in = 0.5; texts(); }
    if (!vise_handle_valid(g_row) && (g_ask_in -= dt) <= 0) add_row();
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!vise_host_compatible(host) || !info) return VISE_ERR_ABI_MISMATCH;
    // LMB also loads the .asi files of mods\ by itself: one copy per game is enough.
    char m[64]; snprintf(m, sizeof m, "Local\\extras_menu-%lu", GetCurrentProcessId());
    HANDLE one = CreateMutexA(nullptr, FALSE, m);
    if (one && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(one); return VISE_ERR_ALREADY_REGISTERED; }
    info->size = sizeof *info; info->abi_major = VISE_ABI_MAJOR; info->abi_minor = VISE_ABI_MINOR;
    info->name = {NAME, sizeof NAME - 1}; info->version = {VERSION, sizeof VERSION - 1}; info->author = {AUTHOR, sizeof AUTHOR - 1};
    g_host = host; make_words(); open_log();
    say("%s %s, VISE ABI %u.%u", NAME, VERSION, host->abi_major, host->abi_minor);
    if (!(g_ready = prepare())) { if (g_early_done) early_remove(); say("nothing added"); return VISE_OK; }
    add_row();  // now, not later: the game builds its pause menu once, the first time it opens
    const vise_status_t s = host->register_tick(host->ctx, on_tick, nullptr, &g_tick);
    if (s != VISE_OK) say("no tick from VISE (%s): the row will open the game's Settings", vise_status_name(s));
    return VISE_OK;
}

#if BENCH
// What the bench needs: the addresses and first bytes of the game functions, to stand the fake game up as the real one.
extern "C" __declspec(dllexport) int banc_site(int k, u32* rva, u8* bytes) { if (k < 0 || k >= SITES) return 0; *rva = SITE[k].rva; memcpy(bytes, SITE[k].bytes, 16); return 1; }
#endif

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        const DWORD n = GetModuleFileNameA(self, g_log, MAX_PATH); char* dot = n && n < MAX_PATH ? strrchr(g_log, '.') : nullptr;
        if (dot && dot - g_log + 5 <= MAX_PATH) strcpy(dot, ".log"); else g_log[0] = 0;
        strcpy(g_dir, g_log); if (char* end = strrchr(g_dir, '\\')) end[1] = 0; else g_dir[0] = 0;
    }
    return TRUE;
}
