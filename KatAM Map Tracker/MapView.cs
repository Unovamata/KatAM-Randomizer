using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace KatAMMapTracker {
    /* MapView; Draws the discovered part of the map like the in-game pause screen map, with the game's own graphics;
     * • Room squares: yellow once every mirror in the room was used, orange while some weren't, pulsing where Kirby is.
     *   Hubs are big squares and Boss/Goal game rooms big star squares.
     * • Lines join the rooms through the mirrors Kirby used, with 0°, 45° and 90° segments and a few colors so they don't blend.
     *   One-Way mirrors are drawn as arrows, like the game does.
     * • Room clusters are tinted, like the colored regions of the in-game map.
     * • Everything is drawn as pixel art (nearest neighbor), never blurred.
     * • The camera eases its pans and zooms. Following Kirby keeps it on the room he's in.
     * • Reveal All (spoiler) shows the whole map, with what wasn't discovered yet faded.
     * • Hovering a room shows its preview, with its background, and its mirrors (green: used, yellow: not yet).
     * • Mouse wheel zooms around the cursor, dragging pans, double clicking a room centers it;
     * • Every Kirby (the player's and the three CPU Kirbys') is his head in his color in the square of the room he's in, as the
     *   pause screen's area map shows them, in rooms the map shows; one out of the window (zoomed or panned away) is an arrow in his
     *   color on its edge, pointing at his room (SetKirbys()); */
    public sealed class MapView : Control {
        const double MinZoom = 0.25, MaxZoom = 8, ZoomStep = 1.2;
        const int AreaRadius = 56, AreaCell = 2, PreviewMaxWidth = 420, PreviewMaxHeight = 280;
        const double PanDuration = 0.45, ZoomDuration = 0.3; // Seconds;
        const float FadedOpacity = 0.35f;

        /* Dynamic scaling: room squares grow by a number of map pixels on every side;
         * • Zoomed in, they grow ZoomedInGrowth pixels, so they read well, while lines keep their in-game thickness to keep
         *   the paths easy to follow (lines are routed 16 pixels away from the squares, so they keep a gap).
         * • Zoomed out, they grow until a small room is at least MinRoomScreenSize screen pixels, so the map can be previewed,
         *   and lines get thicker with them.
         * Small rooms grow up to MaxSmallRoomGrowth (40 pixel squares on the 48 pixel grid) and big rooms up to MaxBigRoomGrowth,
         * so neighbors never touch; */
        const double ZoomedInGrowth = 4, MinRoomScreenSize = 20, MaxSmallRoomGrowth = 12, MaxBigRoomGrowth = 6, LineGrowthShare = 1.0 / 24;

        // Soft colors for the regions behind the room clusters, like the in-game map backdrop;
        static readonly Color[] RegionColors = {
            Color.FromArgb(70, 76, 120), Color.FromArgb(64, 112, 72), Color.FromArgb(120, 92, 60), Color.FromArgb(104, 70, 116),
            Color.FromArgb(56, 108, 116), Color.FromArgb(124, 66, 66), Color.FromArgb(112, 112, 64), Color.FromArgb(66, 82, 128),
            Color.FromArgb(76, 116, 104), Color.FromArgb(128, 104, 48),
        };

        // Scene; What a drawing pass shows: the discovered map, or everything (faded or not where it wasn't discovered);
        // IconScreenScale: screen pixels per map pixel that entity icons are sized for (0 = the drawing's own scale);
        readonly record struct Scene(bool ShowAll, bool FadeUndiscovered, double RoomGrowth = 0, double LineScale = 1, double IconScreenScale = 0);

        RomMap map;
        MapPlan plan;
        // Each connection's segments (MapPlan.Segments() clips them every call), per (from, to, one-way); cleared with the map;
        readonly Dictionary<(int, int, bool), List<RouteSegment>> segments = new Dictionary<(int, int, bool), List<RouteSegment>>();
        // What a paint draws (map pixels): what's in the window, a margin around it; null draws everything (exports);
        RectangleF? cull;
        Dictionary<int, RoomPlacement> layout;
        Dictionary<int, int> regionOf = new Dictionary<int, int>();
        Dictionary<string, int> lineColors = new Dictionary<string, int>();
        MapProgress progress;
        MapGraphics graphics;

        // Camera: the map position at the center of the view, and the zoom;
        double centerX, centerY, zoom = 2;

        // Smooth pan: from where the view was to where it's going (ease-out cubic);
        double panFromX, panFromY, panToX, panToY;
        DateTime panStart;
        bool isPanning;

        // Smooth zoom: around a map point that stays under the same screen point (anchored), or around the center;
        double zoomFrom, zoomTo, zoomAnchorX, zoomAnchorY, zoomAnchorScreenX, zoomAnchorScreenY;
        DateTime zoomStart;
        bool isZooming, isZoomAnchored;

        readonly Dictionary<(Sprite, bool), Bitmap> spriteBitmaps = new Dictionary<(Sprite, bool), Bitmap>();
        readonly Dictionary<int, Bitmap> previews = new Dictionary<int, Bitmap>();
        readonly Queue<int> previewOrder = new Queue<int>();
        readonly Timer pulseTimer = new Timer { Interval = 16 };

        Bitmap areaLayer;
        RectangleF areaLayerBounds;

        /* The scene cache (the owner: "the map lags real bad when you zoom out too much"): zoomed out, the whole map (regions, lines,
         * rooms and their icons, all but the current room) drawn once into a picture at the current zoom, then only copied while the
         * view pans, the current room pulses, the cursor moves or the Kirbys move; drawn again when the zoom settles somewhere else or
         * what it shows changes (SceneKey()). While a zoom eases, the last picture is scaled. Zoomed in (the picture past
         * MaxSceneCachePixels), only what's in the repainted area is drawn instead; */
        const long MaxSceneCachePixels = 12_000_000;
        const double SceneCacheMargin = AreaRadius + 64;
        Bitmap sceneCache;
        RectangleF sceneCacheExtent;
        double sceneCacheZoom;
        object sceneCacheKey;
        bool drawingSceneCache;
        int sceneVersion;
        // (the line pieces' brushes, made once: only their place changes);
        readonly Dictionary<(Sprite, bool), TextureBrush> lineBrushes = new Dictionary<(Sprite, bool), TextureBrush>();
        (int rooms, bool all) areaLayerKey = (-1, false);

        Point dragStart, mouse;
        bool isDragging, hasDragged;
        int hoveredRoom = -1, pulseFrame, pulseTicks;
        DateTime lastPulse = DateTime.Now;

        public bool Follow { get; set; } = true;

        /* The Kirbys (SetKirbys()): his number (0 the player's, then the CPU Kirbys), his room on the map (and his spot in it, pixels,
         * not drawn); the edge arrows: the area map's own (MapGraphics.EdgeArrows: up, right, down, left; the owner: "The map tracker
         * should use KatAM arrow sprites instead, no need to reinvent the wheel with custom arrows"), their white his color
         * (KirbyColors, the game's: pink, yellow, red, green), ArrowScale times their size (ArrowSize screen pixels long), EdgeMargin
         * inside the window; */
        public readonly record struct KirbyMarker(int Player, int Room, int X, int Y);
        static readonly Color[] KirbyColors = { Color.FromArgb(255, 136, 184), Color.FromArgb(255, 216, 40), Color.FromArgb(232, 48, 56), Color.FromArgb(56, 192, 72) };
        const float ArrowScale = 2, ArrowSize = 8 * ArrowScale, EdgeMargin = 6;
        // (the arrows in each Kirby's color, made once: GetBitmap() keeps a bitmap per sprite);
        readonly Dictionary<(Sprite arrow, int player), Sprite> kirbyArrows = new Dictionary<(Sprite, int), Sprite>();
        List<KirbyMarker> kirbys = new List<KirbyMarker>();
        bool showKirbys = true;

        // The Kirbys are drawn (their heads, or arrows to them; on by default);
        public bool ShowKirbys {
            get => showKirbys;
            set { showKirbys = value; Invalidate(); }
        }

        bool dynamicScaling = true;

        HashSet<EntityKind> shownEntityKinds = new HashSet<EntityKind>();

        // The kinds of important objects (bosses, items, chests...) whose in-game sprites are drawn in the rooms; None by default;
        public HashSet<EntityKind> ShownEntityKinds {
            get => shownEntityKinds;
            set { shownEntityKinds = value ?? new HashSet<EntityKind>(); sceneVersion++; Invalidate(); }
        }

        bool ShowEntities => shownEntityKinds.Count > 0;

        // The entities of a room that are shown;
        IEnumerable<MapEntity> ShownEntities(int room) =>
            roomEntities.TryGetValue(room, out List<MapEntity> entities) ? entities.Where(entity => shownEntityKinds.Contains(entity.Kind)) : Enumerable.Empty<MapEntity>();

        bool showChestContents;

        // Chests show what they hold (spoiler) instead of the chest sprite;
        public bool ShowChestContents {
            get => showChestContents;
            set { showChestContents = value; sceneVersion++; Invalidate(); }
        }

        HashSet<int> mapRevealedRooms = new HashSet<int>();

        // Rooms revealed by the area maps of the player's save, shown faded like rooms not visited yet;
        public HashSet<int> MapRevealedRooms {
            get => mapRevealedRooms;
            set { mapRevealedRooms = value ?? new HashSet<int>(); areaLayerKey = (-1, false); sceneVersion++; Invalidate(); }
        }

        /* Entity icons are drawn inside the room square, all the same size: half a small room's square, in a 2x2 grid of up to MaxEntityIcons
         * (a single one in the middle). They're pixel art: nearest neighbor, never smoothed; */
        const int MaxEntityIcons = 4;
        const float MinEntityIconScreenSize = 16;
        const int CullMargin = 32;

        // Bosses, mini-bosses and Big Switches are drawn this much bigger than the other icons, so they stand out;
        const float BigEntityIconScale = 1.5f, LoneBigEntityIconScale = 0.8f;

        Dictionary<int, List<MapEntity>> roomEntities = new Dictionary<int, List<MapEntity>>();
        readonly Dictionary<EntityIcon, Sprite> entitySprites = new Dictionary<EntityIcon, Sprite>();

        // A short message drawn over the map (e.g. how to leave the minimalist mode), until hintUntil;
        string hint;
        DateTime hintUntil;

        // Zoomed out, rooms and lines are drawn bigger so they stay readable (see MinRoomScreenSize);
        public bool DynamicScaling {
            get => dynamicScaling;
            set { dynamicScaling = value; sceneVersion++; Invalidate(); }
        }

        public event Action FollowDisabledByUser;

        // Raised when the zoom changes;
        public event Action ViewChanged;

        public MapView() {
            DoubleBuffered = true;
            ResizeRedraw = true;
            BackColor = Color.FromArgb(28, 28, 36);
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer, true);

            pulseTimer.Tick += (s, e) => {
                AdvanceCamera();
                AdvancePulse();

                if (hint != null && DateTime.Now >= hintUntil) Invalidate();
            };
            pulseTimer.Start();
        }

        public double Zoom => isZooming ? zoomTo : zoom;

        // Map position drawn at the top left corner;
        double OffsetX => centerX - Width / 2.0 / zoom;
        double OffsetY => centerY - Height / 2.0 / zoom;

        bool RevealAll => progress?.RevealAll == true;

        Scene ViewScene => new Scene(RevealAll, true, RoomGrowth, 1 + Math.Min(ZoomedOutGrowth, MaxSmallRoomGrowth) * LineGrowthShare);

        // RoomGrowth(); How many map pixels room squares grow on every side at the current zoom;
        double RoomGrowth => DynamicScaling ? Math.Max(ZoomedInGrowth, ZoomedOutGrowth) : 0;

        // ZoomedOutGrowth(); Growth that keeps small rooms (16 map pixels) at least MinRoomScreenSize on screen; 0 when zoomed in;
        double ZoomedOutGrowth => DynamicScaling ? Math.Max(0, (MinRoomScreenSize / zoom - MapGraphics.TileSize * 2) / 2) : 0;

        // RoomBounds(); Where a room square is drawn, grown around its center (up to MaxSmallRoomGrowth or MaxBigRoomGrowth);
        RectangleF RoomBounds(RoomPlacement placement, double growth) {
            bool isBig = Math.Max(placement.Width, placement.Height) > MapGraphics.TileSize * 2;
            growth = Math.Clamp(growth, 0, isBig ? MaxBigRoomGrowth : MaxSmallRoomGrowth);

            double width = placement.Width + growth * 2, height = placement.Height + growth * 2;
            return new RectangleF((float)(placement.CenterX - width / 2), (float)(placement.CenterY - height / 2), (float)width, (float)height);
        }

        /* SetMap(); Loads a map with its plan (room positions, clusters and connection paths); */
        public void SetMap(RomMap romMap, MapPlan mapPlan, MapProgress mapProgress) {
            ClearImages();

            map = romMap;
            plan = mapPlan;
            segments.Clear();
            layout = mapPlan?.Layout;
            Dictionary<int, int> clusters = mapPlan?.Clusters;
            progress = mapProgress;
            graphics = map == null ? null : new MapGraphics(map);
            kirbyArrows.Clear();
            lineColors = map == null ? new Dictionary<string, int>() : MapRoutes.AssignLineColors(map);
            roomEntities = map == null ? new Dictionary<int, List<MapEntity>>() : map.Rooms.ToDictionary(kvp => kvp.Key, kvp => MapEntities.EntitiesOf(map, kvp.Value));
            entitySprites.Clear();

            // Clusters are numbered in order so neighbor clusters tend to get different region colors;
            regionOf = new Dictionary<int, int>();
            Dictionary<int, int> regionIndex = new Dictionary<int, int>();

            foreach ((int room, int cluster) in (clusters ?? new Dictionary<int, int>()).OrderBy(kvp => kvp.Key)) {
                if (!regionIndex.ContainsKey(cluster)) regionIndex[cluster] = regionIndex.Count;
                regionOf[room] = regionIndex[cluster];
            }

            StopCamera();

            if (progress != null && layout != null && layout.ContainsKey(progress.CurrentRoom)) CenterOn(progress.CurrentRoom, false);
            else FitToDiscovered(false);

            Invalidate();
        }

        public void SetProgress(MapProgress mapProgress) {
            progress = mapProgress;
            areaLayerKey = (-1, false);
            sceneVersion++;
            Invalidate();
        }

        // RefreshProgress(); Redraws after the progress changed outside of room changes (Reveal All);
        public void RefreshProgress() {
            areaLayerKey = (-1, false);
            sceneVersion++;
            Invalidate();
        }

        // OnRoomChanged(); Called when Kirby enters a room, to follow him;
        public void OnRoomChanged() {
            sceneVersion++;
            if (Follow && progress != null && layout != null && layout.ContainsKey(progress.CurrentRoom)) CenterOn(progress.CurrentRoom);

            Invalidate();
        }

        /* CenterOn(); Centers the view on a room. With animate, the view eases there (ease-out cubic) instead of jumping; */
        public void CenterOn(int room, bool animate = true) {
            RoomPlacement placement = layout[room];
            PanTo(placement.CenterX, placement.CenterY, animate);
        }

        void PanTo(double x, double y, bool animate) {
            if (!animate) {
                isPanning = false;
                centerX = x;
                centerY = y;
                Invalidate();
                return;
            }

            panFromX = centerX; panFromY = centerY;
            panToX = x; panToY = y;
            panStart = DateTime.Now;
            isPanning = true;
        }

        void StopCamera() {
            isPanning = false;

            if (isZooming) zoom = zoomTo;

            isZooming = false;
        }

        // AdvanceCamera(); Moves the view along the current smooth pan and zoom, and keeps it on Kirby while following him;
        void AdvanceCamera() {
            if (map == null || layout == null) return;

            // Following never loses Kirby: if the view isn't on his room (resizes, a new layout...), it goes back to it;
            if (Follow && !isPanning && !isDragging && progress != null && layout.TryGetValue(progress.CurrentRoom, out RoomPlacement current) &&
                (Math.Abs(centerX - current.CenterX) > 0.5 || Math.Abs(centerY - current.CenterY) > 0.5)) {
                PanTo(current.CenterX, current.CenterY, true);
            }

            if (!isPanning && !isZooming) return;

            DateTime now = DateTime.Now;

            if (isZooming) {
                double t = Math.Min(1, (now - zoomStart).TotalSeconds / ZoomDuration);
                double eased = 1 - Math.Pow(1 - t, 3);

                // Geometric interpolation, so every step of the zoom feels the same;
                zoom = zoomFrom * Math.Pow(zoomTo / zoomFrom, eased);

                if (isZoomAnchored && !isPanning) {
                    centerX = zoomAnchorX - zoomAnchorScreenX / zoom;
                    centerY = zoomAnchorY - zoomAnchorScreenY / zoom;
                }

                if (t >= 1) isZooming = false;

                ViewChanged?.Invoke();
            }

            if (isPanning) {
                double t = Math.Min(1, (now - panStart).TotalSeconds / PanDuration);
                double eased = 1 - Math.Pow(1 - t, 3);

                centerX = panFromX + (panToX - panFromX) * eased;
                centerY = panFromY + (panToY - panFromY) * eased;

                if (t >= 1) isPanning = false;
            }

            Invalidate();
        }

        /* FitToDiscovered(); Shows every room on the map (the discovered ones, or all of them with Reveal All); */
        public void FitToDiscovered() {
            StopFollowing();
            FitToDiscovered(true);
        }

        // StopFollowing(); The user moved the view away from Kirby; Following comes back when he enters another room;
        void StopFollowing() {
            if (!Follow) return;

            Follow = false;
            FollowDisabledByUser?.Invoke();
        }

        void FitToDiscovered(bool animate) {
            if (layout == null) return;

            List<RoomPlacement> rooms = ShownRooms(ViewScene).Select(r => layout[r]).ToList();

            // Nothing discovered yet; Central Circle is where the adventure starts;
            if (rooms.Count == 0 && layout.TryGetValue(RomMap.CentralCircle, out RoomPlacement hub)) rooms.Add(hub);
            if (rooms.Count == 0) return;

            double minX = rooms.Min(r => r.X), minY = rooms.Min(r => r.Y),
                   maxX = rooms.Max(r => r.X + r.Width), maxY = rooms.Max(r => r.Y + r.Height);
            double margin = 48;
            double target = Math.Clamp(Math.Min(Width / (maxX - minX + margin * 2), Height / (maxY - minY + margin * 2)), MinZoom, 4);

            if (!animate || Width == 0) {
                StopCamera();
                zoom = target;
                PanTo((minX + maxX) / 2, (minY + maxY) / 2, false);
                ViewChanged?.Invoke();
                return;
            }

            ZoomTo(target, null);
            PanTo((minX + maxX) / 2, (minY + maxY) / 2, true);
        }

        public void ZoomBy(double factor) => ZoomAt(factor, null);

        // ZoomAt(); Eases the zoom; Around the cursor, unless the view follows Kirby (or pans), which zooms around the center;
        void ZoomAt(double factor, Point? screen) {
            ZoomTo(Math.Clamp(Zoom * factor, MinZoom, MaxZoom), screen);
        }

        void ZoomTo(double target, Point? screen) {
            isZoomAnchored = screen.HasValue && !Follow && !isPanning;

            if (isZoomAnchored) {
                zoomAnchorScreenX = screen.Value.X - Width / 2.0;
                zoomAnchorScreenY = screen.Value.Y - Height / 2.0;
                zoomAnchorX = centerX + zoomAnchorScreenX / zoom;
                zoomAnchorY = centerY + zoomAnchorScreenY / zoom;
            }

            zoomFrom = zoom;
            zoomTo = target;
            zoomStart = DateTime.Now;
            isZooming = true;
            ViewChanged?.Invoke();
        }

        // AdvancePulse(); Plays the in-game square pulse on the current room, with the game's frame durations (1/60 s);
        void AdvancePulse() {
            if (graphics == null || progress == null || !layout.ContainsKey(progress.CurrentRoom)) return;

            DateTime now = DateTime.Now;
            pulseTicks += (int)Math.Round((now - lastPulse).TotalMilliseconds * 60 / 1000);
            lastPulse = now;

            bool changed = false;

            while (pulseTicks >= graphics.PulseDuration(pulseFrame)) {
                pulseTicks -= graphics.PulseDuration(pulseFrame);
                pulseFrame = (pulseFrame + 1) % graphics.PulseFrameCount;
                changed = true;
            }

            if (!changed) return;

            RectangleF bounds = RoomBounds(layout[progress.CurrentRoom], RoomGrowth);

            // Entity icons (bigger when zoomed out) and the current room's outline reach past the square;
            if (ShowEntities) bounds = RectangleF.Inflate(bounds, bounds.Width + 2, bounds.Height + 2);
            PointF topLeft = ToScreen(bounds.X, bounds.Y);
            Invalidate(Rectangle.Inflate(Rectangle.Round(new RectangleF(topLeft, new SizeF((float)(bounds.Width * zoom), (float)(bounds.Height * zoom)))), 4, 4));
        }

        // ShowHint(); Shows a short message at the bottom of the map for a few seconds;
        public void ShowHint(string text, double seconds = 4) {
            hint = text;
            hintUntil = DateTime.Now.AddSeconds(seconds);
            Invalidate();
        }

        void DrawHint(Graphics g) {
            if (hint == null) return;

            if (DateTime.Now >= hintUntil) {
                hint = null;
                return;
            }

            Size size = TextRenderer.MeasureText(hint, Font);
            Rectangle box = new Rectangle((Width - size.Width) / 2 - 10, Height - size.Height - 28, size.Width + 20, size.Height + 10);

            using (SolidBrush background = new SolidBrush(Color.FromArgb(200, 16, 16, 24))) g.FillRectangle(background, box);
            TextRenderer.DrawText(g, hint, Font, box, Color.White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        PointF ToScreen(double x, double y) => new PointF((float)((x - OffsetX) * zoom), (float)((y - OffsetY) * zoom));

        //////////////////////////////////////////////////////////////////////////////////////////////

        // ShownRooms(); Rooms a scene draws: the visited ones, or all of them;
        IEnumerable<int> ShownRooms(Scene scene) =>
            (scene.ShowAll ? (IEnumerable<int>)map.Rooms.Keys : progress.VisitedRooms.Union(mapRevealedRooms)).Where(layout.ContainsKey);

        bool IsShown(Scene scene, int room) => scene.ShowAll || progress.VisitedRooms.Contains(room) || mapRevealedRooms.Contains(room);

        // IsDoorShown(); Found doors, every door with Reveal All, and the doors between rooms an area map reveals;
        bool IsDoorShown(Scene scene, DoorInfo door) =>
            scene.ShowAll || progress.IsDoorFound(door) || (mapRevealedRooms.Contains(door.Room) && IsShown(scene, door.Destination));

        bool IsFaded(Scene scene, int room) => scene.FadeUndiscovered && !progress.VisitedRooms.Contains(room);

        bool IsFaded(Scene scene, DoorInfo door) => scene.FadeUndiscovered && !progress.IsDoorFound(door);

        protected override void OnPaint(PaintEventArgs e) {
            base.OnPaint(e);

            Graphics g = e.Graphics;

            if (map == null || layout == null || progress == null) {
                TextRenderer.DrawText(g, "Open a randomized ROM to load its map (File > Open ROM...).", Font,
                                      ClientRectangle, Color.Gainsboro, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
                return;
            }

            GraphicsState state = g.Save();
            Scene scene = ViewScene;

            if (SceneCacheReady(scene)) {
                // The cached picture, at its place (whole screen pixels at its own zoom, so it stays sharp), then the current room;
                double scale = zoom / sceneCacheZoom;
                float left = (float)((sceneCacheExtent.X - OffsetX) * zoom), top = (float)((sceneCacheExtent.Y - OffsetY) * zoom);
                if (scale == 1) (left, top) = ((float)Math.Round(left), (float)Math.Round(top));
                g.InterpolationMode = InterpolationMode.NearestNeighbor;
                g.PixelOffsetMode = PixelOffsetMode.Half;
                g.DrawImage(sceneCache, new RectangleF(left, top, (float)(sceneCache.Width * scale), (float)(sceneCache.Height * scale)));
                g.Transform = new Matrix((float)zoom, 0, 0, (float)zoom, (float)(left - sceneCacheExtent.X * zoom), (float)(top - sceneCacheExtent.Y * zoom));
                DrawCurrentAndHovered(g, scene);
            } else {
                // Everything is drawn in map pixels; The transform does the zoom and pan;
                g.Transform = new Matrix((float)zoom, 0, 0, (float)zoom, (float)(-OffsetX * zoom), (float)(-OffsetY * zoom));
                /* Culling: only the rooms, lines and icons in the repainted area (the window, or the part of it that changed: the
                 * current room's pulse, the Kirbys) and CullMargin around it are drawn; */
                Rectangle clip = Rectangle.Intersect(e.ClipRectangle, ClientRectangle);
                cull = new RectangleF((float)(OffsetX + clip.X / zoom - CullMargin), (float)(OffsetY + clip.Y / zoom - CullMargin),
                                      (float)(clip.Width / zoom + 2 * CullMargin), (float)(clip.Height / zoom + 2 * CullMargin));
                DrawScene(g, scene, true);
                cull = null;
            }
            g.Restore(state);

            DrawKirbys(g);

            if (hoveredRoom >= 0 && !isDragging) DrawPreview(g, hoveredRoom);

            DrawHint(g);
        }

        // SceneKey(); What the cached picture shows (its room growth and line scale go with its zoom): when any of it changes, it's drawn again;
        object SceneKey(Scene scene) => (sceneVersion, scene.ShowAll, scene.FadeUndiscovered, progress.VisitedRooms.Count, progress.FoundDoors.Count, progress.CurrentRoom,
                                          mapRevealedRooms.Count, Width > 0);

        /* SceneCacheReady(); Whether the paint copies the cached picture (zoomed out enough for the whole map to fit in
         * MaxSceneCachePixels), drawing it first if what it shows changed, or the zoom settled at another one; */
        bool SceneCacheReady(Scene scene) {
            if (layout.Count == 0) return false;
            RectangleF extent = RectangleF.FromLTRB((float)(layout.Values.Min(r => r.X) - SceneCacheMargin), (float)(layout.Values.Min(r => r.Y) - SceneCacheMargin),
                                                    (float)(layout.Values.Max(r => r.X + r.Width) + SceneCacheMargin), (float)(layout.Values.Max(r => r.Y + r.Height) + SceneCacheMargin));
            int width = (int)Math.Ceiling(extent.Width * zoom), height = (int)Math.Ceiling(extent.Height * zoom);
            if ((long)width * height > MaxSceneCachePixels || width <= 0 || height <= 0) {
                sceneCache?.Dispose();
                sceneCache = null;
                return false;
            }

            object key = SceneKey(scene);
            bool stale = sceneCache == null || !key.Equals(sceneCacheKey) || sceneCacheExtent != extent;
            // (while a zoom eases, the last picture is scaled; drawn again once it settles);
            if (!stale && (sceneCacheZoom == zoom || isZooming)) return true;

            sceneCache?.Dispose();
            sceneCache = new Bitmap(width, height, PixelFormat.Format32bppPArgb);
            using (Graphics cache = Graphics.FromImage(sceneCache)) {
                cache.Transform = new Matrix((float)zoom, 0, 0, (float)zoom, (float)(-extent.X * zoom), (float)(-extent.Y * zoom));
                drawingSceneCache = true;
                try {
                    DrawScene(cache, scene, true, progress.CurrentRoom);
                } finally {
                    drawingSceneCache = false;
                }
            }
            sceneCacheExtent = extent;
            sceneCacheZoom = zoom;
            sceneCacheKey = key;
            return true;
        }

        // DrawCurrentAndHovered(); Over the cached picture: the current room (its pulse) with its icons, and the hovered room's outline;
        void DrawCurrentAndHovered(Graphics g, Scene scene) {
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.SmoothingMode = SmoothingMode.None;
            if (layout.ContainsKey(progress.CurrentRoom) && map.Rooms.ContainsKey(progress.CurrentRoom) && IsShown(scene, progress.CurrentRoom)) {
                DrawRoom(g, scene, progress.CurrentRoom);
                if (ShowEntities) DrawEntities(g, scene, progress.CurrentRoom);
            }
            if (hoveredRoom >= 0 && hoveredRoom != progress.CurrentRoom && layout.TryGetValue(hoveredRoom, out RoomPlacement placement)) {
                using Pen pen = new Pen(Color.White, (float)(1.5 / zoom));
                RectangleF outline = RectangleF.Inflate(RoomBounds(placement, scene.RoomGrowth), 1, 1);
                g.DrawRectangle(pen, outline.X, outline.Y, outline.Width, outline.Height);
            }
        }

        // SetKirbys(); Which room each Kirby is in now: only the old and new icons and arrows are redrawn (where he stands in it isn't drawn);
        public void SetKirbys(IEnumerable<KirbyMarker> markers) {
            List<KirbyMarker> next = markers?.ToList() ?? new List<KirbyMarker>();
            if (next.Select(k => (k.Player, k.Room)).SequenceEqual(kirbys.Select(k => (k.Player, k.Room)))) return;
            foreach (Rectangle area in KirbyMarks().Select(mark => mark.area)) Invalidate(area);
            kirbys = next;
            foreach (Rectangle area in KirbyMarks().Select(mark => mark.area)) Invalidate(area);
        }

        /* KirbyMarks(); How each Kirby is drawn (screen pixels), in drawing order (the player's last, over the others): his head (the
         * area map's, KirbyIcons) in his room's square, the game's way: alone in the middle, with others in the room each in his own
         * corner (sAreaMapNormalRoomKirbyOffsets: the player's top left, then top right, bottom left, bottom right); or, when that's out
         * of the window (zoomed or panned away), an arrow on its edge pointing at his room. None for a Kirby in a room the map doesn't
         * show (not discovered). `center` and `size` are the head's, `arrow` the arrow's tip and the way it points (EdgeArrows' order:
         * 0 up, 1 right, 2 down, 3 left; the edge his room is farthest past) (null when the head is drawn); */
        static readonly EntityIcon[] KirbyIcons = { EntityIcon.KirbyPink, EntityIcon.KirbyYellow, EntityIcon.KirbyRed, EntityIcon.KirbyGreen };
        List<(int player, PointF center, float size, (PointF tip, int side)? arrow, Rectangle area)> KirbyMarks() {
            List<(int, PointF, float, (PointF, int)?, Rectangle)> marks = new List<(int, PointF, float, (PointF, int)?, Rectangle)>();
            if (!showKirbys || map == null || layout == null || progress == null) return marks;
            Scene scene = ViewScene;
            List<KirbyMarker> shown = kirbys.Where(k => layout.ContainsKey(k.Room) && map.Rooms.ContainsKey(k.Room) && IsShown(scene, k.Room)).ToList();
            RectangleF inside = new RectangleF(EdgeMargin, EdgeMargin, Math.Max(1, Width - 2 * EdgeMargin), Math.Max(1, Height - 2 * EdgeMargin));
            foreach (KirbyMarker kirby in shown.OrderByDescending(k => k.Player)) {
                RectangleF square = RoomBounds(layout[kirby.Room], scene.RoomGrowth);
                PointF middle = ToScreen(square.X + square.Width / 2, square.Y + square.Height / 2);
                // (16, 32 or 48 screen pixels: about half the room's square on screen, whole pixels of the sprite);
                float screenSquare = (float)(Math.Min(square.Width, square.Height) * zoom);
                float size = 16 * Math.Clamp((float)Math.Round(screenSquare * 0.6f / 16), 1, 3);
                PointF center = middle;
                if (shown.Count(k => k.Room == kirby.Room) > 1) {
                    int corner = kirby.Player % 4;
                    center = new PointF(middle.X + (corner % 2 == 0 ? -1 : 1) * size * 0.375f, middle.Y + (corner < 2 ? -1 : 1) * size * 0.375f);
                }
                center = new PointF((float)Math.Round(center.X), (float)Math.Round(center.Y));
                if (inside.Contains(center)) {
                    int reach = (int)Math.Ceiling(size / 2) + 2;
                    marks.Add((kirby.Player, center, size, null, new Rectangle((int)center.X - reach, (int)center.Y - reach, 2 * reach, 2 * reach)));
                } else {
                    PointF tip = new PointF(Math.Clamp(center.X, inside.Left, inside.Right), Math.Clamp(center.Y, inside.Top, inside.Bottom));
                    float pastX = Math.Abs(center.X - tip.X), pastY = Math.Abs(center.Y - tip.Y);
                    int side = pastX >= pastY ? (center.X > tip.X ? 1 : 3) : (center.Y > tip.Y ? 2 : 0);
                    int reach = (int)Math.Ceiling(2 * ArrowSize) + 3;
                    marks.Add((kirby.Player, center, size, (tip, side), new Rectangle((int)tip.X - reach, (int)tip.Y - reach, 2 * reach, 2 * reach)));
                }
            }
            return marks;
        }

        // DrawKirbys(); The Kirbys (KirbyMarks()): their heads in their rooms, pixel art; on the edge, the area map's arrows in his color;
        void DrawKirbys(Graphics g) {
            var marks = KirbyMarks();
            if (marks.Count == 0) return;
            GraphicsState state = g.Save();
            g.SmoothingMode = SmoothingMode.None;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            foreach (var (player, center, size, arrow, _) in marks) {
                if (arrow is not (PointF tip, int side)) {
                    Sprite head = GetEntitySprite(KirbyIcons[player % KirbyIcons.Length]);
                    if (head != null) {
                        float scale = size / 16;
                        g.DrawImage(GetBitmap(head), new RectangleF(center.X - head.Width * scale / 2, center.Y - head.Height * scale / 2, head.Width * scale, head.Height * scale));
                        continue;
                    }
                    // (no head in this ROM: an arrow down onto the room instead);
                    (tip, side) = (center, 2);
                }
                if (graphics?.EdgeArrows?[side] is not Sprite shape) continue;
                if (!kirbyArrows.TryGetValue((shape, player), out Sprite sprite))
                    kirbyArrows[(shape, player)] = sprite = Tinted(shape, KirbyColors[player % KirbyColors.Length]);
                // (its point on the tip: the middle of its far side);
                float width = sprite.Width * ArrowScale, height = sprite.Height * ArrowScale;
                RectangleF area = side switch {
                    0 => new RectangleF(tip.X - width / 2, tip.Y, width, height),
                    1 => new RectangleF(tip.X - width, tip.Y - height / 2, width, height),
                    2 => new RectangleF(tip.X - width / 2, tip.Y - height, width, height),
                    _ => new RectangleF(tip.X, tip.Y - height / 2, width, height),
                };
                g.DrawImage(GetBitmap(sprite), area);
            }
            g.Restore(state);
        }

        // Tinted(); A sprite in a color: each pixel's color times it (the arrows' white becomes it, their dark outline stays dark);
        static Sprite Tinted(Sprite sprite, Color color) => new Sprite(sprite.Width, sprite.Height, sprite.Pixels.Select(argb => argb == 0 ? 0
            : (argb & unchecked((int)0xFF000000)) | ((argb >> 16 & 0xFF) * color.R / 255) << 16 | ((argb >> 8 & 0xFF) * color.G / 255) << 8 | (argb & 0xFF) * color.B / 255).ToArray());

        /* DrawScene(); Draws the regions, lines and rooms of a scene in map pixels, as pixel art; */
        void DrawScene(Graphics g, Scene scene, bool useAreaCache, int skipRoom = -1) {
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.SmoothingMode = SmoothingMode.None;

            DrawAreas(g, scene, useAreaCache);
            DrawConnections(g, scene);

            // Faded rooms first, so the discovered ones are drawn over them (the ones out of the window aren't);
            List<int> rooms = ShownRooms(scene).Where(room => room != skipRoom && (cull is not RectangleF view || view.IntersectsWith(RoomBounds(layout[room], scene.RoomGrowth))))
                                               .OrderBy(room => IsFaded(scene, room) ? 0 : 1).ToList();
            foreach (int room in rooms) DrawRoom(g, scene, room);

            if (ShowEntities) {
                foreach (int room in rooms) DrawEntities(g, scene, room);
            }
        }

        /* DrawEntities(); The sprites of the important objects of a room (one per kind of sprite), inside its square, all the same
         * size: one in the middle, two side by side, three or four in a 2x2 grid. The current room gets a blinking outline; */
        void DrawEntities(Graphics g, Scene scene, int room) {
            bool faded = IsFaded(scene, room);

            // Fuse Cannons and Warp Stars not used yet (the room they send Kirby to wasn't visited) are faded like rooms not visited;
            List<(EntityIcon icon, bool isBig, bool faded)> icons = ShownEntities(room)
                .Select(entity => (IconOf(entity), entity.Kind is EntityKind.Boss or EntityKind.MiniBoss or EntityKind.BigSwitch or EntityKind.AmazingMirror,
                                   faded || (entity.Destination >= 0 && !progress.VisitedRooms.Contains(entity.Destination))))
                .GroupBy(icon => icon.Item1).Select(group => group.OrderBy(icon => icon.Item3).First()).Take(MaxEntityIcons).ToList();

            if (icons.Count == 0) return;

            RectangleF square = RoomBounds(layout[room], scene.RoomGrowth);
            float screenScale = g.Transform.Elements[0], sizingScale = scene.IconScreenScale > 0 ? (float)scene.IconScreenScale : screenScale;

            GraphicsState state = g.Save();
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;

            int columns = icons.Count == 1 ? 1 : 2, rows = icons.Count > 2 ? 2 : 1;
            /* The same size in every room: half a small room's square. Zoomed out, icons stay at least MinEntityIconScreenSize screen
             * pixels (up to a whole small room's square), so the room doesn't swallow them; */
            float smallSquare = MapGraphics.TileSize * 2 + 2 * (float)Math.Clamp(scene.RoomGrowth, 0, MaxSmallRoomGrowth);
            float cell = Math.Clamp(MinEntityIconScreenSize / sizingScale, smallSquare / 2, smallSquare);
            float left = square.X + square.Width / 2 - columns * cell / 2, top = square.Y + square.Height / 2 - rows * cell / 2;

            for (int i = 0; i < icons.Count; i++) {
                // Alone in its room, a boss, Big Switch or Amazing Mirror fills most of the square (they're mostly in the big rooms);
                float box = !icons[i].isBig ? cell
                    : icons.Count == 1 ? Math.Max(cell * BigEntityIconScale, Math.Min(square.Width, square.Height) * LoneBigEntityIconScale)
                    : cell * BigEntityIconScale;
                DrawPixelArt(g, GetEntitySprite(icons[i].icon), left + (i % columns + 0.5f) * cell, top + (i / columns + 0.5f) * cell, box, screenScale, icons[i].faded);
            }

            if (room == progress.CurrentRoom && pulseFrame % 2 == 0) {
                using Pen pen = new Pen(Color.White, 2 / screenScale);
                RectangleF outline = RectangleF.Inflate(square, 1, 1);
                g.DrawRectangle(pen, outline.X, outline.Y, outline.Width, outline.Height);
            }

            g.Restore(state);
        }

        // IconOf(); The sprite of an entity: what a chest holds when chest contents are shown, else its own sprite;
        EntityIcon IconOf(MapEntity entity) => ShowChestContents && entity.ContentIcon != null ? entity.ContentIcon.Value : entity.Icon;

        /* DrawPixelArt(); Draws a sprite centered at x, y, fitting exactly in box map pixels, so every icon is the same size.
         * Nearest neighbor only, never smoothed: it stays pixel art; */
        void DrawPixelArt(Graphics g, Sprite sprite, float x, float y, float box, float screenScale, bool faded) {
            if (sprite == null) return;

            float scale = box / Math.Max(sprite.Width, sprite.Height);
            float width = sprite.Width * scale, height = sprite.Height * scale;

            g.DrawImage(GetBitmap(sprite, faded), new RectangleF(x - width / 2, y - height / 2, width, height));
        }

        Sprite GetEntitySprite(EntityIcon icon) {
            if (!entitySprites.TryGetValue(icon, out Sprite sprite)) entitySprites[icon] = sprite = Trim(MapEntities.Render(map, icon));

            return sprite;
        }

        // Trim(); Crops a sprite to its visible pixels, so empty margins don't make it look smaller than the others;
        static Sprite Trim(Sprite sprite) {
            if (sprite == null) return null;

            int left = sprite.Width, top = sprite.Height, right = -1, bottom = -1;

            for (int y = 0; y < sprite.Height; y++) {
                for (int x = 0; x < sprite.Width; x++) {
                    if (((sprite.Pixels[y * sprite.Width + x] >> 24) & 0xFF) == 0) continue;

                    left = Math.Min(left, x); right = Math.Max(right, x);
                    top = Math.Min(top, y); bottom = Math.Max(bottom, y);
                }
            }

            if (right < 0) return sprite;

            int width = right - left + 1, height = bottom - top + 1;
            int[] pixels = new int[width * height];

            for (int y = 0; y < height; y++) Array.Copy(sprite.Pixels, (top + y) * sprite.Width + left, pixels, y * width, width);

            return new Sprite(width, height, pixels);
        }

        void DrawRoom(Graphics g, Scene scene, int room) {
            RoomPlacement placement = layout[room];
            RoomInfo info = map.Rooms[room];

            RoomStyle style = room == progress.CurrentRoom ? RoomStyle.Current
                : info.Doors.All(progress.IsDoorFound) ? RoomStyle.Explored
                : RoomStyle.Unexplored;

            Sprite sprite = graphics.Room(MapGraphics.ShapeOf(info), style, pulseFrame);
            RectangleF bounds = RoomBounds(placement, scene.RoomGrowth);
            g.DrawImage(GetBitmap(sprite, IsFaded(scene, room)), bounds);

            if (room == hoveredRoom && !drawingSceneCache) {
                using Pen pen = new Pen(Color.White, (float)(1.5 / zoom));
                RectangleF outline = RectangleF.Inflate(RoomBounds(placement, scene.RoomGrowth), 1, 1);
                g.DrawRectangle(pen, outline.X, outline.Y, outline.Width, outline.Height);
            }
        }

        void DrawConnections(Graphics g, Scene scene) {
            foreach (int room in ShownRooms(scene)) {
                foreach (DoorInfo door in map.Rooms[room].Doors) {
                    if (!IsDoorShown(scene, door) || !layout.ContainsKey(door.Destination)) continue;

                    bool isTwoWay = door.DoorBack != null;

                    // Two-Way mirrors are drawn once; The found side is drawn, so the line isn't faded when only one was used;
                    if (isTwoWay && (scene.ShowAll || progress.IsDoorFound(door.DoorBack))) {
                        bool backDrawnInstead = IsFaded(scene, door) == IsFaded(scene, door.DoorBack) ? door.Room > door.Destination : IsFaded(scene, door);

                        if (backDrawnInstead) continue;
                    }

                    LineSprites lines = graphics.Lines(lineColors.GetValueOrDefault(MapRoutes.ConnectionKey(door.Room, door.Destination)));
                    bool faded = IsFaded(scene, door);

                    if (!segments.TryGetValue((door.Room, door.Destination, !isTwoWay), out List<RouteSegment> parts))
                        segments[(door.Room, door.Destination, !isTwoWay)] = parts = plan.Segments(door.Room, door.Destination, !isTwoWay);
                    foreach (RouteSegment segment in parts) {
                        if (cull is RectangleF view && !view.IntersectsWith(RectangleF.FromLTRB((float)Math.Min(segment.StartX, segment.EndX) - 8, (float)Math.Min(segment.StartY, segment.EndY) - 8,
                                                                                               (float)Math.Max(segment.StartX, segment.EndX) + 8, (float)Math.Max(segment.StartY, segment.EndY) + 8))) continue;
                        DrawSegment(g, segment, lines, faded, (float)scene.LineScale);
                    }
                }
            }
        }

        /* DrawSegment(); Fills a segment with the in-game line (or arrow) tiles, scaled by the line scale;
         * Straight segments use the in-game pieces aligned to the 8 pixel grid. Diagonals rotate the horizontal pieces 45°; */
        void DrawSegment(Graphics g, RouteSegment segment, LineSprites lines, bool faded, float scale) {
            float half = 8 * scale, thickness = 16 * scale;

            if (!segment.IsDiagonal) {
                Sprite sprite = !segment.IsOneWay
                    ? (segment.IsHorizontal ? lines.Horizontal : lines.Vertical)
                    : segment.IsHorizontal ? (segment.DirectionX > 0 ? lines.ArrowRight : lines.ArrowLeft)
                    : (segment.DirectionY > 0 ? lines.ArrowDown : lines.ArrowUp);

                double left = Math.Min(segment.StartX, segment.EndX), top = Math.Min(segment.StartY, segment.EndY);
                RectangleF area = segment.IsHorizontal
                    ? new RectangleF((float)left, (float)segment.StartY - half, (float)Math.Abs(segment.EndX - segment.StartX), thickness)
                    : new RectangleF((float)segment.StartX - half, (float)top, thickness, (float)Math.Abs(segment.EndY - segment.StartY));

                TextureBrush brush = LineBrush(sprite, faded);
                using (Matrix place = new Matrix(scale, 0, 0, scale, area.X, area.Y)) brush.Transform = place;
                g.FillRectangle(brush, area);
                return;
            }

            /* Diagonal: the horizontal piece (or the arrow pointing right) rotated along the segment, softened (smooth filtering and
             * edges): rotated pixel by pixel, the 45° pieces turn into jagged steps that run into each other; */
            Sprite piece = segment.IsOneWay ? lines.ArrowRight : lines.Horizontal;
            GraphicsState state = g.Save();

            g.InterpolationMode = InterpolationMode.HighQualityBilinear;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TranslateTransform((float)segment.StartX, (float)segment.StartY);
            g.RotateTransform((float)segment.Angle);

            TextureBrush diagonal = LineBrush(piece, faded);
            using (Matrix place = new Matrix(scale, 0, 0, scale, 0, -half)) diagonal.Transform = place;
            g.FillRectangle(diagonal, 0, -half, (float)segment.Length, thickness);

            g.Restore(state);
        }

        // LineBrush(); A line piece's brush, made once (its place set before each use);
        TextureBrush LineBrush(Sprite sprite, bool faded) {
            if (!lineBrushes.TryGetValue((sprite, faded), out TextureBrush brush))
                lineBrushes[(sprite, faded)] = brush = new TextureBrush(GetBitmap(sprite, faded), WrapMode.Tile);
            return brush;
        }

        // DrawAreas(); Colored regions behind the rooms, by cluster, like the in-game map backdrop;
        void DrawAreas(Graphics g, Scene scene, bool useCache) {
            List<int> rooms = ShownRooms(scene).ToList();

            if (rooms.Count == 0) return;

            if (!useCache) {
                (Bitmap layer, RectangleF bounds) = BuildAreaLayer(rooms);
                using (layer) g.DrawImage(layer, bounds);
                return;
            }

            if (areaLayer == null || areaLayerKey != (rooms.Count, scene.ShowAll)) {
                areaLayer?.Dispose();
                (areaLayer, areaLayerBounds) = BuildAreaLayer(rooms);
                areaLayerKey = (rooms.Count, scene.ShowAll);
            }

            g.DrawImage(areaLayer, areaLayerBounds);
        }

        /* BuildAreaLayer(); Every room stamps its region color in a circle around it, in 2 pixel cells.
         * The nearest room wins, which splits the regions like a Voronoi diagram. Cells on the edge of a region get
         * a darker outline, so the regions look crisp, like the in-game map, instead of blurred; */
        (Bitmap, RectangleF) BuildAreaLayer(List<int> rooms) {
            double minX = rooms.Min(r => layout[r].CenterX) - AreaRadius - AreaCell, minY = rooms.Min(r => layout[r].CenterY) - AreaRadius - AreaCell,
                   maxX = rooms.Max(r => layout[r].CenterX) + AreaRadius + AreaCell, maxY = rooms.Max(r => layout[r].CenterY) + AreaRadius + AreaCell;

            int columns = (int)Math.Ceiling((maxX - minX) / AreaCell) + 1, rows = (int)Math.Ceiling((maxY - minY) / AreaCell) + 1;
            double[] distance = new double[columns * rows];
            int[] region = new int[columns * rows];

            Array.Fill(distance, double.MaxValue);
            Array.Fill(region, -1);

            foreach (int room in rooms) {
                RoomPlacement p = layout[room];
                int regionColor = regionOf.GetValueOrDefault(room) % RegionColors.Length;
                int centerColumn = (int)((p.CenterX - minX) / AreaCell), centerRow = (int)((p.CenterY - minY) / AreaCell);
                int reach = AreaRadius / AreaCell + 1;

                for (int row = Math.Max(0, centerRow - reach); row <= Math.Min(rows - 1, centerRow + reach); row++) {
                    for (int column = Math.Max(0, centerColumn - reach); column <= Math.Min(columns - 1, centerColumn + reach); column++) {
                        double dx = minX + (column + 0.5) * AreaCell - p.CenterX, dy = minY + (row + 0.5) * AreaCell - p.CenterY;
                        double d = dx * dx + dy * dy;

                        if (d > AreaRadius * AreaRadius || d >= distance[row * columns + column]) continue;

                        distance[row * columns + column] = d;
                        region[row * columns + column] = regionColor;
                    }
                }
            }

            int[] fill = RegionColors.Select(color => Color.FromArgb(150, color).ToArgb()).ToArray(),
                  outline = RegionColors.Select(color => Color.FromArgb(220, color.R * 3 / 5, color.G * 3 / 5, color.B * 3 / 5).ToArgb()).ToArray();
            int[] pixels = new int[columns * rows];

            for (int row = 0; row < rows; row++) {
                for (int column = 0; column < columns; column++) {
                    int index = row * columns + column, color = region[index];

                    if (color < 0) continue;

                    bool isEdge = column == 0 || row == 0 || column == columns - 1 || row == rows - 1 ||
                                  region[index - 1] != color || region[index + 1] != color ||
                                  region[index - columns] != color || region[index + columns] != color;

                    pixels[index] = isEdge ? outline[color] : fill[color];
                }
            }

            return (ToBitmap(new Sprite(columns, rows, pixels)), new RectangleF((float)minX, (float)minY, columns * AreaCell, rows * AreaCell));
        }

        // DrawPreview(); Shows the hovered room with its in-game graphics and background, and where its mirrors are;
        void DrawPreview(Graphics g, int room) {
            RoomInfo info = map.Rooms[room];
            Bitmap image = GetPreview(room);

            double scale = Math.Min(1, Math.Min((double)PreviewMaxWidth / image.Width, (double)PreviewMaxHeight / image.Height));
            int width = (int)(image.Width * scale), height = (int)(image.Height * scale);

            int found = info.Doors.Count(progress.IsDoorFound);
            string caption = $"Room 0x{RomMap.RealRoom(room):X}   Exits used: {found}/{info.Doors.Count}" + (progress.VisitedRooms.Contains(room) ? "" : "   (not visited)");

            // What's in the room, with counts (e.g. "Cherry x3");
            List<MapEntity> entities = ShownEntities(room).ToList();

            if (entities.Count > 0) {
                caption += "\n" + string.Join(", ", entities.GroupBy(entity => entity.Name).Select(group => group.Count() > 1 ? $"{group.Key} x{group.Count()}" : group.Key));
            }
            Size captionSize = TextRenderer.MeasureText(caption, Font);

            int boxWidth = Math.Max(width, captionSize.Width) + 12, boxHeight = height + captionSize.Height + 14;
            int x = mouse.X + 20, y = mouse.Y + 20;

            if (x + boxWidth > Width) x = Math.Max(0, mouse.X - boxWidth - 20);
            if (y + boxHeight > Height) y = Math.Max(0, mouse.Y - boxHeight - 20);

            using (SolidBrush background = new SolidBrush(Color.FromArgb(235, 16, 16, 24))) g.FillRectangle(background, x, y, boxWidth, boxHeight);
            g.DrawRectangle(Pens.Gold, x, y, boxWidth - 1, boxHeight - 1);
            TextRenderer.DrawText(g, caption, Font, new Point(x + 6, y + 4), Color.White);

            int imageX = x + 6, imageY = y + captionSize.Height + 8;

            // Pixel art, even when the preview is scaled down;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.DrawImage(image, imageX, imageY, width, height);
            g.PixelOffsetMode = PixelOffsetMode.Default;

            foreach (DoorInfo door in info.Doors) {
                float doorX = imageX + (float)(door.X * scale), doorY = imageY + (float)(door.Y * scale);
                using SolidBrush fill = new SolidBrush(progress.IsDoorFound(door) ? Color.LimeGreen : Color.Gold);
                g.FillRectangle(fill, doorX - 4, doorY - 4, 8, 8);
                g.DrawRectangle(Pens.Black, doorX - 4, doorY - 4, 8, 8);
            }
        }

        Bitmap GetPreview(int room) {
            if (previews.TryGetValue(room, out Bitmap cached)) return cached;

            // Only the last few previews are kept, as full size rooms are big;
            if (previewOrder.Count >= 12) {
                int oldest = previewOrder.Dequeue();
                previews[oldest].Dispose();
                previews.Remove(oldest);
            }

            int[] pixels = map.RenderRoom(room, 8, out int width, out int height);
            Bitmap bitmap = ToBitmap(new Sprite(width, height, pixels));
            previews[room] = bitmap;
            previewOrder.Enqueue(room);

            return bitmap;
        }

        // GetBitmap(); The bitmap of a sprite, faded (see-through) for what wasn't discovered yet;
        Bitmap GetBitmap(Sprite sprite, bool faded = false) {
            if (spriteBitmaps.TryGetValue((sprite, faded), out Bitmap cached)) return cached;

            Sprite source = sprite;

            if (faded) {
                int[] pixels = sprite.Pixels.Select(argb => (int)((uint)(((argb >> 24) & 0xFF) * FadedOpacity) << 24) | (argb & 0xFFFFFF)).ToArray();
                source = new Sprite(sprite.Width, sprite.Height, pixels);
            }

            Bitmap bitmap = ToBitmap(source);
            spriteBitmaps[(sprite, faded)] = bitmap;

            return bitmap;
        }

        static Bitmap ToBitmap(Sprite sprite) {
            Bitmap bitmap = new Bitmap(sprite.Width, sprite.Height, PixelFormat.Format32bppArgb);
            BitmapData data = bitmap.LockBits(new Rectangle(0, 0, sprite.Width, sprite.Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);

            for (int y = 0; y < sprite.Height; y++) {
                Marshal.Copy(sprite.Pixels, y * sprite.Width, data.Scan0 + y * data.Stride, sprite.Width);
            }

            bitmap.UnlockBits(data);

            return bitmap;
        }

        /* RenderImage(); Draws the map into an image, to save it: the discovered map, or the entire map (spoilers).
         * Pixel art is scaled 2x (nearest neighbor) unless the image would be too big; */
        const double LineMargin = 24;

        public Bitmap RenderImage(bool entireMap) {
            if (map == null || layout == null || progress == null) return null;

            /* Drawn like the map zoomed all the way out (with Dynamic Scaling): grown squares, thicker lines, bigger icons,
             * as if a small room were MinRoomScreenSize pixels; */
            double growth = DynamicScaling ? MaxSmallRoomGrowth : 0;
            Scene scene = new Scene(entireMap, false, growth, 1 + growth * LineGrowthShare,
                                    DynamicScaling ? MinRoomScreenSize / (MapGraphics.TileSize * 2 + growth * 2) : 0);
            List<int> rooms = ShownRooms(scene).ToList();

            if (rooms.Count == 0) return null;

            double margin = AreaRadius + 8;
            double minX = rooms.Min(r => layout[r].X) - margin, minY = rooms.Min(r => layout[r].Y) - margin,
                   maxX = rooms.Max(r => layout[r].X + layout[r].Width) + margin, maxY = rooms.Max(r => layout[r].Y + layout[r].Height) + margin;

            // Lines going around the map are kept whole;
            foreach (DoorInfo door in rooms.SelectMany(r => map.Rooms[r].Doors).Where(d => layout.ContainsKey(d.Destination) && IsDoorShown(scene, d))) {
                if (!plan.Paths.TryGetValue(MapRoutes.ConnectionKey(door.Room, door.Destination), out List<(double x, double y)> path)) continue;

                foreach ((double x, double y) in path) {
                    minX = Math.Min(minX, x - LineMargin); minY = Math.Min(minY, y - LineMargin);
                    maxX = Math.Max(maxX, x + LineMargin); maxY = Math.Max(maxY, y + LineMargin);
                }
            }

            int scale = Math.Max(maxX - minX, maxY - minY) * 2 <= 6000 ? 2 : 1;
            Bitmap image = new Bitmap((int)Math.Ceiling(maxX - minX) * scale, (int)Math.Ceiling(maxY - minY) * scale, PixelFormat.Format32bppArgb);

            int previousHover = hoveredRoom;
            hoveredRoom = -1;

            using (Graphics g = Graphics.FromImage(image)) {
                g.Clear(BackColor);
                g.Transform = new Matrix(scale, 0, 0, scale, (float)(-minX * scale), (float)(-minY * scale));
                DrawScene(g, scene, false);
            }

            hoveredRoom = previousHover;

            return image;
        }

        void ClearImages() {
            foreach (Bitmap bitmap in spriteBitmaps.Values.Concat(previews.Values)) bitmap.Dispose();
            spriteBitmaps.Clear();
            previews.Clear();
            previewOrder.Clear();
            areaLayer?.Dispose();
            areaLayer = null;
            areaLayerKey = (-1, false);
            foreach (TextureBrush brush in lineBrushes.Values) brush.Dispose();
            lineBrushes.Clear();
            sceneCache?.Dispose();
            sceneCache = null;
            sceneCacheKey = null;
            sceneVersion++;
        }

        int RoomAt(Point screen) {
            if (layout == null || progress == null) return -1;

            double mapX = OffsetX + screen.X / zoom, mapY = OffsetY + screen.Y / zoom;

            double growth = RoomGrowth;

            foreach (int room in ShownRooms(ViewScene)) {
                if (RoomBounds(layout[room], growth).Contains((float)mapX, (float)mapY)) return room;
            }

            return -1;
        }

        //////////////////////////////////////////////////////////////////////////////////////////////

        protected override void OnMouseWheel(MouseEventArgs e) {
            base.OnMouseWheel(e);
            ZoomAt(Math.Pow(ZoomStep, e.Delta / 120.0), e.Location);
        }

        protected override void OnMouseDown(MouseEventArgs e) {
            base.OnMouseDown(e);
            Focus();

            if (e.Button != MouseButtons.Left) return;

            isDragging = true;
            hasDragged = false;
            dragStart = e.Location;
        }

        protected override void OnMouseMove(MouseEventArgs e) {
            base.OnMouseMove(e);
            mouse = e.Location;

            if (isDragging) {
                int dx = e.X - dragStart.X, dy = e.Y - dragStart.Y;

                if (!hasDragged && Math.Abs(dx) + Math.Abs(dy) < 4) return;

                // Panning by hand stops following Kirby;
                if (!hasDragged) {
                    StopFollowing();
                    StopCamera();
                }

                hasDragged = true;
                centerX -= dx / zoom;
                centerY -= dy / zoom;
                dragStart = e.Location;
                Invalidate();
                return;
            }

            int room = RoomAt(e.Location);

            // The preview follows the cursor;
            if (room != hoveredRoom || room >= 0) Invalidate();

            hoveredRoom = room;
        }

        protected override void OnMouseLeave(EventArgs e) {
            base.OnMouseLeave(e);
            hoveredRoom = -1;
            Invalidate();
        }

        // Raised when a room is clicked (left button, without dragging the map): the debug warp (TrackerForm);
        public event Action<int> RoomClicked;

        protected override void OnMouseUp(MouseEventArgs e) {
            base.OnMouseUp(e);
            bool clicked = isDragging && !hasDragged && e.Button == MouseButtons.Left;
            isDragging = false;

            if (clicked && RoomAt(e.Location) is int room && room >= 0) RoomClicked?.Invoke(room);
        }

        protected override void OnMouseDoubleClick(MouseEventArgs e) {
            base.OnMouseDoubleClick(e);

            int room = RoomAt(e.Location);

            if (room < 0) return;

            if (room != progress.CurrentRoom) StopFollowing();

            CenterOn(room);
        }

        protected override void Dispose(bool disposing) {
            if (disposing) {
                pulseTimer.Dispose();
                ClearImages();
            }

            base.Dispose(disposing);
        }
    }
}
