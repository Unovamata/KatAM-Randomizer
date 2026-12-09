/* Chest; Mirror shards in chests (the randomizer's "In chests" option for the mirror shards it adds): a chest holding the item
 * NIDL_CHEST_SHARD + n (an item id KatAM doesn't use) holds mirror shard n. Opening one (sub_0800AFC8, detoured here by
 * KatAMExpansionChests.cs; other chests run the original) collects the shard, so dying before touching it loses nothing, and lets
 * out of the chest the game's own shard object (subtype n, as the boss of shard n drops it), which Kirby takes as a boss's: the
 * shard cutscene. Opened once shard n is owned (from a boss, the field, another chest), it lets out a Maxim Tomato instead, as an
 * owned field shard is one. Each such chest has a treasure index (template unk11) of its own, 0x88 + k (KatAMItems.cs, ShardChestIndex):
 * HasChest reads it, as this marks it, past chestFields, in gTreasures.shardField's bits 8-23, which nothing else uses
 * (NumShardsCollected counts bits 0-7, NumChestsCollected the first 0x80 indices), so the chest shows open once it's been opened,
 * and only then. They aren't in the rooms' 1E8 chest lists (so the pause map doesn't show them): this doesn't mark them there
 * (sub_08002B30 would never find them). This file works without the rest of the expansion: the option copies the code even when no
 * NiDL ROM is loaded; */
#include "global.h"
#include "chest.h"
#include "bonus.h"
#include "shard.h"
#include "random.h"
#include "code_0806F780.h"
#include "object.h"
#include "kirby.h"
#include "functions.h"
#include "treasures.h"
#include "eight_dir_cannon.h"
#include "save.h"
#include "multi_08030C94.h"
#include "constants/object_types.h"
#include "constants/songs.h"
#include "code_0800E0E4.h"
#include "squeak.h"
#include "task.h"
#include "main.h"
#include "tasks.h"

#define NIDL_CHEST_SHARD 0x40
#define NIDL_CHEST_RISE 0x18    // how far above the chest's floor the shard floats (pixels);
#define NIDL_SHARD_STAYS 0x8000 // template unk22: a shard that isn't a boss's (a chest's): after its cutscene Kirby stays (NidlShardDone);

// NidlChest; Filled in by KatAMExpansionChests.cs: the trampoline running the detoured function;
struct NidlChest {
    void (*open)(struct Chest *);
};

const struct NidlChest gNidlChest = { NULL };

// Room for the trampoline KatAMExpansionChests.cs writes (so the option needs no other free space);
const u32 gNidlChestTrampolines[8] = { 0 };

/* Squeak Squad's chests (KatAMExpansionSqueakRooms.cs): KatAM's small and big chests, their treasure index (template unk11)
 * SQUEAK_CHEST, gTreasures.shardField's bit 31, which nothing reads (HasChest's index there is never set: SqueakCreateChest clears
 * it), their own number (0-127) in template unk12, whether opened in rooms.c's saved area (SqueakChestOpened). Their spawn
 * (objects 0x80, 0x81) is SqueakCreateChest, the game's CreateChest in gSqueakChest; */
#define SQUEAK_CHEST_BIT (1u << 31)

bool32 SqueakChestOpened(u8);
void SqueakCollectChest(u8);

// The Vitality halves' chests (KatAMExpansionSqueakRooms.cs: their numbers, 0xFF none);
const u8 gSqueakVitalityChests[8] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

struct SqueakChest {
    void *(*create)(struct ObjectTemplate *, u8);
};

const struct SqueakChest gSqueakChest = { NULL };

/* NidlMaps; Filled in by KatAMExpansionMaps.cs: the areas' maps' shades (light, mid, dark), which the map rising out of a chest
 * draws with: KatAM's (anim 0x2D2's map) takes the chest's palette (sub_0800B7A4: an effect's sprite loads none), its colors 8-10
 * the map's; */
struct NidlMaps {
    const u16 *colors;          // [AREA_MAPS + 1][3]: the areas' maps', then the Secret Map's pieces'
    u16 iconAnim;               // the Collection Room's maps' anim (0: none), whose variants piecePopup + p are piece p's popups
    u16 piecePopup;             //   (its icon in the popup's colors 7-10: KatAMExpansionMaps.cs's AddAreaMapIcons())
};

const struct NidlMaps gNidlMaps = { NULL, 0, 0 };

extern struct Task gTasks[];
extern void sub_0800B7A4(void);
static void NidlChestSave(void);

/* NidlMapBefore(); An area's map, a piece of the Secret Map or an Ability Scroll in a chest (squeak.h's CHEST_MARK_MAP, CHEST_MARK_PIECE, CHEST_MARK_SCROLL:
 * KatAMExpansionMaps.cs): its own bit set before the game's opening saves; the chest's item one of KatAM's maps, which the game gives
 * (sub_0800AFC8's 0xA-0x13): its bit to take back after (NidlMapAfter), unless it was owned; 0 if the chest holds neither; */
