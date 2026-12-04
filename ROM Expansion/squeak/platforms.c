/* squeak/platforms.c: the moving platforms, and the thunder clouds, which are moving platforms (made by squeak/props.c's
 * SqueakCreateSwitch()); */
#include "gimmicks.h"
#include "../tasks.h"

/* The moving platforms (gimmick 4, 0x02223D78, vtable 0x02229898; graphics yakumono/floor, look 0 its animation 0 and look 1 its 3).
 * Its first word (the template's unk14): bits 0-3 its look; 4-6 how it starts (0 and 1 at once, the DS's state 1; 2 when a Kirby
 * stands on it, message 6; 3 on a switch's or an area's message, 0-2); 7-9 what it does after its last leg (0 stops; 1 shakes, falls
 * and is gone, its states 4-7: the shake 0x02227024's +2, -4, +3, -2, +1 pixels, the fall 0x02227304's 0.2 a frame; 2 goes back to
 * its start in one leg, again and again; 3 goes back along its legs, again and again: the constructor adds those legs); 10-11 its
 * speed (0x02227DB0: 1, 2, 4 pixels a frame); 12-14 its legs (3 at most in the game: the template's unk16, unk18, unk1A, each two
 * signed bytes, cells across and up), each a straight run at its speed. Its box (-1.5, -0.25)-(1.5, 0.5) cells: 48 pixels wide, its
 * top 8 pixels over its spot.
 * The carrier: KatAM has no moving floor (its solid objects are terrain cells), so the platform holds its riders itself, as a Kirby
 * landing on terrain is held (Macro_080063B0): its task runs before the Kirbys' (priority 0x1000 to their 0x3000), moves, then
 * carries each Kirby on it the same distance, puts his feet (his y + his box's bottom, unk3F) on its top and marks him on the floor
 * (unk62's 4, his fall speed 0), so his own update that frame walks, ducks or jumps from it as from the ground; a Kirby is on it when
 * he was last frame and hasn't jumped or walked off, or when his feet came down through its top since his last update. The room's
 * other bodies on the terrain (the DS's floors hold every body: the owner, "Entities go through the movable platforms, which doesn't
 * happen in Squeak Squad") ride it the same way (PlatformCarryObjects(): KatAM's objects that collide with the terrain, run after
 * it too); it isn't inhaled (unk5C 0x20: the owner swallowed one); */
struct SqueakPlatform {
    struct Object obj;
    struct SqueakGimmickSprite spr;
    u8 index;
    u8 state;
    u8 leg;
    u8 legs;
    u8 riders;
    u8 speed;
    u16 frame;
    u16 frames;
    u16 timer;
    s8 path[6][2];
    s32 fromX, fromY;
    s32 vx, vy;
};
enum { PLATFORM_WAIT, PLATFORM_MOVE, PLATFORM_STOP, PLATFORM_SHAKE, PLATFORM_FALL, PLATFORM_GONE };
#define PLATFORM_HALF 24
#define PLATFORM_TOP 8
#define PLATFORM_REACH (PLATFORM_HALF + 4)  // (a body this far across from its middle still stands on it);
/* (a chest on one: its bottom up to CHEST_OVER pixels over the platform's top or CHEST_UNDER under it (KatAM's CreateChest() puts it
 * on the cell edge at or under it); one still where it was made, CHEST_STILL_X across and CHEST_STILL_Y up or down of its template's
 * spot, is placed on it, PlatformCarryObjects()); */
#define CHEST_OVER 4
#define CHEST_UNDER 12
#define CHEST_STILL_X 2
#define CHEST_STILL_Y 12
#define PLATFORM_FALL_GRAVITY 0x33
#define PLATFORM_FALL_MOST 160
#define PLATFORM_START_STEP 2
#define PLATFORM_START_MAIL 3
#define PLATFORM_END_STOP 0
#define PLATFORM_END_BREAK 1
#define PLATFORM_END_RETURN 2
static const s8 sPlatformShake[13] = { 2, 2, 2, -2, -2, -2, 1, 1, 1, -1, -1, 0, 0 };
static const u8 sPlatformSpeeds[4] = { 1, 2, 4, 4 };

