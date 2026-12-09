/* Arena; NiDL's mini-boss fights keep Kirby on their screen: the camera stops scrolling there and the screen's edges are walls.
 * KatAM's arenas are rooms a screen big, so its mini-bosses do neither, and NiDL's are open. KatAMExpansionRooms.cs puts one of
 * these before every mini-boss in a NiDL room (behavior NIDL_ARENA << 4, the fight's screen as its template's area, as the
 * mini-boss's): unseen and untouchable, once a Kirby is on that screen (a Squeak Squad stage's mini-boss's: and sees its spot,
 * ARENA_SIGHT) while a mini-boss (types 0x38-0x52, KatAM's or ported) is
 * alive in the room, it holds the camera there as KatAM's scroll locks do (scroll_lock.c, type 0x77: sub_0811C7D0 and sub_0811C8BC,
 * which eases the camera in) and keeps every Kirby in the room on it, until none is left; then it gives the camera back
 * (ScrollLockDestroy) and goes away. Its graphics are Broom Hatter's (never shown).
 * The doors of its fight (its screen, and the cells Kirby goes to from it within ARENA_REACH cells across, ARENA_REACH_Y up or
 * down: KatAMExpansionRooms.cs, ArenaCells()) are built shut (BuildSolidity()): their cells
 * aren't doors (air, water), only their door records (kind 3, KatAM's door collision 0xFF, 0xFD in water) say they are, and their
 * mirrors (subtype 1) hide with them, as KatAM's hidden mirrors do. Once no mini-boss is alive in the room, it opens them: each
 * door record there whose cell has no other record (secret doors' blocks, Mirras' cells) gets its collision; so they show only
 * once the fight is won, whenever Kirby comes in (shut once it began, they showed in a long room before it came on screen).
 * A boss can make its screen sink (ArenaSink(): the Power Orb's, NiDL's fall through space), the camera with it, and hold the camera
 * under it before its fight (ArenaRise(): the Power Orb's intro, its screen rising from the room's bottom), or move it anywhere every
 * frame (ArenaScroll(): Heavy Mole's, NiDL's screen scrolling with it, Kirby pushed along 9.5 inside its sides). One whose template's
 * subtype2 is 1 (King Dedede's) takes Kirby dropping in from above its screen, as NiDL's: from the first frame he's in the room over
 * it, its lock rides above its screen, its x the screen's, its top DROP_VIEW above Kirby (never back up, never above the room's
 * top) until it's down on the screen, as NiDL's camera follows him down (traced in NiDL: 2.5 pixels a frame, his fall, from 8 to
 * 168). One whose subtype2 is 2 is in a screen's room, where NiDL's camera never moves (8, 8; KatAM's room is taller, padded below,
 * and its camera went down 16 with Kirby: Meta Knight's at 24): it holds the camera on its screen whenever a Kirby is in the room,
 * right on it (not easing there), before the fight, through it and after it (its walls only while it's on). One whose subtype2 is 3
 * waits for its boss (Kracko's, at its tower's top: its fight starts at the bottom, its eye chasing Kirby up, the camera following
 * him, as NiDL's) to say the camera locks there (ArenaGo(): NiDL's lock as its camera comes near the top), a Kirby on its screen;
 * once locked, it holds the camera there after the fight too, while a Kirby is on its screen (NiDL's lock is the room's camera's, not
 * its boss's; the tower's top is solid, so none falls off it), and gives it back for good once none is (put elsewhere in the room); */
#include "../nidl.h"
#include "constants/object_types.h"
#include "../tasks.h"

void sub_08088640(struct Kirby *, u8, u16);
void sub_08055D9C(struct Kirby *);

/* The camera's bounds (unk_S32Vec2_7C, unk_S32Vec2_84) are what it may show: the arena's area, the screen, so the camera stays put
 * (as KatAM's scroll locks, 15 x 10 cells); Kirby's (unkA0-unkAC) are that and 39 pixels more below (the room's own: 8, 8,
 * width - 8, height - 1), so he falls off its pits. Kirby stays 8 pixels inside its sides; */
