/* squeak/gimmicks.h: what the Squeak Squad room gimmicks' files share: squeak/logic.c (the room's task and the gimmicks it runs),
 * squeak/cells.c (its cells that change), squeak/props.c (the gimmicks with a look), squeak/platforms.c (the moving platforms and
 * thunder clouds) and squeak/pedestals.c (the ability room's pedestals).
 * Squeak Squad's room gimmicks (section 10 of a room's file, `yakumono`; "Squeak Squad Notes.md", "The gimmicks
 * talk to each other") in its rooms in KatAM (KatAMExpansionSqueakRooms.cs). On the DS a gimmick sends a message to others by their
 * index in the room's gimmick list (0x0221CE2C: the targets' indices, how many, the message's kind); each takes it or not by its
 * state (its vtable's slot 16) and acts on it (slot 17). Here:
 * • the messages are a byte per gimmick in each loaded room's slot (gCurLevelInfo[].unk65E: SqueakMailOf(), rooms.c), cleared
 *   when a room is loaded in it, the message's kind + 1 till its gimmick takes it: one sent to a gimmick not made yet (KatAM makes
 *   a room's objects as they come into view) waits for it (on the DS it's dropped: its gimmicks are made as the camera nears them);
 * • the gimmicks with no look (a trigger area 0x15, a delay relay 0x16, a switch block group 0x10) are run by a task of the room's
 *   (SqueakLogicMain(), made with the room: SqueakGimmicksLoaded()), from its list (gSqueakGimmickRooms, KatAMExpansionSqueakRooms.cs);
 * • the ones with a look are KatAM objects on the hammer peg's type (0x8D: its spawn is SqueakCreateGimmick, KatAMExpansionChests.cs'
 *   HookSqueakSwitches(); KatAM's own pegs made by the game's, gSqueakSwitch.create), told apart by their template's unk11: the small
 *   star switch (gimmick 0) and the shutters (gimmick 2); */
#ifndef GUARD_SQUEAK_GIMMICKS_H
#define GUARD_SQUEAK_GIMMICKS_H

#include "global.h"
#include "object.h"
#include "kirby.h"
#include "functions.h"
#include "task.h"
#include "data.h"
#include "level.h"
#include "gba/macro.h"
#include "constants/object_types.h"
#include "malloc_vram.h"
#include "constants/songs.h"
#include "code_0800E0E4.h"
#include "random.h"
#include "code_0806F780.h"
#include "constants/kirby.h"
#include "../abilities.h"
#include "../squeak.h"

/* The rooms' gimmick lists (KatAMExpansionSqueakRooms.cs, SqueakEntryList): per Squeak Squad room (from SQUEAK_FIRST_ROOM) its
 * list or NULL (no gimmick a task runs); a list is a count, then 24 bytes a gimmick: its type, its index in the room's list, its
 * spot (x, y: pixels, y down) and its parameters (the DS's table entry); */
struct SqueakGimmickEntry {
    u8 type;
    u8 index;
    u16 x;
    u16 y;
    u8 par[18];
};

struct SqueakGimmickList {
    u8 count;
    u8 unused[3];
    struct SqueakGimmickEntry entry[0];
};

#define CRUMBLES 8                  // (walk-once blocks breaking at once in a room);
#define BURNS 16                    // (cells burning at once in a room: a cannon shot through a column of ice, its spread);
#define FAR_VIEW_COLORS 128
#define RELAY_TARGETS 5
// (a message's kinds: a switch's 0, a trigger area's 2; a relay with its parameter's bit 7 takes kind 4 only, sending 2);
#define MESSAGE_SWITCH 0
#define MESSAGE_AREA 2
#define MESSAGE_EVENT 4

// SlotOf(); The room slot of the room an object is in (its player's level info's: KatAM's own objects look it up so);
#define SlotOf(base) (gCurLevelInfo[(base)->unk56].unk65E)

/* The room's task: the trigger areas (0x15), relays (0x16, 0x17), quake triggers (0x13), camera areas (0x14), effect emitters (0x19)
 * and switch block groups (0x10). Its ObjectBase is what KatAM's chain
 * breaker (sub_0800E0E4) reads of the object breaking a chain (its room, its player's level info) and whose spot it starts from; */
