/* Archipelago item sprites (SCUS-94236).
 *
 * A world item pickup (chests' contents too) is an entity of the main table
 * (800A5970, 0xD4 each) with the item id at +3 and its "collected" flag
 * index at +0x6B. Its setup (8003FDD4) picks a sprite descriptor
 *     s1 = *(u32*)(8007E6E4 + 4 * *(u8*)(8007E61C + id))
 * and copies from it: sprite bank slot ([4] -> e+0x3C from 1F8002C8[]),
 * palette ([8],[10] -> e+8 by GetClut when [6] is 0) and animation script
 * ([16] -> e+0x24 when [7] is 0). A bank is a table of frames (u16 parts,
 * u16 offset); a part is 16 bytes: u0 v0 clut u1 v1 tpage u2 v2 w h u3 v3
 * dx dy. Item art other than fruit is part of each area's data, so another
 * item's own descriptor only draws right in that item's home area.
 *
 * So the pickup is given a sprite of its own instead: the item menu's icon
 * for a Tomba item (16x16 cells, 15 a row, in SYSTEM/A00014.000, a 256x256
 * VRAM block loaded at 64,0; palettes in SYSTEM/DSPCLUT.TIM, a 48x32 block
 * at 288,480; each item's palette row in the menu overlay SYSTEM/DSPSUB.BIN
 * at 137936), or the Archipelago logo for another game's item. The art is
 * read from the player's own disc and uploaded to VRAM below the frame
 * buffers (x 384-1023, y 480-511, unused by the game), drawn at 24x24.
 *
 * Hooks (game.toml mod_instruction_sites): 8003FE44 (lbu v0,0(s1), first
 * use of the descriptor) swaps s1 for our copy of it; 8003FEC0 (after
 * e+0x3C is stored) points the entity at our bank. The item id stays, so
 * collecting the pickup does what it always did.
 *
 * The collected flag of index i in area a is bit (i & 31) of the word at
 * 8009BCFC + 32 * a + 4 * (i >> 5) (8002367C; area 16 uses 7, 17 uses 12),
 * which is exactly the apworld's location "at" Bitmask. The Archipelago
 * client gives the sprite for each such flag (tomba_ap_sprites_set).
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tomba_ap_icon.inc"
#include "tomba_ap_filler_icons.inc"

#define SITE_DESCRIPTOR 0x8003FE44u
#define SITE_DESCRIPTOR_WORD 0x92220000u /* lbu v0,0(s1) */
#define SITE_BANK 0x8003FEC0u
#define SITE_BANK_WORD 0x92030003u /* lbu v1,3(s0) */
#define AREA 0x8009BCC8u
#define FLAGS_BASE 0x8009BCFCu

enum { REG_S0 = 16, REG_S1 = 17 };

#define TOMBA_AP_SPRITE_ARCHIPELAGO 0x100u


/* ---------------- flag -> sprite, from the client ---------------- */

typedef struct Sprite {
    uint32_t address; /* flag byte */
    uint8_t mask;
    uint16_t show;    /* game id, or TOMBA_AP_SPRITE_ARCHIPELAGO */
    uint8_t vanilla;  /* the item the pickup holds in the game: only that one is redrawn */
} Sprite;
#define MAX_SPRITES 512
static Sprite s_sprites[MAX_SPRITES];
static volatile unsigned s_n_sprites;
static volatile int s_enabled = 1;

void tomba_ap_sprites_set(const uint32_t* addresses, const uint8_t* masks,
                          const uint16_t* shows, const uint8_t* vanilla, unsigned count) {
    if (count > MAX_SPRITES) count = MAX_SPRITES;
    s_n_sprites = 0;
    for (unsigned i = 0; i < count; ++i) {
        s_sprites[i].address = addresses[i] | 0x80000000u;
        s_sprites[i].mask = masks[i];
        s_sprites[i].show = shows[i];
        s_sprites[i].vanilla = vanilla[i];
    }
    s_n_sprites = count;
}