#define BELOW 39
#define WALL 8
#define ARENA_REACH 4
#define ARENA_REACH_Y 2
#define DROP_VIEW (80 << 8)
#define ROOM_TOP (8 << 8)
#define ONE_SCREEN 2
#define BOSS_LOCKS 3
/* (a Squeak Squad mid-boss's in a stage's room, its template's unk14 ARENA_SIGHT (KatAMExpansionSqueakRooms.cs, SqueakObjects()):
 * its fight starts once a Kirby on its screen sees its spot, nothing solid between them (KatAM's solid 0x0D, the fuses 0x22-0x27,
 * unbroken blocks: SightBlocked()), looked at every SIGHT_STEP pixels from SIGHT_UP over each; its screen, the DS's camera's, takes
 * in the caves, shafts and water under its floor too (3-2-4's channel, under a solid floor: the lock held Kirby swimming there,
 * walled in, the mid-boss out of reach; the owner: "I'm away from the Minibosses area but the camera locked onto him and now I'm
 * trapped"); */
#define ARENA_SIGHT 1
#define SIGHT_STEP 8
#define SIGHT_UP 4

struct Arena {
    struct NidlObject n;
    bool8 active;
    u8 locked;          // The players whose camera it holds (bit per player);
    bool8 opened;       // It opened the doors (once);
    bool8 held;         // Its boss holds the lock off its screen (ArenaRise());
    bool8 go;           // Its boss let it lock the camera (subtype2 BOSS_LOCKS: ArenaGo());
    bool8 boss;         // Its fight is a boss's (NidlIsBoss(), MinibossAlive()): the camera stays on its screen after it;
    u8 back;            // The players beaten in its room, their camera put right on it once they're back (bit per player);
    s16 wall;           // How far inside its sides Kirby is kept (8.8, ArenaScroll(); 0: WALL);
    struct S32Vec2 saved7C, saved84;
    s32 savedA0, savedA4, savedA8, savedAC;
    s32 sink;           // How far its screen has sunk (8.8, ArenaSink());
    s32 lockedTop;      // The top it last held the cameras at (a sinking boss moves `sink` after it, the frame it's beaten too);
    s32 rise;           // How far above its screen the lock is while Kirby drops in (8.8, subtype2 1); under it (negative), its boss's
                        // (ArenaRise());
    s32 scroll;         // How far right its screen has scrolled (8.8, ArenaScroll());
};

// The camera's bounds: its template's area (Kirby's, BELOW more);
#define ARENA_LEFT(a) (((a->n.obj.objTemplate->x + a->n.obj.objTemplate->unk1A) << 8) + a->scroll)
#define SCREEN_TOP(a) (((a->n.obj.objTemplate->y + a->n.obj.objTemplate->unk1C) << 8) + a->sink)
#define ARENA_TOP(a) (SCREEN_TOP(a) - a->rise)
#define ARENA_RIGHT(a) (((a->n.obj.objTemplate->x + a->n.obj.objTemplate->unk1A + a->n.obj.objTemplate->unk1E) << 8) + a->scroll)
#define ARENA_BOTTOM(a) (((a->n.obj.objTemplate->y + a->n.obj.objTemplate->unk1C + a->n.obj.objTemplate->unk20) << 8) + a->sink - a->rise)

typedef char ArenaFits[sizeof(struct Arena) <= NIDL_OBJECT_SIZE ? 1 : -1];

// OpenDoors(); The doors of the fight (ArenaCells()' box: those outside its cells weren't shut), for the room's player: their
// records' collision, where their cell has no other record (the special records, levelInfo->unk1E0: kind, collision, x, y, length);
static void OpenDoors(struct Arena *a) {
    const struct ObjectTemplate *area = a->n.obj.objTemplate;
    u8 player = a->n.obj.base.unk56;
    s32 left = ((area->x + area->unk1A) >> 4) - ARENA_REACH, top = ((area->y + area->unk1C) >> 4) - ARENA_REACH_Y;
    s32 right = ((area->x + area->unk1A + area->unk1E - 1) >> 4) + ARENA_REACH, bottom = ((area->y + area->unk1C + area->unk20 - 1) >> 4) + ARENA_REACH_Y;
    const u8 *record, *other;

    for (record = (const u8 *)gCurLevelInfo[player].unk1E0.pat1; record[4] != 0; record += record[4]) {
        if (record[0] != 3 || record[2] < left || record[2] > right || record[3] < top || record[3] > bottom) continue;
        for (other = (const u8 *)gCurLevelInfo[player].unk1E0.pat1; other[4] != 0; other += other[4])
            if (other != record && other[2] == record[2] && other[3] == record[3]) break;
        if (other[4] == 0 && GetCollisionTile(player, record[2], record[3]) != record[1]) sub_0800255C(player, record[2], record[3], record[1]);
    }
}

