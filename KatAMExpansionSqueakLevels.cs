using System;
using System.Collections.Generic;
using System.Linq;

namespace KatAMRandomizer {
    /* KatAMExpansionSqueakLevels; Squeak Squad's 8 worlds as KatAM levels, laid out by the rulebook ("Documentation/Map and Door Design
     * Rules.md"), as PlanDoors() lays NiDL's out, on Squeak Squad's own stages (PlanSqueakLevels()). The DS's own doors (its doorways,
     * drawn in the rooms' tiles, between a stage's rooms: AddSqueakRooms()) stay as they are; what this adds are KatAM mirrors:
     * • a world's regular stages are a tree from its first (its way in): every other stage is entered through a branch door in a room
     *   of another (deeper ones likelier, a big stage branching more; in a room's middle or hidden away, half and half), two-way, to a
     *   mirror back in the first room of the stage it leads to that takes one (rules 3 and 5); where no stage in the tree has a room
     *   taking a door (Prism Plains 1's are small, 2 doors each), a stage hangs off another's way on instead, one-way;
     * • every stage's goal is a goal door (the owner: "Wide doors should be replaced with goal doors and the expected route should be
     *   placed elsewhere", "Yes, every stage"); the way on is a mirror of its own in the stage (WayOnSpot()), one-way: the deepest
     *   stage's to the boss stage (SqueakBossStages), the others into the world's next stage by number, but 1 or 2 a world, at the
     *   ends of paths, whose goals lead into KatAM's goal games (GoalRooms: Central Circle after); the other goals are entrances to
     *   other areas (GoalEntrance());
     * • at most 2 doors lead into a room where the map can do it (Into(): the DS's doors and their ways back count too);
     * • the boss stage is entered only through its way on; nothing else goes in, no door goes out of a boss room (rule 8: its shard
     *   is the way out); a room of it Kirby reaches only by a cutscene on the DS (the final stage's, between its bosses) gets a mirror
     *   from the room before it, where he lands there, one-way;
     * • loops, few (rule 5): one-way shortcuts from the deepest stages back to a shallower one (a third as many as the world has
     *   stages), and a hidden two-way door between each world and the next, into its first stage (Squeak Squad's alone: never into
     *   NiDL's, the owner's);
     * • no new door in a mini-boss's room, nor a landing there; a room keeps 2 exits at most, 3 if it's big (counting the DS's), never 3
     *   doors in one view, doors kept apart, from landings and from warp stars and cannons (rule 2: SqueakSpot()).
     * • each world's switch room (KatAMExpansionSqueakHubs.cs) found by a mirror in its second half, both ways (its left floor mirror
     *   back onto it: no one-way door, no Mirra, into a hub room), its right floor mirror both ways into the stage before the boss's,
     *   another room (rule 5); the world's Mirra a shortcut onto that stage (rule 6). */
    internal static partial class KatAMExpansion {
        // The stage with each world's boss (5-7, a copy of 5-6's two rooms, is left out of the port: SqueakTestStages);
        static readonly Dictionary<int, int> SqueakBossStages = new Dictionary<int, int> { [1] = 7, [2] = 7, [3] = 7, [4] = 7, [5] = 6, [6] = 7, [7] = 7, [8] = 4 };
        const int SqueakLayoutSeed = 0x4B5353, SqueakGoalFlags = 0x23, SqueakWorlds = 8;
        // (the most doors leading into a room a door added lands Kirby in, PlanSqueakLevels()'s Into());
        const int MaxInto = 2;

