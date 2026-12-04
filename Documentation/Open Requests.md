# Open requests

What the owner has asked for that is still to do: only what's open. When an item is finished, take it out (the pull request that
finishes it says how it was checked). The design rules for doors, mirrors and hubs are in
[Map and Door Design Rules](Map%20and%20Door%20Design%20Rules.md).

## 1. Squeak Squad: lag
- The owner: "Some squeak lairs lag a TON, we need to fix that." (Measured again, USA, every mini-boss room the expansion makes, 600
  frames each from Kirby's start at (40, 159) with Sword, B every 12 frames: 0x51E, 0x537 and 0x58A dropped 16 frames, the rest 0-3.
  Fixed since: Moving()'s 40 tests each frame for every Kirby without Animal or Ninja (the three now 4, the rest 0-2), Dark
  Nebula's and Daroach's sounds. Which lair still lags for the owner, and with what, wanted.) Then: "Room 0x48B has lag, try to keep
  the sprite count managable for the GBA in the Squeak Lair rooms." (0x48B is a lair only with Randomize Squeak Lairs. Every lair
  now has one Squeaker beside its Squeak, not two, and one food of its treasure pile; the same test, USA: 0x51E, 0x537 and 0x58A
  dropped 5 frames each, in one burst, 8 before. 0x48B itself not measured.)