// MinibossAlive(); A mini-boss with HP left in the room, found walking the task list (objects are ObjectBase kind 1, InitObject);
static bool8 MinibossAlive(struct Object *arena) {
    struct Task *t = &gTasks[0];
    u8 n;
    struct Object *other;

    FOR_EACH_OBJECT_IN(t, n, other, arena->base.roomId) {
        if (ObjType38To52(other) && other->unk80 > 0) {
            if (NidlIsBoss(other)) ((struct Arena *)arena)->boss = TRUE;
            return TRUE;
        }
    }
    return FALSE;
}

// SightBlocked(); A cell's collision that hides the fight (ARENA_SIGHT): solid, a fuse, a block not yet broken (0xF3, 0xF4 aren't);
static bool8 SightBlocked(u8 tile) {
    return tile == 0x0D || (tile >= 0x22 && tile <= 0x27) || (tile >= 0xF0 && tile <= 0xF5 && tile != 0xF3 && tile != 0xF4);
}

// SeesFight(); A Kirby sees its spot (its template's, where its mini-boss stands: ARENA_SIGHT), or it doesn't look;
static bool8 SeesFight(struct Arena *a, struct Kirby *kirby) {
    const struct ObjectTemplate *area = a->n.obj.objTemplate;
    s32 x0 = kirby->base.x >> 8, y0 = (kirby->base.y >> 8) - SIGHT_UP, dx, dy, ax, ay, steps, i, x, y;

    if (!(area->unk14 & ARENA_SIGHT)) return TRUE;
    dx = area->x - x0;
    dy = area->y - SIGHT_UP - y0;
    ax = dx < 0 ? -dx : dx;
    ay = dy < 0 ? -dy : dy;
    steps = (ax > ay ? ax : ay) / SIGHT_STEP + 1;
    for (i = 0; i <= steps; i++) {
        x = x0 + dx * i / steps;
        y = y0 + dy * i / steps;
        if (x >= 0 && y >= 0 && SightBlocked(GetCollisionTile(kirby->base.unk56, x >> 4, y >> 4))) return FALSE;
    }
    return TRUE;
}

// LockCamera(); sub_0811C7D0 without its flag 0x10 (which snaps the camera there), then sub_0811C8BC, the first time;
static void LockCamera(struct Arena *a, u8 i) {
    struct LevelInfo *l = &gCurLevelInfo[i];

    // (Kirby's own bounds keep him 8 inside them, sub_080037E8: a scrolling screen's wall more, ArenaScroll()'s);
    l->unk_S32Vec2_7C.x = ARENA_LEFT(a);
    l->unkA0 = ARENA_LEFT(a) + (a->wall ? a->wall - (WALL << 8) : 0);
    l->unk_S32Vec2_7C.y = l->unkA4 = a->lockedTop = ARENA_TOP(a);
    l->unk_S32Vec2_84.x = ARENA_RIGHT(a);
    l->unkA8 = ARENA_RIGHT(a) - (a->wall ? a->wall - (WALL << 8) : 0);
    l->unk_S32Vec2_84.y = ARENA_BOTTOM(a);
    l->unkAC = ARENA_BOTTOM(a) + (BELOW << 8);
    if (a->locked & (1 << i)) return;
    a->locked |= 1 << i;
    l->unk1EC = 0;
    if (ARENA_RIGHT(a) - ARENA_LEFT(a) >= 0xF000) {
        if (l->unk_S32Vec2_6C.x <= l->viewportPosition.x - 0x800) l->unk_S32Vec2_6C.x = l->viewportPosition.x - 0x800;
        if (l->unk_S32Vec2_74.x >= l->viewportPosition.x + 0xF800) l->unk_S32Vec2_74.x = l->viewportPosition.x + 0xF800;
    }
    if (ARENA_BOTTOM(a) - ARENA_TOP(a) >= 0xA000) {
        if (l->unk_S32Vec2_6C.y <= l->viewportPosition.y - 0x800) l->unk_S32Vec2_6C.y = l->viewportPosition.y - 0x800;
        if (l->unk_S32Vec2_74.y >= l->viewportPosition.y + 0xA800) l->unk_S32Vec2_74.y = l->viewportPosition.y + 0xA800;
    }
    if (l->unk90 <= l->viewportPosition.x - 0x800) l->unk90 = l->viewportPosition.x - 0x800;
    if (l->unk94 <= l->viewportPosition.y - 0x800) l->unk94 = l->viewportPosition.y - 0x800;
    if (l->unk98 >= l->viewportPosition.x + 0xF800) l->unk98 = l->viewportPosition.x + 0xF800;
    if (l->unk9C >= l->viewportPosition.y + 0xF800) l->unk9C = l->viewportPosition.y + 0xF800;
}