static u32 NidlMapBefore(struct Chest *chest) {
    u16 mark = chest->obj.objTemplate->unk16;
    u8 number = (mark & 0xFF) - 1;
    u32 katamMap;

    if (chest->unkE0 < 0xB || chest->unkE0 > 0x13)
        return 0;
    if (mark >> 8 == CHEST_MARK_MAP && number < AREA_MAPS)
        gTreasures.bigChestField |= 1 << (AREA_MAP_BIT + number);
    else if (mark >> 8 == CHEST_MARK_PIECE && number < SECRET_MAP_PIECES)
        gTreasures.musicPlayerAndSheetsField |= 1 << (SECRET_MAP_BIT + number);
    else if (mark >> 8 == CHEST_MARK_SCROLL && number < SQUEAK_SCROLLS)
        SqueakTakeScroll(number);
    else
        return 0;
    katamMap = 1 << (chest->unkE0 - 0xA);
    return gTreasures.bigChestField & katamMap ? 0x80000000 : katamMap;
}

/* NidlMapPopup(); The popup of an area's map, each frame: the map's shades into its palette's colors 8-10 (the chest's, which the
 * chest reloads as it opens), its outline (color 7: KatAM's chests' black, some of Squeak Squad's red) KatAM's black, then the
 * game's (sub_0800B7A4); */
#define MAP_POPUP_OUTLINE 0x0421
static void NidlMapPopup(void) {
    struct ChestItemPopup *popup = TaskGetStructPtr(gCurTask);
    const u16 *colors = gNidlMaps.colors + popup->filler52[0] * 3;
    u16 *palette = &gObjPalette[popup->unk4C->obj.base.sprite.palId * 0x10 + 7];

    if (palette[0] != MAP_POPUP_OUTLINE || palette[1] != colors[0] || palette[2] != colors[1] || palette[3] != colors[2]) {
        palette[0] = MAP_POPUP_OUTLINE;
        palette[1] = colors[0];
        palette[2] = colors[1];
        palette[3] = colors[2];
        gMainFlags |= MAIN_FLAG_OBJ_PALETTE_SYNC_ENABLE;
    }
    sub_0800B7A4();
}

/* NidlScrollPopup(); An Ability Scroll's popup: the DS's own icon of that scroll (collection/skill's, SQUEAK_SCROLL_ICON), not KatAM's
 * map in the parchment's colors (the owner: "Ability scroll chests do not display the proper icon they should be displaying."): the
 * game's popup (sub_0800B7A4) as it is, the palette it takes each frame (the chest's, for a map) the scroll's own slot for that call
 * (the chest's own drawing is its object's, not this); the scroll's number in the popup's spare byte 1; */
static void NidlScrollPopup(void) {
    struct ChestItemPopup *popup = TaskGetStructPtr(gCurTask);
    const struct SqueakGraphics *g = &gSqueakData.enemies[SQUEAK_SCROLL_ICON];
    struct Chest *chest = popup->unk4C;
    u8 n = popup->filler52[1], chestPalette = chest->obj.base.sprite.palId;

    chest->obj.base.sprite.palId = g->palette != NULL
                                       ? SqueakLoadPalette(g->palette[n].key, g->palette[n].variant, popup->effectObject.roomId)
                                       : SqueakLoadPalette(g->animId, SQUEAK_HURT_VARIANTS, popup->effectObject.roomId);
    sub_0800B7A4();
    chest->obj.base.sprite.palId = chestPalette;
}

/* NidlScrollPopupStart(); The popup the game made for the scroll's chest (KatAM's map, 4 tiles) made the scroll's icon: its anim and
 * frame (the frame loaded afresh), facing right as the DS's, its tiles' VRAM grown if the icon's frame takes more; left as the map if
 * the icons aren't in the ROM (no Squeak Squad ROM); */
static void NidlScrollPopupStart(struct Task *task, struct ChestItemPopup *popup, u8 n) {
    const struct SqueakGraphics *g = &gSqueakData.enemies[SQUEAK_SCROLL_ICON];
    struct Sprite *sprite = &popup->effectObject.sprite;

    if (n >= SQUEAK_SCROLLS || g->cells < SQUEAK_SCROLLS)
        return;
    if (g->tiles > 4 && sprite->tilesVram && SqueakVramFits(g->tiles)) {
        VramFree(sprite->tilesVram);
        sprite->tilesVram = VramMalloc(g->tiles);
    }
    sprite->animId = g->animId;
    sprite->variant = SQUEAK_HURT_VARIANTS + n;
    sprite->unk1B = 0xFF;
    sprite->unk20[0].unk0 = -1;
    // (facing right, flipped: the Squeak Squad frames are mirrored to face left, KatAMExpansionSqueak.cs's SqueakCanvas());
    popup->effectObject.flags |= 1;
    sprite->unk8 |= 0x400;
    popup->filler52[1] = n;
    task->main = NidlScrollPopup;
}

/* NidlPiecePopupStart(); The popup the game made for a Secret Map piece's chest (KatAM's map, 4 tiles) made the piece's own icon, as
 * the Collection Room shows it (the owner: "The secret map pieces are showing up on chests as vanilla map icons instead of their
 * actual icons in the Collection Room"): the maps' anim's popup variant of the piece (its frame loaded afresh, 4 tiles as the map's),
 * in the parchment NidlMapPopup puts in the chest's palette; left as KatAM's map without it (no Squeak Squad ROM); */