void tomba_ap_sprites_enable(int enabled) { s_enabled = enabled; }

/* The k-th sprite row for this flag (counting from 0, wrapping). */
static int find_show(uint32_t address, uint8_t mask, uint8_t id, unsigned k, uint16_t* show) {
    unsigned n = s_n_sprites, matches = 0;
    int first = -1;
    for (unsigned i = 0; i < n; ++i)
        /* the apworld's ids from 0xA0 up (1Up FE, Max Vitality FF, Apple FD,
         * AP Crystal FC, Heal FB, Cry/Laugh FA) are its own, not the pickup's
         * (a 1Up is 0x10 in the game): those match on the flag alone */
        if (s_sprites[i].address == address && s_sprites[i].mask == mask &&
            (s_sprites[i].vanilla >= 0xA0 || s_sprites[i].vanilla == id)) {
            if (first < 0) first = (int)i;
            ++matches;
        }
    if (first < 0) return 0;
    k %= matches;
    for (unsigned i = (unsigned)first; i < n; ++i)
        if (s_sprites[i].address == address && s_sprites[i].mask == mask &&
            (s_sprites[i].vanilla >= 0xA0 || s_sprites[i].vanilla == id)) {
            if (k == 0) {
                *show = s_sprites[i].show;
                return 1;
            }
            --k;
        }
    return 0;
}

/* Chests with two or three checks (the apworld's "... 1" / "... 2" share
 * one flag) drop that many pickups with the same flag, often the same item:
 * each would find the first row. Every live pickup keeps the row it was
 * given; a new one takes the next row of its flag (user, 2026-12-14). */
#define MAX_ASSIGN 64
typedef struct Assign {
    uint32_t entity, address;
    uint8_t mask, index, k;
} Assign;
static Assign s_assign[MAX_ASSIGN];
static unsigned s_assign_n;

static unsigned pickup_rank(uint32_t e, uint32_t address, uint8_t mask, uint8_t index) {
    /* forget pickups that are gone (slot freed, or reused for another) */
    unsigned w = 0;
    for (unsigned i = 0; i < s_assign_n; ++i) {
        const Assign* a = &s_assign[i];
        if (psx_mod_read_byte(a->entity) == 0 || psx_mod_read_byte(a->entity + 0x6B) != a->index) continue;
        s_assign[w++] = *a;
    }
    s_assign_n = w;
    unsigned taken = 0; /* bit k: row k held by a live pickup of this flag */
    for (unsigned i = 0; i < s_assign_n; ++i) {
        Assign* a = &s_assign[i];
        if (a->entity == e) {
            if (a->address == address && a->mask == mask) return a->k;
            a->address = address; /* the slot holds another pickup now */
            a->mask = mask;
            a->index = index;
            a->k = 0;
            return 0;
        }
        if (a->address == address && a->mask == mask && a->k < 32) taken |= 1u << a->k;
    }
    unsigned k = 0;
    while (k < 31 && (taken & (1u << k))) ++k;
    if (s_assign_n < MAX_ASSIGN)
        s_assign[s_assign_n++] = (Assign){ e, address, mask, index, (uint8_t)k };
    return k;
}

/* ---------------- the menu icons, from the disc ---------------- */

#define ICON_COUNT 0xC8
static uint8_t s_icon[ICON_COUNT][12 * 12]; /* palette index, 0 transparent */
static uint16_t s_icon_clut[ICON_COUNT][16];
static int s_icons_state; /* 0 not read, 1 read, -1 failed */

static uint8_t* read_file(const char* path, uint32_t* size) {
    uint32_t n = 0;
    if (!psx_mod_read_disc_file(path, NULL, 0, &n) || !n) return NULL;
    uint8_t* p = (uint8_t*)malloc(n);
    if (p && !psx_mod_read_disc_file(path, p, n, size)) { free(p); p = NULL; }
    return p;
}

