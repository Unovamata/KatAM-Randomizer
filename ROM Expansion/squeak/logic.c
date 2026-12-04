/* squeak/logic.c: the Squeak Squad rooms' gimmicks with no look, run by a task of the room's from its list (gSqueakGimmickRooms,
 * KatAMExpansionSqueakRooms.cs' SqueakEntryList): the messages between gimmicks, the trigger areas, relays, quake triggers,
 * camera areas, emitters, the far view's light, the switch block groups, the chases, the lairs' ways out, the fuse's wick and
 * the finale's ways on (squeak/gimmicks.h); */
#include "gimmicks.h"
#include "../tasks.h"

struct SqueakGimmickRooms {
    const struct SqueakGimmickList *const *list;
    u32 count;
};

const struct SqueakGimmickRooms gSqueakGimmickRooms = { NULL, 0 };

/* The chase rooms of KatAM's own (the randomizer's "Add Chase Sequences to KatAM", KatAMExpansionChases.cs's AddKatamChases()):
 * per room its gimmick list (its chase's wall and Squeaks), by its id; */
struct SqueakChaseRoom {
    u16 room;
    u16 unused;
    const struct SqueakGimmickList *list;
};

struct SqueakChaseRooms {
    const struct SqueakChaseRoom *rooms;
    u32 count;
};

const struct SqueakChaseRooms gSqueakChaseRooms = { NULL, 0 };

// ListOf(); A room's gimmick list (a Squeak Squad room's, a KatAM chase room's), NULL none;
static const struct SqueakGimmickList *ListOf(u16 roomId) {
    u32 i;

    if (roomId >= SQUEAK_FIRST_ROOM) return roomId - SQUEAK_FIRST_ROOM < gSqueakGimmickRooms.count ? gSqueakGimmickRooms.list[roomId - SQUEAK_FIRST_ROOM] : NULL;
    for (i = 0; i < gSqueakChaseRooms.count; i++)
        if (gSqueakChaseRooms.rooms[i].room == roomId) return gSqueakChaseRooms.rooms[i].list;
    return NULL;
}

/* ChaseKey(), SetChaseKey(); The chase on (its key, 0 none): kept in the rooms' mail slots' spare bytes (rooms.c's SqueakMailOf: not
 * saved, nothing else uses them), slot 0's and its complement in slot 1's (read as none if they don't match: what else uses that memory
 * while no room is loaded, the Collection Room); */
static u8 ChaseKey(void) {
    u8 key = SqueakMailOf(0)->unused;

    return (u8)~SqueakMailOf(1)->unused == key ? key : 0;
}

static void SetChaseKey(u8 key) {
    SqueakMailOf(0)->unused = key;
    SqueakMailOf(1)->unused = ~key;
}

/* SqueakChaseRoom(); The player's Kirby (player 0) going into a room (rooms.c's BigFillLevelInfo): a room of another chase's key (or
 * none) ends the chase on; */
void SqueakChaseRoom(u8 playerId, u16 roomId) {
    const struct SqueakGimmickList *list;
    u8 key = ChaseKey();

    if (playerId != 0 || key == 0) return;
    list = ListOf(roomId);
    if (list == NULL || list->unused[0] != key) SetChaseKey(0);
}

#define QUAKE_REACH 64
#define QUAKE_DONE 2
#define RANDOM_RELAY_TARGETS 8
#define EMITTER_WAIT 100
#define CHASE_NEAR 64               // (a chase's Squeak comes out once its spot is this near the screen, as KatAM's enemies as the camera nears them);
#define LAIR_EXIT_WAIT 30           // (the room's objects made by then: KatAM makes those on screen as the room comes up);
#define LAIR_EXIT_OPEN 0xFF
#define FAR_VIEW_FIRST 96           // (the far view's colors: KatAM's BG palettes 6-13, KatAMExpansionSqueakRooms.cs's SqueakBackground);
#define LIGHT_STEPS 16
#define LIGHT_DIM 16                // (the start: its colors at LIGHT_DIM / LIGHT_STEPS, the DS's, full: Light());
#define STREAKS_WAIT 10
#define STREAKS_NEAR 32

// SqueakSendMail(); A message of `kind` for gimmick `index` of the room in `slot` (it waits till that gimmick takes it);
void SqueakSendMail(u8 slot, u8 index, u8 kind) {
    if (index < SQUEAK_MAIL_GIMMICKS) SqueakMailOf(slot)->box[index] = kind + 1;
}

// TakeMail(); The message waiting for gimmick `index` (its kind + 1), taken; 0 none;
u8 TakeMail(u8 slot, u8 index) {
    struct SqueakMail *mail = SqueakMailOf(slot);
    u8 kind;

    if (index >= SQUEAK_MAIL_GIMMICKS) return 0;
    kind = mail->box[index];
    mail->box[index] = 0;
    return kind;
}

/* Inside(); A Kirby in the room touching a trigger area: its box from its spot, its parameter's low 7 bits blocks right, the next 7
 * down (0x0221E5A4: x 0 to w, y -h to 0, blocks of 16 pixels, in the DS's world, whose y goes up), against his own bounds
 * (unk3C..unk3F, pixels from his spot); */
static bool32 Inside(const struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u16 p = e->par[0] | e->par[1] << 8;
    s32 x0 = e->x, x1 = e->x + (p & 0x7F) * 16, y0 = e->y, y1 = e->y + (p >> 7 & 0x7F) * 16;
    u8 i;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *k = &gKirbys[i];
        s32 kx = k->base.x >> 8, ky = k->base.y >> 8;

        if (k->base.roomId != l->room) continue;
        if (kx + k->base.unk3E > x0 && kx + k->base.unk3C < x1 && ky + k->base.unk3F > y0 && ky + k->base.unk3D < y1) return TRUE;
    }
    return FALSE;
}