static void NidlPiecePopupStart(struct ChestItemPopup *popup, u8 n) {
    struct Sprite *sprite = &popup->effectObject.sprite;

    if (n >= SECRET_MAP_PIECES || gNidlMaps.iconAnim == 0)
        return;
    sprite->animId = gNidlMaps.iconAnim;
    sprite->variant = gNidlMaps.piecePopup + n;
    sprite->unk1B = 0xFF;
    sprite->unk20[0].unk0 = -1;
}

/* NidlMapAfter(); After the game's opening: KatAM's map taken back and saved again, and the popup it made (sub_0800B414's task,
 * sub_0800B7A4, on this chest) the area's map's colors, or the Secret Map's (NidlMapPopup, which in its spare byte); */
static void NidlMapAfter(struct Chest *chest, u32 katamMap) {
    u16 mark = chest->obj.objTemplate->unk16;
    // (a scroll's popup the Secret Map's pieces' parchment, unless the scroll's icons are in the ROM: NidlScrollPopupStart());
    u8 map = mark >> 8 == CHEST_MARK_PIECE || mark >> 8 == CHEST_MARK_SCROLL ? AREA_MAPS : (mark & 0xFF) - 1;
    u8 i;

    if (katamMap & 0x7FFFFFFF) {
        gTreasures.bigChestField &= ~katamMap;
        NidlChestSave();
    }
    if (!gNidlMaps.colors)
        return;
    for (i = 0; i < MAX_TASK_NUM; i++) {
        struct Task *task = &gTasks[i];
        struct ChestItemPopup *popup;

        if (task->main != sub_0800B7A4)
            continue;
        popup = TaskGetStructPtr(task);
        if (popup->unk4C != chest)
            continue;
        popup->filler52[0] = map;
        task->main = NidlMapPopup;
        if (mark >> 8 == CHEST_MARK_SCROLL)
            NidlScrollPopupStart(task, popup, (mark & 0xFF) - 1);
        else if (mark >> 8 == CHEST_MARK_PIECE)
            NidlPiecePopupStart(popup, (mark & 0xFF) - 1);
        break;
    }
}

/* SqueakPopupFollow(); A Squeak Squad chest's item popup, each frame: moved as far as its chest moved since the last (a chest a
 * moving platform carries, squeak/platforms.c; the owner: "When opening a chest on a moving platform, the sprite obtained from the
 * chest is not following the platform": KatAM's popup, sub_0800B7A4, stays where the chest opened, KatAM's chests never moving),
 * then its own frame (KatAM's, or NidlMapPopup, NidlScrollPopup: POPUP_MAIN, its spare bytes 2-5); the chest's spot last frame in
 * its fillerB4's 16-23 (HELD_* take 0-12, before it's let out); none once the chest's gone, as KatAM's popup lets go of it; */
#define POPUP_MAIN(popup) (*(TaskMain *)&(popup)->filler52[2])
#define CHEST_WAS_X(chest) (*(s32 *)&(chest)->fillerB4[16])
#define CHEST_WAS_Y(chest) (*(s32 *)&(chest)->fillerB4[20])

static void SqueakPopupFollow(void) {
    struct ChestItemPopup *popup = TaskGetStructPtr(gCurTask);
    struct Chest *chest = popup->effectObject.parent;

    if (chest != NULL && !(chest->obj.base.header.kind && (chest->obj.base.flags & 0x1000))) {
        popup->effectObject.x += chest->obj.base.x - CHEST_WAS_X(chest);
        popup->effectObject.y += chest->obj.base.y - CHEST_WAS_Y(chest);
        CHEST_WAS_X(chest) = chest->obj.base.x;
        CHEST_WAS_Y(chest) = chest->obj.base.y;
    }
    POPUP_MAIN(popup)();
}

// SqueakPopupFollowStart(); The popup the game made on opening the chest (sub_0800B414's task) follows it (SqueakPopupFollow());
static void SqueakPopupFollowStart(struct Chest *chest) {
    u8 i;

    for (i = 0; i < MAX_TASK_NUM; i++) {
        struct Task *task = &gTasks[i];
        struct ChestItemPopup *popup;

        if (task->main != sub_0800B7A4 && task->main != NidlMapPopup && task->main != NidlScrollPopup)
            continue;
        popup = TaskGetStructPtr(task);
        if (popup->unk4C != chest)
            continue;
        POPUP_MAIN(popup) = task->main;
        CHEST_WAS_X(chest) = chest->obj.base.x;
        CHEST_WAS_Y(chest) = chest->obj.base.y;
        task->main = SqueakPopupFollow;
        break;
    }
}

// NidlChestOpened(); Open and emptied, as the game's own chests once their item is out (sub_0800BD9C);
static void NidlChestOpened(struct Chest *chest) {
    chest->obj.base.flags |= 4;
}

// NidlChestSave(); The world props saved, as the game's chests do once their item is given (sub_0800AFC8);
static void NidlChestSave(void) {
    if (!(gUnk_0203AD10 & 0x10)) {
        if (!(gUnk_0203AD10 & 2) || gLocalPlayerId == gUnk_0203AD24)
            UpdateSaveBufferByOffset(SAVE_BUFFER_TYPE_WORLD_PROPS, gSaveID > 2 ? 0 : gSaveID);
        else
            sub_08031CE4(8);
    }
}

