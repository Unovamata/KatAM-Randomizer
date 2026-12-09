/* squeak/props.c: the Squeak Squad gimmicks with a look, KatAM objects on the hammer peg's type (0x8D: SqueakCreateSwitch() at the
 * end) told apart by their template's unk11: the small star switch, the shutters, the fire columns, the grass tufts and barrels,
 * the icicles, the falling rocks, the ropes, the rolling boulders, the candles; and the looks' helpers the others share
 * (squeak/gimmicks.h); */
#include "gimmicks.h"
#include "../tasks.h"

// The hammer peg's spawn (KatAM's own pegs): the game's CreateHammerPeg, kept by KatAMExpansionChests.cs;
struct SqueakSwitch {
    void *(*create)(struct ObjectTemplate *, u8);
};

const struct SqueakSwitch gSqueakSwitch = { NULL };

/* The small star switch (gimmick 0, 0x022254AC, vtable 0x02229B84): on the DS a body moving into it or an attack presses it (its
 * slot 16, 0x02225458, takes those messages in its states 0 and 3), and it sends its targets a message of kind 0 (0x022252F0: its
 * parameter's first byte's high nibble how many, then their indices). Its states (slots 3-7): 0 up; 1 pressed (its sound, a short
 * quake); 2 going down, then its message sent; 3 down, a body or an attack sending it again (0x02225434: a timed shutter's count
 * starts over), and rising once its targets made (at least one) are all back at rest, their state 0 (0x02225298, 0x0222524C):
 * a timed shutter shut again, so the switch can be pressed again (the owner: "Door switches should always reset"; a shutter that
 * stays open keeps it down for good, as on the DS); 4 coming up, then 0. Here its template's unk14 and unk16 are those 4 bytes; a
 * Kirby moving into it presses it, and so does an attack on it, a thrown one too (the owner: "If I throw a knife at them, they do
 * not activate which this doesn't happen in KatAM": the item holders' kind, HOLDER_KIND, and Struck(); not inhaled). Drawn with
 * Squeak Squad's switch_small (SQUEAK_SWITCH: its up frame, variant 0, then its pressed one, 1: squeak.c's SqueakAnimFor()); */
#define SQUEAK_SWITCH_ARMED 30
#define SQUEAK_SWITCH_DOWN 30       // (frames it's down before it may rise: its targets have taken its message by then);

struct SqueakButton {
    struct Object obj;
    bool8 touching;                 // (a Kirby touching it last frame: one moving into it presses it, standing on it doesn't again);
    u8 down;                        // (frames it's been down, up to SQUEAK_SWITCH_DOWN);
};

static bool32 SwitchTargetsRest(struct Object *obj);
static void SqueakSwitchUp(struct Object *obj);

/* (a body at it: within 12 pixels of it sideways, its middle up to 24 pixels over its spot or 8 under; positions in 1/256 pixels);
 * a Kirby in its room, or one of the Squeak Squad's own (a Squeaker, Spinni, Doc, Storo, Daroach, or any Squeak in a chase): on the
 * DS a body moving into it presses it (message 5), and the Squeaks running through 3-4-8 (room 0x496) press its switch by the tower
 * (the owner: "Squeaks are not activating switches when they should when passing over them"); */
#define SwitchReach(dx, dy) ((dx) > -0xC00 && (dx) < 0xC00 && (dy) > -0x1800 && (dy) < 0x800)
static bool32 SwitchTouched(struct Object *obj) {
    struct Task *t = &gTasks[0];
    u8 i;
    struct Object *other;

    for (i = 0; i < gNumKirbys; i++)
        if (gKirbys[i].base.roomId == obj->base.roomId && SwitchReach(gKirbys[i].base.x - obj->base.x, gKirbys[i].base.y - obj->base.y))
            return TRUE;
    FOR_EACH_OBJECT_IN(t, i, other, obj->base.roomId) {
        struct SqueakObject *s = (struct SqueakObject *)other;

        if (!SqueakIsSqueak(&s->obj) || s->obj.unk80 <= 0) continue;
        if (!s->chase && s->enemy != SQUEAK_SQUEAKER && s->enemy != SQUEAK_SPINNI && s->enemy != SQUEAK_DOC && s->enemy != SQUEAK_STORO
            && s->enemy != SQUEAK_DAROACH) continue;
        if (SwitchReach(s->obj.base.x - obj->base.x, s->obj.base.y - obj->base.y)) return TRUE;
    }
    return FALSE;
}

// (its message to its targets, the DS's 0x022252F0);
static void SwitchSend(struct Object *obj) {
    u8 par[4], i;

    par[0] = obj->objTemplate->unk14;
    par[1] = obj->objTemplate->unk14 >> 8;
    par[2] = obj->objTemplate->unk16;
    par[3] = obj->objTemplate->unk16 >> 8;
    for (i = 0; i < par[0] >> 4 && i < 3; i++) SqueakSendMail(SlotOf(&obj->base), par[1 + i], MESSAGE_SWITCH);
}

// (down: a Kirby moving into it or an attack sends its message again; up again once its targets rest, SqueakSwitchUp());
static void SqueakSwitchDown(struct Object *obj) {
    struct SqueakButton *b = (struct SqueakButton *)obj;
    bool32 touched = SwitchTouched(obj);

    if ((touched && !b->touching) || Struck(obj)) SwitchSend(obj);
    b->touching = touched;
    if (b->down < SQUEAK_SWITCH_DOWN) {
        b->down++;
        return;
    }
    if (!SwitchTargetsRest(obj)) return;
    obj->unk83 = 0;
    obj->unk78 = SqueakSwitchUp;
}

// (pressed: its targets messaged, its sound, down);
static void SqueakSwitchPress(struct Object *obj) {
    struct SqueakButton *b = (struct SqueakButton *)obj;

    SwitchSend(obj);
    PlaySfx(&obj->base, SE_SWITCH_ACTIVATE);
    obj->unk83 = 1;
    b->down = 0;
    obj->unk78 = SqueakSwitchDown;
}

static void SqueakSwitchUp(struct Object *obj) {
    struct SqueakButton *b = (struct SqueakButton *)obj;
    bool32 touched = SwitchTouched(obj);

    // (armed SQUEAK_SWITCH_ARMED frames after it's made: as the room comes up the Kirbys pass where it stands, 3-4-8's pressing then);
    if (obj->unk85 < SQUEAK_SWITCH_ARMED) {
        obj->unk85++;
        b->touching = touched;
        Struck(obj);
        return;
    }
    // (a Kirby moving into it; an attack on it: Kirby's, a thrown one, a helper's);
    if ((touched && !b->touching) || Struck(obj)) SqueakSwitchPress(obj);
    b->touching = touched;
}

static void *SqueakCreateButton(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakButton), 0x1000, TASK_USE_IWRAM, ObjectDestroy);
    struct SqueakButton *b = TaskGetStructPtr(task);
    struct Object *obj = &b->obj;

    InitObject(obj, template, playerId);
    obj->base.flags |= 0x8900;
    // (attacks reach it as they do the item holders, harmless and deaf to a Kirby's body; not inhaled);
    obj->base.unk68 = 0;
    obj->base.unk5C = (obj->base.unk5C & ~7) | 1 | 0x80 | 0x20;
    ObjectSetBounds(&obj->base, -8, -8, 8, 8);
    sub_0803E2B0(&obj->base, -8, -8, 8, 8);
    obj->unk83 = 0;
    obj->unk85 = 0;   // (frames since it was made: the hammer peg's own count, which the game's object code leaves alone);
    b->touching = FALSE;
    b->down = 0;
    ObjectInitSprite(obj);
    obj->base.sprite.palId = SqueakLoadPalette(gSqueakData.enemies[SQUEAK_SWITCH].animId, SQUEAK_HURT_VARIANTS, obj->base.roomId);
    obj->unk78 = SqueakSwitchUp;
    return obj;
}

/* The shutters (gimmick 2, 0x02224EFC): its parameter's low 3 bits its look (0x02227EA4: 0-2 a stone pillar, upright, turned 90 and
 * 270 degrees; 3-6 spikes, at 0, 180, 270 and 90), bit 3 whether it starts open, the rest the frames it stays changed before it
 * changes back (0: it stays). Its box (the ctor's cases, blocks of 16 pixels around its spot): the pillar 1 by 2, turned 2 by 1;
 * the spikes 2 by 1 and a pixel. Its states (vtable 0x02229B24's slots 3-8): 0 waiting; a message (kinds 0 or 2, in states 0 and
 * 4: 0x02224EA4) starts 1: its change's animation (0x02227E7E: shut, 1 opening; open, 3 shutting) and sound; 2 when it's over, the
 * other held (0x02227E80), its wait set, 3 for good (no wait) or 4 counting it down (a message then sets it again: 0x02224E70); at 0
 * the change back (0x02227E82) and 5, back to 0 when it's over. The pillar shut is a wall (checked on the DS: 1-5-1's stops Kirby
 * at its side); the spikes up hurt (checked: 3-6-6's knock Kirby back). Here its cells are KatAM's solid or spike blocks while it's shut
 * (ShutterSetBox()); drawn with SQUEAK_SHUTTER's looks (the DS's animations, its cells as the variants; facing right,
 * as the DS draws them); a stone shutter's change shakes the screen (ShutterSound()); */

void GimmickPlay(struct Object *obj, struct SqueakGimmickSprite *spr, u8 anim) {
    const struct SqueakAnim *a = &gSqueakData.enemies[spr->look].anim[anim];

    spr->anim = anim;
    spr->step = 0;
    spr->frames = a->step[0].frames;
    spr->ended = a->steps <= 1 && !a->loops;
    obj->unk83 = SQUEAK_HURT_VARIANTS + a->step[0].cell;
}

void GimmickAnimate(struct Object *obj, struct SqueakGimmickSprite *spr) {
    const struct SqueakAnim *a = &gSqueakData.enemies[spr->look].anim[spr->anim];

    if (spr->frames > 1) {
        spr->frames--;
        return;
    }
    if (spr->step + 1 < a->steps) spr->step++;
    else if (a->loops) spr->step = 0;
    else {
        spr->ended = TRUE;
        return;
    }
    spr->frames = a->step[spr->step].frames;
    obj->unk83 = SQUEAK_HURT_VARIANTS + a->step[spr->step].cell;
}

/* GimmickInit(); An object a gimmick on the hammer peg's type: still, staying when off the screen, harmless, facing right (Squeak
 * Squad's look as the DS draws it, its frames' canvas mirrored), its sprite as many tiles as its look's frames take and its look's
 * palette; */
/* GimmickShowAgain(); Its unk7C, run before its step each frame: a gimmick hidden last frame for want of VRAM (GimmickVram()) shown
 * again, its own code seeing its own flags; not while the game's stopped (KatAM's ObjectMain draws it then as it is, no step); */
static void GimmickShowAgain(struct Object *obj) {
    struct SqueakGimmickSprite *spr = &((struct SqueakGimmickObject *)obj)->spr;

    if (!spr->unseen || (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10))) return;
    spr->unseen = FALSE;
    obj->base.flags &= ~0x400;
}

void GimmickInit(struct Object *obj, struct SqueakGimmickSprite *spr, u8 look) {
    spr->look = look;
    spr->unseen = FALSE;
    obj->base.flags |= 0x2000000 | 0x8000 | 0x800 | 0x100 | 0x40 | 1;
    // (unkC 0x200: KatAM's sub_0809A630 gives it no VRAM, its type's 4 tiles: GimmickVram() gets its own);
    obj->base.unkC |= 1 | 0x200;
    obj->base.unk68 &= ~7;
    obj->base.unk5C &= ~7;
    ObjectInitSprite(obj);
    if (SqueakVramOk(obj->base.sprite.tilesVram)) VramFree(obj->base.sprite.tilesVram);
    obj->base.sprite.tilesVram = 0;
    obj->base.sprite.unk8 |= 0x80000;
    obj->base.sprite.palId = SqueakLoadPalette(gSqueakData.enemies[look].animId, SQUEAK_HURT_VARIANTS, obj->base.roomId);
    obj->unk7C = GimmickShowAgain;
}

