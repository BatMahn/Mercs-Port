# Comparing the port with the original in DOSBox

The DOS sim (`cd/MERCS/MW2.EXE`) is the reference for Mercenaries' behaviour and its DOS look. This file explains how
to run it headless in DOSBox, straight into a mission, and how to capture the matching frame from the port. All of
it runs on the user's own game folder; nothing from it is distributed.

## 1. Setting up the reference install

    sudo apt install dosbox genisoimage xvfb xdotool imagemagick
    make prjtool
    scripts/dosbox/setup_mercs_dosbox.sh /path/to/Mercs-game /tmp/mercsref BET1SCN1             # 320 x 200
    scripts/dosbox/setup_mercs_dosbox.sh /path/to/Mercs-game /tmp/mercsref480 BET1SCN1 VESA480.DLL   # 640 x 480
    scripts/dosbox/setup_mercs_dosbox.sh /path/to/Mercs-game /tmp/mercsref768 BET1SCN1 VESA768.DLL   # 1024 x 768

The script does the following. Each step fixes a startup failure the DOS sim hit without it.

| Problem | Cause in MW2.EXE | What the script does |
|---|---|---|
| fatal #4D `SYSERR_CANTFINDVFXDRIVER` | 0x1005d: the video driver is `vfx\<name>`; MCGA.DLL when no `-VG` switch is given | Copies `cd/VFX/*` into `C:\` and `C:\VFX\`, and `cd/GIDDI` into `C:\GIDDI` |
| fatal #53 `SYSERR_CDNOTFOUND` (the file check) | 0x20620: `opendir("%c:\")` on the MSCDEX drive must list `OLD_MERC.DRV` **with the hidden attribute** (bit 2 at +0x15) | Builds an ISO of `cd/` with `genisoimage -hidden OLD_MERC.DRV` |
| fatal #53 again (the audio check) | 0x549e5: 0x533cc requires CD audio tracks | Writes a CUE: the ISO as track 1, plus `music/Track02-22.mp3` as audio tracks (DOSBox 0.74-3 reads MP3 in a CUE) |
| fatal #21 `mek\PLY00MER.mek` | `USERSTAR.BWD` names the player's Mech Lab file, which the shell normally writes | Extracts the stock `COM00STD` MEK as `MEK\PLY00MER.MEK` |
| resolution | Command switch `-VG:<driver>` (0x551a8: switch letter V, then G; sets bit 1 of 0x207efc and copies the driver name) | Appends `-VG:VESA480.DLL` or `-VG:VESA768.DLL` to the `MW2 <scene>` line |

The game's own executable is not patched; the PRJ is not touched either.

## 2. Running and capturing

    printf 'sleep 34\nshot a\nkey c\nsleep 2\nshot b\n' > steps.ds
    DOSCONF=/tmp/mercsref480/mercs.conf SHOTDIR=/tmp/shots flock /tmp/dosbox.lock scripts/dosbox/dosrun.sh steps.ds

Step commands: `sleep N`, `key K` (xdotool names: `c`, `Escape`, `F12`, ...), `down K` / `up K`, `type TEXT`, and
`shot NAME`, which writes `ds_NAME.png` (the whole 1280 x 1024 Xvfb screen).

- **Where the game is in the capture.** DOSBox sits at 0,0. The game fills 0,0-639,479 (VESA480), 0,0-1023,767
  (VESA768), or 0,0-639,399 for the default 320 x 200 mode, which DOSBox doubles in both directions.
- **When the mission is up.** The boot and load take 6-30 s of wall time depending on the host (check with an early shot). DOSBox runs slower than real
  time, so match frames by game events, never by wall seconds.
- **Useful keys:** `c` switches to the external view, which shows the player's mech. `Esc` opens the main menu;
  its option 4 is Combat Variables.