// NidlChestOpen(); A Kirby opened the chest (chest.c, sub_0800AFC8): its own index marked, its shard, or a Maxim Tomato once it's owned;
void NidlChestOpen(struct Chest *chest) {
    u16 shard = chest->unkE0 - NIDL_CHEST_SHARD;
    bool32 owned;

    // (a Squeak Squad chest: its own bit, set before the game's opening saves; the game's sets SQUEAK_CHEST's, cleared after it);
    if (chest->unkE2 == SQUEAK_CHEST) {
        u16 spray = chest->obj.objTemplate->unk16;
        u32 katamSpray = 0, katamMap = NidlMapBefore(chest);

        SqueakCollectChest(chest->obj.objTemplate->unk12);
        /* (a Squeak Squad spray, KatAMExpansionSprays.cs: its own bit, set before the game's opening saves; the chest's item is KatAM's spray of the
         * closest color, which the game gives (sub_0800AFC8's 0x14-0x21) and shows rising: taken back after, unless it was owned,
         * and saved again); */
        if (spray != 0 && spray <= SQUEAK_SPRAYS && chest->unkE0 >= 0x14 && chest->unkE0 <= 0x21) {
            katamSpray = 1 << (chest->unkE0 - 0x14);
            if (gTreasures.sprayPaintField & katamSpray)
                katamSpray = 0;
            gTreasures.sprayPaintField |= 1 << (SQUEAK_SPRAY_BIT + spray - 1);
        }
        // (a Vitality half: the game's opening counts a Vitality (sub_0800AFC8's case 6) and saves; with the halves found odd, one
        // taken back first, so only the second of a pair makes one: its heart rises either way, max HP grows on the second);
        if (chest->unkE0 == 6 && chest->obj.objTemplate->unk14 >> 8 == SQUEAK_CHEST_HALF) {
            u8 i, halves = 0;

            for (i = 0; i < ARRAY_COUNT(gSqueakVitalityChests); i++)
                if (gSqueakVitalityChests[i] != 0xFF && SqueakChestOpened(gSqueakVitalityChests[i])) halves++;
            if (halves & 1) gTreasures.vitalityField--;
        }
        gNidlChest.open(chest);
        gTreasures.shardField &= ~SQUEAK_CHEST_BIT;
        if (katamSpray != 0) {
            gTreasures.sprayPaintField &= ~katamSpray;
            NidlChestSave();
        }
        if (katamMap != 0)
            NidlMapAfter(chest, katamMap);
        SqueakPopupFollowStart(chest);
        return;
    }
    if (shard >= 8) {
        // (a NiDL room's chest holding an area's map, as a Squeak Squad one's above);
        u32 katamMap = NidlMapBefore(chest);

        gNidlChest.open(chest);
        if (katamMap != 0)
            NidlMapAfter(chest, katamMap);
        return;
    }
    chest->obj.unk83 = 1;
    owned = HasShard(shard);
    gTreasures.chestFields[chest->unkE2 >> 3] |= 1 << (chest->unkE2 & 7);
    CollectShard(shard);
    PlaySfx(&chest->obj.base, owned ? SE_CHEST_COLLECT_ITEM : SE_CHEST_OPEN);
    NidlChestSave();
    if (owned)
        CreateObjTemplateAndObj(chest->obj.base.unk56, 1, 0x24, chest->obj.base.x >> 8, (chest->obj.base.y >> 8) - NIDL_CHEST_RISE, 0, 0x1F,
                                0, 0, OBJ_TOMATO, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    else
        CreateObjTemplateAndObj(chest->obj.base.unk56, 1, 0x24, chest->obj.base.x >> 8, (chest->obj.base.y >> 8) - NIDL_CHEST_RISE, 0, 0x1F,
                                0, 0, OBJ_MIRROR_SHARD, shard, 0, 0, NIDL_SHARD_STAYS, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    // As the item popups do once their item is given (sub_080029F4: lever walls count these);
    gUnk_02023510[gCurLevelInfo[chest->obj.base.unk56].unk65E]++;
    chest->obj.unk78 = NidlChestOpened;
}

/* SqueakBossChestWait(); A boss room's chest (SQUEAK_CHEST_AFTER_BOSS) unseen and shut while the world's boss is there (its own
 * function not run: nothing opens it), then as the game's: the function KatAM's chest set, kept in its unkDC (CreateChest() zeroes it,
 * nothing reads it; never a static here: the expansion's code is in ROM, a static there reads 0xFFFFFFFF, writes lost); */
static void SqueakBossChestWait(struct Chest *chest) {
    if (SqueakBossAlive(chest->obj.base.roomId)) return;
    chest->obj.base.flags &= ~0x400;
    chest->obj.unk78 = (void *)chest->unkDC;
}

/* SqueakEnemyChestWait(); A chest an enemy holds (SQUEAK_CHEST_AFTER_ENEMY: the DS's Gold Waddle Dees, enemy flag 8, each holding its
 * room's chest, a piece of the Secret Map), its template's unk18 the enemy's template's unk2 and unk3 (its number in the room's list,
 * whatever the randomizer made it): unseen and shut where it is while the enemy's there (its object, found among the live ones by
 * that number, kept in the chest's fillerB4, unused); once the enemy's beaten or swallowed (its object ending with no HP left, or
 * swallowed, or on the screen: not left behind off it, or fallen out of the room into a pit) the chest comes where it was and
 * falls (KatAM's gravity), as the game's chest again (the owner: "Golden Waddle Dee's when defeated or inhaled, they drop the chest
 * they possess in the position they died"), unless nothing's under that spot (a pit): then at its own, where the converter put it
 * (the DS's, on its floor). A beaten enemy's flight (KatAM's) goes through walls, so where it ends can be in one (7-6's Gold Waddle
 * Dee, beaten beside its chamber's stone door, ends in the door): a chest made there would start in the solid and fall through all
 * under it (KatAM's gravity only lands on a floor's top), as the owner saw: "Chests are falling through stone/switch doors". So its
 * spot is open, not in a wall (ChestSpotOpen()): where the enemy ended, else the cell beside it (towards the chest's own spot first)
 * or above; */
#define HELD_BY(chest) (*(struct Object **)&(chest)->fillerB4[0])
// (where the enemy last was with HP left: the chest comes there, not where its beaten flight ends; the owner, of room 0x50E's Gold
// Waddle Dee: "it spawns the chest not in the waddle dee position but in the default position ... the waddle dee, when it dies, it
// spawns the chest where the waddle dee died");
#define HELD_X(chest) (*(s32 *)&(chest)->fillerB4[4])
#define HELD_Y(chest) (*(s32 *)&(chest)->fillerB4[8])
#define HELD_SEEN(chest) ((chest)->fillerB4[12])
#define HELD_TEMPLATE(t) (((const u8 *)(t))[2] | ((const u8 *)(t))[3] << 8)

// (the spots tried, in cells: across (towards the chest's own spot first) and up);
static const s8 sChestSteps[][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, -1 }, { 1, -1 }, { -1, -1 }, { 2, 0 }, { -2, 0 } };

// ChestSpotOpen(); (x, y) in the room, in an empty cell, with a floor under it (the first cell below that isn't empty) in the room;
static bool32 ChestSpotOpen(struct Chest *chest, s32 x, s32 y, s32 bottom) {
    if (x < 0 || y < 0 || y >= bottom || NidlIsFloor(&chest->obj, x, y)) return FALSE;
    for (y += 0x1000; y < bottom; y += 0x1000)
        if (NidlIsFloor(&chest->obj, x, y)) return TRUE;
    return FALSE;
}

static void SqueakEnemyChestWait(struct Chest *chest) {
    struct Object *enemy = HELD_BY(chest), *obj;
    struct LevelInfo *level = &gCurLevelInfo[chest->obj.base.unk56];
    u16 number = chest->obj.objTemplate->unk18;
    struct Task *t;
    s32 side, ex, ey;
    u8 n;

    if (enemy != NULL && (enemy->base.roomId != chest->obj.base.roomId || enemy->objTemplate == NULL
                          || (u32)enemy->objTemplate < 0x08000000 || HELD_TEMPLATE(enemy->objTemplate) != number))
        enemy = HELD_BY(chest) = NULL;
    if (enemy == NULL) {
        // (the enemy's object, once it's come: the live list, as KatAM runs it, not its 128 slots);
        FOR_EACH_TASK(t, n) {
            if (t->main != ObjectMain) continue;
            obj = TaskGetStructPtr(t);
            if (obj == &chest->obj || obj->base.roomId != chest->obj.base.roomId || (obj->base.flags & 0x1000) || obj->objTemplate == NULL
                || (u32)obj->objTemplate < 0x08000000 || HELD_TEMPLATE(obj->objTemplate) != number) continue;
            HELD_BY(chest) = obj;
            break;
        }
        return;
    }
    if (!(enemy->base.flags & 0x1000)) {
        if (enemy->unk80 > 0) {
            HELD_X(chest) = enemy->base.x;
            HELD_Y(chest) = enemy->base.y;
            HELD_SEEN(chest) = TRUE;
        }
        return;
    }
    HELD_BY(chest) = NULL;
    // (gone off the screen alive: it comes back; but one fallen out of the room's bottom, into a pit, is gone: the chest at its own spot);
    if (enemy->unk80 > 0 && !(enemy->base.unkC & 0x2000) && sub_0803D6B4(enemy) && enemy->base.y < (level->roomHeight << 8)) return;
    /* (where it died, or the cell beside it, towards the chest's own spot first, or above: the first open one with a floor under it in
     * the room; KatAM's chest falls onto it); */
    ex = HELD_SEEN(chest) ? HELD_X(chest) : enemy->base.x;
    ey = HELD_SEEN(chest) ? HELD_Y(chest) : enemy->base.y;
    side = chest->obj.base.x < ex ? -0x1000 : 0x1000;
    for (n = 0; n < ARRAY_COUNT(sChestSteps); n++) {
        s32 x = ex + sChestSteps[n][0] * side, y = ey + sChestSteps[n][1] * 0x1000;

        if (!ChestSpotOpen(chest, x, y, level->roomHeight << 8)) continue;
        chest->obj.base.x = x;
        chest->obj.base.y = y;
        chest->obj.base.xspeed = chest->obj.base.yspeed = 0;
        break;
    }
    chest->obj.base.flags &= ~0x400;
    chest->obj.unk78 = (void *)chest->unkDC;
}

/* SqueakCreateChest(); A chest (objects 0x80, 0x81) as the game makes it; one of Squeak Squad's (SQUEAK_CHEST, always a small one)
 * shows open, emptied and counted (sub_0800BD4C's: lever walls count the room's open chests) once its own bit is set; */
void *SqueakCreateChest(struct ObjectTemplate *template, u8 playerId) {
    struct Chest *chest;

    gTreasures.shardField &= ~SQUEAK_CHEST_BIT;
    chest = gSqueakChest.create(template, playerId);
    if (template->unk11 == SQUEAK_CHEST && SqueakChestOpened(template->unk12)) {
        chest->obj.unk83 = 1;
        chest->obj.unk78 = NidlChestOpened;
        gUnk_02023510[gCurLevelInfo[chest->obj.base.unk56].unk65E]++;
    }
    // (an enemy's: unseen till it's beaten, opened or not);
    if (template->unk11 == SQUEAK_CHEST && (template->unk14 & 0xFF) == SQUEAK_CHEST_AFTER_ENEMY) {
        chest->unkDC = (u32)chest->obj.unk78;
        chest->obj.unk78 = SqueakEnemyChestWait;
        chest->obj.base.flags |= 0x400;
        HELD_BY(chest) = NULL;
        HELD_SEEN(chest) = FALSE;
    } else if (template->unk11 == SQUEAK_CHEST && !(chest->obj.unk83 & 1) && (template->unk14 & 0xFF) == SQUEAK_CHEST_AFTER_BOSS) {
        chest->unkDC = (u32)chest->obj.unk78;
        chest->obj.unk78 = SqueakBossChestWait;
        chest->obj.base.flags |= 0x400;
    }
    return chest;
}

/* Squeak Squad's cannons (gimmick 0xB, KatAMExpansionSqueakRooms.cs): KatAM's eight-direction cannon (object 0x8B, its template's
 * unk14 its way, unk22 bit 0 firing on its own); its spawn is SqueakCreateCannon, the game's CreateEightDirCannon in gSqueakCannon.
 * Squeak Squad's (template unk11 SQUEAK_CANNON, fixed, or SQUEAK_CANNON_TURNING) get a step before the cannon's own each frame (the
 * object's unk7C, which the cannon leaves empty). A fixed one never turns (its turn countdown held), and SQUEAK_CANNON_WAIT frames
 * after a Kirby got in (unkBB counting them) fires him its way (unkB7 bit 1, which KatAM's sets after a whole turn), as Squeak
 * Squad's fixed cannons do (the DS emulator: 4-3-6's chain, about 35 frames in each). Both carry the Kirby they shot (unkBC) on as
 * Squeak Squad's do, until he hits something or a cannon catches him: KatAM's shot (sub_08052140) flies 45 frames, then drops him
 * (4-3-6's shots are up to 352 pixels long), so its frame count is held under that (at 30: the Kirbys' step runs before the
 * cannon's, the shot's end at 46), up to SQUEAK_CANNON_FLIGHT frames (unkB6, which KatAM's sets and never reads); */
extern void sub_08052140(struct Kirby *);

struct SqueakCannon {
    void *(*create)(struct ObjectTemplate *, u8);
};

const struct SqueakCannon gSqueakCannon = { NULL };

/* (the shot's box, sub_08083FC0's, 12 pixels round Kirby's middle, reaches CANNON_LEAD more ahead of him: a block breaks some frames after
 * the box touches it, and his feet are 7 pixels under his middle, so a shot down stopped on the block under the first of a column,
 * 6-3-5's five metal blocks, room 0x53E: the owner, "cannons should break through the metal blocks but I'm stopped at the first
 * block, effectively softlocking me"; up, his head 5 over it, it broke them); */
#define CANNON_LEAD 10
extern void sub_080840B8(void);
static void CannonLead(struct Kirby *kirby) {
    struct Task *t = &gTasks[0];
    u8 n;

    FOR_EACH_TASK(t, n) {
        struct ObjectBase *box;

        if (t->main != sub_080840B8) continue;
        box = TaskGetStructPtr(t);
        if (box->parent != kirby) continue;
        sub_0803E2B0(box, -12, -12 - (kirby->base.yspeed > 0 ? CANNON_LEAD : 0), 12 + (kirby->base.xspeed != 0 ? CANNON_LEAD : 0),
                     12 + (kirby->base.yspeed < 0 ? CANNON_LEAD : 0));
        return;
    }
}

static void SqueakCannonStep(struct EightDirCannon *cannon) {
    struct Kirby *kirby = cannon->unkBC;

    if (kirby != NULL && kirby->stateFn == sub_08052140 && kirby->base.counter <= 45) CannonLead(kirby);
    if (cannon->unkB7 & 1)
        cannon->unkB6 = 0;
    else if (kirby != NULL && kirby->stateFn == sub_08052140 && kirby->base.counter >= 30 && kirby->base.counter <= 44
             && cannon->unkB6 < SQUEAK_CANNON_FLIGHT) {
        kirby->base.counter = 30;
        cannon->unkB6++;
    }
    if (cannon->obj.objTemplate->unk11 != SQUEAK_CANNON)
        return;
    cannon->unkB5 = 5;
    if (!(cannon->unkB7 & 1)) {
        cannon->unkBB = 0;
        cannon->unkB7 &= ~2;
    } else if (cannon->unkBB < SQUEAK_CANNON_WAIT)
        cannon->unkBB++;
    else
        cannon->unkB7 |= 2;
}

void *SqueakCreateCannon(struct ObjectTemplate *template, u8 playerId) {
    struct EightDirCannon *cannon = gSqueakCannon.create(template, playerId);

    if (template->unk11 == SQUEAK_CANNON || template->unk11 == SQUEAK_CANNON_TURNING) {
        cannon->unkBB = 0;
        cannon->unkB6 = SQUEAK_CANNON_FLIGHT;
        cannon->obj.unk7C = SqueakCannonStep;
        // (it stays when off the screen, base flag 0x2000000, sub_0803D6B4: it carries its shot on from there);
        cannon->obj.base.flags |= 0x2000000;
    }
    return cannon;
}

/* SqueakCannonArrival(); Kirby's landing after a fuse cannon's shot (object 0x8A: its flight, sub_0805177C, lands him in the next
 * room with sub_0805C024, which falls him and gives him this state, KatAMExpansionChests.cs pointing its literal here): KatAM's own
 * (sub_08051874), which bounces him forward twice as he lands (2 then 0.8 pixels a frame), in a Squeak Squad room (ids from
 * SQUEAK_FIRST_ROOM) without the move forward: he lands at the room's door as the DS's cannons put him there (5-1-1's shoots him
 * into 5-1-6, a small room between two pits, onto a ledge over steps down: KatAM's bounces carried him down them into a pit); */
extern void sub_08051874(struct Kirby *);

void SqueakCannonArrival(struct Kirby *kirby) {
    sub_08051874(kirby);
    if (kirby->base.roomId >= SQUEAK_FIRST_ROOM && kirby->stateFn == SqueakCannonArrival)
        kirby->base.xspeed = 0;
}

/* Field shards: the shards the randomizer puts in rooms instead of in chests (object 0x65, subtype n, from the room's own object
 * list) spawn every time the room is entered, owned or not (CreateShard never asks), and touching one plays the shard cutscene and
 * throws Kirby out of the level, even for a shard he has: one on the way through a room blocks it. Its spawn (gSpawnFuncTable1[0x65],
 * pointed here by KatAMExpansionChests.cs) makes an owned one a Maxim Tomato instead, as a boss fought again leaves. Only the rooms'
 * shards (their templates in the ROM): the ones the game makes as it goes (a boss's, a chest's, which collects its shard first, a NiDL
 * boss room's way out) and the Dimension Mirror (subtype 8) stay as they are; */
/* Bosses' shards: the randomizer's "Bosses give random shards" sets which shard each of KatAM's bosses leaves (bossShards, by the
 * shard it leaves in the game; KatAMExpansionChests.cs also changes the shard number each boss's defeat asks HasShard about, so an
 * owned one still leaves a tomato). A boss's shard is made in its room (the boss rooms, by the game's shard: gUnk_0835105C's), its
 * template's subtype the game's: it's made as the game's, then given the new one (unkD4, the cutscene and the shard it collects;
 * unk83, the piece drawn); the template keeps the game's, which places the victory dance in that room (gUnk_08352DBE). The NiDL
 * bosses' shards are in their templates; */
struct NidlShard {
    void *(*create)(struct ObjectTemplate *, u8);
    u8 bossShards[8];
};

const struct NidlShard gNidlShard = { NULL, { 0, 1, 2, 3, 4, 5, 6, 7 } };

static const u16 sBossRooms[8] = { 0x144, 0x2C6, 0x1A1, 0x336, 0xDB, 0x204, 0x2E2, 0x81 };

/* NidlFieldTomato(); A Maxim Tomato from the shard's own template, as CreateBonus makes a room's (subtype2 0: on the floor), the type
 * changed before its sprite is made; eaten, it's gone until Kirby comes back to the room, as the room's food (the template's
 * slot, unk2/unk3, the shard's); */
static struct Object *NidlFieldTomato(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct Object), 0x2F9C, TASK_USE_EWRAM, ObjectDestroy);
    struct Object *obj = TaskGetStructPtr(task);

    InitObject(obj, template, playerId);
    obj->type = OBJ_TOMATO;
    obj->unk78 = gUnk_08351648[OBJ_TOMATO].unk10;
    obj->unk80 = gUnk_08351648[OBJ_TOMATO].unk4;
    obj->kirbyAbility = gUnk_08351648[OBJ_TOMATO].kirbyAbility;
    obj->base.flags |= 0x10000000;
    obj->base.unkC |= 1;
    obj->base.flags |= 0x10000;
    obj->base.flags |= 0x200000;
    obj->base.flags |= 0x400000;
    obj->base.unk68 &= ~7;
    obj->base.unk5C |= ~0xA7;
    obj->base.flags |= 1;
    obj->base.unkC |= 0x100;
    sub_0803E2B0(&obj->base, -5, 1 - 7, 5, 5);
    ObjectSetBounds(&obj->base, -6, -7, 6, 7);
    obj->base.y = ((obj->base.y + (obj->base.unk3F << 8) + 0xFFF) & 0xFFFFF000) - (obj->base.unk3F << 8) - 1;
    obj->base.unk4C = obj->base.y;
    ObjectInitSprite(obj);
    obj->base.sprite.unk14 = 0x700;
    sub_08123780(obj);
    if (!(template->unk22 & 4))
        sub_0809513C(&obj->base, 0, 0);
    if (template->unk22 & 8) {
        obj->base.flags |= 0x40;
        obj->base.flags |= 0x100;
    }
    return obj;
}