/* GimmickVram(); A gimmick's sprite VRAM, as it's drawn (SqueakGimmickAnim(), after its step): none while it's hidden or well off the
 * screen; else as many tiles as the frame it shows takes (its look's SqueakData.cellTiles, KatAMExpansionSqueak.cs's FitVram: the
 * thunder cloud resting takes far fewer than its zap's 123; its look's most otherwise), a block got again when it needs more or
 * holds far more than that; hidden for the frame while none that big is free. Each held its look's most for the whole visit before:
 * five thunder clouds asked for more than KatAM's 512 tiles, the last given none (VramMalloc's ewram_end) and the sprites after them
 * KatAM's 4 tiles of its type, drawn over others' (the owner: "garbled cloud graphics", room 0x49C: the clouds, Kirby's helpers and the
 * enemies drawn in pieces); */
#define GIMMICK_VRAM_MARGIN 96      // (pixels past the screen's edges a gimmick keeps its VRAM: the thunder cloud's frames 160 across);
#define GIMMICK_VRAM_SLACK 32       // (tiles more than its frame takes a gimmick keeps, not made again each step);
static void GimmickVram(struct Object *obj, struct SqueakGimmickSprite *spr) {
    struct Sprite *sprite = &obj->base.sprite;
    const u16 *cells = gSqueakData.cellTiles != NULL ? gSqueakData.cellTiles[spr->look] : NULL;
    s32 x = (obj->base.x - gCurLevelInfo[gLocalPlayerId].viewportPosition.x) >> 8;
    s32 y = (obj->base.y - gCurLevelInfo[gLocalPlayerId].viewportPosition.y) >> 8;
    u16 need = gSqueakData.enemies[spr->look].tiles, have = SqueakVramOk(sprite->tilesVram) ? SqueakVramTiles(sprite->tilesVram) : 0;
    bool32 shown = !(obj->base.flags & 0x400) && x >= -GIMMICK_VRAM_MARGIN && x < DISPLAY_WIDTH + GIMMICK_VRAM_MARGIN
                   && y >= -GIMMICK_VRAM_MARGIN && y < DISPLAY_HEIGHT + GIMMICK_VRAM_MARGIN;

    if (cells != NULL && obj->unk83 < cells[0]) need = cells[1 + obj->unk83];
    if (shown && need != 0 && have >= need && have <= need + GIMMICK_VRAM_SLACK) return;
    if (have) VramFree(sprite->tilesVram);
    sprite->tilesVram = 0;
    sprite->unk8 |= 0x80000;
    if (shown && need != 0 && SqueakVramFits(need)) {
        u32 vram = VramMalloc(need);

        if (SqueakVramOk(vram)) {
            sprite->tilesVram = vram;
            sprite->unk8 &= ~0x80000;
            sprite->unk1B = 0xFF;   // (its frame's tiles copied in again: sub_0809A7A4);
            return;
        }
    }
    // (none: hidden, unless it is already: an unseen one well off the screen, or one with nothing to show);
    if (!(obj->base.flags & 0x400)) {
        obj->base.flags |= 0x400;
        spr->unseen = TRUE;
    }
}

struct SqueakShutter {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 state;
    u8 index;
    u16 wait;
    u16 par;
    bool8 solid;                // (a pillar: its cells solid now, their own values kept);
    u8 kept[4];
};

enum { SHUTTER_WAIT, SHUTTER_CHANGE, SHUTTER_CHANGING, SHUTTER_HELD, SHUTTER_COUNT, SHUTTER_BACK };
#define ANIM_SHUT 0
#define ANIM_OPEN 2
// (the DS's 0x02227E7C: per its bit 3 the animations it starts with, changes with, holds, changes back with);
static const u8 sShutterAnims[8] = { 0, 2, 1, 3, 2, 0, 3, 1 };
static const u8 sShutterLooks[7] = { SQUEAK_SHUTTER, SQUEAK_SHUTTER_90, SQUEAK_SHUTTER_270, SQUEAK_NEEDLE, SQUEAK_NEEDLE_180,
                                     SQUEAK_NEEDLE, SQUEAK_NEEDLE };
// (per look its box, pixels around its spot);
static const s8 sShutterBoxes[7][4] = { { -8, -16, 8, 16 }, { -16, -8, 16, 8 }, { -16, -8, 16, 8 }, { -17, -8, 16, 8 },
                                        { -16, -8, 17, 8 }, { -8, -16, 8, 17 }, { -8, -17, 8, 16 } };

#define IsSpikes(s) (((s)->par & 7) >= 3)
#define SQUEAK_SOLID 0x0D   // (KatAM's solid block and spike block: KatAMExpansionSqueakRooms.cs's KatAMSolid, KatAMSpikes);
#define SQUEAK_SPIKES 0x1C

/* ShutterBlocks(); Whether it blocks or hurts now: shut (the pillar, the spikes up), and changing: a pillar from the start of its
 * shutting to the end of its opening, the spikes till they're half down, and from half up as they rise; */
static bool32 ShutterBlocks(const struct SqueakShutter *s) {
    const struct SqueakAnim *a = &gSqueakData.enemies[s->spr.look].anim[s->spr.anim];

    switch (s->spr.anim) {
    case ANIM_SHUT: return TRUE;
    case ANIM_OPEN: return FALSE;
    case 1: return IsSpikes(s) ? s->spr.step < a->steps / 2 : !s->spr.ended;
    default: return IsSpikes(s) ? s->spr.step >= a->steps / 2 : TRUE;
    }
}

/* ShutterSetBox(); While it's shut its cells (the ones its box covers, a pixel in from each side: 1 by 2 or 2 by 1, a pillar between
 * two columns 2 by 2) are a wall in the room's collision, KatAM's solid block (0x0D) for the pillar, its spike block (0x1C: it hurts
 * and knocks Kirby back, as the DS's spikes do) for the spikes; their own values back once it's open: the room's, from its template
 * (+0x16 on, KatAMExpansionSqueakRooms.cs), not read off the room as it shuts (made again over its own shut cells, it kept those). (KatAM's solid objects, its
 * sliding door's flags and box, didn't stop Kirby at a pillar, and Gordo's harm didn't hurt him on the spikes, the hammer peg's type
 * not being an enemy's: tried in 1-5-1 and 3-6-6, he walked through both); */
static void ShutterSetBox(struct SqueakShutter *s) {
    struct ObjectBase *base = &s->obj.base;
    bool32 blocks = ShutterBlocks(s);
    const s8 *box = sShutterBoxes[s->par & 7];
    s32 x0, x1, y0, y1, x, y;
    u8 n = 0;

    if (blocks == s->solid) return;
    x0 = ((base->x >> 8) + box[0] + 1) >> 4;
    x1 = ((base->x >> 8) + box[2] - 2) >> 4;
    y0 = ((base->y >> 8) + box[1] + 1) >> 4;
    y1 = ((base->y >> 8) + box[3] - 2) >> 4;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1 && n < 4; x++, n++) {
            if (x < 0 || y < 0) continue;
            sub_0800255C(base->unk56, x, y, blocks ? (IsSpikes(s) ? SQUEAK_SPIKES : SQUEAK_SOLID) : s->kept[n]);
        }
    s->solid = blocks;
}

/* ShutterSound(); Its change's sound, and a stone pillar's quake (the DS's 0x02035FC4 with kind 2 for 22 frames, on its change and
 * its change back, 0x02224E3C and 0x02224D0C: KatAM's timed shake nearest it, QuakeShake(); the owner: "Stone shutters should shake
 * the screen like KatAM does for consistency sake"); */
#define SHUTTER_QUAKE_FRAMES 22
static void ShutterSound(struct SqueakShutter *s) {
    PlaySfx(&s->obj.base, SQUEAK_SE(IsSpikes(s) ? 0x2D : 0x14B)); // (the DS's: 0x02224D1C, 0x02224D28);
    if (!IsSpikes(s)) QuakeShake(SHUTTER_QUAKE_FRAMES, &s->obj.base);
}

static void SqueakShutterMain(struct Object *obj) {
    struct SqueakShutter *s = (struct SqueakShutter *)obj;
    u8 bit3 = s->par >> 3 & 1, mail;

    GimmickAnimate(obj, &s->spr);
    // (a message taken in any state: one it doesn't take, changing, is dropped, as on the DS);
    mail = TakeMail(SlotOf(&obj->base), s->index);
    switch (s->state) {
    case SHUTTER_WAIT:
        if (mail == MESSAGE_SWITCH + 1 || mail == MESSAGE_AREA + 1) s->state = SHUTTER_CHANGE;
        break;
    case SHUTTER_CHANGE:
        GimmickPlay(obj, &s->spr, sShutterAnims[2 + bit3]);
        ShutterSound(s);
        s->state = SHUTTER_CHANGING;
        break;
    case SHUTTER_CHANGING:
        if (!s->spr.ended) break;
        s->wait = s->par >> 4;
        GimmickPlay(obj, &s->spr, sShutterAnims[4 + bit3]);
        s->state = s->wait == 0 ? SHUTTER_HELD : SHUTTER_COUNT;
        break;
    case SHUTTER_HELD:
        break;
    case SHUTTER_COUNT:
        if (mail == MESSAGE_SWITCH + 1 || mail == MESSAGE_AREA + 1) s->wait = s->par >> 4;
        else if (s->wait > 0) s->wait--;
        if (s->wait > 0) break;
        GimmickPlay(obj, &s->spr, sShutterAnims[6 + bit3]);
        ShutterSound(s);
        s->state = SHUTTER_BACK;
        break;
    case SHUTTER_BACK:
        if (!s->spr.ended) break;
        GimmickPlay(obj, &s->spr, sShutterAnims[bit3]);
        s->state = SHUTTER_WAIT;
        break;
    }
    ShutterSetBox(s);
}

static void *SqueakCreateShutter(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakShutter), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakShutter *s = TaskGetStructPtr(task);
    struct Object *obj = &s->obj;
    u8 look;

    InitObject(obj, template, playerId);
    s->index = template->unk12;
    s->par = template->unk14;
    look = s->par & 7;
    s->state = SHUTTER_WAIT;
    s->solid = FALSE;
    s->kept[0] = template->unk16;
    s->kept[1] = template->unk16 >> 8;
    s->kept[2] = template->unk18;
    s->kept[3] = template->unk18 >> 8;
    GimmickInit(obj, &s->spr, sShutterLooks[look]);
    // (not inhaled: the owner, "You can swallow stone doors which should not happen");
    obj->base.unk5C |= 0x20;
    ObjectSetBounds(&obj->base, sShutterBoxes[look][0], sShutterBoxes[look][1], sShutterBoxes[look][2], sShutterBoxes[look][3]);
    GimmickPlay(obj, &s->spr, sShutterAnims[s->par >> 3 & 1]);
    ShutterSetBox(s);
    obj->unk78 = SqueakShutterMain;
    return obj;
}

/* SwitchTargetsRest(); Whether a switch's targets made are all back at rest (the DS's 0x02225298 and 0x0222524C: at least one made,
 * none out of its state 0): the shutters among them, a message they haven't taken yet keeping them busy (a block group, cleared for
 * good, and a target not made yet aren't counted: a switch with only those stays down, as on the DS); */
static bool32 SwitchTargetsRest(struct Object *obj) {
    struct SqueakMail *mail = SqueakMailOf(SlotOf(&obj->base));
    struct Task *t = &gTasks[0];
    u8 count = (obj->objTemplate->unk14 & 0xFF) >> 4, made = 0, targets[3], i, n;

    targets[0] = obj->objTemplate->unk14 >> 8;
    targets[1] = obj->objTemplate->unk16;
    targets[2] = obj->objTemplate->unk16 >> 8;
    if (count > 3) count = 3;
    for (i = 0; i < count; i++)
        if (targets[i] < SQUEAK_MAIL_GIMMICKS && mail->box[targets[i]] != 0) return FALSE;
    FOR_EACH_TASK(t, n) {
        struct Object *o;

        o = TaskGetStructPtr(t);
        if (o->base.header.kind != 1 || o->base.roomId != obj->base.roomId || o->unk78 != SqueakShutterMain) continue;
        for (i = 0; i < count; i++) {
            if (((struct SqueakShutter *)o)->index != targets[i]) continue;
            if (((struct SqueakShutter *)o)->state != SHUTTER_WAIT) return FALSE;
            made++;
        }
    }
    return made > 0;
}