/* CameraArea(); A camera area (0x14, ctor 0x02224B88, vtable 0x02229A7C): its parameter's u16s at +0 its bounds (x0, y0, x1, y1, pixels),
 * its u16 at +8 its box (bits 0-6 blocks right, 7-13 down, as a trigger area's), bits 14-15 how many targets (indices from +0xA), +0xD
 * bit 0 that it holds the camera. A body moving into the box (0x02224AA0) sends its targets kind 2 and holds the camera's view inside
 * the bounds (one DS screen, 256 x 192, in nearly all of the 58: the goal games' and boss rooms' screens, 2-3-8's two). Here the
 * Kirby's view's bounds (KatAM eases his view to them: unk_S32Vec2_7C, unk_S32Vec2_84) are the area's, the GBA's smaller screen
 * moving inside them; let go (his room's bounds again) once he's out of the bounds, so he's never off the screen (the DS keeps them:
 * its rooms close behind him). Not in a room whose fight's arena holds the camera (the converter leaves those out); */
static void CameraArea(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    s32 x0 = e->par[0] | e->par[1] << 8, y0 = e->par[2] | e->par[3] << 8, x1 = e->par[4] | e->par[5] << 8, y1 = e->par[6] | e->par[7] << 8;
    u16 box = e->par[8] | e->par[9] << 8;
    s32 bx0 = e->x, bx1 = e->x + (box & 0x7F) * 16, by0 = e->y, by1 = e->y + (box >> 7 & 0x7F) * 16;
    u8 i, t;

    // (the GBA's screen fitting: bounds narrower or lower than it widened round their middle);
    if (x1 - x0 < DISPLAY_WIDTH) x0 = (x0 + x1 - DISPLAY_WIDTH) / 2, x1 = x0 + DISPLAY_WIDTH;
    if (y1 - y0 < DISPLAY_HEIGHT) y0 = (y0 + y1 - DISPLAY_HEIGHT) / 2, y1 = y0 + DISPLAY_HEIGHT;
    for (i = 0; i < gNumKirbys && i < 4; i++) {
        struct Kirby *k = &gKirbys[i];
        struct LevelInfo *level = &gCurLevelInfo[i];
        s32 kx = k->base.x >> 8, ky = k->base.y >> 8;
        bool32 inBox = k->base.roomId == l->room && kx + k->base.unk3E > bx0 && kx + k->base.unk3C < bx1 && ky + k->base.unk3F > by0
                       && ky + k->base.unk3D < by1;

        if (l->cameraArea[i] == e->index + 1) {
            // (out of the bounds, or of the room: his room's view again);
            if (k->base.roomId != l->room || kx < x0 || kx > x1 || ky < y0 || ky > y1) {
                level->unk_S32Vec2_7C = l->cameraWas[i][0];
                level->unk_S32Vec2_84 = l->cameraWas[i][1];
                l->cameraArea[i] = 0;
                continue;
            }
        } else {
            if (!inBox) continue;
            if (l->cameraArea[i] == 0) {
                l->cameraWas[i][0] = level->unk_S32Vec2_7C;
                l->cameraWas[i][1] = level->unk_S32Vec2_84;
            }
            for (t = 0; t < (box >> 14) && t < 3; t++) SqueakSendMail(l->slot, e->par[10 + t], MESSAGE_AREA);
            if (!(e->par[13] & 1)) continue;
            l->cameraArea[i] = e->index + 1;
        }
        level->unk_S32Vec2_7C.x = x0 << 8;
        level->unk_S32Vec2_7C.y = y0 << 8;
        level->unk_S32Vec2_84.x = x1 << 8;
        level->unk_S32Vec2_84.y = y1 << 8;
    }
}

/* Emitter(); An effect emitter (0x19, ctor 0x02225E9C, vtable 0x02229D30, its state 0x02225D14): 171 in 24 rooms, its parameter's
 * first byte's low nibble its look (0x02229CBC: 0 yakumono/bubble, a water bubble, 51 of them; 1 yakumono/spark, a lava spark, 120;
 * 2 unused), always its animation 0 (0x02227F90). Each time its wait (+0x5C, from 0) runs out it plays that once at its spot (an
 * effect: 0x0221F89C, kind 6, not moving), if its spot is in the camera's view (0x0221FA50), and waits again 100, 200, 300 or 400
 * frames (the random's top 2 bits + 1, times 100), seen or not. Here the local player's view; its wait the relay timer's first; */
static void Emitter(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    s16 *wait = &l->relayTimer[e->index][0];
    const struct LevelInfo *level = &gCurLevelInfo[gLocalPlayerId];
    s32 vx = level->viewportPosition.x >> 8, vy = level->viewportPosition.y >> 8;

    if (*wait > 0) {
        (*wait)--;
        return;
    }
    if (gKirbys[gLocalPlayerId].base.roomId == l->room && e->x >= vx && e->x <= vx + DISPLAY_WIDTH && e->y >= vy && e->y <= vy + DISPLAY_HEIGHT)
        SqueakEffectInRoom(l->room, (e->par[0] & 15) == 0 ? SQUEAK_FX_WATER_BUBBLE : SQUEAK_FX_LAVA_SPARK, e->x << 8, e->y << 8);
    *wait = ((Rand16() >> 14) + 1) * EMITTER_WAIT;
}

/* SoundGimmick(); The sound gimmick (0x1A, ctor 0x0222684C, vtable 0x02229E34, its state 0x022267AC; one, in 4-3-2): when its wait
 * (+0x60) runs out it plays its sound (its first byte's low nibble picks it from 0x02227FB4: the only one, 0x32) at its spot, then
 * waits its parameter's second u16 in frames; its second byte how many times (0: on and on); heard here while the player's Kirby is
 * in its room (KatAMExpansionSqueakSound.cs: the DS's sounds); */