        /* BuildSqueakHub(); The Squeak Squad hub (room `hub`, after the worlds' rooms), a copy of Central Circle (the owner: "The way in is
         * a copy of the main game's central circle"): Central Circle's own tiles, palettes and tilemap (KatAM's entries, found by their
         * room: NiDL's ROM draws its golden mirror into copies of them), its clouds' palettes tinted and a Squeak Squad far view behind
         * (SqueakHubLook), its collision without its doors (its hidden
         * ones, their blocks and records, NiDL's golden mirror: air); Rainbow Route's mirror (MainHubEntry, 19, 14, drawn in its tiles)
         * leads to Prism Plains 1's start, the way in, as the NiDL hub's golden one (both ways: a mirror back there, PlanSqueakLevels());
         * its way back to Central Circle a mirror at MainHubReturn, as the NiDL hub's (the owner: "The way back to the KatAM's hub should
         * be in the same position as the pink door"), in Central Circle's blue (MirrorTwin(), KatAMHubMirrorColor()), onto the grey door
         * (the owner: "the entrance door to the area is a grey door") Central Circle gets on its platform at SqueakHubDoor() (AddKatAMDoor():
         * a door cell with KatAM's door object 0x97 on it in its grey stone frame, SqueakGreyDoorDesign, open from the start, its sparkle
         * until Kirby goes through, as KatAM's new hub doors), which lands Kirby on it; Central Circle's Dimension Mirror (the owner: "Add
         * the amazing mirror to the Squeak hub"), to where Central Circle's leads (SqueakFinale()). Its world doors
         * (one per world: Central Circle's doors at MainHubDoors, the world's number's, their records and hub mirror objects, 0x8C, as
         * Central Circle's, shown by the world's big switch, SqueakSlot()) lead to the world's switch room (from `firstSwitchRoom`),
         * onto its hub door. Central Circle's door to the ability room is there too, at its spot, to the Squeak Squad ability room
         * (`abilityRoom`, BuildSqueakAbilityRoom()), shown once the Secret Map is whole (SecretMapSlot; the owner: "The Squeak Squad
         * ability room should go in the Squeak Squad hub at the same position the ability room is"). Central Circle (`cc`: as it is
         * now, read) gets its door to the hub once the randomizer is done (squeakFinish). Returns an error, or null; */
        /* SqueakHubDoor(); Where Central Circle's grey door is (the owner: "In the KatAM's hub, the SS door should be either in the position
         * where the NiDL door is if there's no NiDL expansion or next to the NiDL door if there's a NiDL expansion"): on its platform's
         * left end, the NiDL hub's pink mirror's cell (MainHubReturn), without NiDL's rooms; with them, right of that mirror, the grey
         * frame (32 pixels wide) between it and the Master Sword's stand, under the Dimension Mirror; */
        static (int x, int y) SqueakHubDoor(bool nidlRooms) => nidlRooms ? (MainHubReturn.x + 2, MainHubReturn.y) : MainHubReturn;
        // (the grey door's frame: anim 0x2C6's variant 16, KatAM's grey stone door frame, the one KatAMDesigns gives room 0x24E's door);
        const int SqueakGreyDoorDesign = 16;
        /* SqueakHubLook; The Squeak Squad hub's look (the owner: "Change the background of the Squeak Squad hub along with its palette for
         * the clouds, show me options in a screenshot"): the far view behind it (map/d_viw_NN), and the hue its clouds take, how
         * saturated, how much (0: Central Circle's, 1: all that hue) and their brightness (a factor); the owner's pick of
         * SqueakHubLooks' mock-ups: D, Prism Plains' castle with Central Circle's own cloud colors; */
        sealed record SqueakHubDesign(string Name, string View, double Hue, double Saturation, double Amount, double Brightness);
        static readonly SqueakHubDesign[] SqueakHubLooks = {
            new SqueakHubDesign("A: Cushy Cloud's sky", "map/d_viw_09.nsbtx", 205, 0.35, 0.6, 1.0),
            new SqueakHubDesign("B: twilight over the clouds", "map/d_viw_17.nsbtx", 285, 0.4, 0.65, 0.95),
            new SqueakHubDesign("C: starry night", "map/d_viw_26.nsbtx", 255, 0.5, 0.7, 0.8),
            new SqueakHubDesign("D: Prism Plains' castle", "map/d_viw_00.nsbtx", 45, 0.25, 0, 1.0),
            new SqueakHubDesign("E: the galaxy", "map/d_viw_1e.nsbtx", 265, 0.4, 0.6, 0.9),
        };
        // (the owner picked D: "The Squeak Squad hub should have this background as well", with the screenshot of D);
        static readonly SqueakHubDesign SqueakHubLook = SqueakHubLooks[3];
        // SqueakCloudTint(); A cloud color of the hub, colorized: its hue and saturation moved toward the look's by its amount, its brightness scaled;
        static int SqueakCloudTint(int color, SqueakHubDesign look) {
            (double h, double s, double v) = ToHsv(color);
            double delta = ((look.Hue - h + 540) % 360) - 180, hue = s < 0.05 ? look.Hue : (h + delta * look.Amount + 360) % 360;
            return FromHsv(hue, s + (look.Saturation - s) * look.Amount, Math.Min(1, v * look.Brightness));
        }
        const int CentralCircle = 0x321;
        /* SqueakDoorDesigns; The world doors in the Squeak Squad hub (the owner: "World theme colors", then "NiDL's hub doors are way more
         * intricate in coloring"): per world one of KatAM's door frames (anim 0x2C6's variant), the hues of its colors near `from` (within
         * `band` degrees) turned to `to` (0, 0, 0: as it is): Prism Plains the pine trees (8); Nature Notch the mossy rock (9), its greens
         * autumn orange; Cushy Cloud the clouds and stars (1); Jam Jungle the waves and flowers (11), its blues green-yellow; Vocal Volcano
         * the flames (2), redder; Ice Island the ice (6); Secret Sea the shells and water (12); Gamble Galaxy the starry night (0), its
         * blues purple, its orbs kept; their palettes (SqueakDoorPaletteOf) as the NiDL hub's doors' (DoorPalettes), its far view in 3; */
        static readonly (int design, double from, double to, double band)[] SqueakDoorDesigns = {
            (8, 0, 0, 0), (9, 100, 28, 55), (1, 0, 0, 0), (11, 205, 78, 40), (2, 30, 8, 30), (6, 0, 0, 0), (12, 0, 0, 0), (0, 228, 278, 40) };
        static readonly int[] SqueakDoorPaletteOf = { 1, 2, 0, 9, 10, 11, 12, 13 };
        const int SqueakHubViewPalettes = 3, SqueakHubTiles = 768;
        // SqueakDoorRecolor(); A door frame's color, its hue turned as the world's design says (greys, the barely colored, kept);
        static int SqueakDoorRecolor(int color, int world) {
            (int design, double from, double to, double band) d = SqueakDoorDesigns[world];
            if (d.band == 0) return color;
            (double h, double s, double v) = ToHsv(color);
            double off = ((h - d.from + 540) % 360) - 180;
            if (s < 0.18 || Math.Abs(off) > d.band) return color;
            return FromHsv((d.to + off + 360) % 360, s, v);
        }
        static string BuildSqueakHub(byte[] rom, IReadOnlyDictionary<string, int> symbols, int spriteTables, bool nidlRooms, int roomProps, int newProps, int newInfos,
                                     int roomInfos, int hub, int firstSwitchRoom, int abilityRoom, (int x, int y, byte facing) abilityLanding,
                                     (int room, int x, int y) wayIn, int navigationRoutes, int noTypes,
                                     Func<string, int, int> add, Func<List<byte>, int, int> doorsList,
                                     Func<string, (int index, int width, int height, int colors)?> viewBackground, out KatAMRoomEdit cc,
                                     out byte[] hubCollision, out int hubWidth, ref int cursor) {
            hubCollision = null;
            hubWidth = 0;
            int Props(int field) => ReadShort(rom, roomProps + CentralCircle * 0x28 + field * 2);
            int Table(string table) => nidlRooms ? roomTables[table].at : symbols[table];
            int Current(string table, int index) => ReadInt(rom, Table(table) + index * 4) - 0x08000000;
            cc = LoadKatAMRoom(rom, newProps, Table, CentralCircle);
            // (KatAM's own entry of a table for Central Circle: the one naming its room at `field`);
            int Vanilla(string table, int field, int fallback) {
                for (int i = 0; i < 0x400; i++) {
                    int entry = ReadInt(rom, symbols[table] + i * 4);
                    if (entry >> 24 != 0x08) break;
                    if (ReadShort(rom, entry - 0x08000000 + field) == CentralCircle) return i;
                }
                return fallback;
            }
            int width = hubWidth = ReadShort(rom, Current("gForegroundTilemaps", Props(12))) / 2;

            // Central Circle's collision and special records, as they are now;
            byte[] collision = cc.Collision;
            int height = collision.Length / width;
            List<byte[]> specials = cc.Specials.Select(r => (byte[])r.Clone()).ToList();
            byte[] Ending() => new byte[] { 0, 0, 0, 0, 0, 0, 0xFF, 0xFF };
            byte Facing(int x, int roomWidth) => (byte)((x - 1) * 2 < roomWidth ? 1 : 2);
            (int x, int y) greyDoor = SqueakHubDoor(nidlRooms);
            if (collision[greyDoor.y * width + greyDoor.x] != KatAMAir || collision[(greyDoor.y + 1) * width + greyDoor.x] == KatAMAir)
                return "Central Circle has no floor for the Squeak Squad door.";

            /* The hub: Central Circle's cells, its doors air, and its two doors, as the NiDL hub's (the owner: "The way back to the KatAM's
             * hub should be in the same position as the pink door"): the golden way in (MainHubEntry) and the way back to Central Circle
             * at MainHubReturn, onto Central Circle's grey door, a mirror in Central Circle's blue (drawn below); */
            hubCollision = collision.Select(v => v >= 0xFC ? KatAMAir : v).ToArray();
            if (hubCollision[MainHubReturn.y * width + MainHubReturn.x] != KatAMAir || hubCollision[(MainHubReturn.y + 1) * width + MainHubReturn.x] == KatAMAir)
                return "Central Circle has no floor for the Squeak Squad hub's way back.";
            Door wayInDoor = new Door(MainHubEntry.x, MainHubEntry.y, wayIn.room, wayIn.x, wayIn.y, 1);
            Door backDoor = new Door(MainHubReturn.x, MainHubReturn.y, CentralCircle, greyDoor.x + 1, greyDoor.y + 1, Facing(greyDoor.x + 1, width));
            List<byte> hubSpecials = new List<byte>();
            List<byte[]> templates = new List<byte[]>();
            List<byte> types = new List<byte>(), nineROM = new List<byte>();
            foreach (Door door in new[] { wayInDoor, backDoor }) {
                hubCollision[door.Y * width + door.X] = 0xFF;
                hubSpecials.AddRange(DoorRecord(door, 0xFF));
                nineROM.AddRange(NineROMEntry(door.Room, door.DestX, door.DestY));
            }
            // (the world doors: Central Circle's door's 3x3 block records, which draw it, its record leading to the world's switch room,
            // and its hub mirror object, 0x8C, on the cell above, the world's slot breaking them, as Central Circle's);
            /* (the world doors, as the NiDL hub's (KatAMExpansionHub.cs, BuildMainHub()): each world's design (SqueakDoorDesigns: one of KatAM's
             * door frames, anim 0x2C6, over its mirror, 0x2C5, as object 0x97 draws them; some of its colors turned to the world's) drawn
             * over Central Circle's room there (its tilemap: the door shut) into new tiles (ones its tilemap and blocks don't use), their
             * colors in a palette of their own (SqueakDoorPaletteOf: 0-2, which Central Circle's tilemap only takes the transparent color
             * of, its doors' blocks 1 and 2, and 9-13, the background's palette block, its far view in 6-8); the owner, of the colors
             * filtered over Central Circle's doors: "NiDL's hub doors are way more intricate in coloring"); */
            int ccInfo = ReadInt(rom, symbols["gForegroundInfo"] + Vanilla("gForegroundInfo", 14, Props(10)) * 4) - 0x08000000;
            int ccTilesPointer = ReadInt(rom, ccInfo);
            byte[] hubTiles = DecompressLZ77(rom, ccTilesPointer - 0x08000000), sourceTiles = (byte[])hubTiles.Clone();
            int ccTilemapEntry = ReadInt(rom, symbols["gForegroundTilemaps"] + Vanilla("gForegroundTilemaps", 0x1E, Props(12)) * 4) - 0x08000000;
            byte[] ccMap = DecompressLZ77(rom, ReadInt(rom, ccTilemapEntry + 0x18) - 0x08000000);
            int ccColumns = width * 2;
            int ccPaletteEntry = ReadInt(rom, symbols["gForegroundPalettes"] + Vanilla("gForegroundPalettes", 10, Props(11)) * 4) - 0x08000000;
            int ccColors = ReadInt(rom, ccPaletteEntry) - 0x08000000;
            int[] hubColors = Enumerable.Range(0, 96).Select(i => ReadShort(rom, ccColors + i * 2) & 0x7FFF)
                .Select((c, i) => i >= 4 * 16 && i % 16 != 0 ? SqueakCloudTint(c, SqueakHubLook) : c).ToArray();
            int[] sourceHubColors = (int[])hubColors.Clone();
            byte[] ccAbility = cc.Templates.FirstOrDefault(t => t[12] == HubMirrorType && t[4] == AbilityRoomSlot);
            List<int> ccAbilityEntries = ccAbility == null ? new List<int>() : specials
                .Where(r => r[0] == 1 && Math.Abs(r[2] - ReadShort(ccAbility, 6) / 16) <= 1 && r[3] >= ReadShort(ccAbility, 8) / 16 - 1 && r[3] <= ReadShort(ccAbility, 8) / 16 + 1)
                .SelectMany(r => Enumerable.Range(0, 4).Select(q => ReadShort(r, 8 + q * 2))).ToList();
            HashSet<int> usedTiles = Enumerable.Range(0, ccMap.Length / 2).Select(i => ReadShort(ccMap, i * 2) & 0x3FF)
                .Concat(ccAbilityEntries.Select(e => e & 0x3FF)).ToHashSet();
            Queue<int> freeTiles = new Queue<int>(Enumerable.Range(1, hubTiles.Length / 32 - 1).Where(t => !usedTiles.Contains(t)));
            int[][] doorColors = new int[SqueakWorlds][];
            Dictionary<(int x, int y), int[]> drawnDoors = new Dictionary<(int, int), int[]>();
            int RoomPixel(int x, int y) {
                int entry = ReadShort(ccMap, ((y / 8) * ccColumns + x / 8) * 2);
                int px = (entry & 0x400) != 0 ? 7 - x % 8 : x % 8, py = (entry & 0x800) != 0 ? 7 - y % 8 : y % 8;
                int index = sourceTiles[(entry & 0x3FF) * 32 + py * 4 + px / 2] >> (px % 2 * 4) & 0xF;
                return index == 0 ? -1 : hubColors[(entry >> 12) * 16 + index];
            }
            var doorMirror = DecodeSprite(rom, spriteTables, DoorMirrorAnim, 0);
            for (int world = 0; world < SqueakWorlds; world++) {
                (int x, int y) door = MainHubDoors[world];
                int left = (door.x - 1) * 16, top = (door.y - 2) * 16, bottomX = door.x * 16 + 8, bottomY = (door.y + 1) * 16;
                int[] area = new int[48 * 48];
                bool[] ofDoor = new bool[48 * 48];
                for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) area[y * 48 + x] = RoomPixel(left + x, top + y);
                var frame = DecodeSprite(rom, spriteTables, DoorFrameAnim, SqueakDoorDesigns[world].design);
                foreach (var sprite in new[] { doorMirror, frame }) {
                    bool recolor = sprite.pixels == frame.pixels;
                    for (int y = 0; y < sprite.height; y++)
                        for (int x = 0; x < sprite.width; x++) {
                            int color = sprite.pixels[y * sprite.width + x], ax = bottomX - sprite.originX + x - left, ay = bottomY - sprite.originY + y - top;
                            if (color < 0 || ax < 0 || ay < 0 || ax >= 48 || ay >= 48) continue;
                            area[ay * 48 + ax] = recolor ? SqueakDoorRecolor(color, world) : color;
                            ofDoor[ay * 48 + ax] = true;
                        }
                }
                bool Touched(int tx, int ty) => Enumerable.Range(0, 64).Any(i => ofDoor[(ty * 8 + i / 8) * 48 + tx * 8 + i % 8]);
                List<int> doorPixels = new List<int>();
                for (int ty = 0; ty < 6; ty++)
                    for (int tx = 0; tx < 6; tx++)
                        if (Touched(tx, ty)) for (int i = 0; i < 64; i++) if (area[(ty * 8 + i / 8) * 48 + tx * 8 + i % 8] >= 0) doorPixels.Add(area[(ty * 8 + i / 8) * 48 + tx * 8 + i % 8]);
                int[] palette = doorColors[world] = Quantize(doorPixels, 15);
                int[][] entries = new int[9][];
                for (int cell = 0; cell < 9; cell++) entries[cell] = new int[4];
                for (int ty = 0; ty < 6; ty++)
                    for (int tx = 0; tx < 6; tx++) {
                        int mapX = door.x * 2 - 2 + tx, mapY = door.y * 2 - 4 + ty, entry = ReadShort(ccMap, (mapY * ccColumns + mapX) * 2);
                        if (Touched(tx, ty)) {
                            int tile;
                            if (freeTiles.Count > 0) tile = freeTiles.Dequeue();
                            else if (hubTiles.Length / 32 < SqueakHubTiles) { tile = hubTiles.Length / 32; Array.Resize(ref hubTiles, hubTiles.Length + 32); }
                            else return "The Squeak Squad hub's doors don't fit its tiles.";
                            for (int i = 0; i < 64; i++) {
                                int color = area[(ty * 8 + i / 8) * 48 + tx * 8 + i % 8];
                                int value = color < 0 ? 0 : 1 + NearestColor(palette, color);
                                if (i % 2 == 0) hubTiles[tile * 32 + i / 2] = (byte)value; else hubTiles[tile * 32 + i / 2] |= (byte)(value << 4);
                            }
                            entry = SqueakDoorPaletteOf[world] << 12 | tile;
                        }
                        entries[ty / 2 * 3 + tx / 2][ty % 2 * 2 + tx % 2] = entry;
                    }
                for (int cell = 0; cell < 9; cell++) drawnDoors[(door.x - 1 + cell % 3, door.y - 2 + cell / 3)] = entries[cell];
            }
            // (the doors' palettes among the foreground's: its colors there; the rest go in the far view's block, below);
            for (int world = 0; world < SqueakWorlds; world++) {
                if (SqueakDoorPaletteOf[world] >= 6) continue;
                for (int i = 0; i < 15; i++) hubColors[SqueakDoorPaletteOf[world] * 16 + 1 + i] = i < doorColors[world].Length ? doorColors[world][i] : 0;
            }
            void DrawSqueakHubDoor(List<byte[]> doorBlocks) {
                foreach (byte[] block in doorBlocks)
                    if (drawnDoors.TryGetValue((block[2], block[3]), out int[] cell))
                        for (int q = 0; q < 4; q++) WriteShort(block, 8 + q * 2, cell[q]);
            }
            squeakHubDoors = new List<Door>();
            for (int world = 1; world <= SqueakWorlds; world++) {
                (int x, int y) spot = MainHubDoors[world - 1];
                (int x, int y) target = SwitchHubDoor(SqueakLayoutLevel(world));
                Door door = new Door(spot.x, spot.y, firstSwitchRoom + world - 1, target.x + 1, target.y + 1, 1, Slot: SqueakSlot(world), Kind: DoorKind.Hub);
                List<byte[]> blocks = specials.Where(r => r[0] == 1 && Math.Abs(r[2] - spot.x) <= 1 && r[3] >= spot.y - 2 && r[3] <= spot.y).ToList();
                if (blocks.Count != 9) return $"Central Circle's door at ({spot.x}, {spot.y}) isn't as it should be.";
                DrawSqueakHubDoor(blocks);
                foreach (byte[] block in blocks) hubSpecials.AddRange(block);
                hubSpecials.AddRange(DoorRecord(door, 0xFF));
                templates.Add(HubMirrorTemplate(spot.x, spot.y - 1, templates.Count, door.Slot));
                if (!types.Contains(HubMirrorType)) types.Add(HubMirrorType);
                nineROM.AddRange(NineROMEntry(door.Room, door.DestX, door.DestY));
                squeakHubDoors.Add(door);
            }
            /* (the ability room's door: Central Circle's own blocks drawing it, its record, to the Squeak Squad ability room's door (its
             * doorway, `abilityLanding`: the landing cell + 1, the facing), and its hub mirror object of SecretMapSlot; its 9ROM entry last,
             * as Central Circle's and the NiDL hub's: the game's door visits look for a door in its list, endlessly); */
            byte[] abilityTemplate = cc.Templates.FirstOrDefault(t => t[12] == HubMirrorType && t[4] == AbilityRoomSlot);
            if (abilityTemplate == null) return "Central Circle has no door to the ability room.";
            int abilityX = ReadShort(abilityTemplate, 6) / 16, abilityY = ReadShort(abilityTemplate, 8) / 16 + 1;
            byte[] abilityRecord = specials.FirstOrDefault(r => r[0] == 3 && r.Length >= 14 && r[2] == abilityX && r[3] == abilityY);
            List<byte[]> abilityBlocks = specials.Where(r => r[0] == 1 && Math.Abs(r[2] - abilityX) <= 1 && r[3] >= abilityY - 2 && r[3] <= abilityY).ToList();
            if (abilityRecord == null || ReadShort(abilityRecord, 8) != KatAMAbilityRoom || abilityBlocks.Count != 9)
                return "Central Circle's door to the ability room isn't as it should be.";
            Door abilityDoor = new Door(abilityX, abilityY, abilityRoom, abilityLanding.x, abilityLanding.y, abilityLanding.facing, Slot: SecretMapSlot,
                                        Kind: DoorKind.Hub);
            /* (its tiles in a palette the doors took, 0-2: copies in that palette's new colors, as the NiDL hub's ability door's);
             * its blocks copied (Central Circle's own are read again below); */
            abilityBlocks = abilityBlocks.Select(b => (byte[])b.Clone()).ToList();
            Dictionary<int, int> recolored = new Dictionary<int, int>();
            foreach (byte[] block in abilityBlocks)
                for (int q = 0; q < 4; q++) {
                    int entry = ReadShort(block, 8 + q * 2), owner = Array.FindIndex(SqueakDoorPaletteOf, p => p == entry >> 12);
                    if ((entry & 0x3FF) == 0 || owner < 0 || SqueakDoorPaletteOf[owner] >= 6) continue;
                    if (!recolored.TryGetValue(entry & 0xF3FF, out int copy)) {
                        int tile;
                        if (freeTiles.Count > 0) tile = freeTiles.Dequeue();
                        else if (hubTiles.Length / 32 < SqueakHubTiles) { tile = hubTiles.Length / 32; Array.Resize(ref hubTiles, hubTiles.Length + 32); }
                        else continue;
                        int source = entry & 0x3FF, sourcePalette = entry >> 12;
                        for (int i = 0; i < 32; i++) {
                            int low = sourceTiles[source * 32 + i] & 0xF, high = sourceTiles[source * 32 + i] >> 4;
                            int Recolor(int index) => index == 0 ? 0 : 1 + NearestColor(doorColors[owner], sourceHubColors[sourcePalette * 16 + index]);
                            hubTiles[tile * 32 + i] = (byte)(Recolor(low) | Recolor(high) << 4);
                        }
                        recolored[entry & 0xF3FF] = copy = sourcePalette << 12 | tile;
                    }
                    WriteShort(block, 8 + q * 2, copy | entry & 0x0C00);
                }
            foreach (byte[] block in abilityBlocks) hubSpecials.AddRange(block);
            hubSpecials.AddRange(DoorRecord(abilityDoor, 0xFF));
            byte[] abilityMirror = (byte[])abilityTemplate.Clone();
            abilityMirror[3] = (byte)templates.Count;
            abilityMirror[4] = SecretMapSlot;
            templates.Add(abilityMirror);
            nineROM.AddRange(NineROMEntry(abilityDoor.Room, abilityDoor.DestX, abilityDoor.DestY));
            squeakAbilityDoor = abilityDoor;
            /* (Central Circle's Dimension Mirror, as the NiDL hub has it: the big mirror, whole once KatAM's 8 shards are found, the way
             * into the finale then (SqueakFinale() points it where Central Circle's goes; the owner: "Add the amazing mirror to the Squeak
             * hub"); */
            byte[] dimensionMirror = cc.Templates.FirstOrDefault(t => t[12] == ShardType && t[14] == 8);
            if (dimensionMirror != null) {
                dimensionMirror = (byte[])dimensionMirror.Clone();
                dimensionMirror[3] = (byte)templates.Count;
                templates.Add(dimensionMirror);
                if (!types.Contains(ShardType)) types.Add(ShardType);
            }
            /* (its way back's mirror: Central Circle's golden one's twin at MainHubReturn, in Central Circle's blue, as the NiDL hub's
             * (MirrorTwin(), KatAMHubMirrorColor()), drawn into a copy of its tilemap; none of the tiles the doors' blocks take); */
            byte[] hubMap = (byte[])ccMap.Clone();
            IEnumerable<int> blockEntries = specials.Concat(abilityBlocks).Where(r => r[0] == 1 && r.Length >= 16).SelectMany(r => Enumerable.Range(0, 4).Select(q => ReadShort(r, 8 + q * 2)))
                .Concat(drawnDoors.Values.SelectMany(e => e)).Concat(ccAbilityEntries).ToList();
            if (hubTiles.Length / 32 < SqueakHubTiles) Array.Resize(ref hubTiles, Math.Min(SqueakHubTiles, hubTiles.Length / 32 + 24) * 32);
            MirrorTwin(hubMap, ccColumns, hubTiles, hubColors, blockEntries, CycledColors(rom, ccPaletteEntry), 3, KatAMHubMirrorColor);
            hubSpecials.AddRange(Ending());
            int collisionAt = AllocateCompressed(rom, CompressRL(hubCollision), ref cursor), specialsAt = AllocateCompressed(rom, hubSpecials.ToArray(), ref cursor);
            int hubSolidity = Allocate(ref cursor, 8, 4);
            WriteInts(rom, hubSolidity, collisionAt + 0x08000000, specialsAt + 0x08000000);
            int objects = WriteObjectList(rom, templates, types, noTypes, ref cursor);
            // (where its Dimension Mirror's object is, for SqueakFinale());
            squeakHubDimensionMirror = -1;
            for (int at = ReadInt(rom, objects) - 0x08000000; rom[at] != 0 || rom[at + 1] != 0; at += 36)
                if (rom[at + 12] == ShardType && rom[at + 14] == 8) squeakHubDimensionMirror = at;
            int navigation = BuildNavigation(rom, width, height, false, hubCollision, navigationRoutes, new List<(int, int, int, int)>(), ref cursor);
            int doors = doorsList(nineROM, 0);

            /* (its look, SqueakHubLook: Squeak Squad's far view behind it, BackgroundRates() as the NiDL hub's (KatAM's camera: the range
             * the room's height - 168), and Central Circle's clouds, its palettes 4 and 5 (scenery: its cycled colors are in palettes 0, 2
             * and 3), tinted to it, SqueakCloudTint(), in a palette entry of its own: Central Circle's, its cycles kept); */
            int paletteEntry = ReadInt(rom, symbols["gForegroundPalettes"] + Vanilla("gForegroundPalettes", 10, Props(11)) * 4) - 0x08000000;
            int sourceColors = ReadInt(rom, paletteEntry) - 0x08000000, colorsAt = Allocate(ref cursor, 0xC0, 4), paletteAt = Allocate(ref cursor, 12, 4);
            for (int i = 0; i < 96; i++) WriteShort(rom, colorsAt + i * 2, hubColors[i]);
            Array.Copy(rom, paletteEntry, rom, paletteAt, 12);
            WriteInt(rom, paletteAt, colorsAt + 0x08000000);
            WriteShort(rom, paletteAt + 10, hub);
            if (viewBackground(SqueakHubLook.View + "|" + SqueakHubViewPalettes) is not { } farView)
                return $"Squeak Squad has no far view {SqueakHubLook.View} for its hub.";
            // (the doors' colors in the far view's freed palettes, 9-13; its tiles Central Circle's with the doors' new ones);
            for (int world = 0; world < SqueakWorlds; world++) {
                if (SqueakDoorPaletteOf[world] < 6) continue;
                for (int i = 0; i < 15; i++)
                    WriteShort(rom, farView.colors + ((SqueakDoorPaletteOf[world] - 6) * 16 + 1 + i) * 2, i < doorColors[world].Length ? doorColors[world][i] : 0);
            }
            int hubInfo = Allocate(ref cursor, 16, 4), hubTilesAt = AllocateCompressed(rom, CompressLZ77(hubTiles), ref cursor);
            Array.Copy(rom, ccInfo, rom, hubInfo, 16);
            for (int i = 0; i < 3; i++) if (ReadInt(rom, hubInfo + i * 4) == ccTilesPointer) WriteInt(rom, hubInfo + i * 4, hubTilesAt + 0x08000000);
            WriteShort(rom, hubInfo + 14, hub);
            (int rateX, int rateY) = BackgroundRates(farView.width, farView.height, width * 16, height * 16 + 40);