/* The fire columns (gimmick 7, 0x02220094, vtable 0x022290EC; yakumono/fire_long: animations 0 its pilot flame, 1 flaring up, 2 the
 * column, 3 dying down): its parameter's first u16: its look's turn (0x02227B30: 0 up, 1 at 180 degrees, 2 at 270, 3 at 90) in
 * bits 0-3, the frames it burns in bits 4-15 (0: for good); its second: its mode in bits 0-3 (0 waiting out, 1 waiting lit: a
 * message, kinds 0 or 2, lights it or puts it out, 0x0221FF14; 2 burning by itself), the frames it waits out in bits 4-15 (0: for
 * good). Its states (slots 3-7): 0 waiting for a message; 1 out (0x0221FE88: its wait, then flaring up); 2 flaring (0x0221FE24:
 * then the column, sound 0x69); 3 lit (0x0221FDC4: its time, then dying down); 4 dying (0x0221FD68: then its pilot flame, and by
 * its mode, 0x02227B08, 0 waiting or 1 out). Its box (the constructor): a column 1 by 4 blocks around its spot (turned, 4 by 1).
 * In KatAM it hurts as KatAM's flame column does (object 0x7C: its unk68, 3 and 0x100) while it burns, its sound KatAM's enemies'
 * fire attack; */
struct SqueakFire {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 state;
    u8 index;
    u16 count;
    u16 burn;
    u16 out;
    u8 mode;
    u8 unused;
};

enum { FIRE_WAIT, FIRE_OUT, FIRE_FLARE, FIRE_LIT, FIRE_DYING };
#define ANIM_PILOT 0
#define ANIM_FLARE 1
#define ANIM_COLUMN 2
#define ANIM_DIE 3
static const u8 sFireLooks[4] = { SQUEAK_FIRE, SQUEAK_FIRE_180, SQUEAK_FIRE_270, SQUEAK_FIRE_90 };
static const s8 sFireBoxes[4][4] = { { -8, -32, 8, 32 }, { -8, -32, 8, 32 }, { -32, -8, 32, 8 }, { -32, -8, 32, 8 } };
static const u8 sFireAfterDying[4] = { FIRE_WAIT, FIRE_OUT, FIRE_OUT, FIRE_LIT };

// FireBurns(); Whether it hurts now: the column, the end of its flaring, the start of its dying;
static bool32 FireBurns(const struct SqueakFire *f) {
    switch (f->spr.anim) {
    case ANIM_COLUMN: return TRUE;
    case ANIM_FLARE: return f->spr.step >= 1;
    case ANIM_DIE: return f->spr.step == 0;
    }
    return FALSE;
}

static void SqueakFireMain(struct Object *obj) {
    struct SqueakFire *f = (struct SqueakFire *)obj;
    u8 mail;

    GimmickAnimate(obj, &f->spr);
    mail = TakeMail(SlotOf(&obj->base), f->index);
    switch (f->state) {
    case FIRE_WAIT:
        if (mail != MESSAGE_SWITCH + 1 && mail != MESSAGE_AREA + 1) break;
        f->count = 0;
        if (f->mode == 0) {
            GimmickPlay(obj, &f->spr, ANIM_FLARE);
            f->state = FIRE_FLARE;
        } else if (f->mode == 1) {
            GimmickPlay(obj, &f->spr, ANIM_DIE);
            f->state = FIRE_DYING;
        }
        break;
    case FIRE_OUT:
        if (f->out == 0 || ++f->count < f->out) break;
        f->count = 0;
        GimmickPlay(obj, &f->spr, ANIM_FLARE);
        f->state = FIRE_FLARE;
        break;
    case FIRE_FLARE:
        if (!f->spr.ended) break;
        GimmickPlay(obj, &f->spr, ANIM_COLUMN);
        PlaySfx(&obj->base, SQUEAK_SE(0x69)); // (the DS's 0x69);
        f->state = FIRE_LIT;
        break;
    case FIRE_LIT:
        if (f->burn == 0 || ++f->count < f->burn) break;
        f->count = 0;
        GimmickPlay(obj, &f->spr, ANIM_DIE);
        f->state = FIRE_DYING;
        break;
    case FIRE_DYING:
        if (!f->spr.ended) break;
        GimmickPlay(obj, &f->spr, ANIM_PILOT);
        f->state = sFireAfterDying[f->mode & 3];
        break;
    }
    obj->base.unk68 &= ~(7 | 0x100);
    if (FireBurns(f)) obj->base.unk68 |= 3 | 0x100;
}

static void *SqueakCreateFire(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakFire), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakFire *f = TaskGetStructPtr(task);
    struct Object *obj = &f->obj;
    u8 look = template->unk14 & 3;

    InitObject(obj, template, playerId);
    f->index = template->unk12;
    f->burn = template->unk14 >> 4;
    f->out = template->unk16 >> 4;
    f->mode = template->unk16 & 15;
    f->count = 0;
    GimmickInit(obj, &f->spr, sFireLooks[look]);
    obj->base.unk5C |= 0x20;
    ObjectSetBounds(&obj->base, sFireBoxes[look][0], sFireBoxes[look][1], sFireBoxes[look][2], sFireBoxes[look][3]);
    sub_0803E2B0(&obj->base, sFireBoxes[look][0], sFireBoxes[look][1], sFireBoxes[look][2], sFireBoxes[look][3]);
    // (its start, 0x02227AF8 and 0x02227AFC by its mode: 0 out waiting, 1 lit waiting, 2 out burning by itself);
    if (f->mode == 1) {
        f->state = FIRE_WAIT;
        GimmickPlay(obj, &f->spr, ANIM_COLUMN);
    } else {
        f->state = f->mode == 2 ? FIRE_OUT : FIRE_WAIT;
        GimmickPlay(obj, &f->spr, ANIM_PILOT);
    }
    obj->unk78 = SqueakFireMain;
    return obj;
}

/* The item holders: the grass tufts (gimmick 0xE: ctor 0x02222078, vtable 0x02229500) and barrels (0xF: 0x0222277C, 0x02229594).
 * What one hides (a record of its room's item or enemy list, the DS letting it out as it's cut or burst: the converter's
 * SqueakHeld(), which leaves it out of the room's objects) is its template's unk14: the KatAM object's type, its behavior byte
 * over it (an ability KatAM's ability star, object 0xA3, its subtype the ability: inhaled, it gives it), unk16 its variant (a
 * Squeak Squad character's unk12). An attack is told by KatAM's collision pass: an attack reaching an object marks it (flags
 * 0x40000, the attacker in unk6C: code_08032E98's pairs, 0x080368B2) before asking whether it hurts it, which an object with
 * flags 0x8000 never is; these are KatAM's enemies' kind (unk5C's low bits 1) for the attacks to reach them, harmless (unk68 0),
 * and deaf to a Kirby's body (its unk68's 0x80, which a touch defeating a weak enemy is: unk5C's 0x80, as a beaten enemy's,
 * masks it out); */
#define HOLDER_HIT 0x40000

/* (KatAM marks a Kirby's touch so too: a hit counts from an attack's object, or from a Kirby whose unk68 shows an attack besides
 * his body's 0x80, his strength the low bits: a slide, a dash); */
#define KIRBY_BODY_ATTACK (7 | 0x80)
bool32 Struck(struct Object *obj) {
    struct ObjectBase *by = obj->base.unk6C;

    if (!(obj->base.flags & HOLDER_HIT)) return FALSE;
    obj->base.flags &= ~HOLDER_HIT;
    if (by == NULL) return FALSE;
    if ((u32)by - (u32)gKirbys < 4 * sizeof(struct Kirby)) return (by->unk68 & ~KIRBY_BODY_ATTACK) != 0;
    return TRUE;
}

// (a Kirby in the room whose middle is in its box, given in pixels from its spot, and, for `moving`, moving);
static bool32 KirbyIn(struct Object *obj, s16 x0, s16 y0, s16 x1, s16 y1, bool32 moving) {
    u8 i;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *k = &gKirbys[i];
        s32 dx = (k->base.x - obj->base.x) >> 8, dy = (k->base.y - obj->base.y) >> 8;

        if (k->base.roomId != obj->base.roomId || dx < x0 || dx > x1 || dy < y0 || dy > y1) continue;
        if (!moving || k->base.xspeed != 0 || k->base.yspeed != 0) return TRUE;
    }
    return FALSE;
}

/* (a chest it holds: the converter's chest template's fields, its item over its type in unk14, its mark and number in unk16, its
 * own number and its half flag in unk18 (chest.c's SqueakCreateChest: SQUEAK_CHEST in unk11, its number unk12, the half flag
 * unk14's high byte); its bottom on the holder's: KatAM's CreateChest() stands a chest's bottom on the cell edge at or under its
 * template's y + half its height, the converter's chests' template y their floor less 16 (a big one) or 8 (a small one));
 * 2-1-3's, 4-3-8's, 5-5-4's and 7-4-5's barrels and 4-1-6's grass hold one; */
#define HoldsChest(obj) (((obj)->objTemplate->unk14 & 0xFF) == OBJ_SMALL_CHEST || ((obj)->objTemplate->unk14 & 0xFF) == OBJ_BIG_CHEST)
static void LetOutChest(struct Object *obj) {
    const struct ObjectTemplate *t = obj->objTemplate;
    u8 type = t->unk14;
    s32 y = (obj->base.y >> 8) + (t->unk11 == SQUEAK_BARREL_OBJECT ? 32 : 0) - (type == OBJ_BIG_CHEST ? 16 : 8);

    CreateObjTemplateAndObj(obj->base.unk56, 1, 0x24, obj->base.x >> 8, y, 0, 0x1F, 0, 0, type, t->unk14 >> 8, 0, 0, 0, 0, 0, 0, 0,
                            SQUEAK_CHEST, t->unk18 & 0xFF, t->unk18 & 0xFF00, t->unk16, 0);
}

static void LetOut(struct Object *obj) {
    s32 x = obj->base.x >> 8, y = obj->base.y >> 8;
    u8 type = obj->objTemplate->unk14, behavior = obj->objTemplate->unk14 >> 8;
    struct Object *out;

    if (!type) return;
    if (HoldsChest(obj)) {
        LetOutChest(obj);
        return;
    }
    // (out of its middle: a grass tuft's spot is its feet, a barrel's its top);
    y += obj->objTemplate->unk11 == SQUEAK_BARREL_OBJECT ? 16 : -8;
    out = CreateObjTemplateAndObj(obj->base.unk56, 1, 0x24, x, y, 0, 0x1F, 0, 0, type, behavior, 0, 0, 0, 0, 0, 0, 0, 0,
                                  obj->objTemplate->unk16, 0, 0, 0);
    // (an ability star's bounces read a Kirby's state: the one nearest);
    if (type == OBJ_ABILITY_STAR_1) out->base.parent = FindTargetKirby(&obj->base);
}

static void HolderInit(struct Object *obj, struct SqueakGimmickSprite *spr, u8 look, s8 x0, s8 y0, s8 x1, s8 y1) {
    GimmickInit(obj, spr, look);
    obj->base.unk5C = (obj->base.unk5C & ~7) | HOLDER_KIND;
    obj->base.unk68 = 0;
    ObjectSetBounds(&obj->base, x0, y0, x1, y1);
    sub_0803E2B0(&obj->base, x0, y0, x1, y1);
}