static void SoundGimmick(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    static const u16 sSounds[] = { 0x32 };
    s16 *wait = &l->relayTimer[e->index][0], *played = &l->relayTimer[e->index][1];
    u8 times = e->par[1];

    if (*wait > 0) {
        (*wait)--;
        return;
    }
    if (times != 0 && *played >= times) return;
    if (gKirbys[gLocalPlayerId].base.roomId == l->room) m4aSongNumStart(SQUEAK_SE(sSounds[(e->par[0] & 15) % ARRAY_COUNT(sSounds)]));
    (*played)++;
    *wait = e->par[2] | e->par[3] << 8;
}

/* Streaks(); A streak emitter (0x18, ctor 0x02226384, vtable 0x02229DD4, its state 0x02225F80): 33 in 18 rooms (Ice Island's snow,
 * 3-4-1's and 7-2-3's wind, 8-1-9's and 8-2-5's falling streams). Its parameter: a u16, bits 0-3 its look (0x02229D78: 0
 * yakumono/stream, 1 yakumono/snow), bits 4-6 the side of its box it comes from (0 the top, 1 the bottom, 2 the left, 3 the right),
 * bits 7-9 its speed; then its box, a byte cells across and one down. Every STREAKS_WAIT frames (+0x60), if its box is near the
 * camera's view (0x0221FA50: a box 64 pixels wider and taller than the screen), a streak (an effect, 0x0221F89C kind 6) at a random
 * spot along that side (a cell's middle across the top or bottom, down the left or right), one of the look's 3 animations at random
 * (0x02227F9C: the stream's 0, 1, 2, the snow's 0, 1, 0), moving the way the side faces at the speed its constructor's table gives
 * (0x0222C75C: the stream 4, 6 or 8 pixels a frame, the snow always 1 pixel down). Both looks' animations loop: the DS's effects end
 * them; here a streak ends once it's been on the screen and left it, or after SQUEAK_DRIFT_LIFE frames (squeak.c's
 * SqueakDriftInRoom); near the view: its box within STREAKS_NEAR pixels of it; */
static void Streaks(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    static const u8 sAnims[2][3] = { { 0, 1, 2 }, { 0, 1, 0 } };
    s16 *wait = &l->relayTimer[e->index][0];
    const struct LevelInfo *level = &gCurLevelInfo[gLocalPlayerId];
    s32 vx = level->viewportPosition.x >> 8, vy = level->viewportPosition.y >> 8;
    u16 p = e->par[0] | e->par[1] << 8;
    u8 look = (p & 15) != 0, side = p >> 4 & 7, speed = p >> 7 & 7, across = e->par[2], down = e->par[3];
    s32 x0 = e->x, y0 = e->y, x1 = e->x + across * 16, y1 = e->y + down * 16, x, y, dx = 0, dy = 0;

    if (*wait > 0) {
        (*wait)--;
        return;
    }
    *wait = STREAKS_WAIT;
    if (gKirbys[gLocalPlayerId].base.roomId != l->room || side > 3) return;
    if (x1 < vx - STREAKS_NEAR || x0 > vx + DISPLAY_WIDTH + STREAKS_NEAR || y1 < vy - STREAKS_NEAR || y0 > vy + DISPLAY_HEIGHT + STREAKS_NEAR) return;
    if (side <= 1) {
        x = x0 + (across ? Rand16() % across : 0) * 16 + 8;
        y = side == 0 ? y0 : y1;
    } else {
        x = side == 2 ? x0 : x1;
        y = y0 + (down ? Rand16() % down : 0) * 16 + 8;
    }
    if (look == 1) dy = 1;
    else {
        s32 v = 4 + (speed > 2 ? 2 : speed) * 2;
        switch (side) {
        case 0: dy = v; break;
        case 1: dy = -v; break;
        case 2: dx = v; break;
        default: dx = -v; break;
        }
    }
    SqueakDriftInRoom(l->room, (look ? SQUEAK_FX_SNOW : SQUEAK_FX_STREAM) + sAnims[look][Rand16() % 3], x << 8, y << 8, dx << 8, dy << 8);
}

/* Light(); The far view's light (gimmick 0x12, ctor 0x022202E4, vtable 0x0222913C; in 2-3-1, 2-8-1 and 7-3-1, where Kirby starts the
 * stage): its parameter's bytes 0-1 its box (cells across, down from its spot, as a trigger area's), its u16 at +2 the frames, bytes
 * 5-7 a color (all three 255: full light). A body moving into its box (or a switch's message) calls the far view's fade (the stage's
 * +0xAC, its vtable +0x10: 0x0221A75C) with those frames: the DS's far view there is a list of 17 pictures, its colors blended from
 * a start palette to its own in 16 steps (0x0221A84C: (start x (16 - k) + own x k) / 16 a channel), the room showing the first till
 * then and stepping through them (k = frames so far x 16 / frames, 0x0221A774) to its own: that list is only built from a room's
 * `PL` palette file of type 2 (map/pa_NN.pal: 256 colors, the boss rooms'; its start the colors in use, 0x0221AD54's), so in these
 * three rooms, which have none, the fade does nothing. The gimmick also fades the far view's light (the stage's +0xA8, 0x0221992C,
 * the gimmick's 0x02220224): from its color as the room starts, the room's light record's bytes 3-5 / 255 (read in the DS emulator:
 * 255, 255, 255 in 2-3-1 and 7-3-1, full; 2-8-1's stage didn't boot that way) to the gimmick's (bytes 5-7: 255, 255, 255 in all
 * three) over its frames: full to full, nothing dims on the DS. Here the far view (KatAM's BG palettes 6-13) starts at its colors
 * times LIGHT_DIM / 16, the DS's start (full; it was half, a stand-in, before the DS's was traced), and steps up the same way; */
