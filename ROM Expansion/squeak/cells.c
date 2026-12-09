/* squeak/cells.c: a Squeak Squad room's cells that change as Kirby goes, run by the room's task (squeak/logic.c): its currents,
 * its walk-once blocks, its cells only Fire burns; */
#include "gimmicks.h"

/* The cells breaking, a queue each (the walk-once blocks', the cells Fire burns': SqueakLogic's crumble and burn). CellQueueStart();
 * a cell set going `wait` frames on, `left` cells under it after it, unless it's going already or the queue is full; */
static void CellQueueStart(struct SqueakCellBreak *q, u8 size, u8 x, u8 y, u8 wait, u8 left) {
    u8 k;

    for (k = 0; k < size; k++)
        if (q[k].timer != 0 && q[k].x == x && q[k].y == y) return;
    for (k = 0; k < size; k++)
        if (q[k].timer == 0) {
            q[k].x = x;
            q[k].y = y;
            q[k].timer = wait;
            q[k].left = left;
            return;
        }
}
/* CellQueueDue(); The queue's next cell due now, its frames counted down (from `*k` on, `*k` past it; NULL once through: each going
 * one counted down once a frame, one started on a later one counted this frame too); */
static struct SqueakCellBreak *CellQueueDue(struct SqueakCellBreak *q, u8 size, u8 *k) {
    while (*k < size) {
        struct SqueakCellBreak *b = &q[(*k)++];

        if (b->timer != 0 && --b->timer == 0) return b;
    }
    return NULL;
}

/* Currents(); The room's currents (the DS's collision ids 0x10-0x3C, on water or air; its grid a byte a cell, 0x80 | way << 2 |
 * strength): a Kirby whose middle is in one is moved its way 0.5, 1 or 2 pixels a frame (strength 0, 1, 2; way 0 up, 1 right, 2
 * down, 3 left), as Squeak Squad's (measured in the DS emulator: Kirby standing in 1-1-1, its cells rewritten to each id, on air
 * and on water, moved by exactly those, whatever he did), unless a wall stands just that way; going up, his fall is held (KatAM's
 * gravity would win over the weaker ones: on the DS the strongest lifts him); */
#define CURRENT_WAY(v) ((v) >> 2 & 3)
#define CURRENT_PUSH(v) (0x80 << ((v) & 3))
static bool32 CurrentWall(u8 p, s32 x, s32 y) {
    return (gCollisionAttributes[GetCollisionTile(p, x >> 12, y >> 12)] & 0x200) != 0;
}
void Currents(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    const u8 *grid = (const u8 *)(e->par[0] | e->par[1] << 8 | e->par[2] << 16 | e->par[3] << 24);
    u8 i;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *k = &gKirbys[i];
        struct LevelInfo *level = &gCurLevelInfo[i];
        s32 w = level->roomWidth >> 4, h = level->roomHeight >> 4, cx = k->base.x >> 12, cy = k->base.y >> 12, push;
        u8 v;

        if (k->base.roomId != l->room || level->currentRoom != l->room || cx < 0 || cy < 0 || cx >= w || cy >= h) continue;
        // (Metal Kirby too heavy for them: the DS's flag 0x800000, abilities/squeak_moves.c);
        if (k->ability == SQUEAK_ABILITY_METAL) continue;
        v = grid[cy * w + cx];
        if (!(v & 0x80)) continue;
        push = CURRENT_PUSH(v);
        switch (CURRENT_WAY(v)) {
        case 0:
            if (CurrentWall(i, k->base.x, k->base.y - 0xC00 - push)) break;
            k->base.y -= push;
            if (k->base.yspeed < 0) k->base.yspeed = 0;
            break;
        case 1:
            if (!CurrentWall(i, k->base.x + 0x800 + push, k->base.y)) k->base.x += push;
            break;
        case 2:
            if (!CurrentWall(i, k->base.x, k->base.y + 0x800 + push)) k->base.y += push;
            break;
        case 3:
            if (!CurrentWall(i, k->base.x - 0x800 - push, k->base.y)) k->base.x -= push;
            break;
        }
    }
}