void *NidlCreateShard(struct ObjectTemplate *template, u8 playerId) {
    struct Shard *shard;
    u8 n = template->subtype1;

    if ((u32)template >= 0x08000000 && n < 8 && HasShard(n))
        return NidlFieldTomato(template, playerId);
    shard = gNidlShard.create(template, playerId);
    if ((u32)template < 0x08000000 && n < 8 && shard->obj.base.roomId == sBossRooms[n]) {
        shard->unkD4 = gNidlShard.bossShards[n];
        shard->obj.unk83 = gNidlShard.bossShards[n];
    }
    return shard;
}

void sub_0801BD68(struct Shard *);

#define DANCE_MARGIN 72 // (pixels: four dancers stand 64 either side of the spot, sub_0804BD98's gUnk_0834C384)

/* FloorRow(); The first row at or below `row` in column `x` with ground in it (any tile but an empty one: gCollisionAttributes
 * bit 0), from the top of the ground there if `row` is in it, or -1 if the column has none down to the room's bottom; */
static s32 FloorRow(u8 playerId, s32 x, s32 row) {
    struct LevelInfo *level = &gCurLevelInfo[playerId];
    s32 rows = level->roomHeight / 16;

    if (x < 0 || x >= level->roomWidth / 16 || row < 0) return -1;
    if (row < rows && !(gCollisionAttributes[GetCollisionTile(playerId, x, row)] & 1)) {
        while (row > 0 && !(gCollisionAttributes[GetCollisionTile(playerId, x, row - 1)] & 1)) row--;
        return row;
    }
    for (; row < rows; row++)
        if (!(gCollisionAttributes[GetCollisionTile(playerId, x, row)] & 1)) return row;
    return -1;
}