extern u16 gUnk_02022120[0x100];    // The BG palettes as loaded (KatAM's palette effects put them back from it);
static u16 LightBlend(u16 c, u8 k) {
    u16 out = 0;
    u8 shift;

    for (shift = 0; shift <= 10; shift += 5) {
        u16 v = c >> shift & 31, dim = v * LIGHT_DIM / LIGHT_STEPS;

        out |= ((dim * (LIGHT_STEPS - k) + v * k) / LIGHT_STEPS) << shift;
    }
    return out;
}

static void LightShow(struct SqueakLogic *l, u8 k) {
    u16 i;

    for (i = 0; i < FAR_VIEW_COLORS; i++) gBgPalette[FAR_VIEW_FIRST + i] = gUnk_02022120[FAR_VIEW_FIRST + i] = LightBlend(l->farView[i], k);
    l->lightStep = k;
    gMainFlags |= MAIN_FLAG_BG_PALETTE_SYNC_ENABLE;
}

/* LightKept(); The far view's colors as loaded, again if the room's loading put them back after Light() took them (it loads them
 * after the room's task first runs): its colors as last shown, else taken again; */
static void LightKept(struct SqueakLogic *l) {
    u16 i;

    for (i = 0; i < FAR_VIEW_COLORS; i++)
        if (gUnk_02022120[FAR_VIEW_FIRST + i] != LightBlend(l->farView[i], l->lightStep)) break;
    if (i == FAR_VIEW_COLORS) return;
    for (i = 0; i < FAR_VIEW_COLORS; i++) l->farView[i] = gUnk_02022120[FAR_VIEW_FIRST + i];
    LightShow(l, l->lightStep);
}

static void Light(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u16 frames = e->par[2] | e->par[3] << 8, i;
    s32 x0 = e->x, x1 = e->x + e->par[0] * 16, y0 = e->y, y1 = e->y + e->par[1] * 16;
    u8 kind = TakeMail(l->slot, e->index);

    if (l->lightState == 3) return;
    if (l->lightState == 0) {
        for (i = 0; i < FAR_VIEW_COLORS; i++) l->farView[i] = gUnk_02022120[FAR_VIEW_FIRST + i];
        LightShow(l, 0);
        l->lightState = 1;
    }
    LightKept(l);
    switch (l->lightState) {
    case 1:
        if (kind == MESSAGE_SWITCH + 1 || kind == MESSAGE_SWITCH + 2) l->lightState = 2;
        for (i = 0; i < gNumKirbys && l->lightState == 1; i++) {
            struct Kirby *k = &gKirbys[i];
            s32 kx = k->base.x >> 8, ky = k->base.y >> 8;

            if (k->base.roomId == l->room && kx + k->base.unk3E > x0 && kx + k->base.unk3C < x1 && ky + k->base.unk3F > y0 && ky + k->base.unk3D < y1)
                l->lightState = 2;
        }
        break;
    case 2:
        l->lightCount++;
        if (frames == 0 || l->lightCount >= frames) {
            LightShow(l, LIGHT_STEPS);
            l->lightState = 3;
        } else if (l->lightCount * LIGHT_STEPS / frames != (l->lightCount - 1) * LIGHT_STEPS / frames) {
            LightShow(l, l->lightCount * LIGHT_STEPS / frames);
        }
        break;
    }
}

/* CandleLight(); The far view's light in a room with candles (the DS's candle, 0x02223588 lit and 0x02223514 out): the first candle lit
 * while none is turns the far view's light (the stage's +0xA8) up to full (0x1000) over 30 frames, the last one going out down to 0x404
 * (a quarter) over 30; the room starts full (its light record's 255, 255, 255: read in the DS emulator in 4-3-7, loaded with its own
 * stage entry). Also the DS fades the room's 3D far view's palette, which only a kind 2 `PL` palette fills: these rooms' `PL` palette is
 * their BG palette (KatAMExpansionSqueakRooms.cs's SqueakRoomTileset()), so that one's the plain fade, which does nothing. Here the
 * far view's colors (KatAM's BG palettes 6-13) times the light, as Light() does with its own; */
#define CANDLE_FULL 0x1000
#define CANDLE_DIM 0x404
#define CANDLE_FADE 30

static u16 CandleBlend(u16 c, u16 level) {
    u16 out = 0;
    u8 shift;

    for (shift = 0; shift <= 10; shift += 5) out |= ((c >> shift & 31) * level >> 12) << shift;
    return out;
}

static void CandleShow(struct SqueakLogic *l, u16 level) {
    u16 i;

    for (i = 0; i < FAR_VIEW_COLORS; i++) gBgPalette[FAR_VIEW_FIRST + i] = gUnk_02022120[FAR_VIEW_FIRST + i] = CandleBlend(l->farView[i], level);
    l->candleLevel = level;
    gMainFlags |= MAIN_FLAG_BG_PALETTE_SYNC_ENABLE;
}

static void CandleLight(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 lit = CandlesLit(l->room) != 0;
    u16 i;

    if (l->candleState == 0) {
        for (i = 0; i < FAR_VIEW_COLORS; i++) l->farView[i] = gUnk_02022120[FAR_VIEW_FIRST + i];
        l->candleLevel = l->candleTo = CANDLE_FULL;
        l->candleState = 1;
    }
    // (the far view's colors again if the room's loading put them back after they were taken, as LightKept());
    for (i = 0; i < FAR_VIEW_COLORS; i++)
        if (gUnk_02022120[FAR_VIEW_FIRST + i] != CandleBlend(l->farView[i], l->candleLevel)) break;
    if (i < FAR_VIEW_COLORS) {
        for (i = 0; i < FAR_VIEW_COLORS; i++) l->farView[i] = gUnk_02022120[FAR_VIEW_FIRST + i];
        if (l->candleLevel != CANDLE_FULL) CandleShow(l, l->candleLevel);
    }
    if (lit != l->candleLit) {
        l->candleLit = lit;
        l->candleFrom = l->candleLevel;
        l->candleTo = lit ? CANDLE_FULL : CANDLE_DIM;
        l->candleCount = 0;
    }
    if (l->candleLevel != l->candleTo) {
        l->candleCount++;
        CandleShow(l, l->candleCount >= CANDLE_FADE ? l->candleTo
                                                     : l->candleFrom + ((s32)l->candleTo - l->candleFrom) * l->candleCount / CANDLE_FADE);
    }
}