/* Crumbles(); The room's walk-once blocks (the DS's blocks grid's block 3 on air over a solid cell, solid cells with records here: rows of
 * cracked blocks, 1-6-6's castle walkway, 2-6-7's leafy bridge; the owner: "Blocks that you can only walk once and they get destroyed
 * after do not work"): the one under a Kirby standing on it (under his middle) breaks CRUMBLE_WAIT frames after he lands on it, then
 * the hidden cells under it (the DS's 0x400 cells over solid ground: 3-6-2's second row, 3-2-3's and 3-1-3's shafts) one after
 * another, CRUMBLE_CHAIN frames apart (measured in the DS emulator, 3-6-2: Kirby put on its first one at x 968 falls 12 frames later,
 * the cell under it breaks 7 frames after; put at x 961, over its edge, only the cell under his middle breaks and he stays on the
 * one beside it). Its list: u16 a count, then 4 bytes a block: x, y (cells), how many hidden cells under it, 0; */
#define CRUMBLE_WAIT 11            // (KatAM sees him standing a frame after he lands: 12 frames in all, as the DS);
#define CRUMBLE_CHAIN 7
#define CRUMBLE_STAR 0xF0           // (KatAMExpansionSqueakRooms.cs' KatAMStarBlock, which they were);
// (they're solid cells with a block record, KatAMExpansionSqueakRooms.cs: no attack breaks them nor inhales them, as on the DS);
#define CRUMBLE_SOLID 0x0D          // (KatAMExpansionSqueakRooms.cs's KatAMSolid);
#define CrumbleSolid(t) ((t) == CRUMBLE_SOLID || (t) == CRUMBLE_STAR)
/* CrumbleBreak(); A walk-once block going: its record applied (its look the third layer's, air or water left), and its break as the
 * DS's (5-5-5 in the DS emulator: a small flash on the block and white puffs of dust; the owner, of KatAM's, "Burst effect looks
 * wrong"): KatAM's landing dust (sub_08089864, anim 0x293) off its top either way, and its block break sound (KatAM's bursts, 0x298
 * and 0x292, were tried: far bigger than the block); */
void sub_08089864(struct ObjectBase *, s8, s8, u32);
static void CrumbleBreak(struct SqueakLogic *l, u8 x, u8 y) {
    u8 p = l->base.unk56;
    const u8 *record;

    if (!CrumbleSolid(GetCollisionTile(p, x, y)) || (record = CellRecord(p, x, y)) == NULL) return;
    sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
    l->base.x = (x * 16 + 8) << 8;
    l->base.y = (y * 16) << 8;
    sub_08089864(&l->base, 4, 0, 0);
    sub_08089864(&l->base, 4, 0, 1);
    PlaySfx(&l->base, SE_BLOCK_BREAK);
}
void Crumbles(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    const u8 *list = (const u8 *)(e->par[0] | e->par[1] << 8 | e->par[2] << 16 | e->par[3] << 24), *c;
    u16 count = list[0] | list[1] << 8, j;
    u8 i, k, p = l->base.unk56;
    struct SqueakCellBreak *b;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *kirby = &gKirbys[i];
        s32 cx = kirby->base.x >> 12, cy = (kirby->base.y + 0x900) >> 12;

        if (kirby->base.roomId != l->room || gCurLevelInfo[i].currentRoom != l->room || !(kirby->base.unk62 & 4) || cx < 0 || cy < 0) continue;
        for (j = 0, c = list + 2; j < count; j++, c += 4) {
            if (c[0] != cx || c[1] != cy) continue;
            if (CrumbleSolid(GetCollisionTile(p, cx, cy))) CellQueueStart(l->crumble, CRUMBLES, cx, cy, CRUMBLE_WAIT, c[2]);
            break;
        }
    }
    for (k = 0; (b = CellQueueDue(l->crumble, CRUMBLES, &k)) != NULL;) {
        CrumbleBreak(l, b->x, b->y);
        if (b->left != 0) {
            b->y++;
            b->left--;
            b->timer = CRUMBLE_CHAIN;
        }
    }
}

/* Burns(); The cells only Fire burns (the DS's blocks grid's 0x800 under 0x38: 4-1-1's leafy walls and log bridge, solid or thin
 * floors as on the DS, each with a block record; the owner, "Room 0x4AC gimmick is not implemented and it has incorrect collisions,
 * and platforms are destructible"): a Kirby's fire touching one (Fire's breath, its puffs reaching BURN_REACH pixels ahead of him:
 * his state ScrollBreath's, scrolls.c; Burning's dash, his body's attack fire's, unk68's 0x100) sets it burning, gone BURN_WAIT
 * frames on (its record applied, the burning sound; the open cell over it, where the main grid draws the log's top, with it: its own
 * record, KatAMExpansionSqueakRooms.cs), and the fire takes the cells of the list beside it BURN_SPREAD frames after, as the DS's
 * flames run along its bridges; */