// HoldBounds(); A player's Kirby's bounds (unk90-unk9C, easing after unkA0-unkAC) right on the lock's (ArenaRise());
static void HoldBounds(u8 i) {
    struct LevelInfo *l = &gCurLevelInfo[i];

    l->unk90 = l->unkA0;
    l->unk94 = l->unkA4;
    l->unk98 = l->unkA8;
    l->unk9C = l->unkAC;
}

// SaveBounds(); The bounds UnlockCameras() gives back;
static void SaveBounds(struct Arena *a, struct LevelInfo *l) {
    a->saved7C = l->unk_S32Vec2_7C;
    a->saved84 = l->unk_S32Vec2_84;
    a->savedA0 = l->unkA0;
    a->savedA4 = l->unkA4;
    a->savedA8 = l->unkA8;
    a->savedAC = l->unkAC;
}

// UnlockCameras(); ScrollLockDestroy: the bounds from before, for the players whose camera it still holds;
static void UnlockCameras(struct Arena *a) {
    u8 i;

    for (i = 0; i < gNumKirbys; i++) {
        struct LevelInfo *l = &gCurLevelInfo[i];

        if (!(a->locked & (1 << i)) || l->unk_S32Vec2_7C.x != ARENA_LEFT(a) || l->unk_S32Vec2_7C.y != a->lockedTop) continue;
        l->unk_S32Vec2_7C = l->unk_S32Vec2_6C = a->saved7C;
        l->unk_S32Vec2_84 = l->unk_S32Vec2_74 = a->saved84;
        l->unkA0 = l->unk90 = a->savedA0;
        l->unkA4 = l->unk94 = a->savedA4;
        l->unkA8 = l->unk98 = a->savedA8;
        l->unkAC = l->unk9C = a->savedAC;
        l->unk1EC = 0;
    }
    a->locked = 0;
}

/* DropRise(); How far above its screen the lock rides for a Kirby dropping in over it (subtype2 1): its top DROP_VIEW above him;
 * -1: none dropping in (no Kirby in the room between its sides less than DROP_VIEW down on its screen); */
static s32 DropRise(struct Arena *a) {
    const struct ObjectTemplate *area = a->n.obj.objTemplate;
    s32 top = SCREEN_TOP(a), rise;
    u8 i;

    if (area->subtype2 != 1) return -1;
    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *kirby = &gKirbys[i];

        if (kirby->base.roomId != a->n.obj.base.roomId || kirby->base.x < ARENA_LEFT(a) || kirby->base.x > ARENA_RIGHT(a)) continue;
        rise = top - (kirby->base.y - DROP_VIEW);
        if (rise <= 0) continue;
        return rise > top - ROOM_TOP ? top - ROOM_TOP : rise;
    }
    return -1;
}