/* Trigger(); A trigger area (0x0221E544, its states 0x0221E520 and 0x0221E4EC): a body moving into it sends its targets (its
 * parameter's bits 14-15 how many, its bytes 2-4 their indices) a message of kind 2 once; again only after it's been left; */
static void Trigger(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    bool32 inside = Inside(l, e);
    u8 count = e->par[1] >> 6, t;

    if (inside && !l->inside[e->index])
        for (t = 0; t < count && t < 3; t++) SqueakSendMail(l->slot, e->par[2 + t], MESSAGE_AREA);
    l->inside[e->index] = inside;
}

/* Relay(); A delay relay (0x02222A50: its parameter's first byte's low 7 bits how many targets, the next 5 bytes their indices, then
 * a u16 each, the frames before its message): a message (kinds 0-2; with the first byte's bit 7 only kind 4, sent on as 2) while it
 * isn't running starts it (0x022229B0, 0x02222930): each target's wait, a target with none sent the message at once; then a frame
 * at a time (0x022228C0) each sent its message as its wait runs out, till all are; */
static void Relay(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 count = e->par[0] & 0x7F, t, kind;
    s16 *timer = l->relayTimer[e->index];
    bool32 running = FALSE;

    if (count > RELAY_TARGETS) count = RELAY_TARGETS;
    if (l->relayKind[e->index] == 0) {
        kind = TakeMail(l->slot, e->index);
        if (kind == 0) return;
        kind--;
        if ((e->par[0] & 0x80) ? kind != MESSAGE_EVENT : kind > MESSAGE_AREA) return;
        if (kind == MESSAGE_EVENT) kind = MESSAGE_AREA;
        l->relayKind[e->index] = kind + 1;
        for (t = 0; t < count; t++) {
            timer[t] = (s16)(e->par[6 + t * 2] | e->par[7 + t * 2] << 8);
            if (timer[t] <= 0) {
                timer[t] = 0;
                SqueakSendMail(l->slot, e->par[1 + t], kind);
            }
        }
        return;
    }
    kind = l->relayKind[e->index] - 1;
    for (t = 0; t < count; t++) {
        if (timer[t] <= 0) continue;
        if (--timer[t] <= 0) SqueakSendMail(l->slot, e->par[1 + t], kind);
        else running = TRUE;
    }
    if (!running) l->relayKind[e->index] = 0;
}

/* MinibossFighting(); Whether a mini-boss (types 0x38-0x52) is alive in the room with a Kirby inside its fight's area (its template's
 * +0x1A-0x21, which KatAM's mini-bosses wait for): the random relays rain their rocks only then (2-5-5's and 5-3-4's, Big Metalun's
 * rooms: from the room's first frame they fell before the fight, and on after it; the owner, "Big Metalun spawns infinite rocks even
 * before the battle starts"); */
static bool32 MinibossFighting(u16 room) {
    struct Task *t = &gTasks[0];
    u8 n, i;
    struct Object *o;

    FOR_EACH_OBJECT_IN(t, n, o, room) {
        const struct ObjectTemplate *a;

        if (!ObjType38To52(o) || o->unk80 <= 0 || (a = o->objTemplate) == NULL) continue;
        for (i = 0; i < gNumKirbys; i++) {
            s32 x = gKirbys[i].base.x >> 8, y = gKirbys[i].base.y >> 8;

            if (gKirbys[i].base.roomId == room && x >= a->x + a->unk1A && x < a->x + a->unk1A + a->unk1E && y >= a->y + a->unk1C
                && y < a->y + a->unk1C + a->unk20) return TRUE;
        }
    }
    return FALSE;
}

/* RandomRelay(); A random relay (0x17: ctor 0x02224384, vtable 0x02229948; its parameter's u16s the least and most frames it waits,
 * then up to 8 targets' indices, 0xFF the end): it waits a random number of frames between the two (state 1, 0x022241A4), sends its
 * targets its message, and waits again; a message (kinds 0-2, 4 kept as 2: 0x022242CC) sets the kind it sends. 2-5-5's and 5-3-4's
 * rain their rocks so. Its wait in relayTimer[i][0], the kind it sends + 1 in relayKind[i] (none yet: a trigger area's kind, 2); */
static void RandomRelay(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    s16 *wait = &l->relayTimer[e->index][0];
    u16 least = e->par[0] | e->par[1] << 8, most = e->par[2] | e->par[3] << 8;
    u8 kind = TakeMail(l->slot, e->index), t;

    if (kind != 0 && kind - 1 <= MESSAGE_EVENT) l->relayKind[e->index] = (kind - 1 == MESSAGE_EVENT ? MESSAGE_AREA : kind - 1) + 1;
    // (not before the room's mini-boss fight, nor after it: MinibossFighting(); its wait starts over then);
    if (!MinibossFighting(l->room)) {
        *wait = 0;
        return;
    }
    if (*wait > 1) {
        --*wait;
        return;
    }
    // (its wait over: its targets sent its message; on its first frame, 0, only its wait set);
    if (*wait == 1) {
        kind = l->relayKind[e->index] ? l->relayKind[e->index] - 1 : MESSAGE_AREA;
        for (t = 0; t < RANDOM_RELAY_TARGETS && e->par[4 + t] != 0xFF; t++) SqueakSendMail(l->slot, e->par[4 + t], kind);
    }
    *wait = least + (most >= least ? Rand16() % (most - least + 1) : 0);
    if (*wait < 1) *wait = 1;
}

