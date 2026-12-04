/* tasks.h; The object scan: KatAM's task list walked along its links as KatAM runs it (gTasks[0] its head, each task's `next` its
 * successor's offset in IWRAM), MAX_TASK_NUM steps at most (a broken link can't loop), not its 128 slots (the Squeaks' every-frame
 * looks for a chest walking all 128 halved the game's speed in the hideouts: squeak/squeakers.c). FOR_EACH_TASK(t, n): its body run
 * with `t` each task in turn (`n`, a u8, counting them; `t` left at the last one once it's through); FOR_EACH_OBJECT_IN(t, n, obj,
 * room): only for the live objects in `room` (KatAM's objects, header kind 1, not going: flags 0x1000), `obj` each. What else a walk
 * looks for (a task's main, a type, a parent, a state) stays its own; */
#ifndef GUARD_EXPANSION_TASKS_H
#define GUARD_EXPANSION_TASKS_H

#include "global.h"
#include "task.h"

#define FOR_EACH_TASK(t, n) \
    for ((t) = &gTasks[0], (n) = 0; (n) < MAX_TASK_NUM && (t)->next && ((t) = (struct Task *)(IWRAM_START + (t)->next), ++(n));)
#define FOR_EACH_OBJECT_IN(t, n, obj, room) \
    FOR_EACH_TASK(t, n) \
        if (((obj) = TaskGetStructPtr(t))->base.header.kind != 1 || (obj)->base.roomId != (room) || ((obj)->base.flags & 0x1000)) {} else

#endif // GUARD_EXPANSION_TASKS_H