static void ArenaMain(struct Object *obj) {
    struct Arena *a = (struct Arena *)obj;
    const struct ObjectTemplate *area = obj->objTemplate;
    s32 left, right, rise;
    u8 i;

    obj->base.flags |= 0x200 | 0x400;
    obj->base.xspeed = obj->base.yspeed = 0;

    // (a screen's room: the cameras of the Kirbys in it on its screen, as NiDL's, fight or not);
    if (area->subtype2 == ONE_SCREEN) {
        for (i = 0; i < gNumKirbys; i++) {
            if (gKirbys[i].base.roomId != obj->base.roomId) continue;
            LockCamera(a, i);
            gCurLevelInfo[i].unk_S32Vec2_6C = gCurLevelInfo[i].unk_S32Vec2_7C;
            gCurLevelInfo[i].unk_S32Vec2_74 = gCurLevelInfo[i].unk_S32Vec2_84;
        }
    }
    // (one its boss locks: nothing till it says, while it's alive);
    if (area->subtype2 == BOSS_LOCKS && !a->go && MinibossAlive(obj)) return;
    // (a Kirby dropping in comes before the boss: KatAM makes it only near the camera; its boss's own lock, ArenaRise(), holds it);
    rise = a->held ? 0 : DropRise(a);
    if (rise <= 0 && !a->held && !MinibossAlive(obj)) {
        if (!a->opened) {
            a->opened = TRUE;
            OpenDoors(a);
        }
        // (a screen's room, or its boss's lock at its tower's top while a Kirby's on it: still held, the fight over);
        if (area->subtype2 == ONE_SCREEN) return;
        if (area->subtype2 == BOSS_LOCKS && a->active) {
            for (i = 0; i < gNumKirbys; i++)
                if (gKirbys[i].base.roomId == obj->base.roomId && Macro_08039430_2(&gKirbys[i].base, obj)) break;
            if (i < gNumKirbys) {
                for (i = 0; i < gNumKirbys; i++)
                    if (gKirbys[i].base.roomId == obj->base.roomId) LockCamera(a, i);
                return;
            }
        }
        if (a->active) {
            // (a boss's: the bounds it gives back are its screen's, the camera staying where the fight had it, as NiDL's (the room's,
            // 16 higher for KatAM's rows padded below, put it up there as Whispy Woods was beaten, and over the room's top where King
            // Dedede's lock had ridden as Kirby dropped in, Kirby held in the air under it, his shard's dance never ending, the
            // owner's); no door out of a boss's room, its shard the way out; Kracko's lets go once none is on its screen, as above);
            if (a->boss && area->subtype2 != BOSS_LOCKS) {
                a->rise = 0;
                for (i = 0; i < gNumKirbys; i++)
                    if ((a->locked & (1 << i)) && gKirbys[i].base.roomId == obj->base.roomId) LockCamera(a, i);
                SaveBounds(a, &gCurLevelInfo[obj->base.unk56]);
            }
            UnlockCameras(a);
            obj->base.flags |= 0x1000;
        }
        return;
    }
    if (!a->active) {
        struct LevelInfo *l = &gCurLevelInfo[obj->base.unk56];

        for (i = 0; i < 4; i++)
            if (gKirbys[i].base.roomId == obj->base.roomId && Macro_08039430_2(&gKirbys[i].base, obj) && SeesFight(a, &gKirbys[i]))
                a->active = TRUE;
        // (a Kirby dropping in over it, or its boss holding it: held from his first frame, the camera snapped to where NiDL's is as
        // he comes in);
        if (rise > 0 || a->held) {
            a->active = TRUE;
            if (rise > 0) a->rise = rise;
            for (i = 0; i < gNumKirbys; i++) {
                if (gKirbys[i].base.roomId != obj->base.roomId) continue;
                LockCamera(a, i);
                gCurLevelInfo[i].unk_S32Vec2_6C = gCurLevelInfo[i].unk_S32Vec2_7C;
                gCurLevelInfo[i].unk_S32Vec2_74 = gCurLevelInfo[i].unk_S32Vec2_84;
            }
        }
        if (!a->active) return;
        SaveBounds(a, l);
    }

    // (the lock comes down with the Kirby dropping in, never back up);
    if (!a->held && a->rise > 0) a->rise = rise >= 0 && rise < a->rise ? rise : rise < 0 ? 0 : a->rise;
    left = ARENA_LEFT(a) + (a->wall ? a->wall : WALL << 8);
    right = ARENA_RIGHT(a) - (a->wall ? a->wall : WALL << 8);
    for (i = 0; i < 4; i++) {
        struct Kirby *kirby = &gKirbys[i];

        if (kirby->base.roomId != obj->base.roomId) continue;
        if (i < gNumKirbys) {
            // (one beaten, brought back in the room (another Kirby in it: KatAM's respawn, sub_08055D9C, his level's bounds the
            // room's again): his lock forgotten till he's back, then his camera right on it, not easing back over the room's height
            // (Kracko's, a helper still up there: 56 below the tower's top for 900 frames, the owner's); still locked while he falls
            // beaten, the screen where the fight had it);
            if (kirby->stateFn == sub_08055D9C) {
                a->locked &= ~(1 << i);
                a->back |= 1 << i;
            } else {
                LockCamera(a, kirby->base.unk56);
                // (dropping in, the camera right on the lock as it comes down, as NiDL's on Kirby, not easing after it);
                if (a->rise || (a->back & (1 << i))) {
                    gCurLevelInfo[kirby->base.unk56].unk_S32Vec2_6C = gCurLevelInfo[kirby->base.unk56].unk_S32Vec2_7C;
                    gCurLevelInfo[kirby->base.unk56].unk_S32Vec2_74 = gCurLevelInfo[kirby->base.unk56].unk_S32Vec2_84;
                    if (a->held) HoldBounds(kirby->base.unk56);
                }
                a->back &= ~(1 << i);
            }
        }
        // (a scrolling screen, ArenaScroll(): Kirby a pixel or more behind its side, pushed against a wall, is crushed, as NiDL's;
        // KatAM's own crush, sub_0803FBB4);
        if (a->wall && kirby->hp > 0 && (kirby->base.x < left - 0x100 || kirby->base.x > right + 0x100)) {
            kirby->hp = 0;
            sub_08088640(kirby, 0x1C, 0x20);
        }
        if (kirby->base.x < left) {
            kirby->base.x = left;
            if (kirby->base.xspeed < 0) kirby->base.xspeed = 0;
        } else if (kirby->base.x > right) {
            kirby->base.x = right;
            if (kirby->base.xspeed > 0) kirby->base.xspeed = 0;
        }
    }
}

