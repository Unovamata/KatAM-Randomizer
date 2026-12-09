# Map and door design rules

The rulebook for laying out mirrors, doors and the ways between rooms, for the ROM Expansion's Nightmare in Dream Land rooms
(`KatAMExpansionRooms.cs`, `PlanDoors()`) and for anything that adds or moves a way between rooms later. The goal is always the
same: the map should read and play like *Kirby & the Amazing Mirror*, not like a pile of teleporters. When a new idea breaks one of
these rules, change the rule here first, on purpose, then the code.

Each rule says where it is enforced, so it can be checked. The navigability check (every room reached, no place you can't get out
of) must pass after any change.

## 1. What counts as a way between rooms

| Way | KatAM object | One-way or two-way | Notes |
|---|---|---|---|
| Mirror (door) | `0x6F` mirror, a door cell | either | The normal way. One-way mirrors are drawn with KatAM's one-way graphic. Every door is a mirror but NiDL's own door halls (rule 2). Squeak Squad's goal doors, the DS's wide black doorways, are a mirror too, their doorway taken out of the room's tiles (the owner: "I think we can drop the wide black doors and replace them with regular mirrors since these look very odd in-game"); so is 2-2-1's castle gate (the owner: "there's wide black doors in some stages, I just need you to replace these"): the tower's stone over its arch, `SqueakGoalDoorways()`. The Squeak Lairs' nests keep their doorways (rule 5). |
| Hub door | `0x97` door object | always two-way | Only in hubs (rule 4). Hidden until its big switch is pressed. |
| Mirra | `0x34` | one-way | A hidden mirror that runs away (rule 6); never into a hub room. |
| Warp star | `0x84` | one-way | NiDL's and Squeak Squad's own; stays a warp star (rule 7). |
| Cannon | `0x8A` + fuse `0x78` | one-way | NiDL's and Squeak Squad's own; stays a cannon (rule 7). |
| Edge | none (the room's edge) | one-way | NiDL's falls out of a room's bottom and climbs out of its top. |
| Boss shard | `0x65` shard | one-way | The only way out of a boss room (rule 8). |

## 2. How many doors a room has

- **At most 3 exits a room, 2 in a small room** (2 screens or less). `MaxExits()`.
- **At most 2 doors lead into a Squeak Squad room, a soft rule** (the owner: "Too many rooms lead to 0x48F, there are other places you know?
  Not everything has to lead to one single room. [...] There should be a maximum of 2 exits leading to a room in the injection
  rooms"): a door added there lands Kirby only in a room fewer than 2 doors lead into, counting the DS's own doors (from the rooms
  Kirby gets to: not the hideouts and gold-pile rooms nothing leads to), their warp stars, the ways back (rule 3), the switch rooms'
  floor mirrors and the doors added before it. The DS's doors and their ways back already lead into most rooms of a stage twice (from
  the room before and the one after), so where a door the map can't do without (a stage's way in, its way on, a link between
  worlds, a switch room's floor mirror, the world's Mirra, a throw out of a trapped place) finds no such room, it goes into the room
  of the stage fewest lead into; the ones it can do without (the shortcuts, the goals leading on, rule 5) go only where there's one.
  `PlanSqueakLevels()`'s `Into()`, `MaxInto`. NiDL's rooms are as they were.
  It keeps doors sensible, it isn't a hard limit (the owner: "it's to keep doors sensible and this is not a hard limit. For example, I
  know that there are doors that redirect to a room several times, in that case it's ok to keep these redirections but if you just
  added shortcuts to the same room for the sake of adding them to land out in the same room, then that's a problem. I want to keep
  the stage/layout structure pretty much the same as in Squeak Squad"): the DS's own doors into a room stay as many as the DS has;
  only the doors the planner adds are held to it.
- **The camera never shows 3 doors at once**: no door goes within a screen (`ViewWidth` x `ViewHeight` cells) of two others.
  `ViewFits()`. NiDL's rooms lagged and read as a mess with many mirrors in view.
- **Mirrors stay inside what the camera shows**: never on a row the camera can't reach, never in mid-air, always on a floor
  3 cells wide with room above. `RoomSpot()`, `Shown()`. In Squeak Squad's rooms the cell right under an added door is flat (solid,
  a thin floor, a ladder's top or a block), never a slope, where the mirror stood over the slope's low side (the owner: "Room 0x4F6
  floating door, floating doors are not allowed"). `SqueakSpot()`.
- **Doors keep their distance** from other doors, from where other doors land Kirby, and from warp stars and cannons
  (`MirrorSpacing` x 2 cells across, 2 up or down; half that in small rooms). `RoomSpot()`.
- **No door, landing or way back in front of a switch** (the owner: "There's instances where switches are in front of doors, this
  breaks the 3 tile rule"): the ones added to Squeak Squad's rooms keep 3 cells across, 2 up or down, from its stone-door switches
  (gimmick 0), as enemies keep from doors; and 2 across, 2 up or down, from its other gimmicks (stone doors, lifts, clouds,
  boulders, fires, rocks, icicles, ropes, candles: 8-1-1's door stood in a stone door's pillar) and its items, chests and the
  rest (2-6-3's mirror stood on its big chest's ledge, 5-3-6's way on on its meat). The DS's own doors stay where the DS has them. `SqueakSpot()`, `NearGimmick()`.
- NiDL's own door halls (Butter Building's tower floors, Rainbow Resort's rooms of doors) keep all their doors, drawn as NiDL's
  own doorways without mirrors, past these limits.
- **Secret doors stay hidden until uncovered**: a door behind breakable blocks or in a hidden spot only shows once Kirby finds it.
- **Squeak Squad's hidden doors show a mirror** (the owner: "I think hidden doors should be replaced with visible mirror doors"):
  the DS's invisible doors (flag 4, the ones Up opens with nothing drawn, into a stage's gold-pile room) get a mirror as its other
  doors do, one-way (they have no way back). Not one with no floor under it (4-6-3's, which Up can't use). `AddSqueakRooms()`.
- **Enemies keep away from doors**: no enemy stands on a door or right where a door lands Kirby (3 cells across, 2 up or
  down), counted where the enemy ends up (a walker dropped onto the floor below its spot), in the NiDL rooms and in KatAM's
  rooms the NiDL doors land in (KatAM's enemy there is left out), and in the Squeak Squad rooms (the DS's doors too).
  `BuildObjects()`, `KatAMSpot()`, `FinishRooms()`, `SqueakObjects()`.

## 3. One-way and two-way

- **Two-way doors are used sparingly**; most added connections are one-way throws, as KatAM's.
- **A two-way door leads back where you came from**: it lands Kirby on (or right beside) the door that brings him back.
- **A one-way door never throws Kirby onto a door, nor in front of a two-way one** (4 cells across, 2 up or down): its landing
  moves to a floor nearby that the camera shows. `Crowded()`, `Clear()`. Where there's none, it lands off the doors only (twice as
  far at most) before anywhere in the room: anywhere left a mini-boss room's way out landing Kirby cut off from the rest (0x29A's).