/* Quake(); A quake trigger (0x13: ctor 0x022240E8, vtable 0x022298F8): its parameter's second u16 its box (bits 0-6 blocks right, 7-13
 * down, as a trigger area's), bits 14-15 how many targets, its bytes 4 on their indices; a body moving into it (message 5) or a switch's
 * message (kinds 0 and 1, 0x022240A8) sets it off once (state 1, 0x02224034): the screen quakes (its first u16's low 4 bits the kind,
 * the rest the frames: KatAM's timed shake nearest its length, QuakeShake(); the owner, of the quakes left out: "I want them") and its
 * targets get a message of kind 2. The bodies that set them off on the DS are its rolling boulders (4-3-2's roll down its shaft into
 * one): a Kirby within QUAKE_REACH pixels of its box does here too (4-3-2's at the end of the corridor the boulders take); */
// QuakeShake(); KatAM's timed screen shake (RequestScreenShake 1-3: 14, 18, 24 frames) nearest a quake of `frames`, the longest for more;
void RequestScreenShake(u16, struct ObjectBase *);
void QuakeShake(u16 frames, struct ObjectBase *by) {
    RequestScreenShake(frames <= 16 ? 1 : frames <= 21 ? 2 : 3, by);
}

static void Quake(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u16 p = e->par[2] | e->par[3] << 8, quake = e->par[0] | e->par[1] << 8;
    struct ObjectBase *by = &gKirbys[0].base;
    s32 x0 = e->x - QUAKE_REACH, x1 = e->x + (p & 0x7F) * 16 + QUAKE_REACH, y0 = e->y - QUAKE_REACH, y1 = e->y + (p >> 7 & 0x7F) * 16 + QUAKE_REACH;
    u8 count = p >> 14, kind = TakeMail(l->slot, e->index), i, t;
    bool32 near = kind == MESSAGE_SWITCH + 1 || kind == MESSAGE_SWITCH + 2;

    if (l->inside[e->index] == QUAKE_DONE) return;
    for (i = 0; i < gNumKirbys && !near; i++) {
        struct Kirby *k = &gKirbys[i];
        s32 kx = k->base.x >> 8, ky = k->base.y >> 8;

        if (k->base.roomId == l->room && kx > x0 && kx < x1 && ky > y0 && ky < y1) near = TRUE, by = &k->base;
    }
    if (!near) return;
    QuakeShake(quake >> 4, by);
    PlaySfx(by, SQUEAK_SE(0x68)); // (the DS's 0x68);
    for (t = 0; t < count; t++) SqueakSendMail(l->slot, e->par[4 + t], MESSAGE_AREA);
    l->inside[e->index] = QUAKE_DONE;
}

/* Blocks(); A switch block group (0x02223900): a message clears its blocks. In KatAM they're a chain (KatAMExpansionSqueakRooms.cs:
 * 0xF2 blocks, 0xF3 links), broken from the group's spot as KatAM's lever walls break theirs: its cell's special block record
 * (sub_08001408), then KatAM's chain breaker from there (sub_0800E0E4). Only while its cell still holds the record's block: a
 * group already cleared takes no more (a trigger area sends again each time a body comes back into it, and KatAM's own search,
 * sub_080025AC, never ends without a record: 4-6-3's bottom left trigger, sent twice, hung the game once its floor was gone); */
static void Blocks(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 x = e->x >> 4, y = e->y >> 4;
    const u8 *record;

    if (TakeMail(l->slot, e->index) == 0) return;
    if ((record = CellRecord(l->base.unk56, x, y)) == NULL) return;
    l->base.x = e->x << 8;
    l->base.y = e->y << 8;
    sub_08001408(l->base.unk56, (struct Unk_0888562C *)record, NULL, NULL);
    sub_0800E0E4((struct Object *)&l->base, x, y);
}

/* ChaseWall(); A chase's wall: a Kirby in the room going past its x (either way, any height: the owner's "the height of the wall will
 * be of the entire room") starts the room's chase (its key, the list's), unless it's on; its byte (inside) a bit per Kirby, his side
 * last frame (bits 0-3), and whether he was in the room then (bits 4-7); */
static void ChaseWall(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 *seen = &l->inside[e->index], key = l->list->unused[0], i;

    for (i = 0; i < gNumKirbys; i++) {
        u8 bit = 1 << i;
        bool8 right;

        if (gKirbys[i].base.roomId != l->room || gCurLevelInfo[i].currentRoom != l->room) {
            *seen &= ~(bit | bit << 4);
            continue;
        }
        right = (gKirbys[i].base.x >> 8) >= e->x;
        if ((*seen & bit << 4) && !!(*seen & bit) != right && key != 0 && ChaseKey() != key) SetChaseKey(key);
        *seen = (*seen & ~bit) | (right ? bit : 0) | bit << 4;
    }
}

/* ChaseSpawn(); A chase's Squeak: once its room's chase is on and its spot nears the screen (CHASE_NEAR), it comes out (type 0x2C, its
 * character and variant, SQUEAK_CHASE_SPAWN: squeak.c makes it a chase's), once while the room's loaded (its byte); */
static void ChaseSpawn(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 *done = &l->inside[e->index];
    struct LevelInfo *level = &gCurLevelInfo[l->base.unk56];
    s32 vx = level->viewportPosition.x >> 8, vy = level->viewportPosition.y >> 8;

    if (*done || ChaseKey() == 0 || ChaseKey() != l->list->unused[0]) return;
    if (e->x < vx - CHASE_NEAR || e->x > vx + DISPLAY_WIDTH + CHASE_NEAR || e->y < vy - CHASE_NEAR || e->y > vy + DISPLAY_HEIGHT + CHASE_NEAR) return;
    *done = 1;
    CreateObjTemplateAndObj(l->base.unk56, 1, 0x24, e->x, e->y, 0, 0x1F, 0, 0, SQUEAK_TYPE, e->par[0], 0, 0, 0, 0, 0, 0, 0, 0,
                            e->par[1] | SQUEAK_CHASE_SPAWN, 0, 0, 0);
}