/* The grass tuft: its look its template's unk12 (0x02227C28: grass_A_S, _A_L, _B_S, _B_L, _C_S, _C_L; even small, its box -16 to 16
 * across and 48 up from its spot, its feet; odd large, -32 to 32 and 56 up). A body moving through it rustles it (message 5: its
 * animation 1); an attack cuts it (0xB, `0x02221C64`): what it holds comes out, its blades fly (animation 5, an object of its own
 * here) and its stub goes (6); one that held something grows back 600 frames later (`0x02221F58`), with it again. A fire attack
 * burns it instead (the DS's: an attack whose flags hold 0x288, its state 9; the owner, "When grass is hit with fire, it doesn't
 * quite burn, room 0x40A"): `0x02221DFC` plays the DS's sound 0x58 and its look's composite 2 (its .mca: flames over the tuft
 * withering, its animation 2) for 40 frames (0x02227C1C's), `0x02221D94` composite 3 (the flames dying over the withered tuft, 3)
 * for its frames, `0x02221CF0` lets out what it holds and plays composite 4 (the withered tuft blinking away, 4), and it's gone,
 * growing back as a cut one does. Here a Kirby's attack with Fire or Burning (AttackKirby()), the flames objects of their own
 * (SqueakCreateFlame(): SQUEAK_GRASS_FLAMES' animations at the compositions' places, GrassFlames(): the A tufts', every tuft's;
 * the withered tuft in its own palette, GrassPlay()). Not ported: the DS's other
 * attacks only shaking it (flags 0x70, composite 0) and its burning's own attack (0x0221C838 each frame); */
struct SqueakGrass {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 state;
    u16 timer;
};
#define GRASS_STILL 0
#define GRASS_RUSTLE 1
#define GRASS_CUT 2
#define GRASS_GONE 3
#define GRASS_BURN 4
#define GRASS_BURN_OUT 5
#define GRASS_FADE 6
#define GRASS_BURN_FRAMES 40
#define GRASS_WITHERING_ANIM 2
#define GRASS_WITHERED_ANIM 3
#define GRASS_FADE_ANIM 4
struct GrassFlame {
    u8 anim;
    s8 x, y;
};
#define GRASS_FLAMES_MAX 11
/* (small and large, the flames' animations (SQUEAK_GRASS_FLAMES': grass_A_L's 11-19 from 0) and places (pixels from its feet, y down):
 * grass_A_S's and grass_A_L's .mca compositions 2 and 3, every look's small or large tuft burning as the A ones: the B and C files'
 * own arrangements of the same fire didn't fit the European ROM); */
static const struct GrassFlame sGrassBurning[2][GRASS_FLAMES_MAX] = {
    { { 0, 0, -2 }, { 2, 8, 0 }, { 1, -11, -1 }, { 2, 0, -19 }, { 0xFF } },
    { { 0, 0, 1 }, { 1, 13, -16 }, { 2, 18, -1 }, { 1, -17, 0 }, { 0, 2, -5 }, { 0, 1, -30 }, { 1, -13, -25 }, { 2, 15, -24 }, { 1, -16, 0 }, { 2, 20, 0 }, { 0xFF } },
};
static const struct GrassFlame sGrassBurnOut[2][GRASS_FLAMES_MAX] = {
    { { 3, 5, -22 }, { 4, 4, -17 }, { 5, -11, -5 }, { 6, 8, 0 }, { 0xFF } },
    { { 5, 4, -17 }, { 4, 22, -12 }, { 3, -14, -5 }, { 6, -1, -29 }, { 7, -15, -28 }, { 8, 17, -22 }, { 0xFF } },
};
static const u8 sGrassBurnOutFrames[2] = { 62, 40 };

// (its flames: each an object of its own, SQUEAK_GRASS_FLAMES' animation at its place, for `frames`);
static void GrassFlames(struct Object *obj, const struct GrassFlame *flames, u16 frames) {
    u8 i;

    for (i = 0; i < GRASS_FLAMES_MAX && flames[i].anim != 0xFF; i++)
        CreateObjTemplateAndObj(obj->base.unk56, 1, 0x24, (obj->base.x >> 8) + flames[i].x, (obj->base.y >> 8) + flames[i].y, 0, 0x1F, 0, 0,
                                OBJ_HAMMER_PEG, 0, 0, 0, 0, 0, 0, 0, 0, SQUEAK_FLAME_OBJECT, 0, flames[i].anim, frames, 0);
}

/* (an animation of the tuft in its own palette, the look's per animation (KatAMExpansion.cs' animPalettes: the withered tuft's cells,
 * 2-4, in the DS's brown one, the green tuft's in its own): GimmickInit() loads the look's first, which drew the withered tuft green); */
static void GrassPlay(struct Object *obj, struct SqueakGimmickSprite *spr, u8 anim) {
    const struct SqueakGraphics *g = &gSqueakData.enemies[spr->look];

    GimmickPlay(obj, spr, anim);
    if (g->palette != NULL) obj->base.sprite.palId = SqueakLoadPalette(g->palette[anim].key, g->palette[anim].variant, obj->base.roomId);
}

// (an attack of a Kirby with Fire or Burning: what the DS's fire flags are here);
static bool32 GrassFire(struct Object *obj) {
    struct Kirby *k = AttackKirby(obj->base.unk6C);

    return k != NULL && ((k->ability & NIDL_ABILITY_MASK) == KIRBY_ABILITY_FIRE || (k->ability & NIDL_ABILITY_MASK) == KIRBY_ABILITY_BURNING);
}
#define GRASS_REGROW 600
#define GrassLarge(obj) ((obj)->objTemplate->unk12 & 1)
static const s8 sGrassBoxes[2][4] = { { -16, -48, 16, 0 }, { -32, -56, 32, 0 } };

static void SqueakBladesMain(struct Object *obj) {
    struct SqueakGimmickSprite *spr = &((struct SqueakGimmickObject *)obj)->spr;

    GimmickAnimate(obj, spr);
    if (spr->ended) obj->base.flags |= 0x1000;
}

static void SqueakGrassMain(struct Object *obj) {
    struct SqueakGrass *g = (struct SqueakGrass *)obj;
    const s8 *box = sGrassBoxes[GrassLarge(obj)];
    u8 size = GrassLarge(obj);

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &g->spr);
    switch (g->state) {
    case GRASS_STILL:
    case GRASS_RUSTLE:
        if (Struck(obj)) {
            if (GrassFire(obj)) {
                PlaySfx(&obj->base, SQUEAK_SE(0x58)); // (the DS's 0x58, its burning);
                GrassPlay(obj, &g->spr, GRASS_WITHERING_ANIM);
                GrassFlames(obj, sGrassBurning[size], GRASS_BURN_FRAMES);
                g->state = GRASS_BURN;
                g->timer = 0;
            } else {
                LetOut(obj);
                CreateObjTemplateAndObj(obj->base.unk56, 1, 0x24, obj->base.x >> 8, obj->base.y >> 8, 0, 0x1F, 0, 0, OBJ_HAMMER_PEG, 0, 0,
                                        0, 0, 0, 0, 0, 0, SQUEAK_BLADES_OBJECT, obj->objTemplate->unk12, 0, 0, 0);
                PlaySfx(&obj->base, SQUEAK_SE(0x59)); // (the DS's 0x59, its cut);
                GimmickPlay(obj, &g->spr, 6);
                g->state = GRASS_CUT;
            }
            obj->base.unk5C &= ~7;
        } else if (g->state == GRASS_STILL && KirbyIn(obj, box[0], box[1], box[2], box[3], TRUE)) {
            GimmickPlay(obj, &g->spr, 1);
            g->state = GRASS_RUSTLE;
        } else if (g->state == GRASS_RUSTLE && g->spr.ended) {
            GimmickPlay(obj, &g->spr, 0);
            g->state = GRASS_STILL;
        }
        break;
    case GRASS_BURN:
        if (++g->timer < GRASS_BURN_FRAMES) break;
        GrassPlay(obj, &g->spr, GRASS_WITHERED_ANIM);
        GrassFlames(obj, sGrassBurnOut[size], sGrassBurnOutFrames[size]);
        g->state = GRASS_BURN_OUT;
        g->timer = 0;
        break;
    case GRASS_BURN_OUT:
        if (++g->timer < sGrassBurnOutFrames[size]) break;
        LetOut(obj);
        GrassPlay(obj, &g->spr, GRASS_FADE_ANIM);
        g->state = GRASS_FADE;
        break;
    case GRASS_CUT:
    case GRASS_FADE:
        if (!g->spr.ended) break;
        obj->base.flags |= 0x400;
        g->state = GRASS_GONE;
        g->timer = 0;
        break;
    case GRASS_GONE:
        // (one that held a chest stays cut: grown back, it would let out the chest again);
        if (!(obj->objTemplate->unk14 & 0xFF) || HoldsChest(obj)) break;
        if (++g->timer < GRASS_REGROW) break;
        obj->base.flags &= ~(0x400 | HOLDER_HIT);
        obj->base.unk5C = (obj->base.unk5C & ~7) | HOLDER_KIND;
        GrassPlay(obj, &g->spr, 0);
        g->state = GRASS_STILL;
        break;
    }
}

static void *SqueakCreateGrass(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakGrass), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakGrass *g = TaskGetStructPtr(task);
    struct Object *obj = &g->obj;
    const s8 *box;

    InitObject(obj, template, playerId);
    box = sGrassBoxes[GrassLarge(obj)];
    HolderInit(obj, &g->spr, SQUEAK_GRASS + template->unk12 % 6, box[0], box[1], box[2], box[3]);
    // (not inhaled, unk5C 0x20 as the boulders' and the platforms': the DS's tufts aren't; the owner, "Bushes and cuttable grasses can be inhaled");
    obj->base.unk5C |= 0x20;
    g->state = GRASS_STILL;
    GimmickPlay(obj, &g->spr, 0);
    obj->unk78 = SqueakGrassMain;
    return obj;
}

// (a flame of a burning tuft, GrassFlames(): SQUEAK_GRASS_FLAMES' animation of its template's unk14, for unk16 frames, then gone);
struct SqueakFlame {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u16 timer;
};

static void SqueakFlameMain(struct Object *obj) {
    struct SqueakFlame *f = (struct SqueakFlame *)obj;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &f->spr);
    if (++f->timer >= obj->objTemplate->unk16) obj->base.flags |= 0x1000;
}

static void *SqueakCreateFlame(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakFlame), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakFlame *f = TaskGetStructPtr(task);

    InitObject(&f->obj, template, playerId);
    GimmickInit(&f->obj, &f->spr, SQUEAK_GRASS_FLAMES);
    GimmickPlay(&f->obj, &f->spr, template->unk14);
    f->timer = 0;
    f->obj.unk78 = SqueakFlameMain;
    return &f->obj;
}

// (its blades flying as it's cut: the grass's look's animation 5, gone as it ends);
static void *SqueakCreateBlades(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakGimmickObject), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakGimmickObject *b = TaskGetStructPtr(task);

    InitObject(&b->obj, template, playerId);
    GimmickInit(&b->obj, &b->spr, SQUEAK_GRASS + template->unk12 % 6);
    GimmickPlay(&b->obj, &b->spr, 5);
    b->obj.unk78 = SqueakBladesMain;
    return &b->obj;
}

/* The barrel (yakumono/barrel: 0 open, its lid up with a down arrow, 1 the lid shutting, 2 shut, 3 the lid opening, 4 shaking,
 * 5 a stave flying, 6 the barrel breaking, 7 its pieces; 8 here its .mca's composite 0, the three together): its spot its top, its
 * box 16 to each side and 32 down (the constructor's -1.0, -2.0 to 1.0, 0 in the DS's y-up world); one holding something starts
 * shut, an empty one open; an attack bursts it (message 0xB, sound 0x51: composite 0, 97 frames), letting out what it holds, and
 * it's gone. An open one hides Kirby (its states, vtable 0x02229594's: 1-2 a Kirby got in, the lid shutting then shut;
 * 6-7 he pressed a way, the barrel shaking then shut; 3-4 he pressed A, the lid opening, he's out, then open; 5 none gets in for
 * 0x1E frames after): a Kirby on the floor in front of it pressing Down gets in, as he would into KatAM's cannon (sub_08051C40:
 * hidden, out of reach of anything, held at the object in his unk6C: here the barrel's bottom, BarrelHold); A lets him out, hopping
 * up into KatAM's own fall (sub_08044EA8: seen again, his collisions back, gravity), a jump's speed up. One with a Kirby in isn't
 * burst. Only empty ones open: 8-1-4's two; */