            // (its props: Central Circle's, KatAM's own graphics, its palettes and far view, the new collision, objects, routes and doors;
            // room 0x397's info, no routes);
            Array.Copy(rom, newProps + CentralCircle * 0x28, rom, newProps + hub * 0x28, 0x28);
            WriteShorts(rom, newProps + hub * 0x28 + 7 * 2, rateX, rateY);
            WriteShort(rom, newProps + hub * 0x28 + 10 * 2, add("gForegroundInfo", hubInfo));
            WriteShort(rom, newProps + hub * 0x28 + 11 * 2, add("gForegroundPalettes", paletteAt));
            int hubTilemap = Allocate(ref cursor, 0x20, 4), hubMapAt = AllocateCompressed(rom, CompressLZ77(hubMap), ref cursor);
            Array.Copy(rom, ccTilemapEntry, rom, hubTilemap, 0x20);
            WriteInt(rom, hubTilemap + 0x18, hubMapAt + 0x08000000);
            WriteShort(rom, hubTilemap + 0x1E, hub);
            WriteShort(rom, newProps + hub * 0x28 + 12 * 2, add("gForegroundTilemaps", hubTilemap));
            WriteShort(rom, newProps + hub * 0x28 + 15 * 2, farView.index);
            WriteShort(rom, newProps + hub * 0x28 + 13 * 2, add("gSolidityMaps", hubSolidity));
            WriteShort(rom, newProps + hub * 0x28 + 16 * 2, add("gLevelObjLists", objects));
            WriteShort(rom, newProps + hub * 0x28 + 17 * 2, add("gUnk_08D63C28", navigation));
            WriteShort(rom, newProps + hub * 0x28 + 18 * 2, add("gUnk_08D640A4", doors));
            int roomInfo = Allocate(ref cursor, 0x4C, 4);
            Array.Copy(rom, ReadInt(rom, roomInfos + 0x397 * 4) - 0x08000000, rom, roomInfo, 0x4C);
            WriteShort(rom, roomInfo + 0x44, hub);
            WriteInt(rom, newInfos + hub * 4, roomInfo + 0x08000000);

            return null;
        }
        // (the hub's world doors, for the tests' door lists; its door to the ability room; its Dimension Mirror's object, or -1);
        static List<Door> squeakHubDoors = new List<Door>();
        static int squeakHubDimensionMirror = -1;
        static Door squeakAbilityDoor;

        /* BuildSqueakAbilityRoom(); The Squeak Squad ability room (room `room`, after the switch rooms; the owner: "just import Squeak
         * Squad's ability room to KatAM along with its pedestals"): Squeak Squad's own, the one room of its stage 9-1 (map/a9s1s1, the
         * Arena's: a hall of shelves, its copy abilities each on a pedestal), converted as the worlds' rooms are (its tiles, far view,
         * collision, tile animations: AddSqueakRooms()); its door (the doorway at the hall's right end, SqueakAbilityRoomDoor()) leads back
         * to the Squeak Squad hub's door to it (Central Circle's spot: where KatAM's ability room's door leads Kirby there), the hub's door
         * landing Kirby on it; its pedestals (its .doe's items, kinds 0x17 on, Squeak Squad's ability the kind less 0x16) squeak/pedestals.c's
         * (object 0x8D, its template's unk11 SqueakPedestalObject: unk12 the DS's ability, its look; unk14 KatAM's, SqueakPedestalAbility();
         * unk16 1 if its icon has pieces in the DS's other palettes), each on the floor under its spot, giving its ability to a Kirby with
         * none touching it, as KatAM's ability statues; its music KatAM's ability room's (the DS's room sets none); reached from the hub
         * once the Secret Map is whole (BuildSqueakHub(), SecretMapSlot). Returns an error, or null; */
        const int KatAMAbilityRoom = 0x3CA;
        // SecretMapSlot; The world slot the Squeak Squad hub's door to its ability room waits for: KatAM's free slot 0x1C, set while the
        // Secret Map is whole ("ROM Expansion/rooms.c"'s BigGetStateSlot, squeak.h's SECRET_MAP_SLOT);
        const byte SecretMapSlot = 0x1C;
        // (the room: Squeak Squad's area 9, stage 1; its pedestals' object, squeak.h's SQUEAK_PEDESTAL_OBJECT, its stand's foot 4 pixels
        // under the DS's spot, the frames' bottom);
        const int SqueakAbilityArea = 9, SqueakAbilityStage = 1, PedestalFoot = 4;
        const byte SqueakPedestalObject = 0x8F;

        // SqueakAbilityRoomFiles(); Squeak Squad's ability room's files (null: not in the ROM);
        static SqueakRoomFiles SqueakAbilityRoomFiles(byte[] squeak) => SqueakStageRooms(squeak, SqueakAbilityArea, SqueakAbilityStage).FirstOrDefault();
        // SqueakAbilityRoomDoor(); Its door: its doorway, the one that isn't where Kirby starts (null: none);
        static SqueakDoor SqueakAbilityRoomDoor(SqueakMap map) => map.Doors().FirstOrDefault(d => d.Kind != SqueakStartKind && d.X < map.Width && d.Y < map.Height);
        /* SqueakPedestalAbility(); KatAM's ability a pedestal gives: SqueakKatAMAbilities' (KatAM's Hi-Jump the NiDL one), and 17, Bun's,
         * KatAM's Throw (squeak.c's SQUEAK_BUN); SqueakPedestalOwn's; and the ROM Expansion's once it has them (nidlAbilitiesBuilt:
         * NiDL's, with its ROM; squeakAbilitiesBuilt: Squeak Squad's Ninja, Animal, Bubble and Metal, abilities.h's SQUEAK_ABILITY_*,
         * with both ROMs; the owner, "Squeak Squad's ability room's pedestals have nothing assigned to some of them even though
         * abilities have been implemented already"); Ghost (24) and Triple Star (26) none, not in the ROM Expansion; */
        static byte SqueakPedestalAbility(int ability) =>
            ability == 17 ? (byte)10
            : SqueakKatAMAbilities.TryGetValue(ability, out byte katam) ? (katam < FirstAbility || nidlAbilitiesBuilt ? katam : (byte)0)
            : SqueakPedestalOwn.TryGetValue(ability, out byte own) ? (own < FirstAbility || nidlAbilitiesBuilt ? own : (byte)0)
            : squeakAbilitiesBuilt && SqueakPedestalSqueak.TryGetValue(ability, out byte squeakOwn) ? squeakOwn : (byte)0;
        /* (the pedestals' others, told by their icons in the room, the DS's numbers: 12 Kirby's wooden hammer's head (taken for a paper
         * lantern, NiDL's Light, before: the owner, "Hammer pedestal in Squeak's gives light for whatever reason, even though Hammer is on
         * the base game"), KatAM's Hammer; 18 a magician's top hat, KatAM's Magic; 19 a kunai, 21 a beast's face, 22 a bubble, 23 a
         * metal ball, abilities 35-38); */
        const byte KatAMHammer = 17;
        static readonly Dictionary<int, byte> SqueakPedestalOwn = new Dictionary<int, byte> { [12] = KatAMHammer, [18] = 21 };
        static readonly Dictionary<int, byte> SqueakPedestalSqueak = new Dictionary<int, byte> { [19] = 35, [21] = 36, [22] = 37, [23] = 38 };
        /* (whether Squeak Squad's Ninja, Animal, Bubble and Metal are in this ROM, set as their looks are built, and NiDL's abilities
         * (27-34: Hi-Jump's pedestal, 15, gives none without them), with a NiDL ROM: AddEnemiesTo()); */
        static bool squeakAbilitiesBuilt, nidlAbilitiesBuilt;

        static string BuildSqueakAbilityRoom(byte[] rom, byte[] squeak, KatAMExpansionCode.Version version, Func<string, int> table, int newProps,
                                             int newInfos, int room, int hub, int navigationRoutes, int noTypes, int paletteCycles,
                                             Func<string, int, int> add, Func<List<byte>, int, int> doorsList,
                                             Func<string, (int index, int width, int height)?> viewBackground, ref int cursor) {
            SqueakRoomFiles f = SqueakAbilityRoomFiles(squeak);
            if (f == null) return "Squeak Squad's ability room wasn't found.";
            SqueakRoom abilityRoom = SqueakRoom.Load(squeak, f);
            SqueakMap map = abilityRoom.Map;
            SqueakTileset front = f.Front == null || SqueakFileAnyCase(squeak, f.Front) is not byte[] frontFile ? null : new SqueakTileset(frontFile);
            SqueakTileset main = f.Main == null || SqueakFileAnyCase(squeak, f.Main) is not byte[] mainFile ? null : new SqueakTileset(mainFile);
            int width = map.Width, height = map.Height;
            byte[] collision = (byte[])abilityRoom.Cells.Collision.Clone();
            List<(int x, int y)> blocks = abilityRoom.Cells.Blocks;
            HashSet<(int x, int y)> chains = abilityRoom.Cells.Chains, burnt = abilityRoom.Cells.Burnt;
            if (blocks.Count > 0 || chains.Count > 0) return "Squeak Squad's ability room has blocks it shouldn't.";
            if (SqueakAbilityRoomDoor(map) is not SqueakDoor door) return "Squeak Squad's ability room has no door.";

            // Its door: back to the hub's door to it, where KatAM's ability room's door leads Kirby in Central Circle (the hub its copy);
            KatAMRoomEdit katam = LoadKatAMRoom(rom, newProps, table, KatAMAbilityRoom);
            byte[] back = katam.Specials.FirstOrDefault(r => r[0] == 3 && r.Length >= 14 && ReadShort(r, 8) == CentralCircle);
            if (back == null) return "KatAM's ability room has no door back to Central Circle.";
            Door way = new Door(door.X, door.Y, hub, back[10], back[11], back[12]);
            collision[door.Y * width + door.X] = 0xFF;
            List<byte> specials = new List<byte>(DoorRecord(way, 0xFF));
            specials.AddRange(new byte[] { 0, 0, 0, 0, 0, 0, 0xFF, 0xFF });
            int collisionAt = AllocateCompressed(rom, CompressRL(collision), ref cursor), specialsAt = AllocateCompressed(rom, specials.ToArray(), ref cursor);
            int solidity = Allocate(ref cursor, 8, 4);
            WriteInts(rom, solidity, collisionAt + 0x08000000, specialsAt + 0x08000000);

            // Its look: its tiles and tile animations, its far view (shared), panning as the worlds' rooms' (AddSqueakRooms());
            SqueakForeground foreground = ConvertSqueakForeground(map, front, main, ForegroundTiles, blocks, SqueakSigns(map), chains.Union(burnt).ToHashSet());
            (int info, int palette, int tilemapEntry) = WriteSqueakForeground(rom, foreground, room, paletteCycles, ref cursor);
            (int index, int width, int height)? view = f.View == null ? null : viewBackground(f.View);
            int background = view?.index ?? ReadShort(rom, newProps + 0x3C9 * 0x28 + 15 * 2);
            (int rateX, int rateY) = view is (int, int, int) v ? BackgroundRates(v.width, v.height, width * 16, height * 16 + 32, 0) : (0, 0);
            int backgroundDown = -((8 * rateY + 0xFF) >> 8);

            // Its pedestals: its items' abilities, each on the floor under its spot (the first cell down that isn't air), its stand's foot on it;
            byte[] objectsFile = f.Objects == null ? null : SqueakFileAnyCase(squeak, f.Objects);
            if (objectsFile == null || objectsFile.Length < 8) return "Squeak Squad's ability room has no objects.";
            SqueakCharacter look = ReadSqueakCharacter(squeak, "copy", "item");
            List<byte[]> templates = new List<byte[]>();
            bool Floor(int cx, int cy) => collision[cy * width + cx] != KatAMAir;
            int items = ReadShort(objectsFile, 6);
            for (int i = 0, count = items + 2 <= objectsFile.Length ? ReadShort(objectsFile, items) : 0; i < count; i++) {
                int at = items + 2 + i * 16, ability = ReadShort(objectsFile, at + 2) - SqueakAbilityKinds;
                int x = ReadShort(objectsFile, at + 4), y = ReadShort(objectsFile, at + 6), cy = y / 16;
                if (ability < 1 || ability > SqueakPedestalAnims.Length || x / 16 >= width) continue;
                while (cy < height && !Floor(x / 16, cy)) cy++;
                if (cy >= height) return $"Squeak Squad's ability room's pedestal at ({x}, {y}) has no floor under it.";
                byte[] pedestal = ObjectTemplate(x, cy * 16 - PedestalFoot, templates.Count, HammerPegType);
                pedestal[0x11] = SqueakPedestalObject;
                pedestal[0x12] = (byte)ability;
                pedestal[0x14] = SqueakPedestalAbility(ability);
                // (its icon's pieces in the DS's other palettes, its icon's sprite: its cell, the pedestal animation's);
                int cell = look.Anims[SqueakPedestalAnims[ability - 1]].Steps[0].Cell;
                pedestal[0x16] = (byte)(look.Cells[cell].Pieces.Any(piece => piece.Attr2 >> 12 != 0) ? 1 : 0);
                templates.Add(pedestal);
            }
            if (templates.Count == 0) return "Squeak Squad's ability room has no pedestals.";
            if (templates.Count > 31) return "Squeak Squad's ability room has more pedestals than a KatAM room holds.";
            int objects = WriteObjectList(rom, templates, new List<byte> { HammerPegType }, noTypes, ref cursor);
            int navigation = BuildNavigation(rom, width, height, false, collision, navigationRoutes, new List<(int, int, int, int)>(), ref cursor);
            int doorsIndex = add("gUnk_08D640A4", doorsList(NineROMEntry(hub, way.DestX, way.DestY).ToList(), 0));
            if (doorsIndex < FirstDoorsList || doorsIndex >= FirstDoorsList + VisitedLists) return "The Squeak Squad ability room's doors list is out of rooms.c's visited doors.";

            // Its info KatAM's ability room's, its room; its camera from the room's top as the worlds' rooms'; its props;
            int roomInfo = Allocate(ref cursor, 0x4C, 4);
            Array.Copy(rom, ReadInt(rom, newInfos + KatAMAbilityRoom * 4) - 0x08000000, rom, roomInfo, 0x4C);
            WriteShort(rom, roomInfo + 0x44, room);
            WriteInt(rom, newInfos + room * 4, roomInfo + 0x08000000);
            rom[CodeAddress + version.CodeSymbols["gNidlRoomTops"] + room] = SqueakCameraTop;
            WriteShorts(rom, newProps + room * 0x28, ReadShort(rom, newProps + KatAMAbilityRoom * 0x28), 0, 0, 0x100, 0x100, 0, backgroundDown, rateX, rateY,
                        RoomFlags, add("gForegroundInfo", info), add("gForegroundPalettes", palette), add("gForegroundTilemaps", tilemapEntry),
                        add("gSolidityMaps", solidity), 0xFFFF, background, add("gLevelObjLists", objects), add("gUnk_08D63C28", navigation), doorsIndex, 0);
            return null;
        }

        /* The finale (the owner: "move the Squeak Squad final boss sequence in between of Nightmare and KatAM's final boss ... The
         * additional sequences only appear when the ROM expansion ROMs are added", then "The entire daroach/dark nebula sequence should
         * go before nightmare's sequences"): Squeak Squad's final stage (SqueakFinalStage, 8-4: Dark Daroach, the dark star's corridor
         * and shaft, Dark Nebula's coming and fight) is no world's boss stage; it's entered through Central Circle's Dimension Mirror
         * (and the NiDL hub's copy of it), first of the finales (SqueakFinale()); Dark Nebula leaves no shard (his template's
         * SqueakBossShard SqueakFinaleShard: "ROM Expansion/squeak.c" dances every Kirby out instead), his way out the Dark Nebula hub
         * (BuildSqueakFinaleHub()), its Amazing Mirror to where the mirror into the stage led: NiDL's finale (the Power Orb's room), or
         * without it KatAM's final boss; */
        static readonly (int area, int stage) SqueakFinalStage = (8, 4);
        /* SqueakPhaseWarp; The finale's stage going on by itself (PlanSqueakLevels()): from a room (Kirby's spot there: the room's arrival)
         * to a room's cell (+ 1, as a door's), once its fight is won (AfterFight) or once Kirby's in (squeak/logic.c's PhaseWarp()); */
        internal sealed record SqueakPhaseWarp(int Room, int X, int Y, int ToRoom, int ToX, int ToY, bool AfterFight);
        static readonly List<SqueakPhaseWarp> squeakPhaseWarps = new List<SqueakPhaseWarp>();
        public static IReadOnlyList<SqueakPhaseWarp> SqueakPhaseWarps => squeakPhaseWarps;
        const int SqueakFinaleShard = 0xFF;
        static (int room, int x, int y)? squeakFinaleEntry;
        /* SqueakLairPlan; A Squeak Lair (PlanSqueakLevels()): its hideout room, the Squeak fought there (its character), the DS door
         * Kirby takes into it (its room, its place in the room's list, its cell), where he lands in it and where its way out leads
         * (the room, the cell + 1); its nest the DS's own on that door (SqueakNests()); */
        internal sealed record SqueakLairPlan(int Room, int Character, int FromRoom, int FromDoor, int FromX, int FromY, (int room, int x, int y) Landing,
                                              (int room, int x, int y) Exit);
        static readonly List<SqueakLairPlan> squeakLairs = new List<SqueakLairPlan>();
        public static IReadOnlyList<SqueakLairPlan> SqueakLairs => squeakLairs;
        /* Randomize Squeak Lairs (the owner: "we can store the Unused Hideouts and actually randomize these per run, as in these hideouts
         * can be anywhere since these are area transitioners. So, it would be a good idea to randomly remove or add these connections to
         * these rooms in a per seed basis ... Of course, we have to have an unrandomized map as well for times where these won't be
         * randomized, for this, the current layout is perfect"): the seed the lairs are picked from (AddEnemies()), null for the DS's
         * thieves' hideouts. Each of a stage's hideouts is a lair one time in LairShare, its door in picked among the stage's doors that
         * can be one; the Squeakers' hideout's fight is one of LairFighters (Spinni, Doc, Storo) leading them; the rest of the map is
         * the same either way (its own generator); */
        static int? squeakLairSeed;
        const int LairShare = 3;
        static readonly int[] LairFighters = { 29, 31, 33 };
        // (a chase record's flags: 8, the stage's thief; a DS door's: 4, a hidden way (the lair doors); the Squeakers' character);
        const int SqueakThief = 8, SqueakHiddenDoor = 4, SqueakerCharacter = 27;
        static int squeakFinaleBoss = -1;
        // (the stages whose goal still leads on: no room of theirs took its way on, PlanSqueakLevels());
        static readonly List<(int area, int stage)> squeakGoalsLeadingOn = new List<(int, int)>();
        public static IReadOnlyList<(int area, int stage)> SqueakGoalsLeadingOn => squeakGoalsLeadingOn;

