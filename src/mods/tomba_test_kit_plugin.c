/* Test Kit (debug): every item, every warp spot.
 *
 * tomba.all-items: in free play, any item Tomba does not hold is put in the
 * item menu (at the end of the list); stackable items are kept at 9 or more.
 * Items given away or used come back, so quests can be set up quickly.
 *
 * tomba.all-warps: every place Charity Wings and Baron can fly to is marked
 * visited (bits at 8009C62C, the apworld's client/handlers/warp.py table).
 *
 * Both act only while Tomba is in free play (HUD shown, no menu, no
 * loading), a few times a second.
 */
#include "mod_plugins.h"
#include <stdint.h>

#define GAME_STATE_1 0x801FD848u
#define GAME_STATE_2 0x801FD84Au
#define GAME_STATE_3 0x801FD84Cu
#define HUD_VISIBILITY 0x800B0770u
#define HUD_VISIBILITY_TIMER 0x800B0774u
#define ITEM_AMOUNT 0x8009C40Cu /* + item id */
#define ITEM_STACK 0x8009C50Cu  /* item ids in menu order */
#define ITEM_COUNT 0x8009C60Cu
#define WARP_SPOTS 0x8009C62Cu

/* Every inventory item (game ids below 0xA0 of the Archipelago item table),
 * and whether it stacks (shown with an amount). */
static const struct { uint8_t id, stacks; } k_items[] = {
    {0x00, 1}, {0x01, 0}, {0x03, 1}, {0x04, 0}, {0x05, 0}, {0x06, 0}, {0x07, 1}, {0x08, 1},
    {0x09, 1}, {0x0A, 0}, {0x0B, 0}, {0x0C, 0}, {0x0D, 0}, {0x0E, 0}, {0x0F, 0}, {0x10, 1},
    {0x11, 0}, {0x12, 0}, {0x13, 0}, {0x14, 0}, {0x15, 0}, {0x16, 0}, {0x17, 0}, {0x18, 0},
    {0x1A, 0}, {0x1B, 0}, {0x1C, 0}, {0x1D, 0}, {0x1E, 1}, {0x1F, 1}, {0x20, 0}, {0x21, 0},
    {0x22, 0}, {0x23, 0}, {0x24, 0}, {0x25, 0}, {0x26, 0}, {0x27, 0}, {0x28, 0}, {0x29, 0},
    {0x2A, 0}, {0x2B, 0}, {0x2C, 0}, {0x2D, 0}, {0x2E, 0}, {0x2F, 0}, {0x30, 0}, {0x31, 0},
    {0x32, 0}, {0x33, 0}, {0x35, 0}, {0x36, 0}, {0x37, 1}, {0x38, 0}, {0x3C, 0}, {0x3F, 0},
    {0x40, 0}, {0x41, 0}, {0x42, 1}, {0x43, 0}, {0x44, 0}, {0x45, 0}, {0x46, 0}, {0x47, 0},
    {0x48, 0}, {0x49, 0}, {0x4A, 0}, {0x4B, 0}, {0x4C, 0}, {0x57, 0}, {0x58, 0}, {0x59, 0},
    {0x5C, 0}, {0x5D, 0}, {0x5E, 0}, {0x5F, 0}, {0x60, 0}, {0x62, 0}, {0x63, 0}, {0x64, 0},
    {0x65, 0}, {0x66, 0}, {0x67, 0}, {0x68, 1}, {0x69, 1}, {0x6A, 1}, {0x73, 0}, {0x75, 0},
    {0x79, 0}, {0x7C, 0}, {0x7D, 0}, {0x7E, 0}, {0x82, 0}, {0x84, 0}, {0x8A, 0}, {0x8B, 0},
    {0x8D, 0}, {0x8E, 0}, {0x8F, 0}, {0x90, 0}, {0x91, 0}, {0x92, 0}, {0x94, 0}, {0x95, 0},
    {0x96, 0}, {0x97, 0}, {0x98, 0}, {0x99, 0}, {0x9A, 0}, {0x9B, 0}, {0x9C, 0}, {0x9D, 0},
    {0x9E, 0}, {0x9F, 0},
};

/* Warp spot bytes (offset from WARP_SPOTS) and the bits of known places. */
static const struct { uint8_t offset, bits; } k_warps[] = {
    {0x00, 0x0F}, {0x02, 0xFF}, {0x04, 0x01}, {0x06, 0x07}, {0x08, 0x01},
    {0x0A, 0x1F}, {0x0C, 0x03}, {0x0E, 0x01}, {0x10, 0x03},
};

static int free_play(void) {
    if (!psx_mod_game_started()) return 0;
    if (psx_mod_read_byte(GAME_STATE_1) != 1 || psx_mod_read_byte(GAME_STATE_2) != 1) return 0;
    const uint8_t s3 = psx_mod_read_byte(GAME_STATE_3);
    if (s3 == 0 || s3 == 3 || s3 >= 7) return 0; /* loading, menu */
    return psx_mod_read_byte(HUD_VISIBILITY) == 1 && psx_mod_read_byte(HUD_VISIBILITY_TIMER) == 1;
}

static unsigned s_items_tick, s_warps_tick;

static void all_items_vblank(void) {
    if (++s_items_tick < 20) return;
    s_items_tick = 0;
    if (!free_play()) return;
    unsigned count = psx_mod_read_byte(ITEM_COUNT);
    uint8_t held[256] = {0};
    for (unsigned i = 0; i < count; ++i) held[psx_mod_read_byte(ITEM_STACK + i)] = 1;
    for (unsigned i = 0; i < sizeof k_items / sizeof *k_items; ++i) {
        const uint8_t id = k_items[i].id;
        const uint8_t want = k_items[i].stacks ? 9 : 1;
        if (psx_mod_read_byte(ITEM_AMOUNT + id) < want) psx_mod_write_byte(ITEM_AMOUNT + id, want);
        if (!held[id] && count < 0xFF) {
            psx_mod_write_byte(ITEM_STACK + count, id);
            held[id] = 1;
            ++count;
        }
    }
    psx_mod_write_byte(ITEM_COUNT, (uint8_t)count);
}

static void all_warps_vblank(void) {
    if (++s_warps_tick < 20) return;
    s_warps_tick = 0;
    if (!free_play()) return;
    for (unsigned i = 0; i < sizeof k_warps / sizeof *k_warps; ++i) {
        const uint32_t a = WARP_SPOTS + k_warps[i].offset;
        const uint8_t v = psx_mod_read_byte(a);
        if ((v & k_warps[i].bits) != k_warps[i].bits) psx_mod_write_byte(a, (uint8_t)(v | k_warps[i].bits));
    }
}

PSX_MOD_CONSTRUCTOR(tomba_register_test_kit_plugins) {
    (void)psx_mod_register_vblank_plugin("tomba.all-items", all_items_vblank);
    (void)psx_mod_register_vblank_plugin("tomba.all-warps", all_warps_vblank);
}