- **NiDL's own two-way doors stay two-way**, and its one-way mirrors were made two-way, unless the way back lands somewhere
  unreachable.
- **Squeak Squad's doors lead both ways too** (the owner: "Squeak Squad's rooms are plagued with 1 way mirrors. The map layouts
  should encourage exploration with Two-ways as we defined in the rules. This makes map exploration stupidly linear"): on the DS
  they only lead on (a room's arrival is no door), so each DS door gets its way back where it lands Kirby (on the floor under
  the arrival, up to 2 cells), landing him on the DS door, both with a mirror (KatAM's own look over the DS's doorway). Not in a
  goal room (rule 5: no way back), from or into a fight's room, in a boss stage, from the rooms after a stage's goal its doors
  don't lead to (hideouts, gold-pile rooms), from a hidden way, where the arrival is a door already, where it would crowd another
  door (`MirrorSpacing` across, 2 up or down), nor where the DS's door, its stone shutters shut, doesn't lead back to where Kirby
  comes into its room (a door past a shutter that opens from one side is a way on only). These keep a one-way mirror. The ways
  back aren't counted in a room's exits (rule 2: the DS's own doors). `PlanSqueakLevels()` (`DoorKind.Back`), `AddSqueakRooms()`.

## 4. Hubs

- **A hub has at most 2 regular doors** (mirrors). Hub doors (`0x97`, the doors a big switch reveals) are counted apart and are
  not limited by this rule.
- **The NiDL switch rooms have 2 hub doors** (all but the Fountain of Dreams', which has no door but its Amazing Mirror and no
  big switch: section 8), in one of KatAM's two hub-door layouts:
  - **A** (`0x122`): doors at the top left and top right, the big switch between them;
  - **B** (`0x250`): one door at the top middle, one at the bottom middle.
- **Every NiDL hub has 2 doors to its level's exploration map** (the owner's rule, for all hubs but the Fountain of Dreams'): each switch room's 2 floor
  mirrors, both two-way, lead into its level, into 2 different rooms: the right one to the stage before the boss, the left one
  back onto the mirror that leads in (rule 5). These are
  its 2 regular doors; its hub doors are counted apart.
- **The hubs stay interconnected the way they were approved**: each level's switch room reveals a hub door leading to
  (`LevelLinks`, `KatAMLinkDoors`):

  | Level | Its hub door leads to |
  |---|---|
  | Vegetable Valley | Rainbow Route East `0x316` |
  | Ice Cream Island | the Moonlight Mansion door `0xBE` |
  | Butter Building | Rainbow Resort's switch room |
  | Grape Garden | Peppermint Palace East `0x122` |
  | Yogurt Yard | Cabbage Cavern West `0x250` |
  | Orange Ocean | Cabbage Cavern East `0xBF` |
  | Rainbow Resort | the NiDL hub |
  | Fountain of Dreams | none: no big switch (section 8); its world map path never opens |

  Each KatAM room in that list gets a hub door back.
- **The world map is fixed as approved** (`worldmap.c`'s `gNidlWorldMapDoors`, one path per level's hub door: the NiDL levels', then
  Squeak Squad's worlds', each to a KatAM door, never to a NiDL or Squeak Squad door, no 3 exits in a chain; the Fountain of Dreams'
  door is off the map, the end game's). Neither the world map nor the hub links change unless the user asks for it.
- **Hub doors are always two-way and never lead to a Mirra.**
- **No one-way door leads into a hub room** (the owner: "No 1 way door can teleport the player to a button room", "With button
  room I mean a hub room"): the central hubs and the switch rooms (the levels' and worlds' hubs) are entered only through doors that
  go both ways, Kirby landing on the door back. Shards, which aren't doors, still send him to a central hub (rule 8).
- **Hub rooms host no one-way doors** (the owner: "Hub rooms cannot host 1 way doors"): every door the expansion puts in a central
  hub or a switch room goes both ways (the hubs' golden ways in land Kirby on a mirror back, the switch rooms' floor mirrors too).
  KatAM's own Central Circle stays as KatAM has it.
- **No Mirra leads into a hub room** (the owner: "No, Mirra enemies do not directly unlock button hub rooms, though defeating them
  often clears the path to reach those rooms. Meaning, no Mirra can go to a hub room"): a switch room is entered through mirrors
  (rule 5); the Mirras are shortcuts (rule 6).
- **A switch room's 2 floor mirrors lead into 2 different rooms** (the owner, of room 0x48F: "no button hub can send the player to
  the same room, we have 2 doors for a reason so players never get stuck and keep cycling through the areas").
- The NiDL hub (a Central Circle copy at night) has one door per level, as Central Circle has one per area. It is reached
  through a mirror in Kirby's pink in Central Circle (at 11, 14, beside Central Circle's own golden one; the owner: "The NiDL
  initial door should be Kirby pink": the golden mirror's gold turned to Kirby's own pinks), and a mirror at the same spot in the
  NiDL hub leads back, drawn in Central Circle's sky blue (the owner: "change that pink door color in both hubs for something that
  better represents KatAM's hub"; `KatAMHubMirrorColor()`).
- **The NiDL hub has Central Circle's ability room door**, at the same spot (top left, cell 3, 4), drawn as Central Circle's,
  leading to the NiDL ability room (room 0x002; the owner: "I would like to create a custom room that holds all NiDL exclusive
  abilities in a pedestal just like that"); it opens only once all the NiDL levels' big switches are pressed (the 7 of them;
  world slot 0x1D, KatAM's free one; the owner: "For the NiDL ability room, it can only be unlocked after all switches have been
  pressed on the NiDL hub"), not with KatAM's 15 (Central Circle's own door, world slot 0x12, still does), and the Unlock the
  Ability Room option opens Central Circle's door only.
- **The NiDL ability room** is KatAM's ability room (0x3CA: its look, collision, music and area) with the 7 NiDL-only abilities'
  statues (Needle, Freeze, Light, Ball, Hi-Jump, Mike, Backdrop: each the NiDL enemy or mini-boss that gives it, shrunk to KatAM's
  statues' size, on KatAM's statue stand) where KatAM's first 7 statues stand, KatAM's own statues gone; its door leads back to the NiDL
  hub's door to it. KatAM's ability room and Central Circle's door to it are unchanged. `BuildNidlAbilityRoom()`.

- **The Squeak Squad hub** (the owner: "The way in is a copy of the main game's central circle. We will later decide on position
  and visuals, the entrance door to the area is a grey door"): a copy of Central Circle (its own tiles, its doors gone), reached
  through the grey door on Central Circle's platform (the owner: "the SS door should be either in the position where the NiDL door
  is if there's no NiDL expansion or next to the NiDL door if there's a NiDL expansion": cell 11, 14 without the NiDL rooms; with
  them 13, 14, right of the NiDL hub's mirror, under the Dimension Mirror): KatAM's door object in its grey stone frame
  (design 16), open from the start, with KatAM's sparkle until Kirby first goes through (`SqueakGreyDoorDesign`). As the NiDL hub,
  its way back is a mirror on its platform's left end (11, 14; the owner: "The way back to the KatAM's hub should be in the same
  position as the pink door"), in Central Circle's sky blue, Kirby landing on the grey door, and the grey door landing him on it.
  Rainbow Route's golden mirror in it (19, 14) is the way in (the owner: "The golden door in Squeak's hub should send to the first
  room in the Squeak layout"), both ways: Prism Plains 1's start gets a mirror back onto it. It has Central Circle's Dimension
  Mirror (the owner: "Add the amazing mirror to the Squeak hub"), whole once KatAM's 8 shards are found, leading where Central
  Circle's does (section 8). It is never reached from the NiDL
  hub, and works with or without the NiDL ROM. Its world doors: Central Circle's own doors (MainHubDoors, the world's number's,
  each drawn as the NiDL hub's doors are: one of KatAM's door frames over its mirror, in its own palette of 15 colors, some of
  its colors turned to the world's (the owner's pick, "World theme colors", then "NiDL's hub doors are way more intricate in
  coloring"; `SqueakDoorDesigns`): Prism Plains the pine trees, Nature Notch the mossy rock gone autumn, Cushy Cloud the clouds and
  stars, Jam Jungle the waves and flowers in jungle green, Vocal Volcano the flames in red, Ice Island the ice, Secret Sea the
  shells and water, Gamble Galaxy the starry night in purple; their palettes the NiDL hub's doors' (0-2, 9-13), its far view in
  6-8), one per world, shown by the world's big switch, to its switch room. Its background is a Squeak Squad far view and its cloud colors are tinted to it (the
  owner: "Change the background of the Squeak Squad hub along with its palette for the clouds"; `SqueakHubLook`): the owner's
  pick of the mock-ups, D, Prism Plains' castle and rainbow (the far view d_viw_00) with Central Circle's own cloud colors (the
  owner, sending the D mock-up: "The Squeak Squad hub should have this background as well"). `BuildSqueakHub()`.
- **The Squeak Squad hub has Central Circle's ability room door**, at the same spot (cell 3, 4), drawn as Central Circle's,
  shown once the Secret Map is whole (its 7 pieces; world slot 0x1C), leading to the Squeak Squad ability room (after the switch
  rooms; the owner: "Create the Squeak Squad ability room in KatAM and replace it on its respective room warp on the Squeak Squad
  hub", then "just import Squeak Squad's ability room to KatAM along with its pedestals"): Squeak Squad's own room, the one room of
  its stage 9-1 (`map/a9s1s1`, the Arena's: a hall of shelves, a bell tower at its right end), as the DS has it (its tiles, far
  view, collision), with its 25 pedestals where the DS puts them, each drawn as the DS draws it (its ability's icon on a gold
  stand) and giving KatAM's ability to a Kirby with none who touches it, as KatAM's ability statues do; a pedestal of an ability
  KatAM doesn't have is shown and gives nothing. Kirby lands on its doorway, at the hall's right end, which leads back to that
  door in the Squeak Squad hub (the owner: "The Squeak Squad ability room should go in the Squeak Squad hub at the same position
  the ability room is"). `BuildSqueakAbilityRoom()`.
- **The Squeak Squad switch rooms** are the NiDL ones' (one per world, KatAM's two hub-door layouts, A for worlds 1, 3, 5, 7, B for
  2, 4, 6, 8, 2 floor mirrors into the world, 2 hub doors, the big switch on its pedestal, 2 ability statues), padded to 13 rows
  as theirs (so KatAM's camera shows each as one screen and stays put), drawn in the world's tiles before the far view the owner
  picked (`SqueakSwitchDesigns`; the polish pass: Prism Plains' right wall 1-3-5's hanging hedge, Cushy Cloud walled by 3-4-7's brick
  pillars under a brick ceiling, Secret Sea in 7-3-4's sand and sea grass, its clouds read as a white frame). Their big switches set
  world slots 0x20-0x27, kept in the expansion's save (the game's free world slots, 0x10, 0x11, 0x1C-0x1F, are fewer than 8:
  rooms.c's `BigGetStateSlot`), which open the world's
  door on the world map. Their hub doors: one to the Squeak Squad hub's world door, one to the KatAM room the world's world map path
  leads to (the owner's pick of the mock-up): Prism Plains to Moonlight Mansion's door (`0xBE`), Nature Notch to Rainbow Route
  South (`0xC2`), Cushy Cloud to Rainbow Route East (`0x316`), Jam Jungle to Rainbow Route West (`0xC0`), Vocal Volcano to Rainbow
  Route North (`0x24E`), Ice Island to Peppermint Palace East (`0x122`), Secret Sea to Olive Ocean (`0x37A`), Gamble Galaxy to
  Candy Constellation (`0x1EA`). Each of those rooms gets a hub door back, by NiDL's own rule for these rooms: a room with one door on
  its top row takes `0x122`'s layout (that door moved from the middle to cell 12, its statues between, the new door at cell 3; with
  NiDL's rooms, which did that already in `0x316` and `0xBE`, the world's door stands in the middle, drawn at x 128); one with two
  doors on top takes the middle (`0xC0`; `0x122` without NiDL's rooms; with them, whose door took its middle, the floor's right, under
  Central Circle's door); one with a door on its lower floor takes `0xBF`'s layout (that door moved to cell 11, the new one at cell
  5). The doors landing on a moved door land on it there. Kirby lands on the door he came through. These KatAM rooms are edited
  once the randomizer is done, after NiDL's edits (`FinishRooms()`, `squeakFinish`). Provisional: the owner's to place and color.
  `KatAMExpansionSqueakHubs.cs`.

## 5. Levels, stages and the order of things

- **A level is a tree of stages** from its first stage. Every other stage is entered through a branch door (in a room's middle or
  hidden, half and half), and its start gets a mirror back.
- **Only the deepest stage's goal leads to the boss stage.** The other goals end their branch, one-way, as KatAM's goal mirrors.
- **Loops are few and each has a reason** (about one per 7 rooms): one-way shortcuts home from deep stages, a two-way door between
  sibling branches, a hidden two-way door between each level and the next, one one-way throw into another level, and links with the
  KatAM area paired with the level (rooms with few doors, far from them).
- **Goal rooms keep their goal door alone**: no branch, no way back.
- **A level's switch room is found by exploring**: a mirror at a hidden, earned spot in the second half of the level (behind
  blocks Kirby breaks where it can, `SecretSpot()`) leads to it, both ways (rule 4: no one-way door into a hub room, no Mirra):
  Kirby lands on its left floor mirror, which leads back onto that mirror. Its right floor mirror goes both ways to the start of
  the stage before the boss (a mirror back in its first room, else in another of its rooms), never into the left one's room. The Fountain of Dreams' switch room has none of these: only Nightmare's
  end leads there (section 8). `PlanDoors()`.

- **Squeak Squad's worlds** follow the same rules (`PlanSqueakLevels()`), on the DS's own stages, whose doors keep their places
  (its doorways are in the rooms' tiles) and lead both ways where they can (rule 3). So:
  - a branch into a stage lands in its **first room** (on a mirror back there if it takes one), else in the earliest room Kirby
    gets to the first from (through the stage's own doors, rides and ways back: no room before is cut off), else one-way onto the
    stage's start, or such a later room fewer doors lead into (rule 2: at most 2 doors into a room); `GetsTo()`, `EntryLanding()`;
  - a new door stands only where Kirby walks to from where the DS brings him into its room (never down through a thin floor:
    7-3-2's way to 7-6-4 under its thin floors cut 7-6 off without Down and B), `Walkable()`;
  - doors go only in rooms the stage's start reaches (through the DS's own doors from every door Kirby lands on in the stage, and
    through the walls only Fire or an unported gimmick opens on the DS, which are KatAM's star blocks; where none of the DS's doors
    needs them gone, or where Fire is in the room (one of its enemies or bubbles that give it, reached from one of its doors without
    them: 6-2-5's Hot Head before its ice, room 0x533, the owner: "Room 0x533 fire gimmick is STILL not implemented as I requested"),
    the cells only Fire burns stay as the DS has them, solid or a thin floor, and only Fire's breath or Burning burns
    them (4-1-1's leafy walls and log bridge, room 0x4AC: the owner, "gimmick is not implemented [...] platforms are destructible"; the
    DS's ice too, which a cannon's shot also breaks: 6-2-3's over its fuse cannon, room 0x531, the owner: "ice blocks can only be
    destroyed with fire abilities or by going through them with a cannon"),
    walls the planner doesn't go through; a single row of blocks the DS breaks from above across a shaft is a thin floor, Kirby going
    up through it (room 0x4E4: "I cannot go up")); where no stage in a world's tree has a room taking a door (Prism Plains 1's
    are small, 2 doors each), **a stage hangs off another's way on** (below), one-way;
  - **every stage's goal is a goal door** (the owner, of room 0x420's "double door clash": "Wide doors should be replaced with goal
    doors and the expected route should be placed elsewhere, that would make the most sense"; asked whether every stage's goal: "Yes,
    every stage"): a path's end's goal (below: the stages with no way on) leads, one-way, into one of KatAM's goal games (0x3D4-0x3D6
    in turn, Central Circle after), ending the stage as KatAM's stages end; **the other goals are entrances to other areas** (the
    owner: "Squeak's maps have too many Goals, we can replace some of these to entrances to other areas, that would be much more
    interesting map design wise"), one-way, in turn as NiDL's goals (`PlanDoors()`): into a stage of a world next to its own (the one
    before or after, by the seed), into another stage of its own world (not its own, nor where its way on goes), onto a floor in a
    room fewer than 2 doors lead into (rule 2); a goal game where no such room is left. `GoalEntrance()`;
  - **the way on is a mirror of its own**, one-way onto the start of where the goal led before (or a later room there, as a branch
    lands, where 2 doors lead into its first already: rule 2) (the owner earlier: "Goal doors reach
    to the next stage correct, however keep in mind the Goal minigame doors from KatAM as well for path ending sections, 1 or 2 per
    area"): the deepest stage's into the boss stage; a stage hung off it, into that stage; the others into the world's next stage
    by number, but 1 or 2 a world (2 where it has 4 such stages or more), at the ends of paths (no stage after them first, then the
    stages nothing hangs off, the deepest first), which have none (their goal game ends the path). It stands in the latest room
    before the goal room that takes a door (the end of the stage), else in the goal room away from its goal door, else in the first
    room after it that takes one (5-3's goal is in its first room, its hub), else in the goal room past bomb chains Kirby blows up
    on his way to its goal (4-5-2's), under the rooms' exits (rule 2); placed before the loops and links, so they come first; one
    that finds no room is tried again once every room is reached (7-3's: 7-3-3 is reached on the DS only by dropping through 7-3-2's
    thin floors, till rule 9's throw), its goal leading on till then. `WayOnSpot()`, `DoorKind.WayOn`;
  - a goal room keeps the DS's own doors (they're drawn in its tiles) and gets no new one but a way on where no room before it
    takes one (the goal door stays apart: `MirrorSpacing` x 2 across, the view keeping 2 doors at most);
  - each world's boss stage (1-7, 2-7, 3-7, 4-7, 5-6, 6-7, 7-7; 5-7, a copy of 5-6, is left out as the Arena's copies are)
    is entered only through the deepest stage's way on; Squeak Squad's final stage (8-4) is not world 8's boss stage but the
    finale's (rule 8): its rooms the DS reaches by cutscenes between its fights go on **by themselves**, with no mirror or door
    (the owner: "Why is there a door in daroach's first phase fight [...] the warp should send me to the next phase automatically"):
    Dark Daroach's room once his defeat has played out, into the dark star's chase, and the room the ride after the chase lands in
    (0x5DF), into the room before Dark Nebula's (0x5E1, with its tomato), whose own door leads into his fight (the owner: "Room 0x5DF
    skips the entrance 0x5E1"; `SqueakPhaseWarps`, squeak/logic.c's `PhaseWarp`); a warp star ride of the DS's still leads on
    where it does; the last two rooms, copies of his room and the one before it, are on no way (so he's fought once); world 8's
    deepest stage has no way on, its goal game ending its path, as other path ends do;
  - the hidden two-way door between worlds leads into the next world's first stage;
  - the shortcuts home from the deepest stages (a third as many as a world has stages) land only in a room fewer than 2 doors lead
    into (rule 2), none where there's none: the goals leading into other areas (above) are the worlds' loops now;
  - **Squeak Lairs** (the owner: "Entrance 1 -> Squeak Lair with Miniboss -> Entrance 2 as an interlude between zones in the
    Squeak Squad map"): each Squeak that steals a stage's treasure on the DS (Spinni, Doc or Storo, its thief) has its hideout
    (one of the stage's rooms after its goal, where it fights with its Squeakers) made a mini-boss room (rule 8) between two of
    the stage's own rooms: a DS door of the stage (the one into the room the thief waits in, else the nearest to it; not
    hidden, Kirby gets to it, not behind blocks Kirby breaks, whose breaking took the nest drawn over them: room 0x485's, the
    owner, "a destroyable lair entrance") leads into the hideout, one-way, onto the DS's arrival there, and the hideout's one way out, shut
    until its mini-boss is beaten, leads where that door led: a door leading on through the stage (into a later room of the DS's
    order), where the stage has one, never back to where Kirby came from (the owner: "Squeak Lairs should be opening branches and
    expanding the map, not making me go in circles"). A nest stands at that door, the DS's own lair door for that room's
    world (a stump, a grassy mound, a rock pile, a castle, an igloo, a submarine, a factory, a UFO..., each with its flag), the
    warning that a fight waits past it. The way out is KatAM's one-way door on the hideout's DS doorway, where its black doorway
    was (the owner: "The one way door on the Squeak Lairs should be where the black door was"), even where Kirby lands beside it
    (Spinni's and the Squeakers' hideouts: it's shut till the fight's won); a hideout with no doorway, on a floor away from where
    he lands (rule 3). Stages with no Squeak thief (7-4) get none; 6-5 has three. With Randomize Squeak Lairs (the owner: "randomly remove
    or add these connections to these rooms in a per seed basis ... Of course, we have to have an unrandomized map as well for
    times where these won't be randomized, for this, the current layout is perfect"), the lairs are picked by the seed among each
    stage's hideouts (each one time in three; the Squeakers' hideout led by Spinni, Doc or Storo), each at a DS door the seed picks
    among the ones that can be (as above, in a room that shows the DS's nest), the rest of the map unchanged; off, as above. A DS
    nest at a door that no longer leads into a lair is taken out of the room's tiles, its door a mirror as any other (6-5-1's igloo,
    room 0x554: the owner, "double door frame");
  - the rooms a stage reaches only through its Squeaks that no lair uses (the other three hideouts of each stage, every stage's
    copies of the same four fights, and its gold-pile treasure rooms nothing leads to) are left out, nothing leading in, and off the
    map viewer (the owner, of room 0x520: "has no entrance, only an exit", then: hide them; `RomMap.HideUnusedSqueakRooms()`: a
    stage's room nothing leads into whose ways out are all mirrors; the sky rooms the rides fly through stay); a room
    after a stage's goal that isn't one of those (1-1-5, the field past its goal) is reached as any room (rule 9); the sky rooms
    the DS's warp stars fly through (3-4-5, 8-3-6, 8-3-7: nothing to stand on; and 7-2-2) are reached on those rides, as the DS's
    (3-4-4's star flies through 3-4-5 into 3-4-6, 7-2-1's through 7-2-2 into 7-2-3, 8-3-5's through 8-3-6 and 8-3-7 into 8-3-8),
    never stood in (rule 7): no door throws Kirby into one (their DS arrival is where the star comes in, at the room's edge; thrown
    there, Kirby fell below the camera's view and died);
  - each world's switch room is found by exploring: a mirror in the world's second half (its stages from the middle on by number,
    the deepest first; any of its stages if none has a spot left), both ways (rule 4): Kirby lands on its left floor mirror, which
    leads back onto it; its right floor mirror both ways with the start of the stage before the boss's (the deepest), with a mirror
    back in that stage's first room if it takes one, else in another of its rooms, else in the world's; never the left one's room
    (the owner: "no button hub can send the player to the same room"). The world's Mirra hides in its second half too, a one-way
    shortcut onto the stage before the boss's (rule 6), never into the switch room;

## 6. Mirras

- **As few as KatAM's**, at most one per room, never chained.
- **Always one-way, always hidden, never in mid-air**, and **never into a hub room** (rule 4).
- **They fall** (the owner's request): KatAM's engine's gravity is on for them, so one standing on blocks that break drops onto
  what's under them, and its door opens where it lands, not where it stood. A door is built at each cell a ported Mirra can land
  in, shown once it opens there. `mirra.c`, `MirraLandings()`.
- **Each leads to real progress**, never sideways: a level's (or world's) Mirra hides in its second half and is a shortcut onto
  the stage before its boss. `PlanDoors()`, `PlanSqueakLevels()`.
- Never in a boss room or a switch room. `MirraSpots()`.
- **Squeak Squad's** (one a world, its shortcut) stand on a floor that can't break, so they never fall: KatAM's own
  Mirra opens the door where it stands, with or without the NiDL ROM.

## 7. Warp stars and cannons

- **They are key routes to other areas and secrets**: they stay KatAM's own objects, where NiDL has them, to where NiDL's take
  Kirby. They are not turned into mirrors. `Transport`.
- **Warp stars float where NiDL puts them** (a cell's middle). **Cannons sit on their fuse** as KatAM's own do (rooms `0x7E`,
  `0x143`, `0x1F6`, `0x33B`): x the right edge of the fuse cell the rope enters, y that cell's top. `TransportSpot()`.
- **They always land Kirby safely**: on a floor, never in a pit or the room's hidden bottom rows. A cannon fires Kirby to the top of
  its room and he must fall onto a floor. `Land()`.
- **A warp star flies NiDL's own ride**, as NiDL's star flies it, frame by frame: it's off as soon as Kirby is on (a jump up, a
  bob down under him, no wait), along its own path out of the room, through the sky rooms NiDL's goes through (each entered where
  NiDL's comes in), and into the room it lands in, where Kirby tumbles off as NiDL's does (the orb, his tumble and bounce) to
  where NiDL's Kirby stands. Kirby and the star are drawn at NiDL's size, frame by frame, where NiDL shrinks them (Ice Cream
  Island 2, Orange Ocean 3), and the screen fades to white before each room change as NiDL's does. The helpers on the star ride
  with him. `NidlRides`, `WarpFlights()`, `warpstar.c`.
- No mirror is placed next to them (rule 2).
- **Squeak Squad's** (the owner: "Ensure Star and Cannon Warps are in the rooms and work.") follow the same rule: its warp stars
  are KatAM's warp stars flying Squeak Squad's own rides (its paths, through the rooms a ride passes, landing where the DS lands
  Kirby), its fuse cannons KatAM's fuse cannons on their fuses, to the door Squeak Squad's names. Its eight-direction cannons
  (in-room, Kirby shot from one to the next) are KatAM's eight-direction cannon (`0x8B`), not a way between rooms. `SqueakRides()`,
  `SqueakFuse()`, `chest.c`'s `SqueakCreateCannon`.

## 8. Bosses and mini-bosses

- **A boss room has no door out, and is the end of its branch.** Taking the shard its boss leaves is the only way out. A one-way door
  that was in a boss room goes elsewhere. A boss whose shard is owned leaves a Maxim Tomato
  instead, never the shard, and grabbing it takes Kirby out as the shard would. `bossExitsOf`,
  `gNidlShardExits`, `NidlShardExit()`.
- **A shard only ever sends Kirby to a central hub**: KatAM's to Central Circle, NiDL's to the NiDL hub, Squeak Squad's to the
  Squeak Squad hub (each world's boss, its last fight in its boss stage, leaves one: the world's spot there is Central Circle's
  door of the area of its number, where its world door will be), onto that level's door there. Never into another level or room. NiDL's empty walk-out rooms after a boss are left out of the port: nothing leads there
  any more.
- **Which shard a boss leaves can be shuffled** (Bosses Give Random Shards): KatAM's bosses always hold all 8 between them, so the
  game can be beaten from KatAM alone; NiDL's 7 that leave one (not the Power Orb nor Nightmare) spread the 8 evenly, and so do
  Squeak Squad's 8 (one each by default, world by world). An owned
  shard is always a Maxim Tomato, never a cutscene in the way.
- **The finale chain** (the owner: "Entire NiDL final boss sequence that's already ported -> Entire final boss sequence from Squeak
  Squad recreated and ported 1:1 -> KatAM's final boss. The additional sequences only appear when the ROM expension ROMs are
  added"; and its hubs: "One hub per finale (If available) Nightmare -> Fountain of Dreams hub -> its mirror -> (If available)
  Squeak Squad's final stage -> Dark Nebula -> new Dark Nebula hub -> its mirror -> (always available) KatAM's final boss. Without
  NiDL, the copy is made from Squeak Squad tiles."; then its order: "The entire daroach/dark nebula sequence should go before
  nightmare's sequences"): one hub after each finale, an interlude before the next fight, Squeak Squad's finale first. With both
  ROMs, Central Circle's Dimension Mirror and the NiDL hub's (once KatAM's 8 shards are found) lead to the start of Squeak Squad's
  final stage (8-4); its fights follow as on the DS (Dark Daroach, the rooms between going on by themselves and by its warp stars,
  then Dark Nebula, who leaves no shard), and Dark Nebula beaten, every Kirby dances out (NiDL's shard exit, `SQUEAK_FINALE_SHARD`)
  into the Dark Nebula hub: a copy of the Fountain of Dreams hub (its look, no other door in or out, no big switch, its Amazing
  Mirror high up in the middle, the Master Sword's stand under it, a Maximum Tomato on the floor's right, a Cutter and a Sword
  statue on its sides; no map's chest, the Fountain of Dreams' stays in its own hub), whose Amazing Mirror leads into NiDL's
  finale, the Power Orb's room (below); Nightmare's ending lands Kirby in the Fountain of Dreams hub, whose Amazing Mirror leads to
  KatAM's final boss sequence (0x38D). Without the NiDL ROM, Central Circle's Dimension Mirror leads to 8-4's start, the Dark
  Nebula hub's mirror to KatAM's final boss, and the Dark Nebula hub is the same layout drawn in Squeak Squad's final stage's
  tiles, Dark Nebula's far view behind it; without the Squeak Squad ROM, NiDL's finale is as below. `SqueakFinale()`,
  `SqueakShardExits()`, `BuildSqueakFinaleHub()`.
- **The Fountain of Dreams is the finale before KatAM's final boss**, reached only once KatAM has the 8 shards: Central Circle's
  Dimension Mirror and the NiDL hub's lead to the Power Orb's room (nothing else leads in; with the Squeak Squad ROM, the Dark
  Nebula hub's Amazing Mirror instead, above). The Power Orb and Nightmare leave no
  shard: beaten, the Power Orb's cinematic plays, every Kirby goes to a warp star and rides it to Nightmare's room, where his
  cinematic plays and the fight starts; beaten, Nightmare's (Kirby going down from the moon) plays and Kirby is in the Fountain
  of Dreams hub (its switch room), which has no other door in or out and no big switch: only an Amazing Mirror to 0x38D, KatAM's
  final boss sequence (unlocked by the 8 shards, as KatAM's), the Master Sword's stand, a Maximum Tomato, and a Cutter and a Sword
  statue on its sides (the owner's), and the Fountain of Dreams' map in a chest on the floor's left (the owner: "The fountain of
  dreams hub can only exist within the amazing Mirror after the nightmare fight. It's a prelude before the final fight."). The Power Orb's and Nightmare's rooms are
  never randomized.
- **Doors into boss rooms are one-way.** Nothing else (branches, links, Mirras) goes in a boss stage.
- **Two boss rooms are entered in the air**, the only landings off a floor, as NiDL's: the Power Orb's, at NiDL's own start at
  the room's bottom, where NiDL's intro flies every Kirby up through space to the fight's screen at the top, the camera rising
  with them (the fight is NiDL's Star Rod flight and takes every Kirby there at once, so nobody falls; `StarRodRoom`,
  `power_orb.c`; the owner: "when entering the Amazing Mirror, you have to copy the cinematic before the Power Orb, the one where
  Kirby flies to the Power Orb and then the battle can start"), and King Dedede's, at NiDL's own start at the room's top, Kirby
  dropping in to the ring with the camera following him down to the fight's screen (`DededeBoss`, `arena.c`).
- **A mini-boss's fight area has no door until it is beaten**: doors there show once the fight ends, whenever Kirby comes in (a
  long room's too, before the fight is on screen). The fight area for doors is its screen and the space it's fought in: the cells
  Kirby walks to from it, up to 4 cells across and 2 up or down (not past a wall). Those doors are built shut and open when the
  mini-boss is beaten. No two-way door in a mini-boss's room; a door into one throws Kirby in, one-way, and its way out is one-way
  too, never right beside the way in (but a Squeak Lair's, on its doorway: rule 5). `Arenas()`, `InArena()`, `ArenaCells()`,
  `arena.c`. A Squeak Squad fight's screen is the one the DS holds its camera on where it has one (a camera area over the fight's
  spot: the GBA's smaller screen inside it, across its middle; room 0x524's Gao Gao, the owner: "camera locks incorrectly [...] Ensure
  camera locking is properly set up for all bosses"), else round the fight's spot. `SqueakArena()`. The Squeak Lairs (rule 5) are such rooms,
  one way out each; their mini-boss, the DS's Squeak by default at its spot there, is one the randomizer's mini-boss
  randomization picks too (Include Bosses: any boss), a boss standing on the floor Kirby lands on (`SQUEAK_LAIR_FIGHT`,
  `SqueakBossFloor()`). A lair's way out shows only once its mini-boss is beaten, with or without the NiDL ROM (the owner: "Do make
  sure that these exits only appear after defeating the miniboss only"; `squeak/logic.c`'s `LairExit()`).

## 9. Every place gets you back out

- **Every room is reached** from the NiDL hub's starter mirror: a group of rooms nothing leads into gets a one-way throw into its
  first room. `Reached()`.
- **Every place Kirby can reach has a way back out** (to the hub or KatAM's rooms), **without needing Down + B** through a thin floor.
  A place with none gets a one-way throw out, into the first stage of its level that has a way out. The way-out pass in `PlanDoors()`;
  Squeak Squad's worlds the same, onto the start of the first stage of its world that has one (`PlanSqueakLevels()`).
- **Thin floors only become KatAM's undroppable kind** when, from every place Kirby arrives, dropping through leads nowhere he
  doesn't reach anyway. `ThinFloors()`. In Squeak Squad's rooms the DS's own kind decides: its `0x200` thin floors, which Kirby
  jumps up through but doesn't drop through on the DS, are KatAM's undroppable ones, its `0x300` ones droppable (the owner: "the
  platform can be passed from below but not dropped down from above. It's part of the puzzle"); the logic check drops through
  neither in its no-drop pass and never through the undroppable ones. `SqueakCollision()`.
- A one-way throw's landing never traps Kirby (rule 3), and breakable blocks a door lands Kirby inside start broken.

## 10. Chests, items and shards

- **Chests go where KatAM would put one**, as a reward for exploring (dead ends, secret rooms, behind blocks, the end of a branch),
  for a challenge, or as a surprise. Never in a boss room, a switch room or a mini-boss's fight area.
- **NiDL chests**: some of NiDL's loose consumables turn into consumable chests, sparingly (a few per level, as KatAM has). The
  ROM Expansion makes them when it ports the rooms, following KatAM's patterns, whether or not the ROM is randomized; the randomizer
  only reads them afterwards, as it reads KatAM's. A chest per 8 rooms of a level (2 to 5), one a room at most, at the best reward
  spots: a loose item behind breakable blocks, a dead end, far from where Kirby comes in; an item there becomes a chest holding it, a
  dead end with none gets a new chest as far into the room as Kirby goes. A dead end with nothing in it at all (no enemy, item or
  boss: 0x298) always gets one, over the level's count: no room is there for nothing. Always on a floor the camera shows, whole: never in a room's first or last column, which the camera shows only half of.
  `PlanChests()`.
- **Squeak Squad's dead ends reward exploring** (the owner: "There are areas in rooms that have nothing in them for no reason. It would
  be wise to reward exploration with a chest or a branching path [...] VERY IMPORTANT to reward the player. Use your critical thinking
  for how a player will approach these places"): a room's standing spots farthest from its ways in and out (its doors, the doors
  added to it and where they land Kirby, its gimmicks), 18 cells or more away by the way Kirby flies there and with nothing within 8
  cells (an item, a chest, a gimmick), get a food, the farther the bigger (a Pep Brew; past 45 cells Meat; past 80 a Maximum
  Tomato): two a room at most, 16 cells apart; never in water, a lair, a boss room or a fight's arena (room 0x549's shaft bottom).
  Squeak Squad's chests are its own treasures (128 a save), so the rewards are foods. `SqueakObjects()`.
- **A chest is listed in its room's doors list**, or opening it hangs the game: the ported rooms' lists are rebuilt after the
  randomizer (`FinishRooms()`), and KatAM's chest lists go into the table the game reads (the expansion moved it).
- **To the randomizer a chest is a consumable spot**: shuffled, a chest can land wherever a consumable was in the original game.
- **Protected, never randomized**: big switches, levers and story progression chests (and the shard chests the randomizer makes).
- **The chest options, top to bottom** (Chests & Items):
  - **No Chests is above every other chest option**: no chests at all in the game (the protected ones aside), so no shards in
    chests either (that option is greyed out). The pause screen's chest lists show only what's left.
  - **Shuffle moves chests around, never two onto one spot** (one would be lost). Unchanged keeps them where they are.
- **Mirror shards the randomizer adds**, two options, used separately or both at once:
  - **Field shards**: Unchanged (none added), Random (1 or 2) or Custom (1 or 2). Each step adds one more copy of all 8 shards, each
    copy as 8 shards lying in rooms, each one replacing a random loose item (never a chest).
  - **Add Shards in Chests**: 1 or 2. Each step adds one more copy of all 8 shards, put into existing chests that held a consumable
    (KatAM's, and NiDL's once they have them). Never a new chest, never a treasure chest, and never so many that the consumable
    chests run out (2 copies take 16 of KatAM's 41).
- **Only a boss's shard takes Kirby out of the level** (to Central Circle, or the NiDL hub). A shard from a chest or lying in a room
  plays its cutscene, then the game goes back to the same room where Kirby was: no victory dance, no warp. `NidlShardDone()`.
- **An owned shard never blocks the way**: a field shard already owned is a Maxim Tomato; a chest whose shard is owned shows open.
- **NiDL's loose items are taken once per visit**, as KatAM's: once eaten they don't come back until the game forgets them.
- **Batteries** go in the NiDL rooms too, at valuable, rewarding places: the farthest floor behind breakable blocks, else the
  farthest floor of a dead end; a battery per 8 rooms of a level (2 to 5), one a room at most, never in a chest's room, a boss room,
  a switch room or a mini-boss's fight area. Taken once per visit, as the items. `PlanChests()`.

## 11. The map viewer

- **Unrandomized ROMs (expanded or not): KatAM's map stays exactly KatAM's**, as the pause screen's area maps draw it
  (`MapVanilla`), and the NiDL levels go **around** it: never in its gaps, never moving it. Each level hugs KatAM's map, the nearest
  free spot first (then the one nearest the rooms it links to, then the squarest map), so the levels surround it on every side; the
  NiDL hub sits just outside it, on the side nearest Central Circle. `MapExpansion.Place(original)`.
- **Clusters come before routes** (the owner's rule): a NiDL level is drawn as one cluster as dense as KatAM's areas on the same map
  (the same map space per room, on average), not spread out so its lines run straight; lines may wind and cross to keep it so.
  Not tighter than KatAM's either. `MapExpansion.Tighten()`.
- **A central hub's lines share one trunk**: the fewer lines out of a hub, the better. Central Circle's and the NiDL hub's
  connections leave it along one line that branches off near each room it leads to. Only those two: other rooms linked to them
  (switch rooms, level hubs, any room) keep a line of their own each. `MapPlan.RouteAll()`.
- **Randomized ROMs**: clusters are enough, and **every cluster looks the same**: each NiDL level is laid out as compact as KatAM's
  clusters there (`MapLayout.LayoutCluster()`, its grid) and packed as close to the others as they are to each other.
  `MapExpansion.ClusterLevel()`.
- **Each level is one cluster**; a stage's rooms stay together, and a room linked only to another level sits by its own stage's
  rooms.
- **The whole map is tight and as square as it fits, with no rogue rooms**: each level goes in the free spot that keeps the map the
  most square, then the closest to its middle (on a randomized map, filling the gaps between clusters); no level is left out in a
  corner on its own.
  The tutorial and the game's end come last, under it all. **The game's end is one row, in the order it's played**: Squeak Squad's
  final stage (8-4: from its way in, through Dark Daroach's and Dark Nebula's rooms, to the Dark Nebula hub; the owner: "The squeak
  squad final boss sequence is not within this same line"), then NiDL's finale (the Power Orb's room, Nightmare's, the Fountain of
  Dreams hub), then KatAM's; Squeak Squad's first where Central Circle's Dimension Mirror leads into it (a ROM made before the
  order changed: NiDL's first). `MapExpansion.Place()`, `PlayOrder()`.
- **A randomized map has no islands of 2-4 rooms**: its clusters are whole communities of rooms (Louvain with its aggregation
  phase), and any cluster under 6 rooms joins the one it shares the most mirrors with. `MapLayout.FindClusters()`.
- Rooms are placed where their doors lead (a door on a room's right edge puts the next room to its right), as KatAM's area maps.
- **The spacing between rooms is consistent, as KatAM's** (on an unrandomized map, the levels as its area maps; on a randomized one, as its clusters), room to room, as much as it can be: no room bleeds into another. This
  holds for the NiDL levels as for KatAM's.
- **Goal rooms are drawn beside each room whose goal mirror leads to them**, as a room of their own each time, not as one room every
  goal mirror's line crosses the map to.
