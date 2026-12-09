/* Shake; One screen shake for KatAM's, NiDL's and Squeak Squad's rooms: ExpansionScreenShake() below; */
#include "global.h"
#include "data.h"
#include "functions.h"
#include "main.h"
#include "task.h"

/* ExpansionScreenShake(); RequestScreenShake, every shake of KatAM's, NiDL's and Squeak Squad's (detoured by
 * KatAMExpansionRooms.cs' ScreenShakeDetour()), all by the same rules (the owner: "rework the way the screenshake works, it's too
 * inconsistent across the board in KatAM, NiDL, and SS. Make a screenshake system that is consistent across all versions"):
 * - KatAM's levels for all: 1 a short shake (14 frames), 2 a middling one (18), 3 a big one (24), 4-6 one that goes on till it's
 *   stopped (sub_080700D8); NiDL's and Squeak Squad's quakes are given the level of their length (nidl_boss.c, squeak/logic.c);
 * - a shake asked for while one as strong or stronger is going in its room is that one: KatAM's restarted it at each request, so
 *   the same blow shook for as long as it was repeated (a thing landing every few frames, a slide through a wall of blocks: the
 *   owner, "Room 0x4A0 do down and B on the star blocks [...] the huge screen vibration bug"); a stronger one takes over;
 * - a block an attack breaks (sub_08036CBC) shakes the screen when the attack is a heavy one (its unk68's 0x10000000: an ability
 *   Kirby's slide): KatAM's lightest (1) in every room, as above; */
#define SHAKE_HEAVY_HIT 0x10000000
#define SHAKE_ON 0x100
#define SHAKE_TIMED_MOST 3
struct ExpansionShake {
    void (*original)(u16, struct ObjectBase *);
};
struct ExpansionShakeSlot {
    u16 flags;
    u16 roomId;
    s16 timer;
    u8 level;
};

const struct ExpansionShake gExpansionShake = { NULL };
// Room for the trampoline KatAMExpansionRooms.cs writes;
const u32 gExpansionShakeTrampoline[8] = { 0 };

void ExpansionScreenShake(u16 level, struct ObjectBase *obj) {
    u8 strength;

    if (obj == NULL) return;
    if (obj->header.kind == 2 && (obj->unk68 & SHAKE_HEAVY_HIT)) level = (level & ~0xFF) | 1;
    strength = level & 0xFF;
    if (gUnk_03000518 != NULL) {
        const struct ExpansionShakeSlot *slot = TaskGetStructPtr(gUnk_03000518);
        u8 i;

        // (one going on: a timed one as strong or stronger, or the same lasting one);
        for (i = 0; i < 4; i++)
            if (slot[i].roomId == obj->roomId && (slot[i].flags & SHAKE_ON)
                && (strength <= SHAKE_TIMED_MOST ? slot[i].level >= strength : slot[i].level == strength)) return;
    }
    gExpansionShake.original(level, obj);
}

/* ExpansionShortShake(); A shake shorter than KatAM's shortest (1, 14 frames, 2 pixels up and down): its last `frames` frames, the
 * timer started that far on, for the DS's short quakes (Metal Kirby's steps, 5 frames each, 0x020CAFFC; KatAM's 14 every 30 frames
 * of his walk shook nearly half the time, the owner: "When walking with metal, the screen vibrates like crazy at times"); none if
 * a shake is going on in its room already (that one as it is); */
#define SHAKE_SHORTEST 1
#define SHAKE_SHORTEST_FRAMES 14
void ExpansionShortShake(u8 frames, struct ObjectBase *obj) {
    struct ExpansionShakeSlot *slot;
    u8 i;

    if (obj == NULL || gUnk_03000518 == NULL || frames >= SHAKE_SHORTEST_FRAMES) {
        ExpansionScreenShake(SHAKE_SHORTEST, obj);
        return;
    }
    slot = TaskGetStructPtr(gUnk_03000518);
    for (i = 0; i < 4; i++)
        if (slot[i].roomId == obj->roomId && (slot[i].flags & SHAKE_ON)) return;
    ExpansionScreenShake(SHAKE_SHORTEST, obj);
    for (i = 0; i < 4; i++)
        if (slot[i].roomId == obj->roomId && (slot[i].flags & SHAKE_ON) && slot[i].level == SHAKE_SHORTEST && slot[i].timer == 0) {
            slot[i].timer = SHAKE_SHORTEST_FRAMES - frames;
            return;
        }
}