// (the next leg, or what it does at the end: FALSE when it stops or breaks);
static bool32 PlatformNextLeg(struct SqueakPlatform *p) {
    s32 x, y, ax, ay;

    if (p->leg >= p->legs) {
        u8 end = p->obj.objTemplate->unk14 >> 7 & 7;

        // (a rope floor: no legs, it breaks; 0x022219C4's states 1-3);
        if (end == PLATFORM_END_BREAK) {
            p->state = PLATFORM_SHAKE;
            p->timer = 0;
            return FALSE;
        }
        if (end == PLATFORM_END_STOP || p->legs == 0) {
            p->state = PLATFORM_STOP;
            return FALSE;
        }
        p->leg = 0;
    }
    x = p->path[p->leg][0] * 16;
    y = -p->path[p->leg][1] * 16;
    p->leg++;
    ax = x < 0 ? -x : x;
    ay = y < 0 ? -y : y;
    // (its length in pixels, near enough: the longer side and 3/8 of the shorter);
    p->frames = ((ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8) + p->speed - 1) / p->speed;
    if (p->frames == 0) p->frames = 1;
    p->frame = 0;
    p->fromX = p->obj.base.x;
    p->fromY = p->obj.base.y;
    p->vx = x << 8;
    p->vy = y << 8;
    return TRUE;
}

/* (the room's other bodies standing on it: KatAM's objects (the tasks' structs of header kind 1) in its room that collide with the
 * terrain (not flags 0x100) and move (not 0x800), not going (0x1000), not rising (an object's yspeed is up), over it, whose feet were
 * on or over its top last frame (unk4C, their y before their last move) and are at it now (a rider's at its old top, which it may
 * have left by a step either way, a lander's through it): carried with it, their feet on its top, on the floor (unk62's 4), their
 * fall stopped; walked off its end, they fall); */
static void PlatformCarryObjects(struct SqueakPlatform *p, s32 oldTop, s32 dx) {
    struct Task *t = &gTasks[0];
    s32 top = p->obj.base.y - (PLATFORM_TOP << 8), low = oldTop < top ? oldTop : top, high = oldTop > top ? oldTop : top;
    u8 n;
    struct Object *o;

    FOR_EACH_OBJECT_IN(t, n, o, p->obj.base.roomId) {
        s32 ax, foot, before;
        bool32 chest;

        if (o == &p->obj) continue;
        chest = o->type == OBJ_SMALL_CHEST || o->type == OBJ_BIG_CHEST;
        // (a still object, flags 0x800, but a chest standing on it: the owner, "Some chests on top of movable platforms are not
        // moving with the platforms");
        if (o->base.flags & 0x100 || o->base.yspeed > 0) continue;
        if (o->base.flags & 0x800 && !chest) continue;
        /* (one placed on it, its template's spot on the platform's template's top, whenever it's made: where the platform is now,
         * moved as it moved; made after the platform had gone down (6-4-4's, room 0x54B, its rope cut with the chest off the
         * screen), it stood where it was placed, in the air: the owner, "rope destroyed yet the chest didn't fall"); */
        if (chest) {
            s32 home = (p->obj.objTemplate->y - PLATFORM_TOP) << 8, placed = (o->objTemplate->y + o->base.unk3F) << 8;
            s32 across = o->objTemplate->x - p->obj.objTemplate->x;

            if (across < 0) across = -across;
            // (still where it was made: one a Squeak carries off goes its own way);
            if (across <= PLATFORM_REACH && placed >= home - (CHEST_OVER << 8) && placed <= home + (CHEST_UNDER << 8)
                && (u32)((o->base.x >> 8) - o->objTemplate->x + CHEST_STILL_X) <= 2 * CHEST_STILL_X
                && (u32)((o->base.y >> 8) - o->objTemplate->y + CHEST_STILL_Y) <= 2 * CHEST_STILL_Y
                && p->obj.base.y >> 8 != p->obj.objTemplate->y) {
                o->base.x = (o->objTemplate->x << 8) + p->obj.base.x - (p->obj.objTemplate->x << 8);
                o->base.y = top - (o->base.unk3F << 8);
                o->base.unk62 |= 4;
                o->base.yspeed = 0;
                continue;
            }
        }
        // (a Squeak Squad body moves itself, squeak.c's SqueakMove(): its own speed, up positive; its landing is there too);
        if (SqueakIsSqueak(o) && ((struct SqueakObject *)o)->vy > 0) continue;
        ax = (o->base.x - p->obj.base.x + dx) >> 8;
        if (ax < 0) ax = -ax;
        if (ax > PLATFORM_REACH) continue;
        foot = o->base.y + (o->base.unk3F << 8);
        before = o->base.unk4C + (o->base.unk3F << 8);
        /* (a chest, its bottom on the cell edge at or under the platform's top where KatAM's CreateChest() put it, up to 12 pixels
         * under it: held there from its first frame, before it falls through, KatAM's chests falling as any object); */
        if (chest) {
            if (foot < oldTop - (CHEST_OVER << 8) || foot > oldTop + (CHEST_UNDER << 8)) continue;
        } else if (before > oldTop + (2 << 8) || foot < low - (4 << 8) || foot > high + (16 << 8)) continue;
        o->base.x += dx;
        o->base.y = top - (o->base.unk3F << 8);
        o->base.unk62 |= 4;
        o->base.yspeed = 0;
    }
}