struct SqueakBarrel {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    bool8 burst;
    u8 rider;   // the Kirby in it + 1, 0 none;
    u8 wait;    // frames before a Kirby gets in again;
    u8 timer;   // frames left of the lid's move or the shake (animations 1, 3, 4, which loop in their files);
    u8 down;    // the Kirbys holding Down last frame (a bit each): a Kirby's own new-press bits (unk11A) are taken by his crouch
                // before the barrel's turn when he stands;
};
#define BARREL_WAIT 0x1E
#define BARREL_BURST 8        // (KatAMExpansionSqueak.cs's barrel: its .mca's composite 0 after its 8 animations);
#define BARREL_HOP 0x300
#define BARREL_REACH 12       // a Kirby's middle within this of its middle, across;
#define BARREL_KEY_DOWN 0x80
#define BARREL_KEY_A 1
#define BARREL_KEYS_WAY 0xF0

extern bool8 sub_08051C40(struct Kirby *);
extern void sub_08044EA8(struct Kirby *);

// (an animation's length in frames, once through; at most 60);
static u8 BarrelAnimLength(struct SqueakGimmickSprite *spr, u8 anim) {
    const struct SqueakAnim *a = &gSqueakData.enemies[spr->look].anim[anim];
    u16 n = 0;
    u8 i;

    for (i = 0; i < a->steps; i++) n += a->step[i].frames;
    return n > 60 ? 60 : n;
}

static void BarrelPlay(struct SqueakBarrel *b, u8 anim) {
    GimmickPlay(&b->obj, &b->spr, anim);
    b->timer = BarrelAnimLength(&b->spr, anim);
}

// (a Kirby in a barrel: at its bottom, under the lid, as KatAM's cannon holds him, sub_0805C018);
static void BarrelHold(struct Kirby *kirby) {
    struct ObjectBase *barrel = kirby->base.unk6C;

    kirby->base.x = barrel->x;
    kirby->base.y = barrel->y + 0x1800;
}

static void BarrelLetOutKirby(struct Object *obj, struct Kirby *kirby) {
    kirby->base.x = obj->base.x;
    kirby->base.y = obj->base.y + 0x1000;
    sub_08044EA8(kirby);
    kirby->base.yspeed = BARREL_HOP;
}

static void BarrelRide(struct SqueakBarrel *b) {
    struct Object *obj = &b->obj;
    struct Kirby *kirby = &gKirbys[b->rider - 1];

    // (a Kirby the game took elsewhere: hurt, a room left, the end of the stage);
    if (kirby->stateFn != BarrelHold || kirby->base.roomId != obj->base.roomId) {
        b->rider = 0;
        GimmickPlay(obj, &b->spr, 0);
        return;
    }
    if (b->timer) b->timer--;
    if ((b->spr.anim == 1 || b->spr.anim == 4) && (b->spr.ended || !b->timer)) GimmickPlay(obj, &b->spr, 2);
    if (kirby->unk11A & BARREL_KEY_A) {
        BarrelLetOutKirby(obj, kirby);
        b->rider = 0;
        BarrelPlay(b, 3);
        return;
    }
    if (kirby->movementState & 0x30) {
        if (kirby->movementState & 0x20) kirby->base.flags |= 1;
        else kirby->base.flags &= ~1;
    }
    if (kirby->unk11A & BARREL_KEYS_WAY && b->spr.anim == 2) BarrelPlay(b, 4);
}

static void BarrelTakeKirby(struct SqueakBarrel *b) {
    struct Object *obj = &b->obj;
    u8 i;

    for (i = 0; i < gNumHumanPlayers; i++) {
        struct Kirby *kirby = &gKirbys[i];
        s32 dx = (kirby->base.x - obj->base.x) >> 8, dy = (kirby->base.y - obj->base.y) >> 8;

        bool32 pressed = kirby->movementState & BARREL_KEY_DOWN && !(b->down & (1 << i));

        if (kirby->base.roomId != obj->base.roomId || !pressed || !(kirby->base.unk62 & 4)) continue;
        if (dx < -BARREL_REACH || dx > BARREL_REACH || dy < 8 || dy > 40) continue;
        if (!sub_08051C40(kirby)) continue;
        kirby->base.unk6C = &obj->base;
        kirby->stateFn = BarrelHold;
        b->rider = i + 1;
        BarrelPlay(b, 1);
        return;
    }
}

static void SqueakBarrelMain(struct Object *obj) {
    struct SqueakBarrel *b = (struct SqueakBarrel *)obj;
    u8 i, down = 0;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &b->spr);
    if (b->burst) {
        if (b->spr.ended) obj->base.flags |= 0x1000;
        return;
    }
    for (i = 0; i < gNumHumanPlayers; i++)
        if (gKirbys[i].movementState & BARREL_KEY_DOWN) down |= 1 << i;
    if (b->rider) {
        obj->base.flags &= ~HOLDER_HIT;
        BarrelRide(b);
        if (!b->rider) b->wait = BARREL_WAIT;
        b->down = down;
        return;
    }
    if (Struck(obj)) {
        LetOut(obj);
        PlaySfx(&obj->base, SQUEAK_SE(0x51)); // (the DS's 0x51);
        /* (its .mca's composite 0, as the DS's burst: the barrel breaking, a stave flying and its pieces, 97 frames; animation 5 alone,
         * one stave, before: the owner, "the barrel destruction animation looks off"); */
        GimmickPlay(obj, &b->spr, gSqueakData.enemies[SQUEAK_BARREL].anims > BARREL_BURST ? BARREL_BURST : 5);
        b->burst = TRUE;
        obj->base.unk5C &= ~7;
        return;
    }
    if (obj->objTemplate->unk14 & 0xFF) return;
    if (b->timer) b->timer--;
    if (b->spr.anim == 3 && (b->spr.ended || !b->timer)) GimmickPlay(obj, &b->spr, 0);
    if (b->wait) {
        b->wait--;
        b->down = down;
        return;
    }
    if (b->spr.anim == 0) BarrelTakeKirby(b);
    b->down = down;
}

static void *SqueakCreateBarrel(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakBarrel), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakBarrel *b = TaskGetStructPtr(task);
    struct Object *obj = &b->obj;

    InitObject(obj, template, playerId);
    HolderInit(obj, &b->spr, SQUEAK_BARREL, -16, 0, 16, 32);
    b->burst = FALSE;
    b->rider = 0;
    b->wait = 0;
    b->timer = 0;
    b->down = 0;
    GimmickPlay(obj, &b->spr, template->unk14 & 0xFF ? 2 : 0);
    obj->unk78 = SqueakBarrelMain;
    return obj;
}

/* The icicle (gimmick 9: ctor 0x022233B0, vtable 0x02229740; yakumono/icicle, 0 hanging, 1 shaking, 2 falling, 3 shattering): it
 * waits for a body under it (state 0, 0x02223260: a box from the body up 12 blocks) and lets a falling icicle go (state 1,
 * 0x0222324C: an object of its own, 0x138 bytes, vtable 0x02229788, made again once the last is gone). Here one object: it
 * hangs over its spot (its tip: the DS draws it above), shakes ICICLE_SHAKE frames once a Kirby is under it (within 24 pixels across, 192 down), falls
 * (KatAM's gravity, hurting as it goes: a plain hit, an enemy's touch's kind 0x80; the fire column's 0x100 burnt Kirby), shatters
 * on the floor and hangs again ICICLE_BACK
 * frames on, blinking in (ICICLE_BLINK); */
struct SqueakIcicle {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 state;
    u16 timer;
};
#define ICICLE_HANG 0
#define ICICLE_SHAKE 1
#define ICICLE_FALL 2
#define ICICLE_SHATTER 3
#define ICICLE_GONE 4
#define ICICLE_BLINK 5
#define ICICLE_BLINK_FRAMES 40
#define ICICLE_SHAKE_FRAMES 30
#define ICICLE_BACK 180
#define ICICLE_GRAVITY 0x30
#define ICICLE_TOP_SPEED 0x500
#define ICICLE_FALL_MOST 512

static bool32 OnFloor(struct Object *obj) {
    u8 tile = GetCollisionTile(obj->base.unk56, obj->base.x >> 12, ((obj->base.y >> 8) + 2) >> 4);

    return tile != 0 && tile < 0x20;
}

static void SqueakIcicleMain(struct Object *obj) {
    struct SqueakIcicle *c = (struct SqueakIcicle *)obj;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &c->spr);
    obj->base.unk68 &= ~(7 | 0x80);
    switch (c->state) {
    case ICICLE_HANG:
        if (KirbyIn(obj, -24, -8, 24, 192, FALSE)) {
            GimmickPlay(obj, &c->spr, 1);
            c->state = ICICLE_SHAKE;
            c->timer = 0;
        }
        break;
    case ICICLE_SHAKE:
        if (++c->timer < ICICLE_SHAKE_FRAMES) break;
        GimmickPlay(obj, &c->spr, 2);
        c->state = ICICLE_FALL;
        obj->base.yspeed = 0;
        break;
    case ICICLE_FALL:
        obj->base.unk68 |= 3 | 0x80;
        if (obj->base.yspeed < ICICLE_TOP_SPEED) obj->base.yspeed += ICICLE_GRAVITY;
        obj->base.y += obj->base.yspeed;
        // (on a floor, or ICICLE_FALL_MOST pixels down: off the room's bottom, as in a pit);
        if (OnFloor(obj) || obj->base.y - (obj->objTemplate->y << 8) >= ICICLE_FALL_MOST << 8) {
            GimmickPlay(obj, &c->spr, 3);
            PlaySfx(&obj->base, SQUEAK_SE(0x54)); // (the DS's 0x54, its shatter: 0x022235E2);
            c->state = ICICLE_SHATTER;
        }
        break;
    case ICICLE_SHATTER:
        if (!c->spr.ended) break;
        obj->base.flags |= 0x400;
        c->state = ICICLE_GONE;
        c->timer = 0;
        break;
    case ICICLE_GONE:
        if (++c->timer < ICICLE_BACK) break;
        obj->base.x = obj->objTemplate->x << 8;
        obj->base.y = obj->objTemplate->y << 8;
        GimmickPlay(obj, &c->spr, 0);
        c->state = ICICLE_BLINK;
        c->timer = 0;
        break;
    /* (back, blinking in ICICLE_BLINK_FRAMES before it hangs again: the DS makes the next as the last is gone, all at once, and so did
     * this, the owner: "Icicles pop out in a very ugly way, they just replenish immediately"); */
    case ICICLE_BLINK:
        if (++c->timer < ICICLE_BLINK_FRAMES) {
            if (c->timer & 2) obj->base.flags &= ~0x400;
            else obj->base.flags |= 0x400;
            break;
        }
        obj->base.flags &= ~0x400;
        c->state = ICICLE_HANG;
        break;
    }
}

static void *SqueakCreateIcicle(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakIcicle), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakIcicle *c = TaskGetStructPtr(task);
    struct Object *obj = &c->obj;

    InitObject(obj, template, playerId);
    GimmickInit(obj, &c->spr, SQUEAK_ICICLE);
    obj->base.unk5C |= 0x20;
    ObjectSetBounds(&obj->base, -8, -32, 8, 0);
    sub_0803E2B0(&obj->base, -6, -28, 6, -2);
    c->state = ICICLE_HANG;
    GimmickPlay(obj, &c->spr, 0);
    obj->unk78 = SqueakIcicleMain;
    return obj;
}