        /* SqueakFinale(); The finale's ways in and out of Squeak Squad's final stage (see SqueakFinalStage; the rulebook's finale chain:
         * the owner, "The entire daroach/dark nebula sequence should go before nightmare's sequences"): Central Circle's Dimension
         * Mirror (its shard object of subtype 8, +0x1E the room, +0x1A, +0x1C the landing + 1) and, with NiDL's finale in the ROM, the
         * NiDL hub's copy of it (gNidlHubRoom) lead into the stage's start; its end (`exit`) is where they led: NiDL's finale, the Power
         * Orb's room (Nightmare's ending then into the Fountain of Dreams hub, whose Amazing Mirror leads to KatAM's final boss, as
         * without Squeak Squad), else KatAM's final boss. Dark Nebula's way out is the Dark Nebula hub (BuildSqueakFinaleHub()), whose
         * Amazing Mirror leads to `exit`; `fountainHub`, the Fountain of Dreams hub's room with NiDL's finale, gives that hub its look.
         * `table`: a room table's base (NiDL's copies with its rooms). Returns an error, or null; */
        static string SqueakFinale(byte[] rom, KatAMExpansionCode.Version version, IReadOnlyDictionary<string, int> symbols, Func<string, int> table,
                                   out (int room, int x, int y) exit, out int fountainHub) {
            exit = default;
            fountainHub = -1;
            if (squeakFinaleEntry is not (int, int, int) entry) return null;
            var nightmare = bossExitsOf.FirstOrDefault(e => (e.Key.Level, e.Key.Stage, e.Key.Index) == NightmareBossRoom);
            List<int> mirrorRooms = new List<int> { EntryRoom };
            if (nightmare.Key != null && endingFlight >= 0) {
                fountainHub = nightmare.Value.room;
                int nidlHub = ReadShort(rom, CodeAddress + version.CodeSymbols["gNidlHubRoom"]);
                if (nidlHub != 0 && nidlHub != EntryRoom) mirrorRooms.Add(nidlHub);
            }
            bool found = false;
            foreach (int mirrorRoom in mirrorRooms) {
                int index = ReadShort(rom, symbols["gRoomProps"] + mirrorRoom * 0x28 + 16 * 2);
                int list = ReadInt(rom, table("gLevelObjLists") + index * 4) - 0x08000000;
                for (int at = ReadInt(rom, list) - 0x08000000; rom[at] != 0 || rom[at + 1] != 0; at += 36)
                    if (rom[at + 12] == ShardType && rom[at + 14] == 8) {
                        if (!found) exit = (ReadShort(rom, at + 0x1E), ReadShort(rom, at + 0x1A), ReadShort(rom, at + 0x1C));
                        found = true;
                        WriteShorts(rom, at + 0x1A, entry.x, entry.y, entry.room);
                        break;
                    }
                if (!found) return "Central Circle's Dimension Mirror wasn't found.";
            }
            // (the Squeak Squad hub's, BuildSqueakHub());
            if (squeakHubDimensionMirror >= 0) WriteShorts(rom, squeakHubDimensionMirror + 0x1A, entry.x, entry.y, entry.room);
            return null;
        }

        /* SqueakShardExits(); Where each world's boss's shard takes Kirby (the rulebook's rule 8: a shard only ever sends Kirby to a central
         * hub, onto the level's door there): gNidlShardExits' entries after the NiDL bosses' ("ROM Expansion/nidl_boss.c", NidlShardExit()
         * after the shard's cutscene, HookShardExit()), the Squeak Squad hub, at the world's door's spot (Central Circle's door of the area
         * of its number, MainHubDoors, as the NiDL hub's levels': the world doors themselves come with the switch rooms), each Kirby on his
         * own cell of its ground (HubGroundBeside()); */
        const int ShardExitCount = 24;
        static string SqueakShardExits(byte[] rom, KatAMExpansionCode.Version version, IReadOnlyDictionary<string, int> symbols, int hub,
                                       Dictionary<int, int> bossRooms, byte[] hubCollision, int hubWidth, (int room, int x, int y) finaleExit) {
            if (HookShardExit(rom, version) is string error) return error;
            int exits = CodeAddress + version.CodeSymbols["gNidlShardExits"], n = 0;
            while (n < ShardExitCount && ReadShort(rom, exits + n * 8) != 0) n++;
            foreach ((int room, int world) in bossRooms.OrderBy(b => b.Key)) {
                if (n >= ShardExitCount) return "Too many boss rooms for the shards' exits.";
                // (the finale's: the Dark Nebula hub, BuildSqueakFinaleHub(); no ground either side);
                if (world == SqueakFinaleShard) {
                    WriteShorts(rom, exits + n * 8, room, finaleExit.room);
                    rom[exits + n * 8 + 4] = (byte)finaleExit.x;
                    rom[exits + n * 8 + 5] = (byte)finaleExit.y;
                    rom[exits + n * 8 + 6] = rom[exits + n * 8 + 7] = 0;
                    n++;
                    continue;
                }
                (int x, int y) spot = MainHubDoors[(world - 1) % MainHubDoors.Length];
                WriteShorts(rom, exits + n * 8, room, hub);
                rom[exits + n * 8 + 4] = (byte)(spot.x + 1);
                rom[exits + n * 8 + 5] = (byte)(spot.y + 1);
                (rom[exits + n * 8 + 6], rom[exits + n * 8 + 7]) = HubGroundBeside(rom, hubCollision, hubWidth, symbols["gCollisionAttributes"], spot.x, spot.y);
                n++;
            }
            // (the map tracker's count of them, "SX": AddRooms() writes it with the NiDL rooms);
            System.Text.Encoding.ASCII.GetBytes("SX").CopyTo(rom, MapShardExits);
            WriteShort(rom, MapShardExits + 2, n);
            WriteInt(rom, MapShardExits + 4, exits + 0x08000000);
            return null;
        }

        // SqueakPlanRoom; What the plan knows of a Squeak Squad room: its place, size, KatAM collision, the DS's doors, its fights, its warp
        // stars and cannons (cells);
        internal sealed class SqueakPlanRoom {
            public int Index, Room, Area, Stage, Number, Width, Height;
            public byte[] Collision;
            public List<SqueakDoor> Doors;
            public bool Midboss, Boss;
            // (its Squeaks the DS brings out in a chase or a hideout's fight (records with flag 4): the character, the spot, the flags);
            public List<(int character, int x, int y, int flags)> Squeaks = new List<(int, int, int, int)>();
            public List<(int x, int y)> Transports = new List<(int, int)>();
            // (a room a warp star's ride flies across into another, as the DS's (3-4-5, 7-2-2, 8-3-6, 8-3-7): reached on the ride, never
            // stood in, so no door throws Kirby into it; SqueakRides()' legs between the star's room and the one it lands in);
            public bool Crossed;
            // (its stone-door switches' cells, gimmick 0, and its other gimmicks' (stone doors, lifts, clouds, boulders, fires, rocks,
            // icicles, ropes, candles) and items' (chests, foods, 1-Ups): no door, landing or way back goes in front of one, NearGimmick());
            public List<(int x, int y)> Switches = new List<(int, int)>(), Gimmicks = new List<(int, int)>();
            // (the cells its stone shutters close till a switch opens them: the ways back, which take them as walls);
            public HashSet<(int x, int y)> Shut = new HashSet<(int, int)>();
            // (its nest blocks' key and whether its front tileset draws a nest: SqueakNestKey(), SqueakNestDrawn());
            public string NestKey;
            public bool NestDrawn;
            // (the stage's rooms its warp stars and fuse cannons take Kirby to, numbered from 1);
            public List<int> Rides = new List<int>();
            // (where each of them stands, its cell, and lands Kirby: the room, the cell; for the way-out pass);
            public List<(int x, int y, int room, int toX, int toY)> RideTo = new List<(int, int, int, int, int)>();
            public byte At(int x, int y) => x < 0 || y < 0 || x >= Width || y >= Height ? KatAMSolid : Collision[y * Width + x];
        }

        // (a cell Kirby goes through: air, water, ladders, doors; star blocks too, once broken, if blocks);
        static bool SqueakOpen(byte v, bool blocks = false) => v is KatAMAir or KatAMWater or KatAMLadder or KatAMLadderTop or >= 0xFC || blocks && v == KatAMStarBlock;
        /* NearGimmick(); Whether a cell is in front of one of the room's stone-door switches (3 cells across, 2 up or down, as enemies keep
         * from doors: the owner, "There's instances where switches are in front of doors, this breaks the 3 tile rule"), or on one of its
         * other gimmicks (2 across, 2 up or down: a stone door, a lift, a fire, an icicle; 8-1-1's door stood in a stone door's pillar); */
        static bool NearGimmick(SqueakPlanRoom r, int x, int y) => r.Switches.Any(s => Math.Abs(s.x - x) <= 3 && Math.Abs(s.y - y) <= 2)
                                                                   || r.Gimmicks.Any(g => Math.Abs(g.x - x) <= 2 && Math.Abs(g.y - y) <= 2);
        // (a cell Kirby stands on: solid, slopes, thin floors, a ladder's top, blocks);
        static bool SqueakFloor(byte v) => v is (>= 0x05 and <= 0x1B) or KatAMLadderTop or (>= KatAMStarBlock and <= KatAMMetalBlock);
        // SqueakFlat(); A floor with no slope (solid, a thin floor, a ladder's top, a block): what a new door stands on (the owner: "Room
        // 0x4F6 floating door, floating doors are not allowed": its mirror stood over a slope's upper half, its bottom over the low side);
        static bool SqueakFlat(byte v) => v is KatAMSolid or KatAMThin or KatAMFirmThin or KatAMLadderTop or (>= KatAMStarBlock and <= KatAMMetalBlock);
        // SqueakGoal(); Whether a DS door is its stage's goal; SqueakArrival(), where its doors land Kirby (no room, not a goal);
        /* (a goal: flags 0x23, with bit 7 too (4-4-9's: as the doors' 0x90), whatever its room (2-8-7's names room 13 of a stage of 7, the
         * only one of the 48 that names one: the DS's goal all the same); a room's start: no room, not a goal); */
        static bool SqueakGoal(SqueakDoor d) => (d.Flags & 0x7F) == SqueakGoalFlags;
        static bool SqueakArrival(SqueakDoor d) => d.Room == SqueakNoRoom && !SqueakGoal(d);