#define BURN_REACH 48
#define BURN_WAIT 12
#define BURN_SPREAD 8
#define BURN_FLIGHT 24
void ScrollBreath(struct Kirby *kirby);
extern void sub_08052140(struct Kirby *);
extern void sub_0805177C(struct Kirby *);
static bool32 BurnListed(const u8 *list, u16 count, s32 x, s32 y) {
    const u8 *c;
    u16 j;

    for (j = 0, c = list + 2; j < count; j++, c += 4)
        if (c[0] == x && c[1] == y) return TRUE;
    return FALSE;
}
static void BurnStart(struct SqueakLogic *l, u8 x, u8 y, u8 wait) {
    if (GetCollisionTile(l->base.unk56, x, y) != 0) CellQueueStart(l->burn, BURNS, x, y, wait, 0);
}
void Burns(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    const u8 *list = (const u8 *)(e->par[0] | e->par[1] << 8 | e->par[2] << 16 | e->par[3] << 24), *c, *record;
    u16 count = list[0] | list[1] << 8, j;
    u8 i, k, p = l->base.unk56;
    struct SqueakCellBreak *b;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *kirby = &gKirbys[i];
        u8 ability = kirby->ability & NIDL_ABILITY_MASK;
        s32 kx = kirby->base.x >> 8, ky = kirby->base.y >> 8, x0, x1;

        if (kirby->base.roomId != l->room || gCurLevelInfo[i].currentRoom != l->room) continue;
        /* (a Kirby shot from a cannon, an eight-direction one's (sub_08052140) or a fuse cannon's flight out of the room (sub_0805177C),
         * melts them as he goes, at once, BURN_FLIGHT round his middle: the DS's shots break the ice over 6-2-3's fuse cannon (room
         * 0x531), the owner: "ice blocks can only be destroyed with fire abilities or by going through them with a cannon"); */
        if (kirby->stateFn == sub_08052140 || kirby->stateFn == sub_0805177C) {
            for (j = 0, c = list + 2; j < count; j++, c += 4)
                if (c[0] * 16 + 16 > kx - BURN_FLIGHT && c[0] * 16 < kx + BURN_FLIGHT && c[1] * 16 + 16 > ky - BURN_FLIGHT
                    && c[1] * 16 < ky + BURN_FLIGHT) BurnStart(l, c[0], c[1], 1);
            continue;
        }
        if (ability == KIRBY_ABILITY_FIRE && kirby->stateFn == ScrollBreath) {
            x0 = kirby->base.flags & 1 ? kx - BURN_REACH : kx;
            x1 = kirby->base.flags & 1 ? kx : kx + BURN_REACH;
        } else if (ability == KIRBY_ABILITY_BURNING && (kirby->base.unk68 & 0x100)) {
            x0 = kx - 16;
            x1 = kx + 16;
        } else {
            continue;
        }
        for (j = 0, c = list + 2; j < count; j++, c += 4)
            if (c[0] * 16 + 16 > x0 && c[0] * 16 < x1 && c[1] * 16 + 16 > ky - 20 && c[1] * 16 < ky + 8) BurnStart(l, c[0], c[1], BURN_WAIT);
    }
    for (k = 0; (b = CellQueueDue(l->burn, BURNS, &k)) != NULL;) {
        u8 x = b->x, y = b->y;

        if (GetCollisionTile(p, x, y) == 0 || (record = CellRecord(p, x, y)) == NULL) continue;
        sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
        // (the log's top, drawn in the open cell over it, with its own record: it goes too, as BoulderBreakUnder()'s ledges');
        if (y > 0 && GetCollisionTile(p, x, y - 1) == 0 && (record = CellRecord(p, x, y - 1)) != NULL)
            sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
        l->base.x = (x * 16 + 8) << 8;
        l->base.y = (y * 16 + 8) << 8;
        sub_08089864(&l->base, 4, 0, 0);
        PlaySfx(&l->base, SQUEAK_SE(0x58));   // (the DS's 0x58, its burning: the grass's);
        if (BurnListed(list, count, x + 1, y)) BurnStart(l, x + 1, y, BURN_SPREAD);
        if (x > 0 && BurnListed(list, count, x - 1, y)) BurnStart(l, x - 1, y, BURN_SPREAD);
        if (BurnListed(list, count, x, y + 1)) BurnStart(l, x, y + 1, BURN_SPREAD);
        if (y > 0 && BurnListed(list, count, x, y - 1)) BurnStart(l, x, y - 1, BURN_SPREAD);
    }
}