- **Run one at a time.** Runs share display :99, so always use `flock`.
- **Restore the install before every run.** When a mission ends (the player dies, or it is won or lost), the DOS sim
  writes the player's mech back to `MEK\PLY00MER.MEK` and leaves `MW2CAR.CFG`, `MW2MSN.CFG` and `SALVAGE.MW2`
  behind. After one death every later run starts with a wrecked mech: no cockpit, an empty weapon list, the camera in
  the ground. Copy the extracted MEK back and delete those three files before each run. (A sweep that skipped this
  reported "dead at the start" on GRA2-4, DOW2 and IVA2-4; they all match once the mech is restored.)

## 3. The port's matching frame

    printf 'game=/path/to/Mercs-game\nrender=320x200\n' > r320.cfg     # only for the 320 x 200 comparison
    SDL_VIDEODRIVER=offscreen MERCS_SIZE=1024x768 MERCS_NO_STARTUP=1 \
      MERCS_AUTOPILOT=3,0,0,0,out.ppm,1 [MERCS_KEYS=1:c] ./mercs /path/to/Mercs-game --mission BET1SCN1

The player's mech must be the same on both sides. Put the same `PLY00MER.MEK` into the game folder's
`install/retail/MEK/`. Diff with PIL: look at the mean difference, the share of pixels more than 32 levels off,
and the difference mask.

## 4. Results so far (BET1SCN1, 2026-11-06)

At 640 x 480 the HUD, cockpit outline, compass, weapon list, radar and skyline line up. 1.0 % of pixels are more than
32 levels off.

**Fixed after comparison:**

- **Original display modes.** The DOS look draws directly at 320 × 200 and uses the MCGA driver's 5:6 vertical
  scale (0xd555). The fixed resolutions use the original camera's near plane, including 81 cm at 320 × 200
  and 257 cm at 1024 × 768 in BET1. Mean playfield RGB error at 320 × 200 averaged 7.72 per channel across
  BET1, MED1, TRA1 and SPA3 with the old scaled-down frame and 3.08 with direct rendering. TRA3's fourteen
  sampled stars each cover the same single pixel as DOS at 320 × 200, 640 × 480 and 1024 × 768.
- **DOS world model detail.** DOS divides the horizontal 16.16 focal length by display detail × 160
  (0x4e460). At 1× zoom and high detail, BET1 reports scales of 65536, 131072 and 209715 at 320, 640
  and 1024 pixels wide. The 320 × 200 pixel aspect affects vertical projection while the original detail
  thresholds use the horizontal focal length.
- **VGA radar.** The ellipse, cone, and blips share the MCGA pixel aspect. The ring keeps the mission's
  palette color while the window animates during startup and shutdown. In BET1, all 201 sampled ring
  pixels match DOS once the mech is online.
- **Inset cameras and satellite map.** The original rear and down views derive the perspective focal length
  and near plane from the inset width. The down view looks vertically from the chassis center, keeps the
  torso heading, and fills its ground shadow with palette entry zero (0x50938). Mean RGB channel error
  in the settled BET1 down-view crop fell from 49.18 to 4.96 at 640 × 480 and from 45.95 to 5.24 in VGA.
  During a torso turn, the rear inset holds its orientation relative to the legs. The satellite view uses
  the DOS vertical pixel scale. Mean channel error in the VGA satellite crop fell from 0.97 to 0.72.
- **Camouflage and insignia by star.** A unit's star value (STAR +0) picks a camouflage set through the mission's
  CAMO chunks: player star 6 → set 3, lancemates 1 → set 4. The set remaps the even plate slots 0-0xa
  (MW2.EXE 0x62e74, 0x62bf6). The insignia uses slot 0x3f plus the star value. The port drew every unit with
  plate set 0. Checked by patching a copy of the PRJ: changing the player's STAR value in DOSBox changed its plates.
- **Unit shadows.** These follow 0x509e4 → 0x50948 → 0x507b4. Polygons whose normal does not point down are
  dropped to the ground under the unit (+5, or 0 when the ground is 0). They are filled through LUMA row
  `shadowtable` (7 on BET1). The port now counts the polygons covering each ground pixel and applies the palette
  lookup once per hit. Across the 1,809 playfield pixels affected by the Shadows switch in paired BET1 DOSBox
  captures, mean RGB error falls from 5.80 to 4.22 per channel.