- The owner: "Squeak lairs are very prone to lag and garbage tiles." (Garbage tiles not reproduced: six lairs' fights, every
  sprite's VRAM its own, the heap at most 338 of 512. Room 0x49C's garbled sprites were the gimmicks' VRAM, fixed.)

## 2. Squeak Squad: bosses
- The owner: "Is the beam supposed to be this thin?" (Daroach's beam: drawn as dancho01.mca's beam composite, about 10 pixels high,
  its reach's box 9 high as the DS's; not yet compared with the DS's own frames.)
- The owner: "Mecha Kracko when I died on phase 2, it showed garbled tiles on phase 1." (Not reproduced: USA with the NiDL ROM, a
  death by a fall through the broken floor and one by a hit in its second form, the room and its first form came back whole. Which
  build, and how Kirby died, wanted.)
- The owner: "Some of the boss rooms have the camera locked in/zoomed in closer than they should, cutting away some details of the map."
  (Every Squeak boss's fight is held to KatAM's 240x160, the DS's arena being 256x192; widening the area lets the camera scroll, but
  the bosses place their moves from the camera, Dark Nebula's from its middle: which rooms cut what, wanted.)

## 3. Squeak Squad: rooms and objects
- The owner: "The squeaker with the chest in 0x4EF runs its animation and then just disappears for whatever reason." (Changed: a
  Squeaker with a chest keeps it, running off from Kirby, and drops it where it's hit; before, its way out was the spot it came from,
  so placed on its chest it went off with it at once. Not seen in the room: the Squeaker and its chest didn't come out on a plain
  visit, only in its chase, which wasn't played.)
- The owner: "Room 0x50E bugged sound effects and double pedestals." (The Gold Waddle Dee's chest is done: it comes where the enemy
  was beaten; the doubled pedestals were KatAM's random pedestal, which no Squeak Squad room has now. The sounds not looked at yet.)
- The owner, of room 0x549's shaft (the map viewer's bottom right): "There are areas in rooms that have nothing in them for no reason.
  It would be wise to reward exploration with a chest or a branching path like in the case of this room." (Every Squeak Squad room's
  dead ends Kirby gets to now get a food, rule 10. That shaft, though, is shut on the DS too: the main grid's row 7 over it is solid,
  its pools at the bottom join nothing, and Kirby comes in at the room's bottom left: no way in. Open a way into it, with a reward?)
- The owner: "0x54B seems like a room that I'm dropped to where the X is." (Nothing lands Kirby there: the DS's two doors land him
  at its bottom left and its top right; the X is the shaft under the hanging platform, where the chest falls once the rope is cut.
  What was meant?)
- The owner: "Some moving platforms don't move on contact." (Checked in the GBA emulator: 6-3-3's platforms that start when Kirby
  stands on them (room 0x53C) and 6-2-1's that a trigger area starts (0x52F) both move; every platform waiting for a message has a
  gimmick sending it one (6-4-4's, 0x54B, its rope when cut). Which room, wanted.)
- The owner: "Down + B on stone doors if opened, send kirby jumping back."
- The owner: "Bomb blocks attacked from any angle can blow up even if you don't hit the bomb square." (On purpose so far: a chain
  whose bomb block can't be reached from outside, as room 0x4A0's in the middle of its 5 by 3 wall, has its outward blocks made bomb
  blocks too, as on the DS an attack from outside sets such a chain off. Only the bomb block itself would leave 0x4A0's chain
  unbreakable. The owner's call wanted.)
- The owner: "Some Squeak Lairs are not locking the camera. Check all of them." (Checked: with the NiDL ROM every lair (38, and 46 with
  Randomize Squeak Lairs) has its arena, the camera held to the DS hideout's screen, 272x224, scrolling the 32 pixels it's wider than
  the GBA's; without the NiDL ROM none has one, the arena being NiDL's object type. Which build, and which lair, wanted.)
- The owner: "When squeaks are matching a coordinate whether it is X or Y of Kirby's, they continue roaming all over the place, they
  should be intelligent enough to recognize that 'I'm on Kirby's coordinate, I should wait' this happens in room 0x496, the squeak
  presses a button but doesn't move forward as it would be the next logical step."

## 4. Squeak Squad: Kirby, abilities and pedestals
- The owner: "Scroll abilities don't seem to be upgrading, I got the Ice Scroll and the Ice ability is the same as ever." (Checked in
  the GBA emulator, room 0x4E2: its chest opened with Up gives the Ice Scroll, and Ice Kirby's breath then bends up with Up held
  (down with Down), as the DS's: that is all the DS's Ice Scroll changes, so without Up or Down it looks the same. Was Up or Down held?
  If another look was expected, which?)
- The owner: "When I die, lives are not being taken away from me." (Not reproduced: past the tutorial, with Skip the Tutorial or
  without, a death takes a life in KatAM's rooms, the Squeak Squad stages, lairs and boss rooms, by a hit or a fall, the HUD too; KatAM
  takes none in its tutorial (gAIKirbyState under 200). How the game was started, and where, wanted.)
- The owner: "When using the Hi-Jump pedestal, you get a very off animation." (After the swallow, KatAM's getting-an-ability poses
  (body animations 52-54) show NiDL's Hi-Jump hat and cape over KatAM's Normal body for about 25 frames; not changed yet.)
- The owner: "Broken color palettes with Ninja and inverted facing as well as being off the ground." (Facing and height done; the
  palettes looked right standing, walking, jumping and floating: in which move were they broken?)
- The owner: "Ghost pedestal doesn't give the ghost ability, is it even implemented?", and again: "Is the ghost ability implemented
  in-game?" (Not implemented: Squeak Squad's Ghost, and Triple Star, aren't in the ROM Expansion, so their pedestals give nothing, nor
  does Tedhaun, which gives Ghost on the DS.)
- The owner: "Do Ice abilities can put out fire objects in the original Squeak Squad." (Done for the candles: a lit one goes out at an
  Ice Kirby's attack. The lava rooms' fire columns burn on their timers as before: does the DS's Ice put those out too?)

## 5. Code refinement
- The owner, on the architecture review's seven candidates: "Do all of them". (The C# ones are done: the Squeak room module, the
  cell word decoded once, placement and rewards out of SqueakObjects(), the typed template view, the room-logic entry list with its
  ids in squeak.h's one table. Still to do, in the ROM Expansion's C: the object scan helper for the task walks, one cell break queue
  for the crumbles and burns, squeak/gimmicks.c split by gimmick family, the screen shake in its own file, the chest margins named,
  one mid-boss depth.)