        /* PlanSqueakLevels(); The mirrors to add to each room (by its index), from SqueakLayoutSeed; each world's way in (its first
         * stage's start: the room, cell + 1), the boss rooms (their room ids, by world) and the switch rooms' floor mirrors (by world: the
         * switch rooms are rooms `firstSwitchRoom` on, KatAMExpansionSqueakHubs.cs); */
        static Dictionary<int, List<Door>> PlanSqueakLevels(List<SqueakPlanRoom> rooms, int firstSwitchRoom, out (int room, int x, int y)[] worldStarts,
                                                           out Dictionary<int, int> bossRooms, out Dictionary<int, List<Door>> switchDoors) {
            Random random = new Random(SqueakLayoutSeed);
            Dictionary<int, List<Door>> doors = rooms.ToDictionary(r => r.Index, r => new List<Door>());
            var byStage = rooms.GroupBy(r => (r.Area, r.Stage)).ToDictionary(g => g.Key, g => g.OrderBy(r => r.Number).ToList());
            Dictionary<int, SqueakPlanRoom> byRoom = rooms.ToDictionary(r => r.Room);
            bool IsBossStage((int area, int stage) s) => SqueakBossStages.TryGetValue(s.area, out int boss) && boss == s.stage;
            HashSet<int> goalRooms = rooms.Where(r => r.Doors.Any(SqueakGoal)).Select(r => r.Room).ToHashSet();
            List<(int room, int x, int y)> landings = new List<(int, int, int)>();
            byte Facing(SqueakPlanRoom to, int x) => (byte)((x - 1) * 2 < to.Width ? 1 : 2);

            // Where Kirby stands at a cell: down to the floor;
            (int x, int y) Drop(SqueakPlanRoom r, int x, int y) {
                while (y + 1 < r.Height && SqueakOpen(r.At(x, y + 1))) y++;
                return (x, y);
            }
            // A stage's start: its first room's first arrival (the DS's kind 6, or another entrance), on the floor;
            (int room, int x, int y) StageStart((int area, int stage) s) {
                SqueakPlanRoom first = byStage[s][0];
                SqueakDoor arrival = first.Doors.FirstOrDefault(SqueakArrival);
                (int x, int y) at = arrival != null ? Drop(first, arrival.X, arrival.Y) : SqueakSpot(first, false, false) ?? (first.Width / 2, first.Height / 2);
                return (first.Room, at.x + 1, at.y + 1);
            }

            // The doors a room has (the DS's ways on, goals, and the new mirrors), and its cells taken (doors, arrivals, landings, rides);
            // (the ways back are the DS's own doors' other end, on its arrivals: not counted, as NiDL's own doors aren't, rule 2);
            int Exits(SqueakPlanRoom r) => r.Doors.Count(d => d.Room != SqueakNoRoom || SqueakGoal(d)) + doors[r.Index].Count(d => d.Kind != DoorKind.Back);
            int MaxExits(SqueakPlanRoom r) => r.Width * r.Height <= 2 * ViewWidth * (ViewHeight + 1) ? 2 : 3;
            IEnumerable<(int x, int y)> Drawn(SqueakPlanRoom r) => r.Doors.Where(d => d.Room != SqueakNoRoom || SqueakGoal(d)).Select(d => (d.X, d.Y))
                                                                           .Concat(doors[r.Index].Select(d => (d.X, d.Y)));
            IEnumerable<(int x, int y)> Taken(SqueakPlanRoom r) => Drawn(r).Concat(r.Doors.Where(SqueakArrival).Select(d => (d.X, d.Y)))
                                                                          .Concat(landings.Where(l => l.room == r.Room).Select(l => (l.x - 1, l.y - 1)));
            bool ViewFits(SqueakPlanRoom r, int x, int y) {
                List<(int x, int y)> near = Drawn(r).Where(d => Math.Abs(d.x - x) < ViewWidth && Math.Abs(d.y - y) < ViewHeight).ToList();
                for (int i = 0; i < near.Count; i++)
                    for (int j = i + 1; j < near.Count; j++) {
                        int[] xs = { x, near[i].x, near[j].x }, ys = { y, near[i].y, near[j].y };
                        if (xs.Max() - xs.Min() < ViewWidth && ys.Max() - ys.Min() < ViewHeight) return false;
                    }
                return true;
            }
            /* The rooms Kirby reaches in each stage from its start, through the DS's doors (they lead on, one-way: a room's arrival is no
             * door back) and the ones added so far; a room nothing leads into on the DS (Prism Plains 1's fifth) isn't one, until a door
             * throws him in (see the end); */
            HashSet<int> reachable = new HashSet<int>();
            /* Through(); A step Kirby takes from a cell to the next: into one he goes through (blocks broken, thin floors crossed, slopes:
             * the room's own walls only), but never down through a thin floor (rule 9: without Down and B); */
            static bool Through(SqueakPlanRoom r, int y, int nx, int ny) {
                byte v = r.At(nx, ny);
                bool through = SqueakOpen(v, true) || v is KatAMThin or KatAMFirmThin or KatAMSpikes or (>= 0x10 and <= 0x1B)
                                                       or (>= 0x01 and <= 0x0C) or (>= 0x34 and <= 0x43) or KatAMMetalBlock or (>= 0xF1 and <= 0xF3);
                return through && !(ny == y + 1 && v is KatAMThin or KatAMFirmThin or (>= 0x10 and <= 0x1B));
            }
            /* Leads(); Whether a DS door of a room is one Kirby gets to from where he comes in: its arrivals, the doors the stage's others
             * land him on, the landings of the doors added so far, joined by the cells he goes through (Through(); 7-3-1's hidden way
             * into 7-3-5, walled in by clouds, isn't: 7-3-5 gets a throw, below; 7-3-2's way on, under a thin floor, isn't either); */
            bool Leads(SqueakPlanRoom r, SqueakDoor door) {
                List<SqueakPlanRoom> stage = byStage[(r.Area, r.Stage)];
                List<(int x, int y)> starts = r.Doors.Where(d => SqueakArrival(d) || stage.Any(t => t.Doors.Any(o => o.Room + 1 == r.Number && o.Door == r.Doors.IndexOf(d))))
                                                     .Select(d => (d.X, d.Y))
                                                     .Concat(doors.Values.SelectMany(list => list).Where(d => d.Room == r.Room).Select(d => (d.DestX - 1, d.DestY - 1))).ToList();
                bool[] seen = new bool[r.Width * r.Height];
                Queue<(int x, int y)> open = new Queue<(int x, int y)>();
                foreach ((int x, int y) in starts)
                    if (x >= 0 && y >= 0 && x < r.Width && y < r.Height && !seen[y * r.Width + x]) { seen[y * r.Width + x] = true; open.Enqueue((x, y)); }
                while (open.Count > 0) {
                    (int x, int y) = open.Dequeue();
                    if (x == door.X && y == door.Y) return true;
                    foreach ((int nx, int ny) in new[] { (x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1) })
                        if (nx >= 0 && ny >= 0 && nx < r.Width && ny < r.Height && !seen[ny * r.Width + nx]
                            && (Through(r, y, nx, ny) || nx == door.X && ny == door.Y)) {
                            seen[ny * r.Width + nx] = true;
                            open.Enqueue((nx, ny));
                        }
                }
                return starts.Count == 0;
            }
            /* Walkable(); The cells Kirby gets to in a room from where the DS brings him in (its arrivals, the DS doors the stage's
             * others land him on), joined by the cells he goes through (Through(): never down through a thin floor). A new door stands
             * only on one (SqueakSpot()): an open-air flood put 7-3-2's way to 7-6-4 under its thin floors, which Kirby reached only
             * by dropping through, its way back from 7-6-4 the one way there (7-6 cut off without Down and B); */
            Dictionary<int, HashSet<(int x, int y)>> walkable = new Dictionary<int, HashSet<(int x, int y)>>();
            HashSet<(int x, int y)> Walkable(SqueakPlanRoom r) {
                if (walkable.TryGetValue(r.Room, out HashSet<(int x, int y)> cells)) return cells;
                List<SqueakPlanRoom> stage = byStage[(r.Area, r.Stage)];
                cells = r.Doors.Where(d => SqueakArrival(d) || stage.Any(t => t.Doors.Any(o => o.Room + 1 == r.Number && o.Door == r.Doors.IndexOf(d))))
                               .Select(d => (d.X, d.Y)).Where(c => c.X >= 0 && c.Y >= 0 && c.X < r.Width && c.Y < r.Height).ToHashSet();
                Queue<(int x, int y)> open = new Queue<(int x, int y)>(cells);
                while (open.Count > 0) {
                    (int x, int y) = open.Dequeue();
                    foreach ((int nx, int ny) in new[] { (x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1) })
                        if (nx >= 0 && ny >= 0 && nx < r.Width && ny < r.Height && !cells.Contains((nx, ny)) && Through(r, y, nx, ny)) {
                            cells.Add((nx, ny));
                            open.Enqueue((nx, ny));
                        }
                }
                return walkable[r.Room] = cells;
            }
            void Reach(int room) {
                Queue<int> queue = new Queue<int>();
                if (reachable.Add(room)) queue.Enqueue(room);
                while (queue.Count > 0) {
                    SqueakPlanRoom r = byRoom[queue.Dequeue()];
                    // (a lair's DS doors aren't doors: its way out is its mirror, below);
                    bool lair = squeakLairs.Any(l => l.Room == r.Room);
                    IEnumerable<int> next = r.Doors.Where(d => d.Room != SqueakNoRoom && !lair && Leads(r, d)).Select(d => byStage[(r.Area, r.Stage)].FirstOrDefault(t => t.Number == d.Room + 1)?.Room ?? -1)
                                                   .Concat(r.Rides.Select(n => byStage[(r.Area, r.Stage)].FirstOrDefault(t => t.Number == n)?.Room ?? -1))
                                                   .Concat(doors[r.Index].Select(d => d.Room)).Where(byRoom.ContainsKey);
                    foreach (int n in next) if (reachable.Add(n)) queue.Enqueue(n);
                }
            }
            // Hosts(); Whether a room takes a new door: one Kirby reaches, under its exits, not a goal room, a boss stage's, nor a mini-boss's;
            bool Hosts(SqueakPlanRoom r) => reachable.Contains(r.Room) && !r.Crossed && Exits(r) < MaxExits(r) && !goalRooms.Contains(r.Room)
                                            && !IsBossStage((r.Area, r.Stage)) && !r.Midboss && !r.Boss;

            /* SqueakSpot(); A floor cell for a mirror (door) or a landing: a floor 3 cells wide under it, open beside and above it, not
             * water, where the camera shows it (rows MirrorTop to the height - 3), one Kirby reaches from where he comes in (through star
             * blocks too), away from the room's doors, arrivals, landings and rides (2 x MirrorSpacing across, 2 up or down), the view
             * keeping 2 doors at most; in the room's middle, or hidden (the farthest from where he comes in, behind blocks); */
            // (firm: its floor no block that breaks, for a Mirra, which falls if it does, KatAM's not opening its door there);
            // (within: only among these cells, for the way-out pass);
            // (chains: through bomb chains too (0xF1-0xF3), which Kirby blows up on his way: a way on in a goal room he goes down through them, 4-5-2's);
            (int x, int y)? SqueakSpot(SqueakPlanRoom r, bool hidden, bool door, bool firm = false, HashSet<(int, int)> within = null, bool chains = false) {
                int width = r.Width, height = r.Height;
                int[] Distances(bool blocks) {
                    int[] distance = Enumerable.Repeat(-1, width * height).ToArray();
                    Queue<(int x, int y)> open = new Queue<(int, int)>();
                    foreach (SqueakDoor d in r.Doors)
                        if (d.X >= 0 && d.Y >= 0 && d.X < width && d.Y < height && distance[d.Y * width + d.X] < 0) { distance[d.Y * width + d.X] = 0; open.Enqueue((d.X, d.Y)); }
                    while (open.Count > 0) {
                        (int x, int y) = open.Dequeue();
                        foreach ((int nx, int ny) in new[] { (x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1) })
                            if (nx >= 0 && ny >= 0 && nx < width && ny < height && distance[ny * width + nx] < 0
                                && (SqueakOpen(r.At(nx, ny), blocks) || chains && blocks && r.At(nx, ny) is >= 0xF1 and <= 0xF3)) {
                                distance[ny * width + nx] = distance[y * width + x] + 1;
                                open.Enqueue((nx, ny));
                            }
                    }
                    return distance;
                }
                int[] plain = Distances(false), broken = Distances(true);
                List<(int x, int y)> taken = Taken(r).ToList();
                // (a door where Kirby walks to, Walkable(); a room the DS brings him into nowhere, anywhere; the way-out pass's own
                // cells, `within`, are where he is);
                HashSet<(int x, int y)> walk = door && within == null ? Walkable(r) : null;
                if (walk != null && walk.Count == 0) walk = null;
                (int x, int y)? best = null;
                double bestScore = double.MinValue;
                for (int y = MirrorTop; y <= height - 3; y++) {
                    for (int x = 1; x <= width - 2; x++) {
                        int distance = broken[y * width + x];
                        if (within != null && !within.Contains((x, y))) continue;
                        if (distance < 0 || r.At(x, y) != KatAMAir || !SqueakOpen(r.At(x, y - 1)) || !SqueakOpen(r.At(x - 1, y)) || !SqueakOpen(r.At(x + 1, y))) continue;
                        if (walk != null && !walk.Contains((x, y))) continue;
                        if (Enumerable.Range(x - 1, 3).Any(fx => !SqueakFloor(r.At(fx, y + 1))) || !SqueakFlat(r.At(x, y + 1))) continue;
                        if (firm && Enumerable.Range(x - 1, 3).Any(fx => r.At(fx, y + 1) is >= KatAMStarBlock and <= KatAMMetalBlock)) continue;
                        if (taken.Any(c => Math.Abs(c.x - x) < MirrorSpacing * 2 && Math.Abs(c.y - y) <= 2)) continue;
                        if (r.Transports.Any(t => Math.Abs(t.x - x) < MirrorSpacing * 2 && Math.Abs(t.y - y) <= 2) || NearGimmick(r, x, y)) continue;
                        if (door && !ViewFits(r, x, y)) continue;
                        double score = hidden ? distance + (plain[y * width + x] < 0 ? 60 : 0) : -Math.Abs(x - width / 2.0) + random.NextDouble() * 6;
                        if (score > bestScore) { bestScore = score; best = (x, y); }
                    }
                }
                return best;
            }
            // HostSpot(); A spot for a new door in a room of a stage that takes one (not its first, if it has others), bigger rooms likelier;
            // (twoWay: its way back leads into the room too, so one fewer than MaxInto doors lead into, Into());
            (SqueakPlanRoom room, int x, int y)? HostSpot((int area, int stage) s, bool hidden, bool twoWay = false) {
                List<SqueakPlanRoom> list = byStage[s];
                var order = list.Skip(list.Count > 1 ? 1 : 0).OrderByDescending(r => random.NextDouble() * (1 + r.Width * r.Height / 330.0)).Concat(list.Take(list.Count > 1 ? 1 : 0));
                foreach (SqueakPlanRoom r in order)
                    if (Hosts(r) && (!twoWay || Into(r) < MaxInto) && SqueakSpot(r, hidden, true) is (int x, int y)) return (r, x, y);
                return null;
            }
            /* EntrySpot(); Where a door into a stage stands, two-way (a branch's way back): in its first room, in its middle, if it takes
             * one; else in a later room Kirby gets to the first from (GetsTo(): entered there, no room before is cut off), the earliest;
             * else none, and the branch throws Kirby into it, one-way (EntryLanding()); a room fewer than MaxInto doors lead into
             * (Into()); */
            (SqueakPlanRoom room, int x, int y)? EntrySpot((int area, int stage) s) {
                SqueakPlanRoom first = byStage[s][0];
                foreach (SqueakPlanRoom r in byStage[s]) {
                    bool hosts = Exits(r) < MaxExits(r) && !goalRooms.Contains(r.Room) && !r.Midboss && !r.Boss && !r.Crossed && !(SqueakLair(r) && SqueakHideout(r))
                                 && Into(r) < MaxInto;
                    if (hosts && (r == first || GetsTo(r, first)) && SqueakSpot(r, false, true) is (int x, int y)) return (r, x, y);
                }
                return null;
            }
            /* Into(); How many doors lead into a room from others (the owner: "Too many rooms lead to 0x48F, there are other places you
             * know? Not everything has to lead to one single room. [...] There should be a maximum of 2 exits leading to a room"): the
             * DS's doors from the stage's other rooms (not from the hideouts and gold-pile rooms after its goal no DS door leads to: a
             * lair's way out is its mirror, where the DS's door into it led, counted as that door; the rest are left out) and its warp
             * stars and cannons, the ways back, the mirrors added so far, the switch rooms'
             * floor mirrors and the hub's golden one (intoOthers). A door added lands Kirby only in a room fewer than MaxInto lead into,
             * where there's one; */
            List<int> intoOthers = new List<int>();
            int Into(SqueakPlanRoom r) {
                int n = intoOthers.Count(room => room == r.Room);
                List<SqueakPlanRoom> stage = byStage[(r.Area, r.Stage)];
                foreach (SqueakPlanRoom t in stage)
                    if (t != r && !(SqueakLair(t) && SqueakHideout(t) && !stage.Any(u => u != t && u.Doors.Any(d => d.Room != SqueakNoRoom && !SqueakGoal(d) && d.Room + 1 == t.Number))))
                        n += t.Doors.Count(d => d.Room != SqueakNoRoom && !SqueakGoal(d) && d.Room + 1 == r.Number) + t.Rides.Count(number => number == r.Number);
                foreach (SqueakPlanRoom t in rooms)
                    if (t != r) n += doors[t.Index].Count(d => d.Room == r.Room && d.Kind != DoorKind.Lair);
                return n;
            }
            // (a room a door lands Kirby in: not a goal room, a fight's, a sky room a ride crosses, nor a hideout the Squeak Lairs keep);
            bool Lands(SqueakPlanRoom r) => !goalRooms.Contains(r.Room) && !r.Midboss && !r.Boss && !r.Crossed && !SqueakLair(r);
            /* EntryLanding(); Where a one-way door into a stage lands Kirby: its start, or a floor in another of its rooms Kirby gets to
             * its first room from (no room before cut off: GetsTo()) fewer doors lead into (Into()), unless fewer than MaxInto lead into
             * its first already: the one fewest lead into, the earliest. (The DS's doors and their ways back lead into most rooms of
             * a stage twice already, the one before and the one after; where every room has 2, the door lands where its start is); */
            (int room, int x, int y) EntryLanding((int area, int stage) s) {
                (int room, int x, int y) start = StageStart(s);
                if (!byRoom.TryGetValue(start.room, out SqueakPlanRoom first)) return start;
                int least = Into(first);
                if (least < MaxInto) return start;
                foreach (SqueakPlanRoom r in byStage[s].Where(r => r != first && Lands(r) && GetsTo(r, first)).Select(r => (r, into: Into(r))).Where(t => t.into < least)
                                                       .OrderBy(t => t.into).ThenBy(t => t.r.Number).Select(t => t.r).ToList())
                    if (SqueakSpot(r, false, false) is (int x, int y)) {
                        landings.Add((r.Room, x + 1, y + 1));
                        return (r.Room, x + 1, y + 1);
                    }
                return start;
            }
            // FreeLanding(); A floor in one of a stage's rooms fewer than MaxInto doors lead into (the fewest first), away from its doors;
            // none, if none;
            (int room, int x, int y)? FreeLanding((int area, int stage) s) {
                foreach (SqueakPlanRoom r in byStage[s].Where(Lands).Select(r => (r, into: Into(r))).Where(t => t.into < MaxInto)
                                                       .OrderBy(t => t.into).ThenBy(_ => random.Next()).Select(t => t.r).ToList())
                    if (SqueakSpot(r, false, false) is (int x, int y)) {
                        landings.Add((r.Room, x + 1, y + 1));
                        return (r.Room, x + 1, y + 1);
                    }
                return null;
            }
            /* GetsTo(); Whether Kirby gets from a room of a stage to another through the stage's own ways: the DS's doors he gets to
             * (Leads(); a lair's aren't doors), its warp stars and cannons, the ways back and the doors added so far (3-4's first room
             * is reached from its third through the second's way back, and from its sixth round the stage, through its goal room and
             * the gold-pile room after it, whose DS door leads back to its start); */
            bool GetsTo(SqueakPlanRoom r, SqueakPlanRoom to) {
                List<SqueakPlanRoom> stage = byStage[(r.Area, r.Stage)];
                HashSet<int> seen = new HashSet<int> { r.Room };
                Queue<SqueakPlanRoom> open = new Queue<SqueakPlanRoom>(new[] { r });
                while (open.Count > 0) {
                    SqueakPlanRoom t = open.Dequeue();
                    if (t == to) return true;
                    bool lair = squeakLairs.Any(l => l.Room == t.Room);
                    IEnumerable<int> next = t.Doors.Where(d => d.Room != SqueakNoRoom && !SqueakGoal(d) && !lair && Leads(t, d)).Select(d => stage.FirstOrDefault(u => u.Number == d.Room + 1)?.Room ?? -1)
                                             .Concat(t.Rides.Select(n => stage.FirstOrDefault(u => u.Number == n)?.Room ?? -1))
                                             .Concat(doors[t.Index].Select(d => d.Room));
                    foreach (int n in next)
                        if (byRoom.TryGetValue(n, out SqueakPlanRoom u) && u.Area == r.Area && u.Stage == r.Stage && seen.Add(n)) open.Enqueue(u);
                }
                return false;
            }
            // LandingIn(); Where a one-way door throws Kirby into a stage: a floor in one of its rooms away from its doors (FreeLanding());
            // where it lands him on the way in, if none (EntryLanding());
            (int room, int x, int y) LandingIn((int area, int stage) s) => FreeLanding(s) ?? EntryLanding(s);
            Door Add(SqueakPlanRoom at, int x, int y, (int room, int x, int y) to, DoorKind kind, bool oneWay, bool hidden = false) {
                Door door = new Door(x, y, to.room, to.x, to.y, byRoom.TryGetValue(to.room, out SqueakPlanRoom target) ? Facing(target, to.x) : (byte)1,
                                     OneWay: oneWay, Hidden: hidden, Kind: kind);
                doors[at.Index].Add(door);
                if (reachable.Contains(at.Room) && byRoom.ContainsKey(to.room)) Reach(to.room);
                return door;
            }
            // A two-way pair: a door at one spot to the other, and one back; Kirby lands on the door back, as KatAM's;
            void Pair((SqueakPlanRoom room, int x, int y) a, (SqueakPlanRoom room, int x, int y) b, DoorKind kind, bool hidden) {
                Add(a.room, a.x, a.y, (b.room.Room, b.x + 1, b.y + 1), kind, false, hidden);
                Add(b.room, b.x, b.y, (a.room.Room, a.x + 1, a.y + 1), kind == DoorKind.Branch ? DoorKind.BranchBack : kind, false);
            }

            /* The ways back (the owner: "Squeak Squad's rooms are plagued with 1 way mirrors. The map layouts should encourage exploration
             * with Two-ways as we defined in the rules. This makes map exploration stupidly linear"): the DS's doors only lead on (a room's
             * arrival is no door), so each gets its way back, as NiDL's one-way mirrors were made two-way (rule 3): where it lands Kirby
             * (its arrival), a door back onto it (Back), both drawn as mirrors (AddSqueakRooms()). None in a goal room (rule 5: no way
             * back), from or into a fight's room (a mini-boss's or boss's), in a boss stage (its chain into the boss room), from the rooms
             * after a stage's goal its doors don't lead to (the hideouts, the gold-pile rooms), from a hidden way (the gold-pile rooms'), where the arrival is already a door, where Kirby doesn't stand on
             * it (in mid-air: the door back on the floor under it, up to 2 cells), or crowding another door (MirrorSpacing across, 2 up or down: two mirrors in one); several DS doors
             * landing on one arrival: back to the first by room; */
            foreach (var s in byStage.Keys.Where(s => !IsBossStage(s))) {
                List<SqueakPlanRoom> list = byStage[s];
                var sources = new List<(SqueakPlanRoom from, SqueakDoor door, SqueakPlanRoom to, SqueakDoor at)>();
                foreach (SqueakPlanRoom r in list)
                    foreach (SqueakDoor d in r.Doors) {
                        if (d.Room == SqueakNoRoom || SqueakGoal(d) || (d.Flags & SqueakHiddenDoor) != 0 || d.Kind == SqueakStartKind || d.X >= r.Width || d.Y >= r.Height) continue;
                        SqueakPlanRoom to = list.FirstOrDefault(t => t.Number == d.Room + 1);
                        if (to == null || to == r) continue;
                        SqueakDoor at = d.Door < to.Doors.Count ? to.Doors[d.Door] : to.Doors.FirstOrDefault(o => o.Number == d.Door);
                        if (at != null && SqueakArrival(at)) sources.Add((r, d, to, at));
                    }
                bool Apart(SqueakPlanRoom r) => r.Midboss || r.Boss || goalRooms.Contains(r.Room) || SqueakLair(r) && SqueakHideout(r);
                // (never back into a room after the goal the stage's doors don't lead to: its gold-pile rooms and hideouts, whose doorways
                // lead back to its start, 2-2-7's, nor 1-1-5, the field past its goal, thrown into);
                /* (and only where Kirby, put back on the DS's door, gets from it to where he comes into its room (its arrival, or a door
                 * Kirby lands on), the room's stone shutters shut: past one, the DS's door is a way on only (2-2-3's top right, whose
                 * shutter opens from below: the way back there would leave him between it and 2-2-5); */
                bool Rejoins(SqueakPlanRoom r, SqueakDoor door) {
                    HashSet<(int, int)> entries = r.Doors.Where(d => SqueakArrival(d) || list.Any(t => t.Doors.Any(o => o.Room + 1 == r.Number && o.Door == r.Doors.IndexOf(d))))
                                                         .SelectMany(d => new[] { (d.X, d.Y), Drop(r, d.X, d.Y) }).ToHashSet();
                    HashSet<(int, int)> seen = new HashSet<(int, int)> { (door.X, door.Y) };
                    Queue<(int x, int y)> open = new Queue<(int, int)>(seen);
                    while (open.Count > 0) {
                        (int x, int y) = open.Dequeue();
                        if (entries.Contains((x, y))) return true;
                        foreach ((int nx, int ny) in new[] { (x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1) })
                            if (nx >= 0 && ny >= 0 && nx < r.Width && ny < r.Height && !r.Shut.Contains((nx, ny)) && Through(r, y, nx, ny) && seen.Add((nx, ny))) open.Enqueue((nx, ny));
                    }
                    return false;
                }
                foreach (var group in sources.Where(x => !SqueakLair(x.from)).GroupBy(x => (x.to.Room, x.at.X, x.at.Y))) {
                    var (from, door, to, at) = group.OrderBy(x => x.from.Number).First();
                    if (Apart(from) || Apart(to) || !Rejoins(from, door) || at.X >= to.Width || at.Y >= to.Height || !SqueakOpen(to.At(at.X, at.Y))) continue;
                    // (on the floor under the arrival: the DS starts Kirby a cell or two above it at times, and he lands there);
                    (int x, int y) back = Drop(to, at.X, at.Y);
                    if (back.y - at.Y > 2 || back.y < MirrorTop || back.y > to.Height - 3) continue;
                    if (Drawn(to).Any(c => Math.Abs(c.x - back.x) < MirrorSpacing && Math.Abs(c.y - back.y) <= 2)
                        || to.Transports.Any(t => Math.Abs(t.x - back.x) < MirrorSpacing && Math.Abs(t.y - back.y) <= 2) || NearGimmick(to, back.x, back.y)) continue;
                    doors[to.Index].Add(new Door(back.x, back.y, from.Room, door.X + 1, door.Y + 1, Facing(from, door.X + 1), Kind: DoorKind.Back));
                }
            }

            worldStarts = new (int, int, int)[SqueakWorlds + 1];
            bossRooms = new Dictionary<int, int>();
            List<(int area, int stage)> stages = byStage.Keys.OrderBy(s => s.Item1).ThenBy(s => s.Item2).ToList();
            Dictionary<(int, int), int> depthOf = new Dictionary<(int, int), int>(), childrenOf = new Dictionary<(int, int), int>();
            Dictionary<(int, int), (int, int)> parentOf = new Dictionary<(int, int), (int, int)>();
            Dictionary<(int, int), (int, int)> goalBranch = new Dictionary<(int, int), (int, int)>();
            for (int world = 1; world <= SqueakWorlds; world++) {
                List<(int area, int stage)> regular = stages.Where(s => s.area == world && !IsBossStage(s)).ToList();
                if (regular.Count == 0) continue;
                worldStarts[world] = StageStart(regular[0]);
                Reach(worldStarts[world].room);
                /* (Prism Plains 1's start: a mirror back to the Squeak Squad hub's golden one (MainHubEntry), the way in, Kirby landing on
                 * each (the owner: "Hub rooms cannot host 1 way doors"; the hub is the room before the switch rooms, BuildSqueakHub()); */
                if (world == 1 && byRoom.TryGetValue(worldStarts[world].room, out SqueakPlanRoom startRoom))
                {
                    Add(startRoom, worldStarts[world].x - 1, worldStarts[world].y - 1, (firstSwitchRoom - 1, MainHubEntry.x + 1, MainHubEntry.y + 1), DoorKind.Entry, false);
                    intoOthers.Add(startRoom.Room);
                }

                // The tree: each stage after the first hangs off one already in it (deeper ones likelier, up to 3 branches a big stage);
                Dictionary<(int, int), int> depth = new Dictionary<(int, int), int> { [regular[0]] = 0 }, children = new Dictionary<(int, int), int> { [regular[0]] = 0 };
                int Branches((int area, int stage) p) => Math.Clamp(1 + byStage[p].Count / 4, 1, 3);
                bool hiddenNext = random.Next(2) == 0;
                // (a stage hangs off the first in the tree with a room that takes a door, those under their branches first, deeper ones
                // likelier; Prism Plains 1's rooms are small, 2 doors each: its branches hang off the stages after it; the stages left
                // out wait for more to be in, round after round);
                List<(int area, int stage)> waiting = regular.Skip(1).OrderBy(_ => random.Next()).ToList();
                for (bool progress = true; progress && waiting.Count > 0;) {
                    progress = false;
                    foreach (var s in waiting.ToList()) {
                        var froms = depth.Keys.OrderBy(p => children[p] < Branches(p) ? 0 : 1).ThenByDescending(p => random.NextDouble() * (1 + depth[p])).ToList();
                        // (the branch door in a room of `from`, two-way to a mirror in `s`'s first room that takes one; else one-way, onto
                        // a floor there; each in a room fewer than MaxInto doors lead into, Into());
                        // (two-way where a room of a stage fewer lead into takes its door; else one-way);
                        (SqueakPlanRoom room, int x, int y)? entry = EntrySpot(s);
                        foreach (bool twoWay in entry != null ? new[] { true, false } : new[] { false }) {
                            foreach (var from in froms) {
                                if (HostSpot(from, hiddenNext, twoWay) is not (SqueakPlanRoom, int, int) at) continue;
                                if (twoWay && entry is (SqueakPlanRoom, int, int) there) Pair(at, there, DoorKind.Branch, hiddenNext);
                                else Add(at.room, at.x, at.y, EntryLanding(s), DoorKind.Branch, true, hiddenNext);
                                hiddenNext = !hiddenNext;
                                children[from]++;
                                depth[s] = depth[from] + 1;
                                parentOf[s] = from;
                                children[s] = 0;
                                waiting.Remove(s);
                                progress = true;
                                break;
                            }
                            if (!waiting.Contains(s)) break;
                        }
                        // (none takes a door: a stage's goal door, unused, leads on into it instead, one-way, as the DS's goals lead on);
                        if (!waiting.Contains(s)) continue;
                        foreach (var from in froms) {
                            if (goalBranch.ContainsKey(from) || !byStage[from].Any(r => r.Doors.Any(SqueakGoal))) continue;
                            goalBranch[from] = s;
                            Reach(StageStart(s).room);
                            children[from]++;
                            depth[s] = depth[from] + 1;
                            parentOf[s] = from;
                            children[s] = 0;
                            waiting.Remove(s);
                            progress = true;
                            break;
                        }
                    }
                }
                foreach (var pair in depth) depthOf[pair.Key] = pair.Value;
                foreach (var pair in children) childrenOf[pair.Key] = pair.Value;
            }

            /* The goals (the owner, of room 0x420's "double door clash": "Wide doors should be replaced with goal doors and the expected
             * route should be placed elsewhere, that would make the most sense"; asked whether every stage's goal: "Yes, every stage"):
             * every stage's goal is a goal door (the DS's goal doors: a mirror on each, their wide doorways taken out, AddSqueakRooms()'s
             * SqueakGoalDoorways()). The way on its goal was is a mirror of its own elsewhere in the stage (WayOnSpot()), one-way onto
             * the start of where it led: the deepest stage's, the boss stage; a stage hung off its goal (goalBranch: Prism Plains 1's
             * small rooms took no branch door), that stage; the others, the world's next stage by number, but 1 or 2 a world, at the
             * ends of paths, which end there (the owner: "keep in mind the Goal minigame doors from KatAM as well for path ending
             * sections, 1 or 2 per area"): those with no stage after them first (never the boss stage), then the stages nothing hangs
             * off, the deepest first; 2 where the world has 4 such goals or more. The goal of a path's end leads into one of KatAM's goal
             * games (GoalRooms, in turn; Central Circle after), ending the stage as KatAM's stages end; the others' goals are entrances
             * to other areas (the owner: "Squeak's maps have too many Goals, we can replace some of these to entrances to other areas,
             * that would be much more interesting map design wise"), GoalEntrance(). Where no room of the stage takes the way on, its
             * goal leads on as before (squeakGoalsLeadingOn counts them); */
            Dictionary<(int, int), (int room, int x, int y)> goals = new Dictionary<(int, int), (int, int, int)>();
            List<((int area, int stage) from, (int area, int stage) to)> waysOn = new List<((int, int), (int, int))>();
            // (the stages whose goal is an entrance to another area, and their turn in their world, GoalEntrance());
            Dictionary<(int, int), int> entranceGoals = new Dictionary<(int, int), int>();
            for (int world = 1; world <= SqueakWorlds; world++) {
                List<(int area, int stage)> reached = stages.Where(s => s.area == world && depthOf.ContainsKey(s)).ToList();
                if (reached.Count == 0) continue;
                var gate = reached.OrderByDescending(s => depthOf[s]).ThenByDescending(s => s.stage).First();
                // (Squeak Squad's final stage isn't world 8's boss stage: it's the finale's, SqueakFinalStage);
                var boss = stages.FirstOrDefault(s => s.area == world && IsBossStage(s) && s != SqueakFinalStage);
                List<(int area, int stage)> others = reached.Where(s => !goalBranch.ContainsKey(s) && !(s == gate && boss != default)).ToList();
                (int area, int stage)? NextStage((int area, int stage) s) =>
                    reached.Where(t => t.stage > s.stage && !IsBossStage(t)).OrderBy(t => t.stage).Cast<(int, int)?>().FirstOrDefault();
                int games = others.Count >= 4 ? 2 : Math.Min(1, others.Count);
                List<(int area, int stage)> toGames = others.Where(s => NextStage(s) == null)
                    .Concat(others.Where(s => NextStage(s) != null && childrenOf.GetValueOrDefault(s) == 0).OrderByDescending(s => depthOf[s]).ThenByDescending(s => s.stage))
                    .Concat(others.OrderByDescending(s => depthOf[s])).Distinct().ToList();
                toGames = toGames.Take(Math.Max(games, others.Count(s => NextStage(s) == null))).ToList();
                int ends = 0, turn = 0;
                foreach (var s in reached) {
                    goals[s] = (GoalRooms[(world + ends++) % GoalRooms.Length], GoalLanding.x, GoalLanding.y);
                    if (!toGames.Contains(s)) entranceGoals[s] = turn++;
                    if (goalBranch.TryGetValue(s, out var child)) waysOn.Add((s, child));
                    else if (s == gate && boss != default) waysOn.Add((s, boss));
                    else if (!toGames.Contains(s)) waysOn.Add((s, NextStage(s).Value));
                }
            }
            /* WayOnSpot(); Where a stage's way on stands: in the latest of its rooms before its goal room that takes a door (the end of
             * the stage, near where its goal was), else in its goal room away from its goal door (2 x MirrorSpacing across, the view
             * keeping 2 doors at most: SqueakSpot()), else in the first room after it that takes one, else in its goal room past bomb
             * chains Kirby blows up on his way to its goal; under its exits (rule 2); */
            (SqueakPlanRoom room, int x, int y)? WayOnSpot((int area, int stage) s) {
                List<SqueakPlanRoom> list = byStage[s];
                SqueakPlanRoom goalRoom = list.FirstOrDefault(r => r.Doors.Any(SqueakGoal));
                int goalNumber = goalRoom?.Number ?? int.MaxValue;
                foreach (SqueakPlanRoom r in list.Where(r => r.Number < goalNumber).OrderByDescending(r => r.Number))
                    if (Hosts(r) && SqueakSpot(r, false, true) is (int x, int y)) return (r, x, y);
                if (goalRoom != null && reachable.Contains(goalRoom.Room) && !goalRoom.Crossed && Exits(goalRoom) < MaxExits(goalRoom) && !goalRoom.Midboss && !goalRoom.Boss
                    && SqueakSpot(goalRoom, false, true) is (int gx, int gy))
                    return (goalRoom, gx, gy);
                // (a goal in the stage's first room, its hub (5-3's): any of its rooms that takes one);
                foreach (SqueakPlanRoom r in list.Where(r => r.Number > goalNumber).OrderBy(r => r.Number))
                    if (Hosts(r) && SqueakSpot(r, false, true) is (int ax, int ay)) return (r, ax, ay);
                // (a goal room Kirby goes down through bomb chains to its goal, 4-5-2's: on his way there);
                if (goalRoom != null && reachable.Contains(goalRoom.Room) && Exits(goalRoom) < MaxExits(goalRoom) && !goalRoom.Midboss && !goalRoom.Boss
                    && SqueakSpot(goalRoom, false, true, chains: true) is (int cx, int cy))
                    return (goalRoom, cx, cy);
                return null;
            }
            squeakGoalsLeadingOn.Clear();
            foreach (((int area, int stage) from, (int area, int stage) to) in waysOn) {
                if (WayOnSpot(from) is (SqueakPlanRoom room, int x, int y)) Add(room, x, y, EntryLanding(to), DoorKind.WayOn, true);
                else {
                    goals[from] = EntryLanding(to);
                    squeakGoalsLeadingOn.Add(from);
                }
            }
            /* GoalEntrance(); Where a goal that isn't a path's end leads, in turn, as NiDL's goals do (PlanDoors()): into a stage of a
             * world next to its own (the one before or after, by the seed), into another stage of its own world (not its own, nor
             * where its way on goes); one-way, onto a floor in one of that stage's rooms fewer than MaxInto doors lead into
             * (FreeLanding()); none (its goal game), if none takes it; */
            (int room, int x, int y)? GoalEntrance((int area, int stage) s, int turn) {
                IEnumerable<(int area, int stage)> them;
                if (turn % 2 == 0) {
                    int other = s.area == 1 ? 2 : s.area == SqueakWorlds ? s.area - 1 : s.area + (random.Next(2) == 0 ? -1 : 1);
                    them = stages.Where(t => t.area == other && depthOf.ContainsKey(t));
                } else {
                    List<(int area, int stage)> on = waysOn.Where(w => w.from == s).Select(w => w.to).ToList();
                    them = stages.Where(t => t.area == s.area && depthOf.ContainsKey(t) && t != s && !on.Contains(t));
                }
                foreach (var t in them.OrderBy(_ => random.Next()).ToList())
                    if (FreeLanding(t) is (int, int, int) landing) return landing;
                return null;
            }
            foreach (SqueakPlanRoom r in rooms)
                foreach (SqueakDoor goal in r.Doors.Where(SqueakGoal))
                    if (goals.TryGetValue((r.Area, r.Stage), out var to) && goal.X < r.Width && goal.Y < r.Height) {
                        if (!squeakGoalsLeadingOn.Contains((r.Area, r.Stage)) && entranceGoals.TryGetValue((r.Area, r.Stage), out int turn)
                            && GoalEntrance((r.Area, r.Stage), turn) is (int, int, int) entrance) {
                            goals[(r.Area, r.Stage)] = to = entrance;
                            entranceGoals.Remove((r.Area, r.Stage));
                        }
                        // (a mirror on it, wherever it leads, its wide black doorway gone: the owner, "I think we can drop the wide black
                        // doors and replace them with regular mirrors since these look very odd in-game");
                        doors[r.Index].Add(new Door(goal.X, goal.Y, to.room, to.x, to.y, byRoom.TryGetValue(to.room, out SqueakPlanRoom target) ? Facing(target, to.x) : (byte)1,
                                                    OneWay: true, Kind: DoorKind.Goal));
                    }

            /* The boss stages: the DS's doors on (into the boss room: one-way, there's none back); a room the DS reaches only by a
             * cutscene (no door or warp star of the stage leads to it: the final stage's, between its fights, room 5 to 7, 6 to 9...)
             * gets a mirror, one-way, from the first room before it with no way on yet (its fight's end), where Kirby lands there; the
             * last room with a boss is the world's boss room. A warp star is a way on (8-4's rides, 3 to 4 to 5: the star lands Kirby
             * where the DS does; its arrival door in 8-4-4 is under the room's floor, in its last rows); */
            /* (in the finale's stage, SqueakFinalStage, no mirror: the room goes on by itself, SqueakPhaseWarps (the owner: "the warp should
             * send me to the next phase automatically"): after Dark Daroach's fight, into the chase; from where the chase's ride lands,
             * a8s4s5 (Dark Nebula's coming, which the port plays in his own room), into the room before his, a8s4s7 (with its tomato;
             * where the DS brings Kirby back after a lost life), whose own door leads into his fight (the owner: "Room 0x5DF skips the
             * entrance 0x5E1"), not straight into his room as the DS's stage switches to a8s4s6); */
            squeakPhaseWarps.Clear();
            foreach (var s in stages.Where(IsBossStage)) {
                List<SqueakPlanRoom> list = byStage[s];
                HashSet<int> led = list.SelectMany(r => r.Doors.Where(d => d.Room != SqueakNoRoom).Select(d => d.Room + 1).Concat(r.Rides)).ToHashSet();
                List<SqueakPlanRoom> ends = new List<SqueakPlanRoom>();
                foreach (SqueakPlanRoom next in list) {
                    if (next != list[0] && !led.Contains(next.Number) && ends.Count > 0) {
                        SqueakPlanRoom before = ends[0];
                        ends.RemoveAt(0);
                        (int x, int y) arrival = before.Doors.FirstOrDefault(SqueakArrival) is SqueakDoor d ? Drop(before, d.X, d.Y) : (before.Width / 2, before.Height / 2);
                        SqueakPlanRoom to = next;
                        (int x, int y) landing = to.Doors.FirstOrDefault(SqueakArrival) is SqueakDoor n ? Drop(to, n.X, n.Y) : (to.Width / 2, to.Height / 2);
                        if (s == SqueakFinalStage) squeakPhaseWarps.Add(new SqueakPhaseWarp(before.Room, arrival.x, arrival.y, to.Room, landing.x + 1, landing.y + 1, before.Boss));
                        else Add(before, arrival.x, arrival.y, (to.Room, landing.x + 1, landing.y + 1), DoorKind.Boss, true);
                    }
                    if (!next.Doors.Any(d => d.Room != SqueakNoRoom) && next.Rides.Count == 0) ends.Add(next);
                }
                if (list.LastOrDefault(r => r.Boss) is SqueakPlanRoom bossRoom) bossRooms[bossRoom.Room] = s.area;
            }
            /* (the finale's part, SqueakFinalStage: its way in where the finale leads in (squeakFinaleEntry: its start), its boss's way out
             * where the finale goes on (SqueakFinaleShard: no shard, SqueakShardExits()); */
            squeakFinaleEntry = null;
            squeakFinaleBoss = -1;
            if (byStage.ContainsKey(SqueakFinalStage) && byStage[SqueakFinalStage].LastOrDefault(r => r.Boss) is SqueakPlanRoom finalBoss) {
                squeakFinaleEntry = StageStart(SqueakFinalStage);
                squeakFinaleBoss = finalBoss.Room;
                bossRooms[finalBoss.Room] = SqueakFinaleShard;
            }

            /* Loops, few and each for a reason: one-way shortcuts from the deepest stages back to one at least two branches shallower
             * (else any shallower), a third as many as a world has stages, each onto a room fewer than MaxInto doors lead into (none
             * where there's none); a hidden two-way door between each world and the next; */
            for (int world = 1; world <= SqueakWorlds; world++) {
                List<(int area, int stage)> reached = stages.Where(s => s.area == world && depthOf.ContainsKey(s)).ToList();
                foreach (var a in reached.OrderByDescending(s => depthOf[s]).Take(Math.Max(1, reached.Count / 3))) {
                    var home = reached.Where(s => depthOf[s] <= depthOf[a] - 2).ToList();
                    if (home.Count == 0) home = reached.Where(s => depthOf[s] < depthOf[a]).ToList();
                    if (home.Count == 0) continue;
                    // (onto a floor in a room fewer than MaxInto doors lead into, FreeLanding(): none, no shortcut);
                    if (HostSpot(a, true) is not (SqueakPlanRoom, int, int) at) continue;
                    foreach (var h in home.OrderBy(_ => random.Next()).ToList())
                        if (FreeLanding(h) is (int, int, int) landing) {
                            Add(at.room, at.x, at.y, landing, DoorKind.Loop, true, true);
                            break;
                        }
                }
                if (world == SqueakWorlds) continue;
                List<(int area, int stage)> next = stages.Where(s => s.area == world + 1 && depthOf.ContainsKey(s)).ToList();
                if (reached.Count == 0 || next.Count == 0) continue;
                // (into the next world's first stage, its way in: its tree is reached from there; from any of ours that takes a door);
                var theirs = next[0];
                (SqueakPlanRoom room, int x, int y)? way = EntrySpot(theirs);
                List<(int area, int stage)> ourStages = reached.OrderBy(_ => random.Next()).ToList();
                bool linked = false;
                foreach (bool twoWay in way != null ? new[] { true, false } : new[] { false }) {
                    foreach (var ours in ourStages)
                        if (HostSpot(ours, true, twoWay) is (SqueakPlanRoom, int, int) here) {
                            if (twoWay && way is (SqueakPlanRoom, int, int) there) Pair(here, there, DoorKind.Link, true);
                            else Add(here.room, here.x, here.y, EntryLanding(theirs), DoorKind.Link, true, true);
                            linked = true;
                            break;
                        }
                    if (linked) break;
                }
            }
            /* The switch rooms (rule 5): both floor mirrors two-way, into two different rooms (the owner: "no button hub can send the
             * player to the same room, we have 2 doors for a reason so players never get stuck and keep cycling through the areas"), and
             * no Mirra into one (the owner: "Mirra enemies do not directly unlock button hub rooms, though defeating them often clears the
             * path to reach those rooms. Meaning, no Mirra can go to a hub room"): the right one with the start of the stage before the
             * boss's (the deepest: its goal leads there), a mirror back in its first room if it takes one (EntrySpot()), else in another
             * of its rooms (else of the world's); the left one with a mirror in the world's second half (its stages from the middle on by
             * number, the deepest first; any of its stages if none has a spot left), never in the right one's room. The world's Mirra
             * hides in its second half too (another room, on a floor that can't break), a one-way shortcut onto the stage before the
             * boss's (rule 6: real progress); */
            switchDoors = new Dictionary<int, List<Door>>();
            for (int world = 1; world <= SqueakWorlds; world++) {
                List<(int area, int stage)> reached = stages.Where(s => s.area == world && depthOf.ContainsKey(s)).ToList();
                if (reached.Count == 0) continue;
                int switchRoom = firstSwitchRoom + world - 1, level = SqueakLayoutLevel(world);
                (int x, int y)[] sides = SwitchSides(level);
                byte FacingOf((int x, int y) side) => (byte)(side.x * 2 < SwitchWidth ? 1 : 2);
                var gate = reached.OrderByDescending(s => depthOf[s]).ThenByDescending(s => s.stage).First();
                int half = reached.Max(t => t.stage) / 2;
                IEnumerable<(int area, int stage)> SecondHalfFirst() =>
                    reached.Where(s => s.stage > half).OrderByDescending(s => depthOf[s]).ThenByDescending(s => s.stage)
                           .Concat(reached.Where(s => s.stage <= half).OrderByDescending(s => depthOf[s]).ThenByDescending(s => s.stage));
                // (a spot for a two-way door (or a Mirra's: hidden, its floor firm) in a room of these stages not taken; a two-way one in a
                // room fewer than MaxInto doors lead into (Into()) if `few`, else the fewest first);
                (SqueakPlanRoom room, int x, int y)? SpotIn(IEnumerable<(int area, int stage)> order, HashSet<int> taken, bool mirra, bool few = false) {
                    foreach (var s in order)
                        foreach (SqueakPlanRoom r in byStage[s].Where(r => Hosts(r) && !taken.Contains(r.Room) && (!few || Into(r) < MaxInto))
                                                               .OrderBy(r => few || mirra ? 0 : Into(r)).ThenBy(_ => random.Next()).ToList())
                            if (SqueakSpot(r, mirra, true, mirra) is (int x, int y)) return (r, x, y);
                    return null;
                }
                HashSet<int> taken = new HashSet<int>();
                (SqueakPlanRoom room, int x, int y)? right = EntrySpot(gate) ?? SpotIn(new[] { gate }, taken, false, true) ?? SpotIn(SecondHalfFirst(), taken, false, true)
                                                             ?? SpotIn(new[] { gate }, taken, false) ?? SpotIn(SecondHalfFirst(), taken, false);
                if (right is (SqueakPlanRoom rr, int, int)) taken.Add(rr.Room);
                (SqueakPlanRoom room, int x, int y)? left = SpotIn(SecondHalfFirst(), taken, false, true) ?? SpotIn(SecondHalfFirst(), taken, false);
                if (left is (SqueakPlanRoom lr, int, int)) taken.Add(lr.Room);
                List<Door> list = switchDoors[world] = new List<Door>();
                foreach (((int x, int y) side, (SqueakPlanRoom room, int x, int y)? spot) in new[] { (sides[0], left), (sides[1], right) }) {
                    if (spot is not (SqueakPlanRoom room, int sx, int sy)) continue;
                    list.Add(new Door(side.x, side.y, room.Room, sx + 1, sy + 1, Facing(room, sx + 1), Kind: DoorKind.SwitchFloor));
                    intoOthers.Add(room.Room);
                    Add(room, sx, sy, (switchRoom, side.x + 1, side.y + 1), DoorKind.SwitchFloor, false);
                    doors[room.Index][^1] = doors[room.Index][^1] with { Facing = FacingOf(side) };
                }
                // (the Mirra: a shortcut onto the stage before the boss's, KatAM's Mirra on the spot, DoorKind.SwitchEntry);
                if (SpotIn(SecondHalfFirst().Where(s => s != gate), taken, true) is (SqueakPlanRoom mr, int mx, int my))
                    Add(mr, mx, my, LandingIn(gate), DoorKind.SwitchEntry, true, true);
            }

            /* Every room reached (rule 9): one nothing leads into gets a one-way door into it, where the DS lands Kirby there (its
             * arrival), from a room of its stage that takes one (else of its world), hidden; but for the rooms a stage reaches only
             * through its Squeaks on the DS (after its goal: the gold-pile treasure rooms and the hideouts where Spinni, Doc or Storo
             * fight for the chest they took), the Squeak Lairs' (below), so SqueakLair(), SqueakHideout(); */
            bool SqueakLair(SqueakPlanRoom r) {
                List<SqueakPlanRoom> list = byStage[(r.Area, r.Stage)];
                int goal = list.FirstOrDefault(t => t.Doors.Any(SqueakGoal))?.Number ?? int.MaxValue;
                if (r.Number <= goal) return false;
                // (but not one the DS's doors lead to from the stage's rooms up to its goal: 7-3-5, behind 7-3-1's hidden way);
                HashSet<int> led = list.Where(t => t.Number <= goal).Select(t => t.Number).ToHashSet();
                for (bool more = true; more;) {
                    more = false;
                    foreach (SqueakPlanRoom t in list.Where(t => led.Contains(t.Number)).ToList())
                        foreach (SqueakDoor d in t.Doors.Where(d => d.Room != SqueakNoRoom && !SqueakGoal(d)))
                            more |= led.Add(d.Room + 1);
                }
                return !led.Contains(r.Number);
            }
            /* SqueakHideout(); Whether a room after a stage's goal is one of the DS's hideouts (one of the four fights, its Squeaks in it)
             * or gold-pile rooms (a screen, or two tall, with nothing in it), every stage's copies of the same few: the ones no lair
             * uses are left out; a stage's other rooms after its goal (1-1-5, the field past its goal) are reached as any (below; the
             * sky rooms the DS's warp stars fly through, 3-4-5, 8-3-6 and 8-3-7, are its rides', never stood in); */
            static bool SqueakHideout(SqueakPlanRoom r) => r.Squeaks.Count > 0 || r.Width == 18 && r.Height is 15 or 32;
            /* The Squeak Lairs (the owner: "Entrance 1 -> Squeak Lair with Miniboss -> Entrance 2 as an interlude between zones in the
             * Squeak Squad map. This should use the same system NiDL made us create of Beat Boss, reveal exit, only 1 exit per boss lock
             * in room"): for each Squeak that steals a stage's treasure on the DS (its thief: Spinni, Doc or Storo, a chase record with
             * SqueakThief too), the hideout it fights in among the stage's rooms after the goal (SqueakLair(), with its Squeakers) is a
             * mini-boss room (rule 8): a DS door of the stage leads into it, one-way, onto the DS's arrival there (the door into the room
             * the thief waits in, else the nearest to it: one Kirby gets to in a room he reaches, not hidden, into another of the
             * stage's own rooms (not its lair rooms), not a fight's), a nest standing at that door (the DS's own, its world's look:
             * SqueakNests()), and its one way out is a mirror, shut until the Squeak is beaten and away from where Kirby lands, to
             * where that door led; */
            squeakLairs.Clear();
            Dictionary<(int room, int door), (int room, int x, int y)> lairRedirect = new Dictionary<(int, int), (int, int, int)>();
            // (Randomize Squeak Lairs: squeakLairSeed; its own generator, the rest of the map as without it);
            Random lairRandom = squeakLairSeed is int lairSeed ? new Random(lairSeed ^ 0x5A1E) : null;
            // (a picked lair's door only in a room that draws the DS's nest: the rooms' usual nest blocks, a tileset with one);
            string nestKey = rooms.Where(r => r.NestKey != null).GroupBy(r => r.NestKey).OrderByDescending(g => g.Count()).Select(g => g.Key).FirstOrDefault();
            foreach (var s in stages.Where(s => !IsBossStage(s))) {
                List<SqueakPlanRoom> list = byStage[s];
                var thieves = list.Where(r => !SqueakLair(r))
                                  .SelectMany(r => r.Squeaks.Where(q => (q.flags & SqueakThief) != 0 && q.character != SqueakerCharacter).Select(q => (q.character, room: r.Number)))
                                  .GroupBy(t => t.character).Select(g => (character: g.Key, room: g.Max(t => t.room))).OrderByDescending(t => t.room).ToList();
                /* (the lairs: each thief's hideout, its door the nearest to the room it waits in; picked from the seed, each of the
                 * stage's hideouts with its Squeaks one time in LairShare, its fight its own Squeak (the Squeakers' one of LairFighters),
                 * its door any that can be one); */
                List<(int thief, int thiefRoom, SqueakPlanRoom hideout)> picks = lairRandom == null
                    ? thieves.Select(t => (t.character, t.room, list.FirstOrDefault(r => SqueakLair(r) && !reachable.Contains(r.Room) && r.Squeaks.Any(q => q.character == t.character)))).ToList()
                    : list.Where(r => SqueakLair(r) && !reachable.Contains(r.Room) && r.Squeaks.Count > 0).Where(_ => lairRandom.Next(LairShare) == 0)
                          .Select(r => (r.Squeaks.Select(q => q.character).FirstOrDefault(c => c != SqueakerCharacter, LairFighters[lairRandom.Next(LairFighters.Length)]), -1, r))
                          .ToList();
                foreach ((int thief, int thiefRoom, SqueakPlanRoom hideout) in picks) {
                    if (hideout == null || hideout.Doors.FirstOrDefault(SqueakArrival) is not SqueakDoor arrival) continue;
                    var entrances = new List<(SqueakPlanRoom r, int index, SqueakDoor d, SqueakPlanRoom to, SqueakDoor at)>();
                    foreach (SqueakPlanRoom r in list.Where(r => reachable.Contains(r.Room) && !r.Midboss && !r.Boss && !SqueakLair(r)))
                        for (int k = 0; k < r.Doors.Count; k++) {
                            SqueakDoor d = r.Doors[k];
                            if (d.Room == SqueakNoRoom || SqueakGoal(d) || (d.Flags & SqueakHiddenDoor) != 0 || d.Kind == SqueakStartKind || d.X >= r.Width || d.Y >= r.Height
                                || lairRedirect.ContainsKey((r.Room, k)) || lairRandom != null && (r.NestKey != nestKey || !r.NestDrawn)) continue;
                            /* (nor one behind blocks Kirby breaks, its nest drawn over them going with them: 3-3-4's left door, behind its
                             * star blocks; the owner, "Room 0x485 has a destroyable lair entrance for whatever reason?"); */
                            if (Enumerable.Range(-2, 5).Any(dx => Enumerable.Range(-2, 4).Any(dy => r.At(d.X + dx, d.Y + dy) is KatAMStarBlock or (>= 0xF1 and <= KatAMMetalBlock)))) continue;
                            SqueakPlanRoom to = list.FirstOrDefault(t => t.Number == d.Room + 1);
                            if (to == null || to == r || SqueakLair(to) || to.Midboss || to.Boss) continue;
                            SqueakDoor at = d.Door < to.Doors.Count ? to.Doors[d.Door] : to.Doors.FirstOrDefault(o => o.Number == d.Door);
                            if (at != null && Leads(r, d)) entrances.Add((r, k, d, to, at));
                        }
                    /* (a door leading on through the stage (the room it led to after its own in the DS's order) where the stage has
                     * one: its way out leads where the door led, and through a door back the lair let Kirby out where he'd come from
                     * (the owner: "There are sequences where a squeak lair takes me to the same room, that makes no sense. Squeak Lairs
                     * should be opening branches and expanding the map, not making me go in circles"); one back only where there's no
                     * other, the lair kept (5-3's hideout)); */
                    if (entrances.Any(e => e.to.Number > e.r.Number)) entrances.RemoveAll(e => e.to.Number <= e.r.Number);
                    var entrance = lairRandom != null ? (entrances.Count > 0 ? entrances[lairRandom.Next(entrances.Count)] : default)
                                 : entrances.OrderBy(e => Math.Abs(e.to.Number - thiefRoom)).ThenBy(e => e.to.Number > thiefRoom ? 1 : 0).ThenByDescending(e => e.r.Number).FirstOrDefault();
                    if (entrance.r == null) continue;
                    (int x, int y) landing = Drop(hideout, arrival.X, arrival.Y);
                    landings.Add((hideout.Room, landing.x + 1, landing.y + 1));
                    /* (the way out on the hideout's own DS doorway, where its black doorway was (the owner: "The one way door on the Squeak
                     * Lairs should be where the black door was"), even where Kirby lands beside it (Spinni's and the Squeakers' hideouts:
                     * it's shut till the fight's won); else, a hideout without one, a floor away from where he lands, SqueakSpot()); */
                    SqueakDoor doorway = hideout.Doors.FirstOrDefault(d => d.Room != SqueakNoRoom && !SqueakGoal(d) && d.X < hideout.Width && d.Y < hideout.Height);
                    (int x, int y)? exitSpot = doorway != null ? (doorway.X, doorway.Y) : SqueakSpot(hideout, false, true) ?? SqueakSpot(hideout, false, false);
                    if (exitSpot is not (int ex, int ey)) {
                        landings.RemoveAt(landings.Count - 1);
                        continue;
                    }
                    (int x, int y) after = Drop(entrance.to, entrance.at.X, entrance.at.Y);
                    (int room, int x, int y) exit = (entrance.to.Room, after.x + 1, after.y + 1);
                    doors[hideout.Index].Add(new Door(ex, ey, exit.room, exit.x, exit.y, Facing(entrance.to, exit.x), OneWay: true, Kind: DoorKind.Lair, Shut: true));
                    hideout.Midboss = true;
                    lairRedirect[(entrance.r.Room, entrance.index)] = (hideout.Room, landing.x + 1, landing.y + 1);
                    squeakLairs.Add(new SqueakLairPlan(hideout.Room, thief, entrance.r.Room, entrance.index, entrance.d.X, entrance.d.Y,
                                                       (hideout.Room, landing.x + 1, landing.y + 1), exit));
                    Reach(hideout.Room);
                }
            }
            for (bool progress = true; progress;) {
                progress = false;
                // (not a room a ride flies across: its DS arrival is where the star comes in, at its edge; thrown there, Kirby fell into
                // its bottom rows, out of the camera's view, and died (the owner: "Some doors spawn out of view from the player"));
                foreach (SqueakPlanRoom r in rooms.Where(r => !reachable.Contains(r.Room) && !r.Crossed && !IsBossStage((r.Area, r.Stage)) && !(SqueakLair(r) && SqueakHideout(r)))) {
                    // (where the DS lands him: its arrival, else the door a DS door from the stage lands him on: 7-2-8's, under 7-2-7's thin
                    // floor);
                    SqueakDoor arrival = r.Doors.FirstOrDefault(SqueakArrival)
                        ?? byStage[(r.Area, r.Stage)].SelectMany(t => t.Doors).Where(o => o.Room != SqueakNoRoom && o.Room + 1 == r.Number)
                                                     .Select(o => o.Door < r.Doors.Count ? r.Doors[o.Door] : r.Doors.FirstOrDefault(d => d.Number == o.Door)).FirstOrDefault(d => d != null);
                    if (arrival == null) continue;
                    (int x, int y) landing = Drop(r, arrival.X, arrival.Y);
                    // (from the world's other stages first: a room of its own stage may lead to it, back into the throw's own room, 7-3-5
                    // into 7-3-2's top, whose free spot then held its way on);
                    var hosts = rooms.Where(t => t.Area == r.Area && t.Stage != r.Stage).Concat(byStage[(r.Area, r.Stage)]).Where(Hosts);
                    foreach (SqueakPlanRoom host in hosts)
                        if (SqueakSpot(host, true, true) is (int x, int y)) {
                            Add(host, x, y, (r.Room, landing.x + 1, landing.y + 1), DoorKind.Loop, true, true);
                            progress = true;
                            break;
                        }
                }
            }

            /* (a stage whose way on found no room, its goal leading on (squeakGoalsLeadingOn): again, now that every room is reached
             * (7-3's: its rooms before its goal full of doors, 7-3-3 reached only by dropping through 7-3-2's thin floors till the pass
             * above threw Kirby in); found, its goal a goal game's as the others'); */
            foreach (var s in squeakGoalsLeadingOn.ToList()) {
                if (WayOnSpot(s) is not (SqueakPlanRoom room, int x, int y)) continue;
                Add(room, x, y, goals[s], DoorKind.WayOn, true);
                (int room, int x, int y) game = (entranceGoals.TryGetValue(s, out int turn) ? GoalEntrance(s, turn) : null) ?? (GoalRooms[s.area % GoalRooms.Length], GoalLanding.x, GoalLanding.y);
                goals[s] = game;
                foreach (SqueakPlanRoom r in byStage[s])
                    for (int k = 0; k < doors[r.Index].Count; k++)
                        if (doors[r.Index][k].Kind == DoorKind.Goal)
                            doors[r.Index][k] = doors[r.Index][k] with { Room = game.room, DestX = game.x, DestY = game.y,
                                                                         Facing = byRoom.TryGetValue(game.room, out SqueakPlanRoom target) ? Facing(target, game.x) : (byte)1 };
                squeakGoalsLeadingOn.Remove(s);
            }

            /* Every place Kirby gets to gets him back out (rule 9): a place (a room's cells he gets through from where he arrives, never
             * down through a thin floor: Through()) none of whose ways on (the DS's doors, the doors added, its warp stars and fuse
             * cannons) leads out of the worlds' rooms (into a goal game, a switch room, or a boss's shard), nor to a place that does,
             * gets a one-way door out, as KatAM's one-way mirrors throw him on: onto the start of the first stage of its world he gets
             * out from (7-3-2's top, whose way on is under a thin floor, the DS's own; not in a goal room, a fight's or a boss stage's); */
            List<(int room, int x, int y)> entries = worldStarts.Where(w => byRoom.ContainsKey(w.room))
                                                                .Concat(switchDoors.Values.SelectMany(list => list).Select(d => (d.Room, d.DestX, d.DestY))).ToList();
            HashSet<int> shardRooms = bossRooms.Keys.ToHashSet();
            for (int pass = 0; pass < rooms.Count; pass++) {
                List<(SqueakPlanRoom r, HashSet<(int, int)> cells, List<(int room, int x, int y)> leads)> places = new List<(SqueakPlanRoom, HashSet<(int, int)>, List<(int, int, int)>)>();
                Dictionary<(int, int, int), int> placeOf = new Dictionary<(int, int, int), int>();
                // PlaceAt(); The place an arrival leads into (-1: out of the worlds' rooms), flooding it the first time;
                int PlaceAt(int room, int x, int y) {
                    if (!byRoom.TryGetValue(room, out SqueakPlanRoom r)) return -1;
                    x = Math.Clamp(x, 0, r.Width - 1); y = Math.Clamp(y, 0, r.Height - 1);
                    if (placeOf.TryGetValue((room, x, y), out int known)) return known;
                    HashSet<(int, int)> seen = new HashSet<(int, int)> { (x, y) };
                    Queue<(int x, int y)> open = new Queue<(int, int)>(seen);
                    while (open.Count > 0) {
                        (int cx, int cy) = open.Dequeue();
                        foreach ((int nx, int ny) in new[] { (cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1) })
                            if (nx >= 0 && ny >= 0 && nx < r.Width && ny < r.Height && Through(r, cy, nx, ny) && seen.Add((nx, ny))) open.Enqueue((nx, ny));
                    }
                    bool Near(int dx, int dy) => Enumerable.Range(-1, 3).Any(ox => Enumerable.Range(-1, 3).Any(oy => seen.Contains((dx + ox, dy + oy))));
                    List<(int, int, int)> leads = new List<(int, int, int)>();
                    // (a DS door into a lair leads there; a lair's own DS doors aren't doors);
                    bool lair = squeakLairs.Any(l => l.Room == r.Room);
                    for (int k = 0; k < r.Doors.Count && !lair; k++) {
                        SqueakDoor d = r.Doors[k];
                        if (d.Room == SqueakNoRoom || SqueakGoal(d) || !Near(d.X, d.Y)) continue;
                        if (lairRedirect.TryGetValue((r.Room, k), out var into)) leads.Add((into.room, into.x - 1, into.y - 1));
                        else if (byStage[(r.Area, r.Stage)].FirstOrDefault(t => t.Number == d.Room + 1) is SqueakPlanRoom t
                                 && (d.Door < t.Doors.Count ? t.Doors[d.Door] : t.Doors.FirstOrDefault(o => o.Number == d.Door)) is SqueakDoor landing)
                            leads.Add((t.Room, landing.X, landing.Y));
                    }
                    foreach (Door d in doors[r.Index].Where(d => Near(d.X, d.Y))) leads.Add((d.Room, d.DestX - 1, d.DestY - 1));
                    foreach (var ride in r.RideTo.Where(t => Near(t.x, t.y))) leads.Add((ride.room, ride.toX, ride.toY));
                    if (shardRooms.Contains(r.Room)) leads.Add((-1, 0, 0));
                    places.Add((r, seen, leads));
                    return placeOf[(room, x, y)] = places.Count - 1;
                }
                Queue<int> unvisited = new Queue<int>();
                HashSet<int> visited = new HashSet<int>();
                foreach ((int room, int x, int y) in entries)
                    if (PlaceAt(room, x - 1, y - 1) is int first && first >= 0 && visited.Add(first)) unvisited.Enqueue(first);
                while (unvisited.Count > 0)
                    foreach ((int room, int x, int y) in places[unvisited.Dequeue()].leads)
                        if (PlaceAt(room, x, y) is int next && next >= 0 && visited.Add(next)) unvisited.Enqueue(next);
                // (the places he gets out from: leading out, or to one that does);
                HashSet<int> outs = new HashSet<int>();
                for (bool more = true; more;) {
                    more = false;
                    foreach (int i in visited)
                        if (!outs.Contains(i) && places[i].leads.Any(l => PlaceAt(l.room, l.x, l.y) is int to && (to < 0 || outs.Contains(to)))) { outs.Add(i); more = true; }
                }
                List<int> trapped = visited.Where(i => !outs.Contains(i)).OrderBy(i => (places[i].r.Area, places[i].r.Stage, places[i].r.Number)).ToList();
                if (trapped.Count == 0) break;
                (SqueakPlanRoom room, int x, int y)? from = null;
                foreach (int i in trapped) {
                    SqueakPlanRoom r = places[i].r;
                    if (IsBossStage((r.Area, r.Stage)) || r.Midboss || r.Boss || goalRooms.Contains(r.Room)) continue;
                    if ((SqueakSpot(r, false, true, within: places[i].cells) ?? SqueakSpot(r, false, false, within: places[i].cells)) is (int x, int y)) {
                        from = (r, x, y);
                        break;
                    }
                }
                if (from is not (SqueakPlanRoom, int, int) spot) throw new InvalidOperationException($"No way out of Squeak Squad room 0x{places[trapped[0]].r.Room:X}.");
                (int room, int x, int y)? way = null;
                // (a stage's start fewer than MaxInto doors lead into first, Into());
                foreach (var stage in stages.Where(t => t.area == spot.room.Area && !IsBossStage(t) && depthOf.ContainsKey(t))
                                            .OrderBy(t => byRoom.TryGetValue(StageStart(t).room, out SqueakPlanRoom first) && Into(first) < MaxInto ? 0 : 1).ThenBy(t => t.stage)) {
                    (int room, int x, int y) start = StageStart(stage);
                    if (PlaceAt(start.room, start.x - 1, start.y - 1) is int at && at >= 0 && outs.Contains(at)) { way = start; break; }
                }
                if (way is not (int, int, int) to) throw new InvalidOperationException($"No way out of Squeak Squad room 0x{spot.room.Room:X}: no stage of its world leads out.");
                Add(spot.room, spot.x, spot.y, to, DoorKind.Link, true);
            }
            return doors;
        }
    }
}
