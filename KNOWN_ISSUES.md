# Known issues

What is still open in the Mercenaries port, in plain language.

- **Side-by-side comparison with the original.** Every fixed mission's opening has been compared with the DOS game in
  DOSBox (docs/DOSBOX_COMPARISON.md). Differences found and not yet fixed:
  - **Light levels** follow DOS's span walk, cosine, near plane and 2D screen clip (v1.0.1, v1.0.2, v1.2.0), and a
    textured polygon now covers the pixels DOS's walk covers. LUT1's foreground dither improved after rounding
    the DOS cockpit's height and using the game-space normal when choosing the base vertex of a near-plane edge.
    With a diagnostic palette that shows each light level, rows 64–439 now match DOSBox at 98.76 % of pixels,
    up from 93.63 % for the same capture. On the fog-table mission MED1 8 % of pixels are two or
    more levels off, nearly all on the near building at the left. A DOSBox trace of actual pixel writes shows the far
    floor slab overwriting the nearer wall at (55, 58), (80, 62) and (82, 82). Both faces have the same farthest-corner
    depth key of 52560 quarter-centimeters. The pillars also overwrite the wall where their smaller keys sort later.
    DOS sorts the draw queue at 0x4b9b4. The partition can exchange entries that share a key.
    The native depth buffer selects the face nearest each pixel.
    Matching the original visibility remains open. On BET3, DOS replaces the texture of very dark faces with the
    first texel's palette ramp (0x4edf0). Applying the same rule reduces the mean RGB error across rows 240–250 from
    18.22 to 6.22 in the diagnostic capture. DOS still draws an extra bottom row in parts of the horizon strip.
  - **Camo stripe edges** in external views still differ in places. New settled BET1 and MED1 captures match DOSBox
    best without shifting the image, even though BET1's camera is one centimeter higher and one centimeter farther
    back in the port. **Shadow interiors** are a multiply by the shadow row's mean darkening, where
    DOS remaps each pixel through the row. Remapping texel by texel was tried;
    with the port's overlapping shadow polygons it came out no closer to DOSBox, so it was left out.

  - **From the full campaign sweep (v1.2.29, docs/DOSBOX_COMPARISON.md section 5), not yet fixed:**
    - SOL1/SPA3: DOS's mechs start fighting a little earlier than the port's. LUT1's tower
      facades and OUT4's cockpit and DropShip are lit in DOS and dark in the port: both missions have their sun at
      +x (LITE x +100000); flipping its sign lights them but also the mech's back, which DOS keeps dark, so the vertex
      normal transform (MW2.EXE 0x4f79f, vertex +0x20..+0x28) still needs tracing.
  - **Office tower window bands** (issue [#22](https://github.com/BatMahn/Mercs-Port/issues/22)). The renderer now
    measures the authored window corners against the wall instead of treating the two planes as parallel. The
    positive-Z face passes the DOS Vulkan regression at 90–650 m. Confirmation on the reporter's setup is pending.
  - **REC1/REC2's external view.** The settled REC1 camera matches DOS at (-7150, 9064, -52300) cm. The DOS trace
    and the port draw the same nearby S_1CRIER roof faces. DOS applies FOG.TBL at lighting level 15 and the port had
    skipped that lookup. Restoring it drops mean RGB error in the playfield from 38.72 to 10.98 at 640 × 480.
    A follow-up REC2 capture within 10 cm vertically and 1 cm horizontally of the DOS camera drops mean RGB error
    from 49.85 to 15.33. Restoring DOS's per-corner palette shading on untextured lit faces brings those
    errors to 7.48 and 14.18 respectively. Some roof texels and other surfaces still differ in both scenes.
  - **Every mission crashes at start on one Windows 11 machine** (AMD Radeon RX 9070 XT; status 0xC0000005, access
    violation, campaign and Instant Action alike). Not reproduced; suspected the Direct3D 12 driver building the world
    shaders. Workaround to try: Combat Variables -> GPU -> Vulkan. MERCS-MISSION.LOG in the installation folder holds
    the mission's last messages.
  - **TRA1's instructor Catapult route still differs from DOS.** An earlier port run stalled on a dune. Traced in
    DOSBox (after v1.1.0, the four friendly AI records and the player's position watched over four minutes on
    autopilot at full throttle): the Thug, Bombardier
    and Panther go north and stop around (-470, 2180) m within the first 80 s, as in the port. The Catapult leads the
    player round the navs (Alpha, Beta, Gamma) in both, and passes within about 20 m of the player near Nav Gamma in
    both (DOS about 19 m, the port about 12 m). It then heads north-west towards Nav Delta. At (-927, 1528) m it walks
    into the slope of the TLADUNL dune. DOS slows there for about 3 s and then climbs the dune (its height rises from
    64 m to 92 m) and walks on. The port's Catapult stays stuck at that spot for the rest of the run, 250 to 400 m
    from the player. The terrain height there matches DOS exactly. The port refuses every move against a terrain face
    whose normal is about (0.48, 0.71, -0.51), right at the 45 degree climbable limit; the move is harmless (no
    damage), but it is cut back each tick and the AI's avoidance turns back and forth without getting free.
    Checked against DOS after v1.2.0: DOS's move test (MW2.EXE 0x280d0, called from the unit move 0x30c5d) is the same
    rule as the port's - the segment from the centre extended by |u.y| H + (1 - |u.y|) R (Catapult: 654 and 640 cm in
    both), every crossed face refused (0x23918 -> 0x2643c / 0x23bdc), the touching point and untravelled length signed,
    the reflection x 1/4, the second try's revert on a different object (0x313c3) and the harmless window (normal y at
    least 0xb506, feet -100 m .. +10 m, 0x31490). So the move rule is not what differs. In two new DOSBox runs (the
    Catapult's position watched every ~1.5 s) the DOS Catapult never reaches (-927, 1528) m: it first walks south-east
    to about (-440, 1470) m and goes west along z = 1403 m, and from (-929, 1411) m it heads north-north-west and
    passes about 50 m west of the dune, climbing the hill there. The port's Catapult turns west at about
    (-518, 1580) m, about 8 s after it starts walking (DOS keeps going south-east for about 23 s), so it reaches the
    dune on a different line. At the
    dune its goal swings round to the east (bearing 75 degrees) while the avoidance, with its side set to the left,
    keeps turning it left into the slope; the goal steering and the avoidance cancel out. What is still open is why
    the Catapult's route leaves DOS's that early (its goal or the player's progress).
    A later replay matched the player's positions across engines and traced the actual Catapult by its spawn.
    DOS reads the previous drive speed, applies a 54-tick leg-turn servo, and carries the walking velocity
    through the turn. The native AI had applied the turn and swung the velocity immediately. The DOS mech AI
    now follows that update order, with six captured servo frames and the route through Nav Delta covered by
    tests. At 110 seconds the horizontal separation drops from about 69 m to 13 m with the same player track.
    The patched Catapult also clears the dune and starts the return leg in three native control replays with
    slightly different autopilot start times. The first order change in the timing trace occurs at DOS tick
    9502 and native tick 9276. The DOS trace starts at tick 227, which accounts for the apparent departure
    delay to within one tick. The route and subsequent steering still differ.
  - **GRA1's ambush timing** varies from run to run in DOS. Traced in DOSBox (after v1.1.0, AI records watched through
    the whole run): the Catapult and the Hunchback stay powered down in their rest state (10) in place for the whole
    mission in DOS as well, so the earlier report that DOS's Catapult wakes sooner was wrong. In both games the Crab
    walks in from the west on nearly the same track (the port's starts 1 to 2 s sooner) and it is the Crab that
    destroys the player. DOS took 28 to 44 s from the HUD over six runs (its randomness differs each run); the port
    takes 25 to 28 s over seven seeds, at or just before the early edge of DOS's spread. A later trace from the
    first sampled frame recorded the Crab's first actual launch at 26.0 to 34.1 s in four DOSBox runs. The port
    fired at 23.4 to 24.7 s across five fixed frame rates. Weapon 55 was first in both engines and the earliest
    launches happened at similar positions. In three DOS runs the Crab slowed near x = -415 m with full throttle,
    whereas the port crossed that stretch at walking speed. A follow-up DOS trace records two downhill impacts.
    Replaying the six traced movement segments in the port gives the same two hits on TL1GRAVA and the same four
    clear moves. DOS AI mechs now use the mean frame velocity for horizontal travel and begin falling on the frame
    after stepping onto lower terrain. Endpoint rounding still follows the native collision path. A later GRA1 trace
    also verified the Crab's heat cutoff of 48 and the direct-aim pitch gate. DOS mech AI now uses the authored heat
    cutoff and checks pitch before selecting a weapon on the direct-aim path. Direct aim uses the body's center and
    the original discrete torso and pitch inputs. DOS aim servos now use the previous frame's demand and integer
    updates. The Crab stays centered during startup. The first six Crab frames and eleven player frames, including
    release of the torso keys, match the values captured in DOSBox. Target entry and subsequent fire decisions use
    absolute DOS deadlines, with 18 ticks per entry roll and 22 ticks per repeat roll. In an OmarDell DOSBox capture,
    the Crab enters large-laser range at 23.9 s and fires at 28.8 s after the first sampled frame. Two earlier
    in-range decisions reach weapon selection without reaching
    the line-of-sight check. A second OmarDell trace captures the two ready large lasers in slot order. A roll of 1
    skips the first slot and 0 selects the next, which the native selector reproduces. DOS draws from a shared
    127-entry random table. The port's random streams and the live first-shot timing still differ.

  Damage application has been compared hit by hit with DOS (v1.2.0, GRA1, about 1,400 hits) and matches; which weapon
  fired each hit was not logged, so per-weapon damage values are checked only against the port's weapon table.
- **The Salvage Yard (Titanium's dynamic salvage, v1.1.0)** is built from Titanium's code and art but has not been
  compared with the running Titanium game, and no career has been played through it by a person. Damaged salvaged
  items follow Titanium's arms dealer and Mech Lab (no install until repaired; sold at 15% and scrapped; repaired for
  15% with the Titanium-only Repair button), but that screen has not been compared with the running game. The wreck
  list is kept with each native save from the return until the debrief is left, so a career saved there keeps its
  Salvage Yard; an original `mersaveN.sav` export does not carry it.
- **The full career has not been played by a person from start to finish.** Both careers are walked to the ending in
  every edition with recorded wins (every contract accepted, returned, debriefed and continued), and individual
  contracts, salvage, repairs and save exchange are tested; the missions after the first few have not been fought.
- **Windows has been run only under Wine** (Vulkan, through Mesa's software Vulkan driver): the menus, movies,
  registration, DropShip, Duty Roster, a career mission and Instant Action with their returns all work, and a mission
  frame is pixel-identical to the Linux build. Direct3D 12 could not be checked: Wine 9's vkd3d cannot compile the
  shaders, and the game now steps over to Vulkan by itself when that happens. On real Windows hardware neither
  backend has been run yet.
- **The latest cockpit motion fix** (accelerated looks) still needs a visual check on a Mac.
- **MercNet multiplayer** is not implemented.
- **Some original details are approximated:** the accelerated looks' near clipping is done differently from the
  original (same depth and fog, more vertex work; the world near plane is 60 cm in first person where Titanium uses
  half the view width + 1, 161 cm at 640 x 480 - see ASSUMPTIONS.md), and some multi-unit timings follow one traced path rather than a
  side-by-side capture.
- **Tests that check the palette effects against the original** need private fixtures (captured palettes from the game)
  and are left out of `make check`.