/* The falling rock (gimmick 8: ctor 0x02221740, vtable 0x02229348; yakumono/rock, 0 appearing, 1 falling and spinning, 2 breaking):
 * it waits (state 0, 0x0221E664: nothing) for a message (kinds 0-2, 0x022216F4: a switch, a trigger area, a relay, the cascades
 * of 8-1-8 and 4-6-8 the relays' waits), then lets a rock fall from its spot (state 1, 0x02221688: an object of its own, 0x138
 * bytes, vtable 0x02229390, its look by the parameter's bits 0-2, 0x02227BD0: rock's animations 0-2) and waits again. Here one
 * object: hidden till a message, then its delay (the parameter's bits 4-15, frames), it appears (ROCK_APPEAR frames), falls with gravity spinning and hurting (a plain hit), breaks
 * on the floor and hides again; */
struct SqueakRock {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 index;
    u8 state;
    u16 timer;
};
#define ROCK_WAIT 0
#define ROCK_APPEAR 1
#define ROCK_FALL 2
#define ROCK_BREAK 3
#define ROCK_DELAY 4
#define ROCK_APPEAR_FRAMES 16

static void SqueakRockMain(struct Object *obj) {
    struct SqueakRock *r = (struct SqueakRock *)obj;
    u8 kind;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &r->spr);
    obj->base.unk68 &= ~(7 | 0x80);
    kind = TakeMail(SlotOf(&obj->base), r->index);
    switch (r->state) {
    case ROCK_WAIT:
        if (kind == 0 || kind > MESSAGE_AREA + 1) break;
        // (its parameter's bits 4-15 the frames before it comes: 8-1-8's five at 10, 30, 60, 100 and 120);
        r->timer = obj->objTemplate->unk14 >> 4;
        r->state = ROCK_DELAY;
        // fallthrough
    case ROCK_DELAY:
        if (r->timer != 0 && --r->timer != 0) break;
        obj->base.x = obj->objTemplate->x << 8;
        obj->base.y = obj->objTemplate->y << 8;
        obj->base.flags &= ~0x400;
        GimmickPlay(obj, &r->spr, 0);
        r->state = ROCK_APPEAR;
        r->timer = 0;
        break;
    case ROCK_APPEAR:
        if (++r->timer < ROCK_APPEAR_FRAMES) break;
        GimmickPlay(obj, &r->spr, 1);
        obj->base.yspeed = 0;
        r->state = ROCK_FALL;
        break;
    case ROCK_FALL:
        obj->base.unk68 |= 3 | 0x80;
        if (obj->base.yspeed < ICICLE_TOP_SPEED) obj->base.yspeed += ICICLE_GRAVITY;
        obj->base.y += obj->base.yspeed;
        if (GetCollisionTile(obj->base.unk56, obj->base.x >> 12, ((obj->base.y >> 8) + 8) >> 4) - 1u < 0x1F
            || obj->base.y - (obj->objTemplate->y << 8) >= ICICLE_FALL_MOST << 8) {
            GimmickPlay(obj, &r->spr, 2);
            PlaySfx(&obj->base, SQUEAK_SE(0x4B)); // (the DS's 0x4B, its break: 0x02221898);
            r->state = ROCK_BREAK;
            r->timer = 0;
        }
        break;
    case ROCK_BREAK:
        if (++r->timer < 30) break;
        obj->base.flags |= 0x400;
        r->state = ROCK_WAIT;
        break;
    }
}

static void *SqueakCreateRock(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakRock), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakRock *r = TaskGetStructPtr(task);
    struct Object *obj = &r->obj;

    InitObject(obj, template, playerId);
    r->index = template->unk12;
    GimmickInit(obj, &r->spr, SQUEAK_ROCK);
    obj->base.unk5C |= 0x20;
    ObjectSetBounds(&obj->base, -8, -8, 8, 8);
    sub_0803E2B0(&obj->base, -7, -7, 7, 7);
    obj->base.flags |= 0x400;
    r->state = ROCK_WAIT;
    GimmickPlay(obj, &r->spr, 0);
    obj->unk78 = SqueakRockMain;
    return obj;
}

/* The ropes (gimmick 1, ctor 0x022249C8, vtable 0x02229A2C): no sprite (the rope is the terrain's: its front layer's blocks 0x260-0x262
 * over the blocks grid's rope cells, ids 0x40-0x42 under top byte 0x38; a KatAM ladder here), an area 4 pixels wide (table
 * 0x02229A20 by its first byte's low nibble: pixels 6-9 of its cell) and its second byte's pixels long, down from its spot. A
 * cutting attack on it (message 0xB with the attack's flag 8, its check 0x02224960) cuts it (state 1, 0x022248A0: sound 0x48 or 0x49
 * by its look) and messages its targets (its first byte's high nibble how many, from its third byte): the floor it holds (gimmick
 * 3), 8-1-8's rock relay; and the rope goes (the stage's 0x022164C0: from the cut, up then down, each cell whose id is a rope's gets
 * a short fade, 0x022124F8's tiles 0x10-0x14, and is cleared, 0x02215830, one further out each frame). Here (the template's unk14,
 * unk16, unk18 its 6 bytes) an object hidden, its box over the rope's cells (2-14 pixels across), taking any attack as the grass tufts
 * do (Struck()), but cutting only as the DS's does: a Kirby's with a blade, Cutter, Sword or Master, or Needle (AttackKirby(); not his
 * inhale or a plain hit, which dropped its floor here before), and reached by attacks only while such a Kirby is in its room
 * (RopeCutterNear()); once; not inhaled (unk5C 0x20); its cells go from the cut (the attacker's row, in the rope) out,
 * ROPE_CLEAR_STEP frames apart, each way till a cell isn't a ladder: each one's block record (KatAMExpansionSqueakRooms.cs's SqueakRopeCells(): the cell drawn without
 * its front layer, air) applied as a broken block's, so its look goes and Kirby can't climb it; */
struct SqueakRope {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 ways;                    // (cut, its cells going: ROPE_UP, ROPE_DOWN the ways that still have some);
    u8 step;                    // (how far from the cut its cells have gone; with ways 0, cut and gone);
    u8 row;                     // (the cut's row);
    u8 wait;
};
#define ROPE_TARGETS 3
#define ROPE_CLEAR_STEP 2
#define ROPE_UP 1
#define ROPE_DOWN 2
#define ROPE_LADDER_TOP 0x20
#define ROPE_LADDER 0x21

// (a cell's block record of type 1 matching its collision now, or NULL: KatAM's own search, sub_080025AC, never ends without one);
const u8 *CellRecord(u8 p, u8 x, u8 y) {
    const u8 *record;
    u8 value = GetCollisionTile(p, x, y);

    for (record = (const u8 *)gCurLevelInfo[p].unk1E0.pat1; record[4] != 0; record += record[4])
        if (record[0] == 1 && record[1] == value && record[2] == x && record[3] == y) return record;
    return NULL;
}

// (the rope's cell in a row, if it's one still standing, a ladder with its record: cleared; FALSE where the rope ends);
static bool32 RopeClear(struct Object *obj, s32 y) {
    u8 p = obj->base.unk56, x = obj->base.x >> 12, value;
    const u8 *record;

    if (y < 0 || y >= gCurLevelInfo[p].roomHeight / 16) return FALSE;
    value = GetCollisionTile(p, x, y);
    if ((value != ROPE_LADDER_TOP && value != ROPE_LADDER) || (record = CellRecord(p, x, y)) == NULL) return FALSE;
    sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
    return TRUE;
}

// (a cutting attack, the DS's flag 8: a Kirby's with a blade, or with Needle (the owner: "Needle counts as a cutting ability."));
static bool32 RopeCutter(struct Kirby *k) {
    u8 ability = k != NULL ? k->ability & NIDL_ABILITY_MASK : KIRBY_ABILITY_NORMAL;

    return ability == KIRBY_ABILITY_CUTTER || ability == KIRBY_ABILITY_SWORD || ability == KIRBY_ABILITY_MASTER
        || ability == NIDL_ABILITY_NEEDLE;
}

/* (whether a Kirby who cuts is in its room: only then has it a hit box (KatAM's object flag 0x200 clear: an attack's box marks any
 * object with one it meets, whatever its kind), as the DS's rope takes no notice of any other attack; with it all the time, it stopped
 * Ninja's kunai, stuck in it 200 frames each and piling up, and burst Bubble's bubbles, their sprites dropping frames by the platforms
 * (the owner: "When hitting floating platforms with non cutting powers, the game lags.", with Needle and Bubble); */
static bool32 RopeCutterNear(struct Object *obj) {
    u8 i;

    for (i = 0; i < gNumKirbys; i++)
        if (gKirbys[i].base.roomId == obj->base.roomId && RopeCutter(&gKirbys[i])) return TRUE;
    return FALSE;
}

static void SqueakRopeMain(struct Object *obj) {
    struct SqueakRope *r = (struct SqueakRope *)obj;
    u8 par[6], i;
    s32 top, bottom, row;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    // (cut: its cells go, the cut's first, then one further out each way each ROPE_CLEAR_STEP frames, till neither way has any);
    if (r->ways) {
        if (++r->wait < ROPE_CLEAR_STEP) return;
        r->wait = 0;
        if (r->ways & ROPE_UP && !RopeClear(obj, (s32)r->row - r->step)) r->ways &= ~ROPE_UP;
        if (r->ways & ROPE_DOWN && r->step > 0 && !RopeClear(obj, (s32)r->row + r->step)) r->ways &= ~ROPE_DOWN;
        r->step++;
        return;
    }
    if (r->step) return;
    if (RopeCutterNear(obj)) obj->base.flags &= ~0x200;
    else obj->base.flags |= 0x200;
    if (!Struck(obj) || !RopeCutter(AttackKirby(obj->base.unk6C))) return;
    par[0] = obj->objTemplate->unk14;
    par[1] = obj->objTemplate->unk14 >> 8;
    par[2] = obj->objTemplate->unk16;
    par[3] = obj->objTemplate->unk16 >> 8;
    par[4] = obj->objTemplate->unk18;
    par[5] = obj->objTemplate->unk18 >> 8;
    for (i = 0; i < par[0] >> 4 && i < ROPE_TARGETS; i++)
        if (par[2 + i] != 0xFF) SqueakSendMail(SlotOf(&obj->base), par[2 + i], MESSAGE_SWITCH + 1);
    PlaySfx(&obj->base, SQUEAK_SE((obj->objTemplate->unk14 & 15) < 2 ? 0x48 : 0x49)); // (the DS's, by its look: 0x022248CE);
    obj->base.unk5C &= ~7;
    obj->base.flags |= 0x200;
    // (where it was cut: the attacker's row, kept in the rope's);
    top = obj->base.y >> 12;
    bottom = ((obj->base.y >> 8) + (par[1] > 0 ? par[1] : 16) - 1) >> 4;
    row = obj->base.unk6C != NULL ? ((struct ObjectBase *)obj->base.unk6C)->y >> 12 : (top + bottom) / 2;
    r->row = row < top ? top : row > bottom ? bottom : row;
    r->ways = ROPE_UP | ROPE_DOWN;
    r->step = 0;
    r->wait = ROPE_CLEAR_STEP - 1;
}

static void *SqueakCreateRope(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakRope), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakRope *r = TaskGetStructPtr(task);
    struct Object *obj = &r->obj;
    s16 length = template->unk14 >> 8;

    InitObject(obj, template, playerId);
    HolderInit(obj, &r->spr, SQUEAK_FLOOR, 2, 0, 14, length > 0 ? length : 16);
    obj->base.unk5C |= 0x20;
    obj->base.flags |= 0x400;
    r->ways = 0;
    r->step = 0;
    r->row = 0;
    r->wait = 0;
    obj->unk78 = SqueakRopeMain;
    return obj;
}