/* ArenaSink(); The arena in a boss's room sinks its screen to `sink` (8.8) below where it was, the cameras right on it that frame (as
 * NiDL's, the Power Orb's 8 + its sink: KatAM's own ease after the lock's would have them 2 frames late, its background a pixel off); */
void ArenaSink(struct Object *boss, s32 sink) {
    struct Task *t = &gTasks[0];
    u8 n, i;

    FOR_EACH_TASK(t, n) {
        struct Object *other;
        struct Arena *a;

        other = TaskGetStructPtr(t);
        if (other->base.header.kind != 1 || other->type != NIDL_TYPE || other->base.roomId != boss->base.roomId) continue;
        if (((struct NidlObject *)other)->enemy != NIDL_ARENA) continue;
        a = (struct Arena *)other;
        a->sink = sink;
        for (i = 0; i < gNumKirbys; i++) {
            if (!(a->locked & (1 << i))) continue;
            // (a Kirby gone from the room, a helper lost and back in another: its camera's that room's now; held here, KatAM's helper
            // AI looks there for a zone inside these bounds forever, sub_08010034; coming back, it's locked anew);
            if (gKirbys[i].base.roomId != boss->base.roomId) {
                a->locked &= ~(1 << i);
                continue;
            }
            LockCamera(a, i);
            gCurLevelInfo[i].unk_S32Vec2_6C = gCurLevelInfo[i].unk_S32Vec2_7C;
            gCurLevelInfo[i].unk_S32Vec2_74 = gCurLevelInfo[i].unk_S32Vec2_84;
        }
    }
}

/* ArenaRise(); The arena in a boss's room holds the cameras `below` (8.8) under its screen (0: on it, as it was), right on its lock,
 * at once, the Kirbys' bounds too (KatAM's own ease after the lock's, sub_080037E8 keeping Kirby inside them: the screen rising,
 * they'd push him down); back on its screen, those are the bounds it gives back once the fight's over (the camera staying there,
 * as with Kirby coming in on it); */