static void load_icons(void) {
    if (s_icons_state) return;
    s_icons_state = -1;
    uint32_t na = 0, nc = 0, ns = 0;
    uint8_t* a = read_file("SYSTEM/A00014.000", &na);
    uint8_t* c = read_file("SYSTEM/DSPCLUT.TIM", &nc);
    uint8_t* s = read_file("SYSTEM/DSPSUB.BIN", &ns);
    if (a && c && s && na >= 131072 && nc >= 3072 && ns >= 137936 + ICON_COUNT) {
        for (unsigned id = 0; id < ICON_COUNT; ++id) {
            unsigned palette = s[137936 + id];
            if (palette > 31) palette = 0;
            const uint8_t* pal = c + 32 + palette * 96;
            for (unsigned k = 0; k < 16; ++k) s_icon_clut[id][k] = (uint16_t)(pal[2 * k] | (pal[2 * k + 1] << 8));
            unsigned u0 = (id % 15) * 16 + 8, v0 = (id / 15) * 16 + 8;
            uint8_t cell[16][16];
            for (unsigned y = 0; y < 16; ++y)
                for (unsigned x = 0; x < 16; ++x) {
                    unsigned tx = u0 + x;
                    uint8_t b = a[(v0 + y) * 512 + (128 + tx / 4) * 2 + (tx % 4) / 2];
                    cell[y][x] = (tx & 1) ? (b >> 4) : (b & 15);
                }
            /* The art sits on a dark panel inside a frame: keep the inner
             * 12x12 and clear the panel (and the frame's bevel) reachable
             * from its edge. */
            uint16_t panel = 0x0C63, bevel = s_icon_clut[id][cell[1][3]];
            uint8_t clear[12][12];
            memset(clear, 0, sizeof(clear));
            int changed = 1;
            for (unsigned y = 0; y < 12; ++y)
                for (unsigned x = 0; x < 12; ++x) {
                    uint16_t col = s_icon_clut[id][cell[y + 2][x + 2]];
                    int edge = y == 0 || x == 0 || y == 11 || x == 11;
                    if (edge && (col == panel || col == bevel || col == 0)) clear[y][x] = 1;
                }
            while (changed) {
                changed = 0;
                for (unsigned y = 0; y < 12; ++y)
                    for (unsigned x = 0; x < 12; ++x) {
                        if (clear[y][x]) continue;
                        uint16_t col = s_icon_clut[id][cell[y + 2][x + 2]];
                        if (col != panel && col != 0) continue;
                        if ((y && clear[y - 1][x]) || (y < 11 && clear[y + 1][x]) ||
                            (x && clear[y][x - 1]) || (x < 11 && clear[y][x + 1])) {
                            clear[y][x] = 1;
                            changed = 1;
                        }
                    }
            }
            for (unsigned y = 0; y < 12; ++y)
                for (unsigned x = 0; x < 12; ++x)
                    s_icon[id][y * 12 + x] = clear[y][x] ? 0 : cell[y + 2][x + 2];
            /* Index 0 is transparent: make sure nothing kept uses it */
            s_icon_clut[id][0] = 0;
            for (unsigned k = 1; k < 16; ++k)
                if (s_icon_clut[id][k] == 0) s_icon_clut[id][k] = 0x0421; /* opaque black */
        }
        s_icons_state = 1;
    }
    free(a);
    free(c);
    free(s);
}

/* ---------------- VRAM slots and the sprite records ---------------- */

/* Slot s: 24x24 4bpp at x = 384 + 64*(s/10) + 6*(s%10), y = 480 (texture
 * page x/64, v 224); its palette at x = 384 + 16*(s%40), y = 504 + s/40. */
#define SLOTS 100
#define SLOT_AP 0
#define RECORD 96 /* desc 20 | script pointer 4 | script 8 | bank 4 + part 16 | pad */
static uint32_t s_guest; /* records (expansion memory) */
static int16_t s_slot_item[SLOTS]; /* game id held, -1 none (slot 0 is the logo) */
static unsigned s_next_slot = 1;