/* The rolling boulders (gimmick 6, ctor 0x0221EE04, vtable 0x02228FE8; yakumono/ball_rock: animation 0 the rock, a 64-pixel ball, 1 and
 * 2 its pieces spinning): its spot its middle, its box ±2 cells (0x0221EE04's -0x20000-0x20000). Its first byte: bits 0-3 its look (one,
 * 0x02227AA0); 4-5 how it starts (0 rolling at once, the constructor's state 1; else waiting, state 0, for a message: 2-4-1's quake
 * triggers, 4-3-2's relays, 4-6-7's trigger areas); 6-7 its speed (0x02227AB4: 0x2F frames to 2 pixels a frame, 0x40 to 3, 0x61 to 4,
 * a ramp, 0x02226CE4). Rolling (state 2, 0x0221EAE0) it's a body of the DS's physics on the terrain: down its slopes, a quake as it
 * lands, and on a wall (its body's flags 0x400, 0x800) a bigger quake, sound 0x4F and it breaks (0x0221E7D8: its pieces); it hurts
 * (0x0221ED6C: harm kind 0x0E, strength 8). Here: KatAM's own terrain collision (ObjectMain's sub_0809D8C8, its box), gravity,
 * rolling down the slope under it (the ground lower on one side than the other), on along flat ground the way it went (none yet: it
 * stays, as the DS's body at rest: 2-4-2's, 4-3-2's and 8-2-4's sit in pockets 4 cells wide till their floor goes), its speed ramped
 * up as the DS's; turned as it rolls (animation 3, SqueakRolled(): its step by how far it went);
 * on a wall it breaks (the block-break sound, a puff, a piece flying off spinning, animation 1); it hurts as the other gimmicks do (a
 * plain hit). Its quakes (the owner, of those left out: "I want them"): landing after a fall (the DS's 0x02035FC4(4, 16, 2): a 16-frame
 * quake, KatAM's 14-frame shake, 1), and bursting on a wall (the DS's bigger 7: KatAM's longest timed shake, 24 frames, 3); a fall is
 * BOULDER_FALL_FRAMES frames in the air or more (going over a slope's bumps isn't one). Unlike the DS's, every one in the room rolls
 * from the start, whatever its bits 4-5, and comes again from its spot after it burst (BoulderAgain(); the owner: "Boulders should be
 * moving always, not only when Kirby passes a certain part of the map"); */
struct SqueakBoulder {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 index;
    u8 state;
    s8 way;
    u8 air;
    u16 timer;
    u32 rolled;
    u8 stuck;
};
#define BOULDER_FALL_FRAMES 8
// (frames it rolls without getting anywhere before it breaks as on a wall: 0x4E4's, wedged in a dip between two slopes, spun in place);
#define BOULDER_STUCK_FRAMES 8
#define BOULDER_LAND_SHAKE 1
#define BOULDER_BURST_SHAKE 3
#define BOULDER_WAIT 0
#define BOULDER_ROLL 1
#define BOULDER_PIECE 2
#define BOULDER_GONE 3
#define BOULDER_RADIUS 28
#define BOULDER_GRAVITY 0x30
#define BOULDER_TOP_FALL 0x600
#define BOULDER_ROLL_ANIM 3
#define BOULDER_PIECE_ANIM 1
#define BOULDER_STEPS 16
// (a step of its turn: the ball's round, 2π × 30 pixels, over 16, in 1/256 pixels);
#define BOULDER_STEP_LENGTH 0xBC0
#define BOULDER_PIECE_FRAMES 48
// (frames after it burst before it rolls again from its spot, once the spot is off screen);
#define BOULDER_AGAIN 120
static const u16 sBoulderRamp[4][2] = { { 0x2F, 0x200 }, { 0x40, 0x300 }, { 0x61, 0x400 }, { 0x61, 0x400 } };

// (the rows down from its middle to the first with ground under x, 6 at most);
static u8 GroundRows(struct Object *obj, s32 x) {
    s32 y = obj->base.y;
    u8 r;

    if (x < gCurLevelInfo[obj->base.unk56].levelMinPosition.x || x > gCurLevelInfo[obj->base.unk56].levelMaxPosition.x) return 0;
    for (r = 0; r < 6 && y <= gCurLevelInfo[obj->base.unk56].levelMaxPosition.y; r++, y += 0x1000)
        if (NidlIsFloor(obj, x, y)) return r;
    return r;
}

/* (-1 or 1 the side whose ground is lower, 0 flat: looked at 16 pixels either side, inside its round, so a wall it touches isn't
 * taken for ground higher up, and it rolls on into it); */
#define BOULDER_PROBE 16
static s8 Downhill(struct Object *obj) {
    u8 left = GroundRows(obj, obj->base.x - (BOULDER_PROBE << 8)), right = GroundRows(obj, obj->base.x + (BOULDER_PROBE << 8));

    return left > right ? -1 : right > left ? 1 : 0;
}

static void BoulderTurn(struct Object *obj, struct SqueakBoulder *b) {
    const struct SqueakAnim *a = &gSqueakData.enemies[b->spr.look].anim[BOULDER_ROLL_ANIM];
    u32 step = b->rolled / BOULDER_STEP_LENGTH % BOULDER_STEPS;

    // (animation 3's steps turn it the DS's way, drawn as KatAM draws the gimmicks: anticlockwise; rolling right, clockwise: backwards);
    if (b->way > 0) step = (BOULDER_STEPS - step) % BOULDER_STEPS;
    obj->unk83 = SQUEAK_HURT_VARIANTS + a->step[step].cell;
}

/* BoulderBreak(); The star blocks in front of it, across its height, broken (their records: sub_08001408): the block groups nothing
 * else sets off, KatAM's star blocks in the converter (KatAMExpansionSqueakRooms.cs' "loose" groups), which on the DS the boulder
 * breaks as it runs into them (4-3-2's wall, 4-6-7's floors over its shaft; the owner: "Destroyed tiles by boulders are still
 * walkable": the boulder burst on them and they stayed); */
#define SQUEAK_STAR_BLOCK 0xF0      // (KatAMExpansionSqueakRooms.cs' KatAMStarBlock);
static void BoulderBreak(struct Object *obj, s8 way) {
    u8 p = obj->base.unk56;
    s32 cx = ((obj->base.x >> 8) + way * (BOULDER_RADIUS + 4)) >> 4, cy;
    s32 y0 = ((obj->base.y >> 8) - BOULDER_RADIUS + 2) >> 4, y1 = ((obj->base.y >> 8) + BOULDER_RADIUS - 2) >> 4;
    const u8 *record;

    if (cx < 0 || way == 0) return;
    for (cy = y0 < 0 ? 0 : y0; cy <= y1; cy++)
        if (GetCollisionTile(p, cx, cy) == SQUEAK_STAR_BLOCK && (record = CellRecord(p, cx, cy)) != NULL)
            sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
}

/* BoulderBreakUnder(); The loose groups' thin floors its round overlaps, from its middle down to under it, broken (their records:
 * sub_08001408): KatAMExpansionSqueakRooms.cs keeps them thin floors with a record, as the DS's boulders break the floors they fall on
 * (8-4-4's ledges in the dark star's shaft, room 0x5DE: the owner, "Boulders pass through the platforms"; KatAM's terrain, which
 * tests its middle, let one by a ledge's end fall past it, half over it), and each one's top, drawn in the open cell over it. Other
 * thin floors have no record; star blocks under it stay for Kirby (2-4-2's and 8-2-4's sit in pockets till their floor goes); */
static bool32 BoulderThin(u8 c) {
    return c == 0x0E || c == 0x0F || (c >= 0x10 && c <= 0x1B);   // (KatAM's thin floors, dropped through or not);
}

static void BoulderBreakUnder(struct Object *obj) {
    u8 p = obj->base.unk56;
    s32 x0 = ((obj->base.x >> 8) - BOULDER_RADIUS + 4) >> 4, x1 = ((obj->base.x >> 8) + BOULDER_RADIUS - 4) >> 4;
    s32 y0 = (obj->base.y >> 8) >> 4, y1 = ((obj->base.y >> 8) + BOULDER_RADIUS + 2) >> 4, cx, cy;
    const u8 *record;

    if (y0 < 0) y0 = 0;
    if (x0 < 0) x0 = 0;
    for (cy = y0; cy <= y1; cy++)
        for (cx = x0; cx <= x1; cx++)
            if (BoulderThin(GetCollisionTile(p, cx, cy)) && (record = CellRecord(p, cx, cy)) != NULL) {
                sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
                // (the ledge's top, drawn in the open cell over it, with its own record: it goes too);
                if (cy > 0 && GetCollisionTile(p, cx, cy - 1) == 0 && (record = CellRecord(p, cx, cy - 1)) != NULL)
                    sub_08001408(p, (struct Unk_0888562C *)record, NULL, NULL);
            }
}

/* BoulderBoxTop(); Its terrain box's top kept inside the room: KatAM's terrain (ObjectMain's sub_0809D8C8) shifts a box whose top is
 * over the room's down into it before testing, and back after, so a ball resting by the room's top (0x451's, its shaft 56 pixels
 * high, the ball 58) was pushed out of the floor at the shifted spot each frame and rose (the owner: "Room 0x451 boulders move up
 * for whatever reason?"); */
static void BoulderBoxTop(struct Object *obj) {
    s32 over = gCurLevelInfo[obj->base.unk56].levelMinPosition.y - obj->base.y;
    s32 top = -BOULDER_RADIUS;

    if (over > top * 0x100) top = (over + 0xFF) >> 8;
    if (top > BOULDER_RADIUS) top = BOULDER_RADIUS;
    obj->base.unk3D = top;
}

// (the spot it starts at: InitObject's);
static s32 BoulderSpotX(struct Object *obj) { return obj->objTemplate->x * 0x100; }
static s32 BoulderSpotY(struct Object *obj) { return obj->objTemplate->y * 0x100; }

// (in the room: one over it, 4-6-7's in room 0x4C1, waits for its trigger, or the three would fall in at once);
static bool32 BoulderAtOnce(struct ObjectTemplate *template) {
    return !(template->unk14 & 0x30) || template->y >= 0;
}

// (its spot, with the ball's round, in sight of the camera);
#define BOULDER_SIGHT (BOULDER_RADIUS + 16)
static bool32 BoulderSpotSeen(struct Object *obj) {
    struct LevelInfo *level = &gCurLevelInfo[gLocalPlayerId];
    s32 x = (BoulderSpotX(obj) - level->viewportPosition.x) >> 8, y = (BoulderSpotY(obj) - level->viewportPosition.y) >> 8;

    return x > -BOULDER_SIGHT && x < DISPLAY_WIDTH + BOULDER_SIGHT && y > -BOULDER_SIGHT && y < DISPLAY_HEIGHT + BOULDER_SIGHT;
}

/* (the ball in sight of the camera: its quakes, sound and puff only then; KatAM's shake and object sounds take the whole room, and one
 * rolling out of sight, from the start now, would rumble on wherever Kirby is); */
static bool32 BoulderSeen(struct Object *obj) {
    struct LevelInfo *level = &gCurLevelInfo[gLocalPlayerId];
    s32 x = (obj->base.x - level->viewportPosition.x) >> 8, y = (obj->base.y - level->viewportPosition.y) >> 8;

    return obj->base.roomId == gKirbys[gLocalPlayerId].base.roomId && x > -BOULDER_SIGHT && x < DISPLAY_WIDTH + BOULDER_SIGHT
           && y > -BOULDER_SIGHT && y < DISPLAY_HEIGHT + BOULDER_SIGHT;
}

static void BoulderStart(struct Object *obj, struct SqueakBoulder *b) {
    b->stuck = 0;
    b->way = 0;
    b->rolled = 0;
    b->timer = 0;
    b->air = 0;
    b->state = BOULDER_WAIT;
    if (BoulderAtOnce(obj->objTemplate)) {
        b->state = BOULDER_ROLL;
        obj->base.flags &= ~(0x800 | 0x100);
    }
    BoulderBoxTop(obj);
    BoulderTurn(obj, b);
}

/* BoulderAgain(); Back at its spot, as it started (the owner: "Boulders should be moving always, not only when Kirby passes a certain
 * part of the map": after it burst, the next one comes, out of sight; the same object, so a room never has more than its own); */