/* ChaseChest(); A chest the chase brings (the owner: "the 5 Ability Scroll chests the DS brings out only in the chase"; the DS's chase
 * chests, their objects' flag 4, KatAMExpansionSqueakRooms.cs): not in the room until its chase is on, then made at its spot as the
 * room's other chests (KatAM's chest, chest.c's SqueakCreateChest's fields: SQUEAK_CHEST in unk11, its number unk12, the half flag
 * unk14's high byte, the mark unk16, as LetOutChest()); once while the room's loaded (its byte): an opened one stays opened (its bit); */
static void ChaseChest(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 *done = &l->inside[e->index];

    if (*done || ChaseKey() == 0 || ChaseKey() != l->list->unused[0]) return;
    *done = 1;
    CreateObjTemplateAndObj(l->base.unk56, 1, 0x24, e->x, e->y, 0, 0x1F, 0, 0, e->par[5], e->par[0], 0, 0, 0, 0, 0, 0, 0,
                            SQUEAK_CHEST, e->par[1], e->par[4] << 8, e->par[2] | e->par[3] << 8, 0);
}

/* LairExit(); A Squeak Lair's way out (the rulebook's rule 8; the owner: "Do make sure that these exits only appear after defeating the
 * miniboss only. These can have any miniboss in game"): built shut, its door record alone, its mirror (KatAM's one-way door) hidden
 * (KatAMExpansionSqueakRooms.cs). LAIR_EXIT_WAIT frames after the room comes up, once no mini-boss with HP is left in it (types
 * 0x38-0x52: KatAM's, NiDL's and Squeak Squad's, whichever the randomizer put there; one beaten before isn't made again), its record's
 * collision is written (as enemies/arena.c's OpenDoors()), and its mirror shows, as KatAM's hidden ones do; once (its byte); */
static bool8 MinibossLeft(u16 room) {
    struct Task *t = &gTasks[0];
    u8 n;
    struct Object *other;

    FOR_EACH_OBJECT_IN(t, n, other, room)
        if (ObjType38To52(other) && other->unk80 > 0) return TRUE;
    return FALSE;
}

// MinibossThere(); Whether a mini-boss is still in the room at all, beaten or not (its defeat playing out: Dark Daroach's own);
static bool8 MinibossThere(u16 room) {
    struct Task *t = &gTasks[0];
    u8 n;
    struct Object *other;

    FOR_EACH_OBJECT_IN(t, n, other, room)
        if (ObjType38To52(other)) return TRUE;
    return FALSE;
}

static void LairExit(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 *state = &l->inside[e->index], x = e->x >> 4, y = e->y >> 4, p = l->base.unk56;
    const u8 *record;

    if (*state == LAIR_EXIT_OPEN) return;
    if (*state < LAIR_EXIT_WAIT) {
        (*state)++;
        return;
    }
    if (MinibossLeft(l->room)) return;
    *state = LAIR_EXIT_OPEN;
    for (record = (const u8 *)gCurLevelInfo[p].unk1E0.pat1; record[4] != 0; record += record[4])
        if (record[0] == 3 && record[2] == x && record[3] == y && GetCollisionTile(p, x, y) != record[1]) sub_0800255C(p, x, y, record[1]);
}

/* FuseWick(); A fuse the DS lights from the side (5-1-1's, room 0x4EB): KatAM's burner starts with a step down out of its object's cell,
 * so the object is a cell over the rope's end the DS draws, its wick in the air (the owner: "the fuse rope start seems to be offset by
 * some pixels"): hidden (flag 0x400) till it's lit (its +0xB6, cannon_fuse.c's: 0 waiting, 3 the frame it's lit), then shown, the
 * spark going down into the rope; */
static void FuseWick(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    struct Task *t = &gTasks[0];
    u8 n;

    FOR_EACH_TASK(t, n) {
        struct Object *obj;
        u16 state;

        obj = TaskGetStructPtr(t);
        if (obj->base.header.kind != 1 || obj->type != OBJ_CANNON_FUSE || obj->base.roomId != l->room || obj->objTemplate == NULL
            || obj->objTemplate->x != e->x || obj->objTemplate->y != e->y) continue;
        state = *(u16 *)((u8 *)obj + 0xB6);
        if (state == 0) obj->base.flags |= 0x400;
        else if (state == 3) obj->base.flags &= ~0x400;
        return;
    }
}

/* PhaseWarp(); Squeak Squad's final stage (8-4) goes from part to part on its own, as the DS's stage switches (the owner: "Why is there
 * a door in daroach's first phase fight [...] the warp should send me to the next phase automatically", "the mirror to go to the next
 * phase is literally right there"): from Dark Daroach's room once he's beaten (LAIR_EXIT_WAIT frames after the room comes up, its
 * objects made, then once no mini-boss with HP is left in it, as soon as none is there at all: his defeat played out, its end the
 * DS's stage switch, squeak/daroach_boss.c's DEFEAT_END; counted PHASE_STEP frames a count, PHASE_DEFEAT_MAX counts at most: a
 * defeat that leaves its mini-boss there), into the dark star's chase; from where the ride after the chase lands (a8s4s5, whose
 * coming the port plays in Dark Nebula's own room) into the room before his (a8s4s7, its door into his fight: the owner, "Room 0x5DF
 * skips the entrance 0x5E1"), PHASE_ARRIVAL frames after Kirby comes in. Every Kirby in the room
 * goes, as through a door (KatAM's room change, sub_08055920(): the one the shard cutscene ends in), onto the cell. Its byte: the
 * frames counted (after a fight: LAIR_EXIT_WAIT while the fight's on, then the counts from there), PHASE_GONE once gone; */