static int guest_ready(void) {
    if (s_guest) return 1;
    uint32_t g = psx_mod_alloc_guest_memory(SLOTS * RECORD, 16);
    if (!g) return 0;
    s_guest = g;
    for (unsigned i = 0; i < SLOTS; ++i) s_slot_item[i] = -1;
    return 1;
}

/* Reserved at every session start (memory is cleared then), never lazily:
 * the reservation is part of a save state's identity, so a state saved
 * after the first pickup would otherwise not load in a fresh session. */
void tomba_ap_sprites_session_start(void) {
    s_guest = 0;
    s_next_slot = 1;
    (void)guest_ready();
}

static void slot_vram(unsigned s, unsigned* x, unsigned* y, unsigned* cx, unsigned* cy) {
    *x = 384 + 64 * (s / 10) + 6 * (s % 10);
    *y = 480;
    *cx = 384 + 16 * (s % 40);
    *cy = 504 + s / 40;
}

/* Upload 24x24 4bpp pixels (index per pixel) and a palette into slot s.
 * LoadImage reads main RAM only and completes at once, so the data is
 * staged in the unused stack below the game's stack pointer. */
static void upload(uint32_t sp, unsigned s, const uint8_t* pixels24, const uint16_t* clut) {
    uint32_t s_stage_pixels = ((sp - 0x400u) & ~15u), s_stage_clut = s_stage_pixels + 24 * 12;
    unsigned x, y, cx, cy;
    slot_vram(s, &x, &y, &cx, &cy);
    uint8_t row[12];
    for (unsigned r = 0; r < 24; ++r) {
        for (unsigned k = 0; k < 12; ++k)
            row[k] = (uint8_t)((pixels24[r * 24 + 2 * k] & 15) | ((pixels24[r * 24 + 2 * k + 1] & 15) << 4));
        psx_mod_host_write_ram(s_stage_pixels + r * 12, row, 12);
    }
    uint8_t c[32];
    for (unsigned k = 0; k < 16; ++k) {
        c[2 * k] = (uint8_t)clut[k];
        c[2 * k + 1] = (uint8_t)(clut[k] >> 8);
    }
    psx_mod_host_write_ram(s_stage_clut, c, 32);
    psx_mod_psyq_load_image(x, y, 6, 24, s_stage_pixels);
    psx_mod_psyq_load_image(cx, cy, 16, 1, s_stage_clut);
}

static void w8(uint32_t a, uint8_t v) { psx_mod_write_byte(a, v); }
static void w16(uint32_t a, uint16_t v) { psx_mod_write_half(a, v); }
static void w32(uint32_t a, uint32_t v) { psx_mod_write_word(a, v); }

/* Build slot s's descriptor from the pickup's own (so it moves and collides
 * as before) and its one-frame bank; returns the descriptor address. */
static uint32_t build(unsigned s, uint32_t original) {
    uint32_t r = s_guest + s * RECORD;
    uint32_t desc = r, script_ptr = r + 20, script = r + 24, bank = r + 32;
    unsigned x, y, cx, cy;
    slot_vram(s, &x, &y, &cx, &cy);
    for (unsigned k = 0; k < 20; ++k) w8(desc + k, psx_mod_read_byte(original + k));
    w8(desc + 2, 0);           /* texture page base (added to the part's, 80049010) */
    w8(desc + 6, 0);           /* palette from [8],[10] */
    w8(desc + 7, 0);           /* one script */
    w16(desc + 8, (uint16_t)cx);
    w16(desc + 10, (uint16_t)cy);
    w32(desc + 16, script_ptr);
    w32(script_ptr, script);
    /* frame 0, held (0x803C: 60 frames, back to the start) */
    w16(script, 0); w16(script + 2, 0); w16(script + 4, 0); w16(script + 6, 0x803C);
    /* bank: frame 0 = 1 part at +4 */
    w16(bank, 1); w16(bank + 2, 4);
    uint32_t p = bank + 4;
    uint8_t u0 = (uint8_t)((x % 64) * 4), v0 = (uint8_t)(y - 256);
    uint16_t clut = (uint16_t)((cy << 6) | (cx >> 4));
    uint16_t tpage = (uint16_t)((x / 64) | (1u << 4) | 0x20u); /* 4bpp, y 256 */
    w8(p + 0, u0); w8(p + 1, v0); w16(p + 2, clut);
    w8(p + 4, (uint8_t)(u0 + 23)); w8(p + 5, v0); w16(p + 6, tpage);
    w8(p + 8, u0); w8(p + 9, (uint8_t)(v0 + 23)); w8(p + 10, 24); w8(p + 11, 24);
    w8(p + 12, (uint8_t)(u0 + 23)); w8(p + 13, (uint8_t)(v0 + 23));
    w8(p + 14, (uint8_t)-12); w8(p + 15, (uint8_t)-12);
    return desc;
}