/* A cell breaking (squeak/cells.c's queue, CellQueueStart(): a walk-once block, Crumbles(); a cell Fire burns, Burns()): its cell, the
 * frames left before it goes, how many hidden cells under it go after it (a walk-once block's); */
struct SqueakCellBreak {
    u8 x, y, timer, left;
};

struct SqueakLogic {
    struct ObjectBase base;
    const struct SqueakGimmickList *list;
    u16 room;
    u8 slot;
    u8 generation;
    u8 inside[SQUEAK_MAIL_GIMMICKS];            // A trigger area: a body in it last frame;
    u8 relayKind[SQUEAK_MAIL_GIMMICKS];         // A relay: the kind it sends + 1 while it runs;
    s16 relayTimer[SQUEAK_MAIL_GIMMICKS][RELAY_TARGETS];
    u8 cameraArea[4];                           // Per Kirby, the camera area holding his view (its index + 1), 0 none;
    struct S32Vec2 cameraWas[4][2];             // and his view's bounds' targets before it (unk_S32Vec2_7C, unk_S32Vec2_84);
    u8 lightState;                              // The far view's light (gimmick 0x12, Light()): its state, its step shown, its
    u8 lightStep;                               // frames so far,
    u16 lightCount;
    u16 farView[FAR_VIEW_COLORS];               // and the far view's colors as loaded;
    u8 candleState;                             // The candles' light (CandleLight()): whether it has the far view's colors, whether a
    u8 candleLit;                               // candle was lit last frame, the fade's frames so far, from and to which light, and the
    u16 candleCount;                            // light shown (CANDLE_FULL full);
    u16 candleFrom, candleTo, candleLevel;
    struct SqueakCellBreak crumble[CRUMBLES];   // The walk-once blocks breaking (Crumbles());
    struct SqueakCellBreak burn[BURNS];         // The cells only Fire burns burning (Burns());
};

/* A gimmick's look (the shutters', the fire columns'): its graphics (SQUEAK_SHUTTER...), the DS animation playing, its step, the
 * frames left on it, whether it's over (a non-looping one holds its last step); right after its Object, as SqueakGimmickAnim()
 * reads it; */
struct SqueakGimmickSprite {
    u8 look;
    u8 anim;
    u8 step;
    u8 frames;
    bool8 ended;
    bool8 unseen;               // (hidden this frame for want of VRAM: GimmickVram(), shown again before its next step);
};

struct SqueakGimmickObject {
    struct Object obj;
    struct SqueakGimmickSprite spr;
};

// (the item holders' kind, KatAM's enemies' for the attacks to reach them: squeak/props.c's "The item holders");
#define HOLDER_KIND (1 | 0x80)

// squeak/logic.c: a gimmick's message taken (TakeMail()), and KatAM's shake for a quake's frames (QuakeShake());
u8 TakeMail(u8 slot, u8 index);
void QuakeShake(u16 frames, struct ObjectBase *by);
// squeak/cells.c: the room's currents, walk-once blocks and cells only Fire burns, each frame of the room's task;
void Currents(struct SqueakLogic *l, const struct SqueakGimmickEntry *e);
void Crumbles(struct SqueakLogic *l, const struct SqueakGimmickEntry *e);
void Burns(struct SqueakLogic *l, const struct SqueakGimmickEntry *e);
// squeak/props.c: the room's candles lit, a cell's record (the room's collision records), the looks' helpers, a holder struck;
u8 CandlesLit(u16 room);
const u8 *CellRecord(u8 p, u8 x, u8 y);
void GimmickPlay(struct Object *obj, struct SqueakGimmickSprite *spr, u8 anim);
void GimmickAnimate(struct Object *obj, struct SqueakGimmickSprite *spr);
void GimmickInit(struct Object *obj, struct SqueakGimmickSprite *spr, u8 look);
bool32 Struck(struct Object *obj);
// squeak/platforms.c: the Kirby behind an attack, and the platforms' and thunder clouds' spawns;
struct Kirby *AttackKirby(struct ObjectBase *by);
void *SqueakCreatePlatform(struct ObjectTemplate *template, u8 playerId);
void *SqueakCreateCloud(struct ObjectTemplate *template, u8 playerId);
// squeak/pedestals.c: the pedestals' spawn;
void *SqueakCreatePedestal(struct ObjectTemplate *template, u8 playerId);

#endif // GUARD_SQUEAK_GIMMICKS_H