- **Radar nav blips.** The sprite table at 0xc9d14 has rows of 3 and is the same in MERCSW.DLL. Navs use row 4,
  RTGTNP / RRTGTNP (a diamond). The selected nav adds row 5 on top, RNP / RRNP; off the radar it uses row 6,
  RTGTOF. Pixel-identical at 1024 x 768, before and after `n`.
- **Removed:** the "ramp-3 texels take the polygon's ramp" plate rule. LUT1SCN1 contradicted it: its grey panel
  lines came out yellow.
- **Lighting.**
  - DOS lights textured polygons per vertex (0x46168, 0x4f6c8, 0x49f20).
  - The per-vertex call (0x4f79f) passes the vertex normal as z, y, x.
  - The mission's MLIT point lights add to everything inside their boxes (0x62ba9, 0x4fb3b).
  - The old "darker than DOS" finding came from missing all three; the paint rule and the ×2 idea were dead ends.
  - The DOS levels now match per pixel across the BET1 mech. The remaining mismatches sit on stripe edges, where
    the texture sampling falls a texel off.
- **Building window grid.** This was fixed by the x/z swap.
- **Gouraud cockpits (2026-11-09).** Mercenaries' Gouraud fill (0x495d0, colour type 0x4000) draws a ramp-shade corner
  as the polygon's ramp + the corner's level, or ramp + 15 - level when the LUMA table is a fog table (its first byte
  not 0, 0x49d06 -> 0xb3f6c). The port had used MW2's ramp + intensity x level. Checked by patching a copy of the PRJ:
  IVA1 with ambient 20 instead of 95 turns DOS's cockpit light; replacing the FOG LUMA table changes nothing there (so
  the table is not looked up). With a fog table the MLIT point lights are not added per vertex (0x4f84a). The
  re-captured cockpit frames of IVA1-4, MCC3/6/7, MED1, REC1/2 and LUT3/6 went from 5-30 % of pixels off to under 3 %.
- **Night ground (BET2, BET4).** TL1PLAIN is drawn (patching it to untextured removes BET1's green patch in DOS), but
  black at night: its corners are hundreds of metres off, so the depth term takes their light to 0, and DOS
  interpolates the corner levels in screen space, where the near-plane corners lie far off the screen (raising the
  fog distance 100 x in a PRJ copy shows it). The port now interpolates the vertex levels in screen space and lights
  the corners it makes on the near plane itself. Its 4 cm drawing lift of flat ground pieces is no longer in the
  collision (DOSBox BET2: Alt 0.00 m).
- **External camera floor (DOU1).** The orbit camera's height floor left out moving objects: the DropShip leaving over
  DOU1's start had pushed the port's camera 50 m up for two seconds. Shots after `c` at 0.15-4.5 s match DOSBox.
- **Capture timing.** On this machine DOSBox has the mission up about 6 s after launch, so `sleep 34` frames are ~25 s
  into the mission. Compare against the port at the same mission time (REC2's exhaust puffs and MYB1's Dragon were
  only that).
- **Damage shading in the DOS look.** 0x4689b darkens a damaged mech location's levels by (16 - n) / 16 (or brightens
  them, PLNT +52); the port had applied it only to the 3D editions. Traced, not yet captured in DOSBox.
- **The compass at mission start.** The DOS heading passes through the integer rotation matrix before the compass
  truncates it to whole degrees. MW2.EXE 0x405cb reads 0x22fffc for BET1's authored 35° and 0x81fffd for TRA1's 130°.
  Applying the same conversion at DOS spawns aligns every compass pixel in BET1's 640 × 480 satellite view. The
  north-facing MCC3 capture still matches.
- **Textured walls close to the camera.** The DOS clipper (0x4cd65) uses signed camera depths to find the texture
  coordinates at the near plane. The span sampler wraps repeated textures after interpolation. With both rules,
  mean RGB error in the same left-hand cockpit crop falls from 22.27 to 20.90 in MED1 and from 1.60 to 1.39 in LUT1.
- **Flat polygons under point lights.** DOS calculates a single level from the face normal and the polygon's first
  corner (0x4fa4c → 0x4d20e). The renderer uses that corner and the integer cosine for both LITE and MLIT sources.
  A wall lit at its first corner takes palette entry 110 across the face for either source when the material starts at entry 96.