// (whether a Kirby stands on it now: on it last frame and still over it, or his feet came down through its top);
static void PlatformCarry(struct SqueakPlatform *p, s32 oldTop, s32 dx, s32 dy) {
    s32 top = p->obj.base.y - (PLATFORM_TOP << 8);
    u8 i, riders = 0;

    for (i = 0; i < gNumKirbys; i++) {
        struct Kirby *k = &gKirbys[i];
        s32 ax = (k->base.x - p->obj.base.x + dx) >> 8, foot = k->base.y + (k->base.unk3F << 8);

        /* (one riding it stays on while an attack holds him still: KatAM's 0x800 and 0x2000000 midway through a sword swing, with
         * which he was left in the air as it moved on: the owner, "If an attack is used on up and down movable platforms, you just
         * go through it"; one not on it isn't taken on in such a state); */
        if (k->base.roomId != p->obj.base.roomId || k->hp <= 0 || k->base.flags & 0x100) continue;
        if (!(p->riders & (1 << i)) && k->base.flags & (0x800 | 0x2000000)) continue;
        if (ax < 0) ax = -ax;
        if (k->base.yspeed > 0 || ax > PLATFORM_REACH) continue;
        if (p->riders & (1 << i)) {
            if (foot < oldTop - (4 << 8) || foot > oldTop + (8 << 8)) continue;
        } else {
            s32 before = k->base.unk4C + (k->base.unk3F << 8);

            if (before > oldTop + (2 << 8) || foot < top - (2 << 8) || foot > top + (16 << 8)) continue;
        }
        k->base.x += dx;
        k->base.y = top - (k->base.unk3F << 8);
        k->base.unk62 |= 4;
        k->base.yspeed = 0;
        k->movementOverride.y = 0;
        if (!(k->base.flags & 0x40)) k->base.flags &= ~0x1060;
        riders |= 1 << i;
    }
    p->riders = riders;
    PlatformCarryObjects(p, oldTop, dx);
}

static void SqueakPlatformMain(struct Object *obj) {
    struct SqueakPlatform *p = (struct SqueakPlatform *)obj;
    s32 x = obj->base.x, y = obj->base.y, oldTop = y - (PLATFORM_TOP << 8);
    u8 kind;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    kind = TakeMail(SlotOf(&obj->base), p->index);
    switch (p->state) {
    case PLATFORM_WAIT:
        if ((obj->objTemplate->unk14 >> 4 & 7) == PLATFORM_START_STEP ? p->riders != 0 : kind != 0 && kind <= MESSAGE_AREA + 1)
            if (PlatformNextLeg(p)) p->state = PLATFORM_MOVE;
        break;
    case PLATFORM_MOVE:
        if (p->frame >= p->frames && !PlatformNextLeg(p)) break;
        p->frame++;
        obj->base.x = p->fromX + p->vx * p->frame / p->frames;
        obj->base.y = p->fromY + p->vy * p->frame / p->frames;
        break;
    case PLATFORM_SHAKE:
        obj->base.x += sPlatformShake[p->timer] << 8;
        if (++p->timer < ARRAY_COUNT(sPlatformShake)) break;
        p->state = PLATFORM_FALL;
        p->timer = 0;
        obj->base.yspeed = 0;
        break;
    case PLATFORM_FALL:
        obj->base.yspeed += PLATFORM_FALL_GRAVITY;
        obj->base.y += obj->base.yspeed;
        // (it breaks where it lands, the DS's state 3: a puff, sound 0x4B; or once fallen out of the room);
        if (GetCollisionTile(obj->base.unk56, obj->base.x >> 12, ((obj->base.y >> 8) + 4) >> 4) - 1u < 0x1F)
            PlaySfx(&obj->base, SQUEAK_SE(0x4B)); // (the DS's 0x4B);
        else if (++p->timer < PLATFORM_FALL_MOST && obj->base.y >> 8 < gCurLevelInfo[obj->base.unk56].roomHeight + 32) break;
        obj->base.flags |= 0x400;
        p->state = PLATFORM_GONE;
        p->riders = 0;
        return;
    case PLATFORM_GONE:
        return;
    }
    PlatformCarry(p, oldTop, obj->base.x - x, obj->base.y - y);
}