static uint32_t bank_of(unsigned s) { return s_guest + s * RECORD + 32; }

static int slot_for(uint32_t sp, uint16_t show) {
    if (show == TOMBA_AP_SPRITE_ARCHIPELAGO) {
        static uint8_t big[24 * 24];
        memcpy(big, kApIcon, sizeof(big));
        upload(sp, SLOT_AP, big, kApIconClut);
        return SLOT_AP;
    }
    uint8_t big[24 * 24];
    uint16_t clut[16];
    int filler = show >= ICON_COUNT && filler_icon(show, big, clut);
    if (show >= ICON_COUNT && !filler) return -1;
    if (!filler) {
        load_icons();
        if (s_icons_state != 1) return -1;
    }
    int s = -1;
    for (unsigned i = 1; i < SLOTS; ++i)
        if (s_slot_item[i] == (int16_t)show) { s = (int)i; break; }
    if (s < 0) {
        s = (int)s_next_slot;
        s_next_slot = s_next_slot + 1 >= SLOTS ? 1 : s_next_slot + 1;
        s_slot_item[s] = (int16_t)show;
    }
    /* Uploaded every time: an area load may have drawn over it */
    if (filler) {
        upload(sp, (unsigned)s, big, clut);
        return s;
    }
    for (unsigned y = 0; y < 24; ++y)
        for (unsigned x = 0; x < 24; ++x) big[y * 24 + x] = s_icon[show][(y / 2) * 12 + x / 2];
    upload(sp, (unsigned)s, big, s_icon_clut[show]);
    return s;
}

/* ---------------- hooks ---------------- */

typedef struct Setup {
    uint32_t entity, before, after, flag;
    uint8_t area, index, id, mask;
    uint16_t show;
} Setup;
#define MAX_LOG 256
static Setup s_log[MAX_LOG];
static volatile unsigned s_log_n;

static uint32_t s_pending_entity, s_pending_bank;

static void on_descriptor(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    s_pending_entity = 0;
    uint32_t e = cpu->gpr[REG_S0];
    uint8_t id = psx_mod_read_byte(e + 3);
    uint8_t index = psx_mod_read_byte(e + 0x6B);
    uint8_t area = psx_mod_read_byte(AREA);
    uint8_t flag_area = area == 16 ? 7 : area == 17 ? 12 : area;
    uint32_t word = FLAGS_BASE + 32u * flag_area + 4u * (index >> 5);
    uint32_t bit = index & 31u;
    uint32_t address = word + (bit >> 3);
    uint8_t mask = (uint8_t)(1u << (bit & 7));
    uint32_t before = cpu->gpr[REG_S1], after = before;
    uint16_t show = 0xFFFF;
    if (s_enabled && index != 0xFF && find_show(address, mask, id, 0, &show) &&
        find_show(address, mask, id, pickup_rank(e, address, mask, index), &show) &&
        guest_ready()) {
        int s = slot_for(cpu->gpr[29], show);
        if (s >= 0) {
            after = build((unsigned)s, before);
            cpu->gpr[REG_S1] = after;
            s_pending_entity = e;
            s_pending_bank = bank_of((unsigned)s);
        }
    }
    unsigned n = s_log_n % MAX_LOG;
    s_log[n] = (Setup){ e, before, after, address, area, index, id, mask, show };
    s_log_n = s_log_n + 1;
}