#define PHASE_STEP 4
#define PHASE_DEFEAT_MAX 200
#define PHASE_ARRIVAL 30
#define PHASE_GONE 0xFF
void sub_08055920(struct Kirby *);  // KatAM's room change (kirby.c): to kirby->roomId, onto spawnLocation;
void sub_080534D0(struct Kirby *);  // a flight's step (kirby.c): a warp star's ride;
static void PhaseWarp(struct SqueakLogic *l, const struct SqueakGimmickEntry *e) {
    u8 *state = &l->inside[e->index], i;
    u16 to = e->par[0] | e->par[1] << 8;

    if (*state == PHASE_GONE) return;
    if (e->par[4]) {
        if (*state < LAIR_EXIT_WAIT) { (*state)++; return; }
        if (*state == LAIR_EXIT_WAIT && MinibossLeft(l->room)) return;
        if (MinibossThere(l->room) && *state < LAIR_EXIT_WAIT + PHASE_DEFEAT_MAX) {
            if ((gFrameCount & (PHASE_STEP - 1)) == 0) (*state)++;
            return;
        }
    } else if (*state < PHASE_ARRIVAL) {
        // (counted once the ride that brought Kirby in has set him down: its flight, sub_080534D0, ended);
        if (gKirbys[0].base.roomId == l->room && gKirbys[0].stateFn != sub_080534D0) (*state)++;
        return;
    }
    *state = PHASE_GONE;
    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *kirby = &gKirbys[i];

        if (kirby->base.roomId != l->room || kirby->hp <= 0) continue;
        kirby->roomId = to;
        kirby->spawnLocation.x = e->par[2];
        kirby->spawnLocation.y = e->par[3];
        sub_08055920(kirby);
    }
}

static void SqueakLogicMain(void) {
    struct SqueakLogic *l = TaskGetStructPtr(gCurTask);
    struct SqueakMail *mail = SqueakMailOf(l->slot);
    u8 p, i;

    // (gone once its slot holds another room, or this one loaded again, or no Kirby's in it);
    if (mail->room != l->room || mail->generation != l->generation) {
        TaskDestroy(gCurTask);
        return;
    }
    for (p = 0; p < gNumKirbys; p++)
        if (gCurLevelInfo[p].currentRoom == l->room) break;
    if (p == gNumKirbys) {
        TaskDestroy(gCurTask);
        return;
    }
    // (frozen as the room's objects are: the pause screen, a cutscene; Macro_0810B1F4);
    if (gUnk_03000510.unk4 & ((1 << p) | 0x10)) return;
    l->base.unk56 = p;
    for (i = 0; i < l->list->count; i++) {
        const struct SqueakGimmickEntry *e = &l->list->entry[i];

        if (e->index >= SQUEAK_MAIL_GIMMICKS) continue;
        switch (e->type) {
        case GIMMICK_TRIGGER: Trigger(l, e); break;
        case GIMMICK_RELAY: Relay(l, e); break;
        case GIMMICK_RANDOM_RELAY: RandomRelay(l, e); break;
        case GIMMICK_BLOCKS: Blocks(l, e); break;
        case GIMMICK_QUAKE: Quake(l, e); break;
        case GIMMICK_CAMERA: CameraArea(l, e); break;
        case GIMMICK_EMITTER: Emitter(l, e); break;
        case GIMMICK_STREAKS: Streaks(l, e); break;
        case GIMMICK_LIGHT: Light(l, e); break;
        case GIMMICK_SOUND: SoundGimmick(l, e); break;
        case GIMMICK_CHASE: ChaseWall(l, e); break;
        case GIMMICK_CHASE_SPAWN: ChaseSpawn(l, e); break;
        case GIMMICK_CHASE_CHEST: ChaseChest(l, e); break;
        case GIMMICK_CANDLE_LIGHT: CandleLight(l, e); break;
        case GIMMICK_LAIR_EXIT: LairExit(l, e); break;
        case GIMMICK_CURRENTS: Currents(l, e); break;
        case GIMMICK_CRUMBLES: Crumbles(l, e); break;
        case GIMMICK_BURNS: Burns(l, e); break;
        case GIMMICK_PHASE_WARP: PhaseWarp(l, e); break;
        case GIMMICK_FUSE_WICK: FuseWick(l, e); break;
        }
    }
}

/* SqueakGimmicksLoaded(); A room just loaded in `slot` by `playerId` (rooms.c's BigFillLevelInfo, the room not loaded in another
 * player's slot): its messages cleared, and a Squeak Squad room with gimmicks a task runs gets its task; */
void SqueakGimmicksLoaded(u8 playerId, u16 roomId, u8 slot) {
    struct SqueakMail *mail = SqueakMailOf(slot);
    const struct SqueakGimmickList *list;
    struct SqueakLogic *l;
    struct Task *task;
    u8 i;

    mail->room = roomId;
    mail->generation++;
    for (i = 0; i < SQUEAK_MAIL_GIMMICKS; i++) mail->box[i] = 0;
    list = ListOf(roomId);
    if (list == NULL) return;
    task = TaskCreate(SqueakLogicMain, sizeof(struct SqueakLogic), 0x1000, TASK_USE_EWRAM, NULL);
    l = TaskGetStructPtr(task);
    CpuFill16(0, l, sizeof(struct SqueakLogic));
    l->list = list;
    l->room = roomId;
    l->slot = slot;
    l->generation = mail->generation;
    l->base.roomId = roomId;
    l->base.unk56 = playerId;
}