/* SqueakPlatformLanding(); A Squeak Squad body's move (squeak.c's SqueakMove(), after KatAM's terrain pass) coming down onto a platform
 * or a thunder cloud of its room (its feet on or over its top before the move, `before` its y then, and at it or a step through it
 * now: the platform may have moved since), or standing on one: its feet put on its top and it's on the floor (unk62's 4), as
 * on the terrain; the platform carries it on as it moves (PlatformCarryObjects()); */
static void SqueakCloudMain(struct Object *obj);
bool32 SqueakPlatformLanding(struct ObjectBase *b, s32 before) {
    struct Task *t = &gTasks[0];
    u8 n;

    FOR_EACH_TASK(t, n) {
        struct Object *o;
        s32 ax, top, foot;

        o = TaskGetStructPtr(t);
        if (o->base.header.kind != 1 || o->base.roomId != b->roomId || (o->unk78 != SqueakPlatformMain && o->unk78 != SqueakCloudMain)) continue;
        if (((struct SqueakPlatform *)o)->state == PLATFORM_GONE) continue;
        ax = (b->x - o->base.x) >> 8;
        if (ax < 0) ax = -ax;
        if (ax > PLATFORM_REACH) continue;
        top = o->base.y - (PLATFORM_TOP << 8);
        foot = b->y + (b->unk3F << 8);
        if (before + (b->unk3F << 8) > top + (4 << 8) || foot < top - (6 << 8) || foot > top + (16 << 8)) continue;
        b->y = top - (b->unk3F << 8);
        b->unk62 |= 4;
        return TRUE;
    }
    return FALSE;
}

// (its way back: in one leg, or along its legs);
static void PlatformReturnLegs(struct SqueakPlatform *p, u16 word, u8 n) {
    u8 i;

    switch (word >> 7 & 7) {
    case PLATFORM_END_RETURN: {
        s32 sx = 0, sy = 0;

        for (i = 0; i < n; i++) sx += p->path[i][0], sy += p->path[i][1];
        p->path[p->legs][0] = -sx;
        p->path[p->legs][1] = -sy;
        p->legs++;
        break;
    }
    case PLATFORM_END_RETURN + 1:
        for (i = n; i-- > 0;) {
            p->path[p->legs][0] = -p->path[i][0];
            p->path[p->legs][1] = -p->path[i][1];
            p->legs++;
        }
        break;
    }
}

void *SqueakCreatePlatform(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakPlatform), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakPlatform *p = TaskGetStructPtr(task);
    struct Object *obj = &p->obj;
    u16 word = template->unk14;
    const u16 *legs = &template->unk16;
    u8 i, n = word >> 12 & 7;

    InitObject(obj, template, playerId);
    p->index = template->unk12;
    GimmickInit(obj, &p->spr, SQUEAK_FLOOR);
    ObjectSetBounds(&obj->base, -PLATFORM_HALF, -PLATFORM_TOP, PLATFORM_HALF, 4);
    obj->base.unk5C |= 0x20;
    p->speed = sPlatformSpeeds[word >> 10 & 3];
    if (n > 3) n = 3;
    for (i = 0; i < n; i++) {
        p->path[i][0] = (s8)legs[i];
        p->path[i][1] = (s8)(legs[i] >> 8);
    }
    p->legs = n;
    PlatformReturnLegs(p, word, n);
    p->state = PLATFORM_WAIT;
    if ((word >> 4 & 7) <= 1 && PlatformNextLeg(p)) p->state = PLATFORM_MOVE;
    GimmickPlay(obj, &p->spr, (word & 15) == 1 ? 3 : 0);
    obj->unk78 = SqueakPlatformMain;
    return obj;
}