static void on_bank(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    uint32_t e = cpu->gpr[REG_S0];
    if (s_pending_entity && e == s_pending_entity) psx_mod_write_word(e + 0x3C, s_pending_bank);
    s_pending_entity = 0;
}

/* ---------------- debug commands ---------------- */

/* "sprite_log [N]": setups from number N on (default: the oldest still kept),
 * as many as fit; the header's setups= tells a caller where to stop paging */
static int cmd_sprite_log(const char* args, char* out, int cap) {
    size_t out_size = (size_t)cap, used = 0;
    unsigned total = s_log_n, first = total > MAX_LOG ? total - MAX_LOG : 0;
    unsigned from = 0;
    if (args && sscanf(args, "%u", &from) == 1 && from > first) first = from;
    used += (size_t)snprintf(out + used, out_size - used, "sprites=%u setups=%u icons=%d enabled=%d\n",
                             s_n_sprites, total, s_icons_state, s_enabled);
    for (unsigned i = first; i < total && used + 100 < out_size; ++i) {
        const Setup* s = &s_log[i % MAX_LOG];
        used += (size_t)snprintf(out + used, out_size - used,
                                 "n=%u e=%08X area=%u idx=%u id=%02X flag=%08X/%02X show=%X s1=%08X->%08X\n", i,
                                 s->entity, s->area, s->index, s->id, s->flag, s->mask, s->show,
                                 s->before, s->after);
    }
    return 0;
}

/* "sprite_force ADDR MASK SHOW ID" (hex) adds one entry; no arguments clears */
static int cmd_sprite_force(const char* args, char* out, int cap) {
    unsigned a = 0, m = 0, s = 0, v = 0;
    if (!args || !*args) {
        s_n_sprites = 0;
        snprintf(out, (size_t)cap, "sprites=0");
        return 0;
    }
    if (sscanf(args, "%x %x %x %x", &a, &m, &s, &v) != 4) {
        snprintf(out, (size_t)cap, "usage: sprite_force ADDR MASK SHOW ID (hex)");
        return 0;
    }
    unsigned n = s_n_sprites;
    if (n < MAX_SPRITES) {
        s_sprites[n] = (Sprite){ a | 0x80000000u, (uint8_t)m, (uint16_t)s, (uint8_t)v };
        s_n_sprites = n + 1;
    }
    snprintf(out, (size_t)cap, "sprites=%u", s_n_sprites);
    return 0;
}

/* "sprite_dump PATH": the menu icons as read from the disc (ICON_COUNT x
 * 12x12 palette indices, then ICON_COUNT x 16 u16 palettes), for checking
 * which icon each item id gets */
static int cmd_sprite_dump(const char* args, char* out, int cap) {
    load_icons();
    FILE* f = (args && *args && s_icons_state == 1) ? fopen(args, "wb") : NULL;
    if (f) {
        fwrite(s_icon, 1, sizeof(s_icon), f);
        fwrite(s_icon_clut, 1, sizeof(s_icon_clut), f);
        fclose(f);
    }
    snprintf(out, (size_t)cap, "icons=%d written=%d", s_icons_state, f != NULL);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_ap_sprites) {
    (void)psx_mod_register_command("sprite_dump", cmd_sprite_dump);
    (void)psx_mod_register_instruction_plugin("tomba.archipelago", SITE_DESCRIPTOR,
                                              SITE_DESCRIPTOR_WORD, on_descriptor);
    (void)psx_mod_register_instruction_plugin("tomba.archipelago", SITE_BANK, SITE_BANK_WORD, on_bank);
    (void)psx_mod_register_command("sprite_log", cmd_sprite_log);
    (void)psx_mod_register_command("sprite_force", cmd_sprite_force);
}