- **Textured local lights.** DOS calculates one light direction from the first corner and uses it with each vertex
  normal (0x4f855 → 0x4f97d). This keeps a face with parallel normals at one shade in the fixture. The LUT1 trace
  contains seven simultaneously allocated projectile lights at mission tick 2678. The port now admits 32 light
  sources per frame. DOS allocates 256 slots (0x4f374). In the captured scenes, the planet LITE position and ambient
  level remain fixed through active projectile and impact lights. The DOS profile now keeps that planet light.
- **The brightest texture shade.** The span's light pass (0x7bdcd) remaps texels through every LUMA row, including
  level 15. FOG.TBL and STANDARD.TBL both change texels in that row. In REC1's settled external view, the share of
  playfield pixels with a channel more than 32 levels off falls from 48.16% to 11.49%. REC2's near-matched
  external camera gives 70.32% → 23.05%. Both comparisons use rows 31–448 at 640 × 480.
- **Untextured lit faces.** The face level selects the span renderer (0x4966e). DOS fills reserved indices with one
  color. Other indices use a palette ramp, shaded per corner and reversed on fog tables. The REC1 roof fixture
  now matches DOS palette entry 0x48 at (305, 330), up from 0x46. Mean playfield RGB error falls from 10.98 to
  7.48 for REC1 and from 15.33 to 14.18 for REC2 with the same captures and crop.
- **REC1 and REC2 roof textures.** DOS material type 6 uses affine texture coordinates (0x49a2b → 0x7d7f0).
  The screen clip and span walk now carry its 16.16 texture coordinates. In the settled 640 × 480 external
  views, playfield mean channel error falls from 7.17 to 0.59 in REC1 and from 13.82 to 0.75 in REC2. In the
  REC2 right roof crop it falls from 14.63 to 0.12, with 99.23 % of channel values matching DOS.
- **BET3's horizon.** The backdrop draws its haze through row 240, inclusive, with a truncated 16.16 palette step
  from its upper edge (0x4b4cc → 0x6e703). The port samples the same screen coordinates and dither phase. A
  separate missing row at y=249 came from TL1PLAIN's shallow triangle. Its long edge now keeps its padding when
  the vertex shader caps the corner expansion. In the 640 × 480 comparison, mean RGB error across rows 240–250
  falls from 9.51 to 4.16 per channel.
- **World face depth.** DOS sorts faces by their farthest corner (0x4b9b4). The depth test now uses that key across
  the face in the DOS perspective view. In a settled MED1 capture, the mean RGB error across rows 31–447 falls
  from 3.44 to 2.01 per channel. Polygons with equal keys can still draw in a different order.
- **Shadows with Terrain Textures off.** In a BET1 DOSBox run with that setting off, the original still called the
  shadow fill at 0x50938. The STANDARD table's BET1 shadow row (7) leaves flat ground index 0xd0 unchanged.

**Still different (open):**

1. **Shadow edges and order.** The original queues shadow packets (material 0x9xxx) alongside world polygons.
   The port remaps the indexed ground and draws the scene over it. Original 2D span coverage also differs at a few edges.
2. **Camo stripe edges.** DOS corrects perspective texture coordinates every 16 pixels and picks the nearest texel
   (MW2.EXE 0x7b43e). The external view still places some edges about a pixel lower than DOSBox.

## 5. Full campaign sweep (v1.2.28, 2026-11-20)

All 68 campaign missions that start straight from `MW2 <scene>` were captured in DOSBox at 640 x 480 and in the port
at the same mission time, one cockpit frame and one external frame each. Per-scene sheets (DOS | port | pixels more
than 32 levels off) come from `scripts/dosbox/sweep_compare.py`; they stay on the user's machine.

**Timing.** DOS draws the full HUD only once the player's mech is up, 0x43e + rand(0x16a) ticks into the mission
(6.0-8.0 s). The DOS harness waits for that HUD, so "sync + 3 s" is mission time ~10 s, not 3 s. The port frames are
taken at mission 10 s (cockpit) and 13 s (external, `c` at 10.3 s), with the start-up left on
(`MERCS_NO_STARTUP` unset). An earlier pass at 3 s / 5 s compared different moments and is void.