/* The thunder clouds (gimmick 5, ctor 0x02220C00, vtable 0x02229230; yakumono/thunder_cloud): a moving platform's first word and
 * legs (its legs from its 6th byte; the same straight runs, 0x022270A4, at the speeds of its table 0x02227BA0), so here a moving
 * platform with the cloud's look. The DS plays only its .mca's 4 composites (its look's table 0x02227BAC: 0x3000000-3), here
 * animations 14-17 (KatAMExpansionSqueak.cs's SqueakFlattenComposites): 14 resting (147 frames, looping), 15 the zap (its green
 * burst and sparks, 12 frames, looping), 16 the shake before it breaks, 17 breaking up. Its zaps (its +0x5C phases 0-6): an attack
 * on it (message 0xB, 0x02220ADC to 0x02220B0C) sets phase 1 while it rests, or 2 while it zaps (zapping on); as each loop of its
 * animation ends (0x02220A24): phase 1 starts the zap (harm kind 0x0B, strength 8: +0x48, +0x4C) and 2, phases 2-5 go on to the
 * next (the thunder, sound 0x11F, on 3 and 5), phase 6 back to rest and 0: a zap is 5 of its loops, 60 frames, starting once the
 * resting loop it was struck in ends. It has no timer of its own: it rests until struck (its +0x60 counter is only reset there).
 * The zap hurts in its burst's box, ±40 pixels (yakumono/thunder_cloud.rca's attack boxes, ±40 and ±42), riders too (a plain hit).
 * Its break (a platform's end 1: states 4-6, 0x02220854-0x022207EC): 30 frames of animation 16 where it is, then 17 (sound 0x29)
 * and it's gone, riders dropped; */
struct SqueakCloud {
    struct SqueakPlatform p;
    u8 phase;
    u16 clock;
};
#define CLOUD_REST_ANIM 14
#define CLOUD_ZAP_ANIM 15
#define CLOUD_SHAKE_ANIM 16
#define CLOUD_BREAK_ANIM 17
#define CLOUD_ZAP_HALF 40
#define CLOUD_ZAP_LAST 6
#define CLOUD_SHAKE_FRAMES 30
enum { CLOUD_SOLID, CLOUD_SHAKING, CLOUD_BREAKING };

// (whether the animation's loop ends with this frame: its last step's last frame);
static bool32 GimmickLoopEnds(struct SqueakGimmickSprite *spr) {
    const struct SqueakAnim *a = &gSqueakData.enemies[spr->look].anim[spr->anim];

    return a->loops && spr->frames <= 1 && spr->step + 1 >= a->steps;
}

static void CloudBox(struct Object *obj, bool32 zap) {
    if (zap) sub_0803E2B0(&obj->base, -CLOUD_ZAP_HALF, -CLOUD_ZAP_HALF, CLOUD_ZAP_HALF, CLOUD_ZAP_HALF);
    else sub_0803E2B0(&obj->base, -PLATFORM_HALF, -PLATFORM_TOP - 4, PLATFORM_HALF, 8);
}