void ArenaRise(struct Object *boss, s32 below) {
    struct Task *t = &gTasks[0];
    u8 n, i;

    FOR_EACH_TASK(t, n) {
        struct Object *other;
        struct Arena *a;

        other = TaskGetStructPtr(t);
        if (other->base.header.kind != 1 || other->type != NIDL_TYPE || other->base.roomId != boss->base.roomId) continue;
        if (((struct NidlObject *)other)->enemy != NIDL_ARENA) continue;
        a = (struct Arena *)other;
        a->held = below != 0;
        a->rise = -below;
        if (!a->active) continue;
        for (i = 0; i < gNumKirbys; i++) {
            if (gKirbys[i].base.roomId != boss->base.roomId) continue;
            LockCamera(a, i);
            gCurLevelInfo[i].unk_S32Vec2_6C = gCurLevelInfo[i].unk_S32Vec2_7C;
            gCurLevelInfo[i].unk_S32Vec2_74 = gCurLevelInfo[i].unk_S32Vec2_84;
            HoldBounds(i);
        }
        if (!below) SaveBounds(a, &gCurLevelInfo[other->base.unk56]);
    }
}

/* ArenaScroll(); The arena in a boss's room moves its screen to `left`, `top` (8.8: Heavy Mole's, NiDL's screen scrolling with it,
 * bosses/heavy_mole.c), the cameras right on it that frame, the Kirbys' bounds too (KatAM's own ease after the lock's would leave them
 * behind it, sub_080037E8 pushing Kirby back), Kirby `wall` (8.8) inside its sides; */
void ArenaScroll(struct Object *boss, s32 left, s32 top, s32 wall) {
    struct Task *t = &gTasks[0];
    u8 n, i;

    FOR_EACH_TASK(t, n) {
        struct Object *other;
        struct Arena *a;

        other = TaskGetStructPtr(t);
        if (other->base.header.kind != 1 || other->type != NIDL_TYPE || other->base.roomId != boss->base.roomId) continue;
        if (((struct NidlObject *)other)->enemy != NIDL_ARENA) continue;
        a = (struct Arena *)other;
        a->scroll = left - ((other->objTemplate->x + other->objTemplate->unk1A) << 8);
        a->sink = top - ((other->objTemplate->y + other->objTemplate->unk1C) << 8);
        a->wall = wall;
        for (i = 0; i < gNumKirbys; i++) {
            if (!(a->locked & (1 << i))) continue;
            // (a Kirby gone from the room: as ArenaSink()'s);
            if (gKirbys[i].base.roomId != boss->base.roomId) {
                a->locked &= ~(1 << i);
                continue;
            }
            LockCamera(a, i);
            gCurLevelInfo[i].unk_S32Vec2_6C = gCurLevelInfo[i].unk_S32Vec2_7C;
            gCurLevelInfo[i].unk_S32Vec2_74 = gCurLevelInfo[i].unk_S32Vec2_84;
            HoldBounds(i);
        }
    }
}

// ArenaGo(); The arena in a boss's room (subtype2 BOSS_LOCKS) may lock the camera on its screen now, a Kirby on it;
void ArenaGo(struct Object *boss) {
    struct Task *t = &gTasks[0];
    u8 n;

    FOR_EACH_TASK(t, n) {
        struct Object *other;

        other = TaskGetStructPtr(t);
        if (other->base.header.kind != 1 || other->type != NIDL_TYPE || other->base.roomId != boss->base.roomId) continue;
        if (((struct NidlObject *)other)->enemy == NIDL_ARENA) ((struct Arena *)other)->go = TRUE;
    }
}

// ArenaStart(); Behavior start (also the engine's after a hit, which it never takes); never culled off the screen (sub_0803D6B4: 128
// pixels up or down, the Power Orb's screen above Kirby as he came in), as the bosses;
void ArenaStart(struct Object *obj) {
    ObjectSetFunc(obj, 0, ArenaMain);
    obj->kirbyAbility = 0;
    obj->base.flags |= 0x200 | 0x400 | 0x2000000;
}

// ArenaInit(); Where its template is;
void ArenaInit(struct NidlObject *n) {
    struct Arena *a = (struct Arena *)n;

    a->active = FALSE;
    a->locked = 0;
    a->opened = FALSE;
    a->sink = 0;
    a->lockedTop = 0;
    a->rise = 0;
    a->held = FALSE;
    a->go = FALSE;
    a->boss = FALSE;
    a->back = 0;
    a->scroll = 0;
    a->wall = 0;
}