**Message bars.** The DOSBox config has no sound card, so DOS prints voiced lines as text ("Reactor, Sensors and
Weapons on-line", "External camera engaged."). The port with voices plays them without text, as DOS does with sound.
The top and bottom 30 rows are left out of the numbers below.

**Result.** Cockpit frames: 54 of 68 have under 2 % of pixels more than 32 levels off, 62 under 5 % (median 0.4 %).
External frames: 36 under 2 %, 55 under 5 % (median 1.9 %). Nearly all of what is left is units that moved
differently.

| Scene | cockpit mean | cockpit % off | external mean | external % off |
|---|---|---|---|---|
| BET1 | 2.5 | 0.5 | 5.4 | 3.3 |
| BET2 | 1.5 | 1.0 | 2.7 | 2.7 |
| BET3 | 1.3 | 0.2 | 4.0 | 2.0 |
| BET4 | 1.0 | 0.6 | 1.9 | 2.2 |
| BET5 | 0.2 | 0.1 | 2.0 | 1.8 |
| BIG1 | 1.3 | 0.2 | 1.4 | 0.3 |
| BUZ1 | 2.0 | 0.9 | 6.4 | 4.1 |
| DOM1 | 1.3 | 0.0 | 4.2 | 1.8 |
| DOU1 | 2.8 | 1.8 | 124.0 | 56.1 |
| DOW2 | 0.4 | 0.0 | 1.3 | 1.7 |
| GRA1 | 1.4 | 0.1 | 5.0 | 2.4 |
| GRA2 | 0.6 | 0.3 | 2.0 | 0.4 |
| GRA3 | 2.5 | 1.0 | 6.2 | 3.5 |
| GRA4 | 2.2 | 0.5 | 5.2 | 3.0 |
| GRA5 | 1.1 | 0.4 | 1.7 | 0.7 |
| IVA1 | 1.2 | 0.6 | 3.5 | 2.9 |
| IVA2 | 0.8 | 0.1 | 3.0 | 1.9 |
| IVA3 | 4.3 | 0.7 | 11.2 | 7.4 |
| IVA4 | 0.8 | 0.1 | 2.9 | 1.9 |
| IVA5 | 3.5 | 0.8 | 5.0 | 3.0 |
| LUT1 | 1.5 | 0.1 | 10.8 | 3.9 |
| LUT2 | 0.8 | 0.2 | 3.8 | 2.8 |
| LUT3 | 1.0 | 0.0 | 3.0 | 0.6 |
| LUT4 | 1.0 | 0.0 | 2.8 | 0.5 |
| LUT5 | 0.8 | 0.2 | 3.8 | 2.9 |
| LUT6 | 1.0 | 0.0 | 2.9 | 0.6 |
| MCC1 | 10.0 | 12.8 | 4.2 | 2.4 |
| MCC2 | 2.3 | 1.4 | 0.3 | 0.1 |
| MCC3 | 2.4 | 1.2 | 19.6 | 37.0 |
| MCC4 | 5.5 | 0.1 | 7.5 | 2.0 |
| MCC5 | 2.5 | 0.1 | 4.1 | 1.9 |
| MCC6 | 0.8 | 0.1 | 4.3 | 2.6 |
| MCC7 | 0.9 | 0.5 | 2.5 | 0.9 |
| MED1 | 4.1 | 2.8 | 7.8 | 5.2 |
| MOU1 | 1.4 | 0.1 | 4.2 | 1.4 |
| MYB1 | 3.6 | 3.6 | 5.4 | 2.9 |
| OUT1 | 1.7 | 0.8 | 2.3 | 0.4 |
| OUT2 | 3.7 | 2.4 | 5.8 | 3.4 |
| OUT3 | 4.4 | 2.9 | 10.4 | 10.2 |
| OUT4 | 15.4 | 14.9 | 3.2 | 0.6 |
| REC1 | 1.0 | 0.0 | 36.3 | 38.3 |
| REC2 | 5.0 | 6.3 | 54.5 | 64.9 |
| REV1 | 5.2 | 4.4 | 6.0 | 5.2 |
| ROG1 | 0.2 | 0.0 | 1.1 | 0.0 |
| SIG1 | 1.6 | 0.7 | 3.8 | 1.8 |
| SIG2 | 3.2 | 2.0 | 5.3 | 3.8 |
| SIG3 | 1.3 | 0.1 | 2.5 | 1.8 |
| SIG4 | 1.1 | 0.1 | 2.9 | 1.4 |
| SOL1 | 5.0 | 5.1 | 13.2 | 22.7 |
| SOL2 | 1.5 | 0.3 | 2.1 | 1.0 |
| SOL3 | 0.9 | 0.1 | 1.5 | 0.4 |
| SOL4 | 0.4 | 0.0 | 1.5 | 0.5 |
| SOL5 | 75.3 | 87.5 | 37.5 | 26.9 |
| SOL6 | 0.9 | 0.3 | 1.8 | 0.2 |
| SPA1 | 2.2 | 0.5 | 5.9 | 3.3 |
| SPA2 | 4.2 | 3.1 | 9.3 | 7.0 |
| SPA3 | 34.0 | 57.3 | 15.4 | 9.3 |
| SUR1 | 4.2 | 2.7 | 32.5 | 64.0 |
| TRA1 | 2.0 | 0.4 | 4.0 | 1.6 |
| TRA2 | 2.5 | 0.4 | 4.1 | 1.5 |
| TRA3 | 1.8 | 0.3 | 3.2 | 0.8 |
| TRA4 | 1.8 | 0.3 | 4.1 | 1.6 |
| WOL1 | 1.5 | 0.8 | 3.1 | 0.7 |
| WOL2 | 3.2 | 0.0 | 5.6 | 1.2 |
| WOL3 | 0.9 | 0.0 | 2.8 | 0.4 |
| WOL4 | 3.1 | 0.0 | 7.0 | 0.6 |
| WOL5 | 0.9 | 0.0 | 2.9 | 0.4 |
| WOU1 | 0.9 | 0.0 | 3.3 | 0.7 |

**Observations from the sweep:**

1. **The end of a mission (updated after the sweep).** The DOS profile shows "Exiting Mission Area..." and returns
   after the clock passes the exit deadline of 364 ticks (2 s). A combat loss starts the exit immediately. A normal
   ejection keeps the camera for 910 ticks (5 s) before handing off to the exit. With the player still active, the
   first outcome queues its radio line as the objective resolves, and the exit waits for the radio. These timings
   follow the original DOS manager at `0x57918`, ejection at `0x32e3a`, and outcome announcement at `0x1d334`.
2. **BET4's skyline.** The original DOS path update (0x23306) puts BET4ARE2's rescue helicopter at
   (2200, 10000, -140000) cm at tick zero and moves it north, as the port does. The extra windows near the
   reticle came from the static S_1FYJGC tower, which sits entirely beyond the 1500 m view limit at the start.
   Its bounding sphere overlaps that limit. DOS also rejects polygons with every corner beyond the view
   distance (0x4d490–0x4d4c6). With that test enabled, the extra tower windows disappear from the port's opening.
3. **Unit shadows on fog-table missions (fixed).** DOS skips the shadow pass at 0x50a2f and 0x50a57 when
   the LUMA table's first byte is nonzero. The port now does the same. WOU1, MED1 and MCC1 have no unit
   shadows in either engine. BET1 still draws them.
4. **MCC3's start height (matches on repeat).** The data puts the start (MCC3ST01, y 4800) just above the flat top of a terrain piece
   (MCC3ARE1's TL1MCCHB at x -10000: its top polygons p46-p51 at 4721 span local x -11362..14306, so the start at
   local x 6600 is over p47). The port lands on that top at 47.21 m. The first sweep reported that DOSBox displayed
   Alt 0.00 m and that its external camera sat inside the piece.
   A later repeat launched the original retail `MW2.EXE MCC3SCN1 -VG:VESA480.DLL` in DOSBox using the stock
   COM00STD Commando as PLY00MER and the same USERSTAR.BWD on both sides. Both HUDs display 72.04 m after landing.
   The native feet settle at (x, y, z) = (-3400, 4721, 13000) cm. The DOS object is at (-3400, 5234, 13000) cm,
   measured at the body center. Its HUD subtracts the center offset before multiplying the result by 1000 / 65536,
   which displays 4721 cm as 72.04 m. The earlier 0.00 m DOS reading has not been reproduced.
5. **Early fights (resolved: not a bug).** The test mech (the harness's PLY00MER, used on both sides) has 5 armour
   points per location and 15 on the head. SOL5's fatal shot was 10 points into the centre torso: 5 broke the armour
   and the rest reached the structure, where the critical-hit rolls (rand(5) passes, 20 % each, 1 % of them destroying
   the location: 0x30482..) can end the mech at once. The rolls follow the RNG, so one run in each engine dies early
   and another does not; DOU1 shows both sides dying at 11-13 s.
6. **SOL1’s hangar.** The original PLNT ground flag disables the tiled backdrop in SOL1, SOL2 and SPA1–SPA3.
   In a low, matched-camera SOL1 comparison at 640 × 480, honoring the flag reduces mean playfield RGB
   error from 16.10 to 8.85 per channel. The paired BET1 control is pixel-identical before and after.
   SOL1 can settle on the arena surface or fall below it depending on the first controller frame’s length.
   The direct DOS and native ground queries agree at the heights tested. Beam and local light timing still varies.
7. **LUT1's skyline.** The white facade in the external capture comes from eleven explosions within range
   of the tower. Replaying the original light positions in the native view matches all 3,168 tested facade
   pixels. The explosions can occur on different frames in ordinary runs.
8. **OUT4's cockpit at 10 s** is lit bright in DOS (a glow ahead of the player) and dark in the port. A later
   stationary capture had no glow in either engine. The event that produced the light in the sweep is still open.

The external camera beside rocks and buildings (REC1, REC2, SUR1) is the known issue in KNOWN_ISSUES.md.

## 6. Combat and mission timing

Paired replays use the retail DOS executable in DOSBox on OmarDell and the native DOS profile with the same Commando
loadout, initial random seed and captured frame ticks. Some long replays disable player damage in both engines so the
scripted objective remains observable while the player stays parked. Times below use the mission's 182 Hz clock.

| Mission | Observed in both engines |
| --- | --- |
| SPA3 | Opening volley at tick 1838 and the first laser hit at tick 1882. The laser starts at (-8346, 1716, 20592) cm with the same fixed-point velocity. |
| WOL1 | WOL1NUK1 activates at tick 25863 (142.105 s in the native clock) and WOL1NUK2 at tick 52254 (287.110 s). |
| GRA1 | The Crab retains its torso and pitch commands during startup, with the servos moving on the first online physics frame. After ejection at tick 2029, the exit manager sees the camera signal on the next frame. Both runs flush radio at tick 3208 and return at tick 3311. |
| GRA1 landing order | The tank at (-55500, 26400) cm matches six body heights in the seed-116 replay after switching free fall to whole ticks and sampling terrain at the new position. It falls past the hillside on tick 687 and lands on tick 756 with matching sound timing. The first shared random-stream mismatch moves from tick 687 to 4396. The Crab fires weapon 55 first in both runs, at tick 5276 in DOS and tick 5351 in the port. |
| GRA1 terrain height | All 522 sampled ground queries agree to the centimetre using the original signed plane calculation. The DOS terrain-face test also follows the original edge traversal, including how reversing vertex order can affect a point on a sloping edge. |
| GRA1 terrain contacts | The DOS movement segment is clipped in integer centimetres. The clipped direction is recalculated before reflecting the remaining motion and velocity. All 120 controlled replays match the original, including 68 hillside contacts and 52 clear moves. |
| DOS building and sphere contacts | 1,680 executed retail box cases and 1,848 bounding-sphere cases match the integer movement and probe calculations. Another 480 cases match the scenery-sphere endpoint and rebound. The mech and building damage paths agree in 500 executed comparisons, including with Collision Damage off. |
| DOS unit contacts | The original controller and the port agree on contact selection, normal, projection and first rebound in 606 executed cases, including 230 overlaps. The mover checks its projected endpoint against units and scenery before accepting the move. The damage amount and location match 1,400 additional original cases. |
| DOS slope drive | The original controller adjusts the drive servo after a supported move when the signed slope along the prior heading exceeds the planet threshold. All 2,880 original arithmetic cases agree, and the TRA1 instructor passes its route checkpoints. |
| DOS jump jets and landing | In 3,456 original controller executions, vertical movement and velocity agree with the restored integer thrust and damping calculation. Ground equality sets the support flag. A subsequent move below ground or a forced landing plays its sound before applying damage. Horizontal thrust, drag and travel agree in 5,400 original arithmetic cases, and the compiled native calculation also matches 1,440 long-frame cases that exercise 32-bit wrapping. |
| BET4 | The original order is projectile collision, SAM controller, debris and smoke, moving helicopter, then objective evaluation. Fixed-point world-box contacts restore the debris-smoke cutoff in the replay that diverged. All seven controlled replays announce the helicopter's loss on the same tick in both engines, including tick 25533 in that replay. |
| MCC1 | Mech speed uses the previous throttle reading, and the approach break-off radius uses the closing speed truncated to whole cm per tick. The earlier trace matches 135 opening random draws and the Commando's first launch at tick 2710. A second trace matches 162 opening draws, then diverges on a footstep. Later launches remain sensitive to movement and sound timing. |
| MCC2 | The player's feet start at 0 cm. All six turrets run their hardware startup timers while their AI remains under shutdown orders. The Trebuchet carries its steering through startup and begins driving at 477/1024 throttle. The seed-94 replay matches all 398 random draw values and bounds in order over 144 seconds. Of those, 254 occur on the same tick. |
| Player ground steering, torso alignment and throttle | GRA1 and BET1 use the original key ramp, turn servo and whole-centimeter ground movement. The two driven captures match 110 headings after steering begins, with final positions within 6 cm. A separate BET1 recording matches 37 controller samples through torso key input and Feet to Torso, including the four-degree completion threshold. Two further recordings match 84 pitch and throttle samples, covering incremental changes, both throttle endpoints, and a numbered preset. |
| MCC3 and WOL1 weather | WTHR spawns sand and rain using the combat random stream. Replays match the opening emission counts, offsets, drift, and the draw order through the first 382,199 random draws in MCC3 and 233,688 in WOL1. The native renderer now recovers the closest palette index from the scene RGB, steps it within the ramp, and walks the original line pixels. The renderer preserves emitter order and carries the exact index when a later streak samples an earlier one. Duplicate background colors still use the estimated starting index. |
| MCC3 patrol aiming | DOS mechs on follow and direct-travel orders sweep the torso in five-degree steps, once per callback when the 32- or 64-tick deadline comes due. The Sentinel's recorded sweep and its first non-player firing decision at tick 3579 match the port's replay. |
| BIG1 aircraft startup | The class-8 gunship keeps its steering input while its controller starts. The first powered throttle is 477/1024 in the captured engagement, and the initial descent uses the 300 cm per-callback limit. The larger encounter still diverges before the Atlas receives its travel order. |
| BIG1 | The scripted Atlas order is issued at tick 33128 in the tracked avoidance run. The Atlas's subsequent route and objective arrival still differ. In a separate seed-88 replay, the Jenner reaches gunship detection range one callback earlier in the port (tick 4464 versus 4487). |

Across 68 stationary mission replays using the recorded DOS clocks and matched seeds, the number of first non-player shots
with the same tick, shooter and weapon rose from seven in v1.2.46 to 15. Both engines fired in 39 of the 68 final
replays. These opening events measure timing under the captured conditions.

The scripted career regression walks both careers through settlement and ending states using controlled mission outcomes.
The native WOL1 timers also fire on the first frame after 141 and 286 seconds in 15, 30, 60 and 120 fps runs
starting from a zero clock.