static void SqueakCloudMain(struct Object *obj) {
    struct SqueakCloud *c = (struct SqueakCloud *)obj;
    bool32 loopEnds;

    if (gUnk_03000510.unk4 & ((1 << obj->base.unk56) | 0x10)) return;
    // (its break: shaking where it is, then breaking up, gone with its animation);
    if (c->p.state == PLATFORM_SHAKE || c->p.state == PLATFORM_FALL) {
        obj->base.unk68 &= ~(7 | 0x80);
        if (c->clock == 0) {
            CloudBox(obj, FALSE);
            GimmickPlay(obj, &c->p.spr, CLOUD_SHAKE_ANIM);
        }
        GimmickAnimate(obj, &c->p.spr);
        if (++c->clock == CLOUD_SHAKE_FRAMES) {
            GimmickPlay(obj, &c->p.spr, CLOUD_BREAK_ANIM);
            PlaySfx(&obj->base, SQUEAK_SE(0x29)); // (the DS's 0x29);
            c->p.riders = 0;
            c->p.state = PLATFORM_FALL;
        }
        if (c->clock < CLOUD_SHAKE_FRAMES) {
            // (it holds its riders where it is while it shakes);
            s32 top = obj->base.y - (PLATFORM_TOP << 8);
            PlatformCarry(&c->p, top, 0, 0);
        } else if (c->p.spr.ended) {
            obj->base.flags |= 0x400;
            c->p.state = PLATFORM_GONE;
        }
        return;
    }
    if (c->p.state == PLATFORM_GONE) return;

    // (struck: its zap after the loop it's in, or a zap going on again);
    if (Struck(obj)) c->phase = c->phase <= 1 ? 1 : 2;
    loopEnds = GimmickLoopEnds(&c->p.spr);
    GimmickAnimate(obj, &c->p.spr);
    if (loopEnds && c->phase != 0) {
        if (c->phase == 1) {
            GimmickPlay(obj, &c->p.spr, CLOUD_ZAP_ANIM);
            CloudBox(obj, TRUE);
            c->phase = 2;
        } else if (c->phase < CLOUD_ZAP_LAST) {
            c->phase++;
            if (c->phase == 3 || c->phase == 5) PlaySfx(&obj->base, SQUEAK_SE(0x11F)); // (the DS's 0x11F);
        } else {
            GimmickPlay(obj, &c->p.spr, CLOUD_REST_ANIM);
            CloudBox(obj, FALSE);
            c->phase = 0;
        }
    }
    obj->base.unk68 &= ~(7 | 0x80);
    if (c->phase >= 2) obj->base.unk68 |= 3 | 0x80;
    SqueakPlatformMain(obj);
    // (a cloud's break is its own: above);
    if (c->p.state == PLATFORM_SHAKE) c->clock = 0;
}

void *SqueakCreateCloud(struct ObjectTemplate *template, u8 playerId) {
    struct Task *task = TaskCreate(ObjectMain, sizeof(struct SqueakCloud), 0x1000, TASK_USE_EWRAM, ObjectDestroy);
    struct SqueakCloud *c = TaskGetStructPtr(task);
    struct Object *obj = &c->p.obj;
    u16 word = template->unk14;
    const u16 *legs = &template->unk16;
    u8 i, n = word >> 12 & 7;

    InitObject(obj, template, playerId);
    c->p.index = template->unk12;
    GimmickInit(obj, &c->p.spr, SQUEAK_THUNDER);
    // (attacks reach it, as the grass tufts and ropes: Struck());
    obj->base.unk5C = (obj->base.unk5C & ~7) | HOLDER_KIND | 0x20;
    ObjectSetBounds(&obj->base, -PLATFORM_HALF, -PLATFORM_TOP, PLATFORM_HALF, 4);
    CloudBox(obj, FALSE);
    c->p.speed = sPlatformSpeeds[word >> 10 & 3];
    if (n > 3) n = 3;
    for (i = 0; i < n; i++) {
        c->p.path[i][0] = (s8)legs[i];
        c->p.path[i][1] = (s8)(legs[i] >> 8);
    }
    c->p.legs = n;
    PlatformReturnLegs(&c->p, word, n);
    c->p.state = PLATFORM_WAIT;
    if ((word >> 4 & 7) <= 1 && PlatformNextLeg(&c->p)) c->p.state = PLATFORM_MOVE;
    c->phase = 0;
    c->clock = 0;
    GimmickPlay(obj, &c->p.spr, CLOUD_REST_ANIM);
    obj->unk78 = SqueakCloudMain;
    return obj;
}

// (the Kirby behind an attack: a Kirby itself, or what one let go, its parent);
struct Kirby *AttackKirby(struct ObjectBase *by) {
    if (by == NULL) return NULL;
    if ((u32)by - (u32)gKirbys < 4 * sizeof(struct Kirby)) return (struct Kirby *)by;
    by = by->parent;
    if (by != NULL && (u32)by - (u32)gKirbys < 4 * sizeof(struct Kirby)) return (struct Kirby *)by;
    return NULL;
}