static void BoulderAgain(struct Object *obj, struct SqueakBoulder *b) {
    obj->base.x = BoulderSpotX(obj);
    obj->base.y = BoulderSpotY(obj);
    obj->base.xspeed = obj->base.yspeed = 0;
    obj->base.flags &= ~0x400;
    obj->base.flags |= 0x800 | 0x100;
    b->spr.unseen = FALSE;
    BoulderStart(obj, b);
}

static void SqueakBoulderMain(struct Object *obj) {
    struct SqueakBoulder *b = (struct SqueakBoulder *)obj;
    u16 frames = sBoulderRamp[obj->objTemplate->unk14 >> 6 & 3][0], top = sBoulderRamp[obj->objTemplate->unk14 >> 6 & 3][1];
    u8 kind;
    s8 slope;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    kind = TakeMail(SlotOf(&obj->base), b->index);
    obj->base.unk68 &= ~(7 | 0x80);
    switch (b->state) {
    case BOULDER_WAIT:
        if (kind == 0 || kind > MESSAGE_AREA + 1) break;
        b->state = BOULDER_ROLL;
        b->timer = 0;
        obj->base.flags &= ~(0x800 | 0x100);
        break;
    case BOULDER_ROLL:
        obj->base.unk68 |= 3 | 0x80;
        BoulderBoxTop(obj);
        // (fallen out of the room: gone, to come again);
        if (obj->base.y > gCurLevelInfo[obj->base.unk56].levelMaxPosition.y + (BOULDER_RADIUS * 2 << 8)) {
            obj->base.flags |= 0x400 | 0x800 | 0x100;
            obj->base.xspeed = obj->base.yspeed = 0;
            b->state = BOULDER_GONE;
            b->timer = 0;
            break;
        }
        // (rolling and not getting anywhere: x where it was before its last move, unk48);
        if (obj->base.xspeed != 0 && obj->base.x == obj->base.unk48) {
            if (b->stuck < 0xFF) b->stuck++;
        } else b->stuck = 0;
        // (on a wall it ran into, or wedged: it breaks);
        if (obj->base.xspeed != 0 && ((obj->base.unk62 & 3) || b->stuck >= BOULDER_STUCK_FRAMES)) {
            BoulderBreak(obj, b->way);
            if (BoulderSeen(obj)) {
                PlaySfx(&obj->base, SQUEAK_SE(0x4F)); // (the DS's 0x4F);
                RequestScreenShake(BOULDER_BURST_SHAKE, &obj->base);
                CreateEffectObject(&obj->base, 0, 0x292, 0);
            }
            GimmickPlay(obj, &b->spr, BOULDER_PIECE_ANIM);
            obj->base.flags |= 0x100;
            obj->base.xspeed = -b->way * 0x100;
            obj->base.yspeed = 0x300;
            b->state = BOULDER_PIECE;
            b->timer = 0;
            break;
        }
        BoulderBreakUnder(obj);
        if (!(obj->base.unk62 & 4)) {
            obj->base.yspeed -= BOULDER_GRAVITY;
            if (obj->base.yspeed < -BOULDER_TOP_FALL) obj->base.yspeed = -BOULDER_TOP_FALL;
            if (b->air < 0xFF) b->air++;
        } else {
            // (landed after a fall: a quake);
            if (b->air >= BOULDER_FALL_FRAMES && BoulderSeen(obj)) RequestScreenShake(BOULDER_LAND_SHAKE, &obj->base);
            b->air = 0;
            // (on flat ground it keeps the way it went; one that hasn't gone yet stays, as the DS's body at rest: 2-4-2's in their pockets);
            if ((slope = Downhill(obj)) != 0) b->way = slope;
            if (b->way != 0 && b->timer < frames) b->timer++;
        }
        obj->base.xspeed = b->way * (s32)(top * b->timer / frames);
        // (on the ground pressed down as far as it goes across, so it keeps to a slope going down: the terrain lifts it back);
        if (obj->base.unk62 & 4) obj->base.yspeed = -(top * b->timer / frames) - BOULDER_GRAVITY;
        b->rolled += obj->base.xspeed < 0 ? -obj->base.xspeed : obj->base.xspeed;
        BoulderTurn(obj, b);
        break;
    case BOULDER_PIECE:
        GimmickAnimate(obj, &b->spr);
        obj->base.yspeed -= BOULDER_GRAVITY;
        if (++b->timer < BOULDER_PIECE_FRAMES) break;
        obj->base.flags |= 0x400 | 0x800;
        obj->base.xspeed = obj->base.yspeed = 0;
        b->state = BOULDER_GONE;
        b->timer = 0;
        break;
    case BOULDER_GONE:
        if (b->timer < BOULDER_AGAIN) b->timer++;
        else if (!BoulderSpotSeen(obj)) BoulderAgain(obj, b);
        break;
    }
}

static void *SqueakCreateBoulder(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakBoulder), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakBoulder *b = TaskGetStructPtr(task);
    struct Object *obj = &b->obj;

    InitObject(obj, template, playerId);
    b->index = template->unk12;
    GimmickInit(obj, &b->spr, SQUEAK_BOULDER);
    obj->base.unk5C |= 0x20;
    ObjectSetBounds(&obj->base, -BOULDER_RADIUS, -BOULDER_RADIUS, BOULDER_RADIUS, BOULDER_RADIUS + 2);
    sub_0803E2B0(&obj->base, -BOULDER_RADIUS + 2, -BOULDER_RADIUS + 2, BOULDER_RADIUS - 2, BOULDER_RADIUS);
    BoulderStart(obj, b);
    obj->unk78 = SqueakBoulderMain;
    return obj;
}

/* The candles (gimmick 0xA, ctor 0x022237A4, vtable 0x022297E8; yakumono/candle, its look the parameter's low 4 bits, 0x02227D9C: one,
 * animation 0 lit, its flame flickering, 1 out): 4-3-7's, 4-3-8's and 8-1-6's. Its box ±0.5 cells across, 1.5 up from
 * its spot. A burning attack on it (the message's flags 0x901, 0x022236A0) lights it (state 1) for the parameter's bits 4-15 frames
 * (400-540 in the rooms; again while lit: as long again), a blowing one (flag 2) puts it out with a puff; out (0x02223514), once none of
 * the room's is lit, the far view's light dims (CandleLight()). Here: lit by an attack of a Kirby with Fire or Burning (his own, or
 * one he let go: its parent), or with NiDL's Light (its flash, with the NiDL ROM: the owner, "the light ability should light up Squeak
 * Squad sections that require the candle if NiDL expansion is present"), for its frames, then out (or put out by an Ice Kirby's
 * attack, as the DS's blowing one); lit, it isn't culled off screen
 * (the DS's candles count down wherever the camera is), so the room's light follows it; */
struct SqueakCandle {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u16 timer;
};
#define CANDLE_LIT_ANIM 0
#define CANDLE_OUT_ANIM 1

static void SqueakCandleMain(struct Object *obj) {
    struct SqueakCandle *c = (struct SqueakCandle *)obj;
    struct ObjectBase *by = obj->base.unk6C;
    struct Kirby *k;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    GimmickAnimate(obj, &c->spr);
    if (Struck(obj) && (k = AttackKirby(by)) != NULL) {
        u8 ability = k->ability & NIDL_ABILITY_MASK;

        if (ability == KIRBY_ABILITY_FIRE || ability == KIRBY_ABILITY_BURNING || ability == NIDL_ABILITY_LIGHT) {
            if (c->timer == 0) {
                GimmickPlay(obj, &c->spr, CANDLE_LIT_ANIM);
                PlaySfx(&obj->base, SE_ABILITY_FIRE_ATTACK);
                obj->base.flags |= 0x2000000;
            }
            c->timer = obj->objTemplate->unk14 >> 4;
        /* (lit, an Ice Kirby's attack puts it out, as the DS's blowing one (flag 2) does: the owner, "Ice abilities can put out fire
         * objects in the original Squeak Squad"); */
        } else if (ability == KIRBY_ABILITY_ICE && c->timer > 1) {
            PlaySfx(&obj->base, SE_ABILITY_ICE_ATTACK);
            c->timer = 1;
        }
    }
    if (c->timer != 0 && --c->timer == 0) {
        GimmickPlay(obj, &c->spr, CANDLE_OUT_ANIM);
        obj->base.flags &= ~0x2000000;
    }
}

// CandlesLit(); The room's candles lit (CandleLight());
u8 CandlesLit(u16 room) {
    struct Task *t = &gTasks[0];
    u8 n, count = 0;

    FOR_EACH_TASK(t, n) {
        struct Object *other;

        other = TaskGetStructPtr(t);
        if (other->base.header.kind != 1 || other->unk78 != SqueakCandleMain) continue;
        if (other->base.roomId == room && ((struct SqueakCandle *)other)->timer != 0) count++;
    }
    return count;
}

static void *SqueakCreateCandle(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakCandle), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakCandle *c = TaskGetStructPtr(task);
    struct Object *obj = &c->obj;

    InitObject(obj, template, playerId);
    HolderInit(obj, &c->spr, SQUEAK_CANDLE, -8, -24, 8, 0);
    c->timer = 0;
    GimmickPlay(obj, &c->spr, CANDLE_OUT_ANIM);
    obj->unk78 = SqueakCandleMain;
    return obj;
}

// SqueakGimmickAnim(); A gimmick's look and cell as squeak.c's SqueakAnimFor() draws it (0: the object isn't one);
u32 SqueakGimmickAnim(struct Object *obj) {
    if (obj->type != OBJ_HAMMER_PEG) return 0;
    if (obj->objTemplate->unk11 == SQUEAK_SWITCH_OBJECT)
        return gSqueakData.enemies[SQUEAK_SWITCH].animId | (SQUEAK_HURT_VARIANTS + (obj->unk83 & 1)) << 16;
    if (obj->objTemplate->unk11 >= SQUEAK_FLAME_OBJECT && obj->objTemplate->unk11 <= SQUEAK_SHUTTER_OBJECT) {
        GimmickVram(obj, &((struct SqueakGimmickObject *)obj)->spr);
        return gSqueakData.enemies[((struct SqueakGimmickObject *)obj)->spr.look].animId | obj->unk83 << 16;
    }
    return 0;
}

// SqueakCreateSwitch(); Object 0x8D's spawn: a Squeak Squad gimmick by its template's unk11, else KatAM's hammer peg;
void *SqueakCreateSwitch(struct ObjectTemplate *template, u8 playerId) {
    switch (template->unk11) {
    case SQUEAK_SWITCH_OBJECT: return SqueakCreateButton(template, playerId);
    case SQUEAK_SHUTTER_OBJECT: return SqueakCreateShutter(template, playerId);
    case SQUEAK_FIRE_OBJECT: return SqueakCreateFire(template, playerId);
    case SQUEAK_GRASS_OBJECT: return SqueakCreateGrass(template, playerId);
    case SQUEAK_BARREL_OBJECT: return SqueakCreateBarrel(template, playerId);
    case SQUEAK_BLADES_OBJECT: return SqueakCreateBlades(template, playerId);
    case SQUEAK_FLAME_OBJECT: return SqueakCreateFlame(template, playerId);
    case SQUEAK_ICICLE_OBJECT: return SqueakCreateIcicle(template, playerId);
    case SQUEAK_ROCK_OBJECT: return SqueakCreateRock(template, playerId);
    case SQUEAK_PLATFORM_OBJECT: return SqueakCreatePlatform(template, playerId);
    case SQUEAK_CLOUD_OBJECT: return SqueakCreateCloud(template, playerId);
    case SQUEAK_ROPE_OBJECT: return SqueakCreateRope(template, playerId);
    case SQUEAK_BOULDER_OBJECT: return SqueakCreateBoulder(template, playerId);
    case SQUEAK_CANDLE_OBJECT: return SqueakCreateCandle(template, playerId);
    case SQUEAK_PEDESTAL_OBJECT: return SqueakCreatePedestal(template, playerId);
    }
    return gSqueakSwitch.create(template, playerId);
}