/* NidlShardDance(); A NiDL boss's shard after its cutscene (its room not one of KatAM's boss rooms): sub_0801BD68's victory dance,
 * each Kirby in the room once, on the ground under the shard, each dancer on the ground under him (KatAM's spot is its table's for
 * the shard, gUnk_08352DBE: made for that shard's KatAM boss room, it can be in the ground or past the room's edge of a NiDL boss's,
 * where Kirby died: Meta Knight's with shard 5, (46, 17), past its corner); none under the shard, KatAM's dance; */
static void NidlShardDance(struct Shard *shard) {
    struct LevelInfo *level = &gCurLevelInfo[shard->obj.base.unk56];
    u16 room = shard->obj.base.roomId, i;
    u8 order[4], count = 0;
    s32 x = shard->unkD8, row, own;

    if (level->roomWidth >= 2 * DANCE_MARGIN) {
        if (x < DANCE_MARGIN) x = DANCE_MARGIN;
        if (x > level->roomWidth - DANCE_MARGIN) x = level->roomWidth - DANCE_MARGIN;
    }
    row = FloorRow(shard->obj.base.unk56, x >> 4, shard->unkDA >> 4);
    if (row < 0) {
        sub_0801BD68(shard);
        return;
    }
    for (i = 0; i < 4; i++)
        if (gKirbys[i].base.roomId == room) order[i] = count++;
    for (i = 0; i < 4; i++) {
        struct Kirby *kirby = &gKirbys[i];

        if (kirby->base.roomId != room || (shard->unkE0 >> i) & 1) continue;
        // (sub_0804BD98 stands him at the spot's x + his place in the row - 128, on the ground of row `row`);
        sub_0804BD98(kirby, order[i], count, shard->unkDC, (x >> 4) - 8, row);
        own = FloorRow(shard->obj.base.unk56, kirby->base.x >> 12, row);
        if (own >= 0) kirby->base.y = own * 0x1000 - 0x800;
        shard->unkE0 |= 1 << i;
    }
}

/* NidlShardDone(); The shard's step once its cutscene ends (sub_0801C558, which jumps here: replaced whole, its work done here): a
 * boss's shard starts the victory dance (sub_0801BD68, as sub_0801C558 does; a NiDL boss's, NidlShardDance()), which ends with Kirby
 * taken out of the level (to Central Circle, or the NiDL hub for a NiDL boss); a shard that isn't a boss's (a room's own, its
 * template in the ROM, or a chest's, NIDL_SHARD_STAYS) is simply gone, its shard collected by the cutscene, and Kirby plays on where
 * he is: no dance, no trip out; */
void NidlShardDone(struct Shard *shard) {
    struct ObjectTemplate *template = shard->obj.objTemplate;
    void (*dance)(struct Shard *) = NidlShardDance;
    u8 i;

    if ((u32)template >= 0x08000000 || (template->unk22 & NIDL_SHARD_STAYS)) {
        shard->obj.base.flags |= 0x1000;
        return;
    }
    shard->unkDC = (Rand16() & 1) + 2;
    shard->unkE0 = 0;
    for (i = 0; i < 8; i++)
        if (shard->obj.base.roomId == sBossRooms[i]) dance = sub_0801BD68;
    shard->obj.unk78 = dance;
    dance(shard);
}
