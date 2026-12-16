# Mercenaries development history

## v1.2.48 — First-launch disc import — 2026-12-15

- First-launch setup lets you choose an existing game folder or import a Mercenaries BIN/CUE or
  data ISO into a folder you choose. Select the CUE for a BIN/CUE set. The port reads the data
  track directly and stages the files before installing them in the destination's CD folder.
- BIN/CUE imports offer to rip the CD soundtrack to numbered WAV files or skip music and launch.
  The importer preserves existing CD and music folders and remembers the selected game folder.
- Linux startup tests covered BIN/CUE with and without music, data ISO import, existing and
  remembered folders, truncated images, and destination protection.

## v1.2.47 — DOS movement, rain and cockpit displays — 2026-12-10

- DOS rain samples the scene at each streak’s starting pixel and uses the next shade in its palette ramp.
  Streaks follow the original integer pixel walk and preserve the palette index when later emitters cross them.
  When the background contains duplicate RGB colors, the renderer estimates the starting index.
- The BIG1 gunship matches six original takeoff frames, including its two-key drive timing. DOS units respond
  to active attackers and restore their interrupted orders after the attacker is destroyed.
- The DOS player uses the original keyboard turn ramp, leg servo and ground drive. Matched GRA1 and BET1
  input replays reproduce 110 sampled turn headings and finish within 6 cm of the reference. Torso pan,
  pitch and incremental throttle use the original per-frame key ramps. Pitch and throttle match 84
  samples, including the original throttle's below-idle and over-full settings. Feet to Torso follows
  the leg servo and preserves the view direction during alignment, matching 37 controller frames in BET1.
- DOS free fall follows the original whole-tick calculation and samples terrain at the end of the move.
  Jump-jet lift, damping, thrust loss and directional motion use DOS fixed-point arithmetic.
  The player’s directional thrust and fall go through one move and collision test. Long-frame
  jet velocities retain the original 32-bit behavior. DOS applies a landing once at the accepted
  height and plays its sound before the damage calculation.
- DOS units resolve scenery contact once per callback. Ground queries, building boxes and bounding spheres
  use the original integer calculations. All 120 controlled GRA1 terrain moves match the original contact
  results, positions and rebound velocities. The falling tank matches six original heights and landing timing.
  DOS selects overlapping units in the original order, honors reciprocal contacts and retries the projected
  move against both units and scenery. Unit damage uses the attempted velocity, with the DOS hit-location boundaries
  and head-impact multiplier. Scenery spheres use the original endpoint projection and rebound, and impacts
  apply whole-point damage to destructible scenery. Supported mechs adjust their drive speed using the planet’s
  original slope threshold.
- SOL1, SOL2 and SPA1–SPA3 respect the original planet flag that disables the tiled ground layer.
- A damaged DOS target viewer can show static with an empty selection. Configurable cockpit displays roll static
  in their original order using the mission’s random table.

### Verification

- The Linux bundle launched all 68 authored DOS mission openings. In matched DOSBox replays of those
  openings, the number where the first shooter, weapon, and tick all matched rose from 7 to 15.
- Engine, shell, and packaging suites passed 112 checks. Six optional fixture groups were unavailable.
- Ordinary-input campaign runs recorded wins in BET1, BET2, and MCC2. The MCC3 run ended in defeat.

## v1.2.46 — DOS weather and mission fixes — 2026-12-08

- MCC2 starts the player at the original ground height and restores the six turret startup timers. The native
  campaign playthrough completed the contract and saved the win. A 144-second DOS replay matches all 398 random
  draws in order, with 254 on the same tick.
- Restored DOS sandstorms and rain in eight retail missions, including MCC3 and WOL1. The weather uses the shared
  combat random stream. Rain streaks approximate the original palette effect with additive RGB.
- DOS AI mechs and aircraft keep their steering and aim inputs through reactor startup. Mech torso sweeps on
  follow and direct-travel orders use the original direction and timing.
- All 78 retail mission openings passed smoke tests. All seven BET4 replays still match the original
  rescue-helicopter loss tick.

## v1.2.45 — DOS combat timing and campaign fixes — 2026-12-03

- DOS AI mechs use the previous throttle reading to calculate speed and apply the original integer rules for
  weaving and breaking off an attack. Flank reservations belong to each target and clear when attackers leave
  the fight. Player and AI walking animations use the DOS clock for footsteps.
- The MCC1 campaign test completed the escort and unlocked MCC2. The Commando's first shot matched DOS in one
  controlled replay. Subsequent firing still varies across captures.
- Projectile impacts against scenery boxes use DOS fixed-point contact coordinates. All seven BET4 rescue
  helicopter replays match the original loss tick.
- The satellite map closes on ejection or destruction so the external camera takes over. Windows builds report
  the release tag in the executable's version properties.

## v1.2.44 — DOS combat and rendering parity — 2026-12-02

- The DOS simulation uses the original shared random table for the traced combat events. AI startup, weapon
  retries, projectile impacts, aircraft motion and objective checks follow the DOS mission clock. SPA3's opening
  volley and first laser hit match the recorded ticks. Six of seven BET4 replays match the helicopter-loss tick.
- The DOS look draws directly at 320 × 200. Fixed display modes use their original near planes, and the radar,
  satellite map and inset cameras use the original pixel aspect and focal lengths. Sampled TRA3 stars match
  their DOS pixel positions at all three fixed resolutions. The down view keeps the player's ground shadow
  while hiding the mech itself.
- Hidden and empty cockpit views skip their actor uploads. The BET1 weapon view with no missile in flight
  uses about 53% less GPU upload data in the sampled frames.
- Restored affine roof textures in REC1 and REC2, palette-based ground shadows, and the original DOS lighting
  direction for overlapping local lights. Corrected the last BET3 haze row and the edges of shallow terrain
  polygons. Perspective textures now keep stepping across spans wider than 1,024 pixels.
- Joysticks can connect or disconnect during a mission. Reopening the same game folder preserves configured data
  and music paths. A missing requested CD track stops playback of the previous one. The CD emulator rejects
  track layouts that exceed its packed address range.
- If a GPU cannot allocate the requested multisampling attachments, the renderer tries fewer samples. The mission
  resumes drawing when a temporarily unavailable drawable returns. The mission log records GPU initialization
  and names the shader pipeline under construction. Direct3D 12 under Wine now builds the DOS world pipeline
  and draws the clipped polygons in the REC1 and LUT1 regression captures.

## v1.2.43 — DOS aim timing and terrain lighting — 2026-12-02

- DOS player and AI torso and pitch servos use the previous frame's demand and fixed-point timing. All 17 sampled
  frames match DOSBox. AI fire decisions use absolute game ticks.
- Corrected DOS cockpit height rounding, near-plane clipping, and textured spans. Exact pixel agreement in LUT1's
  diagnostic capture rose from 93.63% to 98.76%.
- Restored DOS's solid-color fill for very dark terrain. Mean RGB error in the sampled BET3 horizon strip dropped
  from 18.22 to 6.22. Differences remain along the strip's edges and in MED1's draw order.

## v1.2.42 — DOS AI aiming and firing — 2026-12-01

- DOS mech AI uses the mission's heat limit for weapon selection. Direct aim measures elevation from the mech's
  body center, uses the original discrete torso and pitch inputs, and checks both angles before firing.
- Entering the target state uses the DOS delay multiplier. Two additional DOS AI profiles now use their original
  missile-warning and forced-lock chances of 25% and 35%.
- Added regressions for the GRA1 Crab's heat limit, aim elevation and large-laser selection. GRA1's first-shot
  timing still varies between DOS and the port.

## v1.2.41 — DOS lighting and AI movement — 2026-11-30

- Untextured lit faces use per-corner palette shading where DOS does. Against DOSBox, mean playfield RGB error
  fell from 10.98 to 7.48 in REC1 and from 15.33 to 14.18 in REC2. The sampled REC1 roof pixel matches DOS.
- DOS AI mechs move using the mean of their starting and ending velocities. Gravity starts on the frame after
  they step onto lower terrain. The TRA1 instructor route passes its DOS checkpoint tests. GRA1's ambush timing
  remains open.

## v1.2.40 — Office tower window colors — 2026-11-30

- Fixed an office tower window band that changed shade too early in the DOS look. Fog shading now uses the
  original window positions, and the depth bias keeps the bands visible. All 42 sampled window colors matched
  DOSBox across seven distances from 180 to 480 m. [Issue #22](https://github.com/BatMahn/Mercs-Port/issues/22)

## v1.2.39 — DOS rendering, movement and controls — 2026-11-30

- Improved DOS texture clipping, texture repeats and flat lighting. Textured surfaces now use all 16 LUMA rows.
  In external-view comparisons, the share of playfield pixels with a color channel more than 32 levels off
  fell from 48.2% to 11.5% in REC1 and from 70.3% to 23.1% in REC2.
- Matched the DOS spawn heading used by the compass and the far-plane rejection of world polygons. Looping
  scene paths now preserve their position after crossing multiple laps in one update.
- Improved DOS AI turning and the TRA1 instructor's route. Falling mechs follow the DOS collision rules during
  power-up, and the cockpit camera follows the mech through falls and directional jet movement.
- Held gameplay controls stay frozen in Pause and the Escape menu. Training speech plays from disc copies with
  lowercase file and folder names.

## v1.2.38: Office tower windows — 2026-11-30

- Fixed disappearing window bands on the office tower. The renderer measures each window corner against the wall
  before applying depth bias, which keeps slightly tilted bands visible as the camera moves. The original tower
  passed five DOS-look Vulkan regression checks at distances of 90 to 650 m.
  [Issue #22](https://github.com/BatMahn/Mercs-Port/issues/22)

## v1.2.37: Career recovery, combat and cockpit fixes — 2026-11-30

- Failed Load and Continue operations preserve the active career, its generated mission and its salvage. The working
  career is locked across game looks during deployment and recovery. New saves retire superseded generations created
  by this version and preserve older save history.
- Accepting the OUT3 Kodiak writes a receipt with the debrief so resuming that save cannot offer the same salvage again.
- Player fire registers an attacker when the projectile hits. GRA1's sleeping Hunchback stays powered down through
  a missed volley and wakes on impact. OUT4's visible DropShip hull can now be targeted and hit away from its center.
- The cockpit pans and tilts smoothly. The DOS horizon uses the general world shader, redundant buffer uploads are
  combined before draws, and GPU submission failures identify the backend and device in the mission log.
- Settings are replaced atomically. Shell buttons cancel their press on focus loss and track the cursor after movies.

## v1.2.36: DOS shot and explosion lights; OUT4's DropShip in place — 2026-11-22

- **Shots and explosions light the scene in the DOS look,** as MW2.EXE's point-light list does (head 0xb411c, slots
  0x4f4a8 / 0x4f4fc): the first shot of each volley carries a light with a 10000 box (0x667ea, moved each frame at
  0x645e0, freed at 0x649f7), and explosions from projectile visuals 3, 6, 0x22 and 0x23 a 20000 box while they last
  (0x64ad8). A light reaches a whole polygon when any corner is inside its box (0x4f5f8), adding up to 0x80 after fog
  (0x4f6c8, 0x4fa4c), so a large arena wall lights all over; MLIT lights now use the same per-polygon test. DOSBox
  SOL1: the hall's back wall glows red around a firefight and is as dark as the port's between them. Which shots
  carry a light (those with an object, as in the Titanium edition) is INFERRED. The port keeps the 4 nearest.
- **Unanimated units with an MGEO centre height sit at their place,** as animated ones already did in the DOS look:
  OUT4's DropShip (TURRETE) was drawn 93 m to the left at its root child's offset; DOSBox has it dead ahead.
  INFERRED from the DOSBox frame and the centre heights matching the child offsets (TURRETD, E, H, I).
- Traced, no change: the grey shapes on BET1's DOSBox satellite map are the "Satellite link established." message
  bar (the DOSBox setup has no sound card, so DOS prints voiced lines); with voice text on the port matches 99.7 %.

## v1.2.35: the DOS exit without a fade; solid thin flat polygons; the satellite ground shade — 2026-11-21

- **"Exiting Mission Area..." leaves without dimming the picture.** Watched side by side in DOSBox (LUT5, star lost
  leaving the area with the mech up, Sound Blaster on): the outcome voice, then "Exiting Mission Area..." once the radio
  is clear, then black 2.0 s later and the C:\> prompt; the scene keeps full brightness to the last frame. The port's
  timings matched (within 0.3 s) but it ran its 1.3 s exit fade first; that fade now stays only for ejection and the
  original MechWarrior 2 path.
- **Thin flat polygons keep at least a pixel per row,** as DOS's flat (0x6da0c) and flat-lit (0x6e703) fills do: every
  row from the top corner to the bottom, each from the left edge's pixel to the right's, inclusive. SOL1's wall lasers
  (S_1LASER, 0.35 m thick) are solid 1-pixel lines instead of dashes, and the vertical one shows. The DOS look grows
  them and trims them to that walk, as it already did for Gouraud polygons.
- **The satellite map's ground is shade 0.** The map shade (0x129bc) divides by 0xa76b8, which only 0x1147c sets (with
  the -1000 margin), and a mission start does not reach it before the map draws; so the map shades from the PLNT low
  over the data default 6400. BET1's ground is palette 0xd0 as in DOSBox (93.9 % of the map's pixels equal, from
  12.7 %). INFERRED from the DOSBox frame (ASSUMPTIONS.md).
- Traced, no change: SOL1PLT1's LITE record is read as DOS reads it (light vector, ambient, dir flag, fog distance;
  +28 unused), so SOL1's brighter far hall comes from somewhere else.

## v1.2.34: missions end as DOS ends them; lit type-2 models; the satellite map's background — 2026-11-21

- **A mission ended by its objectives leaves as DOS does.** Traced in MW2.EXE: the star loop (0x1df08) flags the end
  once the player's star (0xa8f44, the alliance-0 table) has its result, the radio queue is empty (0xb5ba4) and no
  launch switch holds it (0xb5e34); the manager (0x57918) then shows "Exiting Mission Area..." and leaves 0x16c ticks
  (2 s) later. The port had the original MechWarrior 2's "Press any key to exit..." and a 20 s wait. (v1.2.32 had also
  put the 3D editions' "Press CTRL-Q to exit..." on a DOS-look mission that ended with the mech alive: gone.)
- **Colour type 2 polygons are lit and textured,** as 0x5000-0x7000 are (the colour function's 0x4682d branch, level
  << 8); without their bitmap they take the flat lit ramp (DOS's 0x1000 fallback). The port had drawn them as an
  unlit palette entry: BET4's night helicopter (S_1AHUEY, 0x2447) showed as a dark shape where DOS fogs it to black
  against the black sky. BET4's cockpit frame against DOSBox 1.04 -> 0.97 mean; eight other compared scenes unchanged
  or closer.
- **The satellite map's background is the DOS ground grey.** DOS fills the window with palette 0xd0 (0xdf with a fog
  LUMA table, 0x11970 -> 0x6aa20) before the map's polygons; the port cleared it to black, so gaps in a ground mesh -
  BET1's road cut through TL1PLAIN - drew as a black strip.

## v1.2.33: no unit shadows on fog-table missions, as DOS — 2026-11-21

- **Shadows follow the mission's LUMA table.** Traced in MW2.EXE: as a mission loads, 0x49d06 keeps the LUMA table's
  first byte (FOG 1, STANDARD 0) in 0xb3f6c, and each unit's shadow (0x509e8) is skipped while it is not 0
  (0x50a2f / 0x50a57). So fog-table missions (WOU1, MED1, MCC1, ...) draw no unit shadows at all; standard-table ones
  (BET1) keep them. The port drew them everywhere. WOU1's external frame against DOSBox: 0.72 % -> 0.64 % of pixels
  off; BET1 unchanged.
- Traced, no change: BET4's helicopter flies from the start in DOS too (its path task starts at load, MW2.EXE
  0x62754 / 0x22d3a, nothing holds it back); DOSBox's night sky is palette black there, so the dark helicopter most
  likely just does not show. MCC3's start: DOS's ground query (0x234xx) and its 250 m grid (0x271b4) include the
  terrain piece under the start, so why DOS falls through it needs a live DOS debugger (docs/DOSBOX_COMPARISON.md).

## v1.2.32: the DOS end after the player's mech is destroyed — 2026-11-21

- **"Exiting Mission Area..." and back to the shell, as DOS.** Traced in MW2.EXE (0x57918, the end-of-mission
  manager): in single player, once the player's mech is destroyed the top bar says "Exiting Mission Area..." and the
  sim leaves 0x16c ticks (2 s) later. DOSBox shows exactly that (DOU1 shot down, GRA1 Ctrl+Alt+X). The port had
  shown "Press any key to exit..." and waited about 20 s: that prompt is in no Mercenaries DOS file - it came over
  from the original MechWarrior 2. A mission ended by its objectives keeps its current end for now.

## v1.2.31: the satellite map's cone from the mech on tall screens; shell art no longer runs out — 2026-11-21

- **Satellite map (F3) on screens taller than 768 lines.** Its view cone and marks used the screen's pixels as HUD
  units, but above 768 lines the HUD is drawn at height / 768: at 1080 lines the cone's point sat 1.4x off the
  centre, down and to the right of the mech, and its lines swept from there (GitHub report). The map now converts
  as the reticle does; the point is on the mech at 2560 x 1080 and 1024 x 768.
- **Shell pictures and buttons going missing late in a session.** The shell kept every clip and button picture it
  had opened, up to 96, and never let one go: after enough pages every new one failed to open. That is the Weapons
  Grouping page with no mech and no NEXT button and the save screen without one of its buttons (GitHub
  screenshots). When the cache is full, the pictures no page has used since the current one opened are dropped.
  Checked by running the shell checks with a 6-entry cache.

## v1.2.30: the radar's view cone on wide screens, a clean satellite map, window bands on near walls — 2026-11-20

- **The radar's view cone keeps its V on wide screens.** The DOS look took the rim points' aspect from the window's
  shape (MW2.EXE scales by the screen's height / width x 4 / 3, which is 1 on DOS's 4:3 screen), so on a 21:9 window
  the cone came out nearly flat (GitHub report). The aspect is now DOS's 4:3 at any window shape (320 x 200 keeps its
  own).
- **The satellite map (F3) is readable.** The DOS look grows each lit and textured polygon 3 pixels and lets its
  span walk trim it; the satellite map paints flat map colours without that walk, so every mech's edge-on polygons
  became 24-pixel spikes - the "green clumps" (GitHub report). No growth on the satellite map: the mechs are small
  marks as in DOSBox (BET1, F3). The cone lines are now in the radar's colour 1 (DOSBox: 121, 97, 0), and the
  reticle is no longer drawn over the map (DOSBox shows none) - it sat above the map's centre.
- **Window bands on a near wall.** A grown lit polygon's corners were moved on screen but kept their depth, tilting
  the polygon's depth plane; close to a wall that was enough for a band a few centimetres proud of it to sink into
  it in a diagonal patch (GitHub video, office tower). Grown corners now stay on their triangle's plane, as the
  textured ones already did. Not yet reproduced here: the Instant Action tower stays unlit in this build's captures.
- Open (seen in the same comparison): the satellite map shows BET1's road as a black strip; DOSBox shows none.

## v1.2.29: a full comparison with the DOS game — 2026-11-20

- **All 68 directly startable campaign missions compared with DOSBox**, one cockpit and one external frame each, at
  the same mission time (docs/DOSBOX_COMPARISON.md, section 5). Cockpit frames: 62 of 68 within 5 % of pixels;
  external frames: 55 of 68. The differences found are listed there and in KNOWN_ISSUES.md; none is changed in this
  release.
- The capture timing is now documented: DOS shows its HUD only once the mech is up (6-8 s into the mission), so a
  DOSBox frame taken 3 s after the HUD appears matches the port at about 10 s.
- New: `scripts/dosbox/sweep_compare.py` makes the per-scene sheets and numbers.

## v1.2.28: the office tower's window bands, for real — 2026-11-20

- **The Instant Action office tower's window bands stay whole.** Its bands (S_1SMTWR, the "Office Building" target)
  stand 7 cm proud of the walls, not on them, so the v1.2.23 / v1.2.26 overlay handling (polygons within 2 cm of a
  face) never applied: seen at an angle from a few hundred metres the walls ate the bands' ends (GitHub report,
  video). Polygons standing up to 60 cm proud of a face on its seen side now get the same depth bias. Checked by
  rendering seed 13's office area at 1080 x 720 from the side: the bands now reach the ends they should. Cockpit
  sets are left out (they keep their own draw order).
- (Test hook: `MERCS_RMG_TRACE` prints the procedural mission's areas and where they are placed.)

## v1.2.27: the commander's letter only on a fresh career; a taken contract hides its buttons — 2026-11-20

- **Cmdr. Holly Harris's letter no longer replays after loading a save** (GitHub #28). The DOS shell plays it on the
  news terminal only while the career is still on its starting campaign (save header +0x1fe = 3, in the mode
  +0x23bb = 1; shell 0x5dd1e) - a new career, until its first contract is accepted. The port played it on the first
  terminal visit after every load.
- **Contracts: once one is accepted, only EXIT is shown.** The arrows and ACCEPT no longer stay on screen after a
  contract is taken (they already did nothing then), as in DOS (GitHub report, Mercenary Commander).

## v1.2.26: tower windows hold still at any distance — 2026-11-20

- **The office tower's window bands no longer flicker.** The tall glass tower in the report (S_1SMTWR, 232 m - the tall
  model with window bands laid over its walls) has them as separate polygons 1 cm off the glass. v1.2.23 lifted such overlays 4 cm, but the depth
  buffer's precision falls with distance - at the 650 m in the report's video it is about 4 cm - so they still fought
  (GitHub report, video). Overlays now also get a fixed depth-buffer bias toward the eye, which holds at any distance,
  and the same handling now covers the Titanium look's models.

## v1.2.25: the training missions' dune pits are no longer "quicksand" — 2026-11-20

- **Walking into a dip in the dunes no longer sinks you into the ground.** The dunes in Sgt. Unther's training
  missions dip below ground level in places (one pit 6.4 m deep, where the report's screenshot reads Alt -6.30 m). DOS
  paints the flat ground first and every object over it, so the pit's slopes and the mechs in it stay in view. The port
  wrote the flat ground into the depth buffer, so it covered everything below ground level: the pit looked like a
  flat sheet you sank through, and lancemates in it lost their legs (GitHub report). In the DOS look the ground no
  longer hides what is drawn after it. (The v1.2.23 runway change stays: that was a separate floating surface.)

## v1.2.24: the near hillside stays in view at high resolutions — 2026-11-20

- **Walking along a steep dune no longer cuts the slope out of the view.** DOS stops drawing anything nearer than a
  near plane of a quarter of the view's width in pixels plus 1 cm: 161 cm at its 640 x 480. The port took the width of
  its own window, so the near plane grew with the resolution - 271 cm at 1080 wide, 481 cm at 1920 - and a hillside
  beside or ahead of a short mech was cut away, showing the far terrain through it (GitHub report, video from Sgt.
  Unther's night mission). The near plane now stays at the 640-wide view's distance at any window size.

## v1.2.23: night stars, office doors, windows that stay put, a self-destruct that coasts — 2026-11-20

- **Stars in the night sky.** Some missions (Sgt. Unther's third training mission, the space station missions) place a
  field of one-point "STAR" objects 25-35 km out. DOS draws each as a single pixel; the port skipped any polygon with
  fewer than three corners, so the sky was empty. They are now drawn one 480-line pixel each, behind everything,
  through the same distance haze (checked against DOSBox TRA3SCN1: same places and shades). (GitHub report)
- **The Office's Mech Bay door animates.** Going from the Office to the Mech Bay plays the right-hand door opening
  (OFFDOORB), and coming back from the Mech Bay plays it closing behind you (OFFDOORD); coming in from the starport hall
  plays the left-hand door closing (OFFDOORC), as the DOS shell does. The port had cut straight to the next room.
  (GitHub report)
- **Building windows no longer cut in and out.** Windows, doors and markings are separate polygons lying on a wall.
  DOS paints them over the wall in order; the port's depth buffer made the two fight. Each such overlay is now lifted
  4 cm off the face it lies on. (GitHub report)
- **The runway in the training missions no longer swallows feet.** The dark strips at the base in Sgt. Unther's
  missions (TL1STRP*, with TL1LINE* markings) float 1.29 m above the ground; DOS draws them too (checked in DOSBox), but
  paints units over them, while the port hid every foot below 1.29 m. Flat terrain overlays like these now sit at a
  quarter of their height. (GitHub report)
- **Self-destruct coasts to a stop.** In DOS the mech slows to a halt over about two seconds as it blows up (DOSBox,
  full speed then the key); the port froze it mid-stride. A destroyed mech on the ground now coasts down at the
  throttle-off rate and its stride winds down to standing. (GitHub report)

## v1.2.22: the ground texture fades out as in DOS in Instant Action and generated contracts — 2026-11-19

- **No more hard line and bright band in the ground texture.** Generated scenes (Instant Action and generated
  contracts) have no line of their own in SKYGND.PAR. The port had used the game's starting values for them, which
  draw the texture at full strength out to 100 m and then a brighter band beyond: the "invisible line" across the
  ground, with shimmering in the bright band as you walk (GitHub report). DOS does not do that: its loader writes every
  line's ground values as it reads, so a scene without a line keeps the file's last line (the texture fades out
  from 15 m to 200 m, with the original's ground brightness and texture scale). Checked in DOSBox by removing a
  mission's line and changing the last one. The ground grid's tiles follow the same leftover values (0x4a3d4).

## v1.2.21: every shell button presses like DOS, the Mech Lab's sound stays put, the loading line animates — 2026-11-19

- **Every button in the shell now presses the same way.** Rather than fixing screens one at a time, the pressed look
  is now part of drawing any button: a button shows its depressed frame while the mouse button that went down on it
  is held over it, and acts when you let go over it; slide off first and nothing happens. Buttons that had shown
  pressed whenever the pointer was over them (the Mech Ops menu, the 'Mech purchase screen, weapon groups, the crew
  biography's exit) now behave the same. Tab-style buttons still show which tab is chosen. (GitHub report)
- **Cycling through your 'Mechs in the Mech Lab no longer restarts its sound.** Each arrow click had closed and
  reopened the Mech Lab, starting its background loop again (GitHub report, Mercenary mode).
- **The loading screen's heartbeat line animates, as in DOS:** a bright pulse runs along the trace, a new frame every
  third of a second, at the original's place on the screen. The port had drawn MW2's version of that overlay
  (a text and spinner), which left nothing visible.

## v1.2.20: the loading screen stays up for 5 seconds — 2026-11-18

- **"Synchronizing Neurohelmet Interface" now holds for 5 seconds from launch** (it had been 2), then fades out as
  before into the mission. If loading takes longer, the screen stays until it is done.

## v1.2.19: no more black screen while the shaders build — 2026-11-18

- **The loading screen comes up at once, and the shaders are built behind it.** On a new install (or after a
  graphics-driver update) the driver compiles the game's shaders the first time each is used, which on one Windows
  machine left the window black for about a minute before the mission appeared (GitHub report). Now:
  - the "Synchronizing Neurohelmet Interface" picture is shown as soon as the window opens, before the graphics device
    starts (Windows and Linux; macOS's Metal builds quickly);
  - every pipeline a mission uses (21, found by sweeping the looks, anti-aliasing, resolutions, HUD displays, menus and
    cameras) is built during the loading screen, one at a time, the screen redrawn between them, before the mission
    starts. The driver keeps them in its own cache, so later launches are quick.

## v1.2.18: buttons press like DOS, Flee self-destructs, the HUD fades out with the mission — 2026-11-18

- **The main menu's and Instant Action's buttons press like DOS's.** A button shows its depressed frame while you
  hold the mouse button on it and acts when you let go over it; slide off before letting go and nothing happens. The
  main menu's buttons had never shown pressed, and Instant Action's had shown pressed whenever the pointer was over
  them (GitHub report). The Instant Action parameters' skill and mission-type buttons stay toggles.
- **Flee to Windows / Linux / macOS from the mission's Esc menu now sets off the self-destruct sequence, as in DOS**,
  and the game leaves once the mission has ended. Before, the game closed at once (GitHub report).
- **Leaving a mission, the HUD fades to black with the picture.** In DOS the HUD is drawn into the 3D view and
  fades with it; only the message bar stays until the screen is black. The port had faded the view alone and left
  the HUD lit to the end (GitHub report).

## v1.2.17: the drop-in lands on "Weapons on-line", with no damage to the legs — 2026-11-17

- **The mech touches down as the start-up voice finishes saying "Weapons on-line".** The voice is four phrases
  ("Reactor on-line", "Sensors on-line", "Weapons on-line", "All systems nominal"); the end of the third, 4.7 s into
  it, is now the landing time. A free fall from the 100 m start takes longer than that, so the mech now drops a
  little faster from the start (gravity unchanged; it lands at about the same speed as DOS's drop); on a planet where
  the fall would be quicker it waits at its start height while the screen is still black. If an opening radio call
  holds the voice back, the timing follows the voice.
- **No more leg damage from the drop.** v1.2.16 landed the mech after it came on line, and damage only goes live at
  that moment, so the 100 m fall hurt the legs. The landing is now always at least 0.2 s before the mech comes on
  line, as in DOS.

## v1.2.16: the drop-in lands on "Weapons on-line", not "All systems nominal" — 2026-11-17

- **The mech now touches down as the start-up ends and "Weapons on-line" sounds**, with the full HUD coming up.
  v1.2.15 timed the landing to the end of the first start-up voice, which ends on "All systems nominal"; the
  "Weapons on-line" call is a separate sound, played when the mech comes on line 6 to 8 seconds into the mission (the
  original's random start-up time). The fall and the fade work as in v1.2.15.

## v1.2.15: the drop-in lands as "Weapons on-line" ends, heavy mechs land harder — 2026-11-17

- **The mech touches down as the start-up voice finishes "...and Weapons on-line".** In DOS it lands about 1.4 s
  before the line ends. The fall itself is unchanged (the planet's gravity, as DOS); the mech now waits at its start
  height while the screen is still black, then drops so it lands as the voice ends. The voice's length comes from its
  own recording, and if it is held back behind a mission's opening radio call, the drop waits for it too. The fade
  from black still opens 1.55 s into the fall, as in DOS, so the picture never shows the mech hanging in the air.
- **Heavy mechs land harder.** The landing nod of the view and the dip of the eye now scale with the mech's weight,
  and a heavy mech takes longer to settle: a 100-ton mech nods about one and a half times as far as a 55-tonner, a
  20-ton mech about half as far. DOS gives every mech the same landing.

## v1.2.14: the last six cheat codes do what they did in the original — 2026-11-17

Hold Ctrl, Alt and Shift and type the code, as before. Each was read from the DOS game and the Windows edition:

| Code | Effect |
| --- | --- |
| `inmybeautifulballoon` | A mech without jump jets gets three, with a full tank ("jumpjets") |
| `bubbleboy` | Draws every object's bounding sphere, and frames each region of the damage display; type it again to clear |
| `beholdmyglory` | The free-eye camera: Z / Shift+Z fly forward / back, Ctrl + arrow keys turn and climb; the external-view key returns to the cockpit |
| `flashyflashy` | AutoGrouping: with a target, the trigger fires every ready weapon that can reach it |
| `walkthisway` | The leading reticle: where to aim so a shot meets a moving target |
| `wediditagain` | Five seconds later the view closes to the centre of the screen and reopens, twice (the DOS edition's gag; Windows only said "Type this cheat in the DOS version") |

Some details are the port's best reading rather than traced pixel for pixel (ASSUMPTIONS: "Cheat details").

## v1.2.13: cheat codes, the F10 missile camera, game folders copied from Windows, the fade after the drop screen — 2026-11-17

- **The mission cheat codes work.** Hold Ctrl, Alt and Shift and type a code, as in the original. These work as they do
  in DOS (read from the DOS game and the Windows edition):

  | Code | Effect |
  | --- | --- |
  | `superfunkicalifragisexy` | Invulnerability on / off |
  | `iseenfireandiseenrain` | Unlimited ammunition on / off |
  | `ooohhhlllaaalllaaa` | Heat tracking on / off |
  | `crazysexycool` | Infinite jump jets on / off |
  | `itsdabooomb` | A nuclear blast on your target |
  | `redjackandtikrules` | Your target's centre torso is destroyed |
  | `likethecomstarbaby` | The mission succeeds |
  | `ontimeeverytime` | Arms Ctrl+Alt+F as an 8x time compression key |
  | `antijolt` | Time expansion (quarter speed) on / off |

  `wediditagain`, `inmybeautifulballoon`, `bubbleboy`, `beholdmyglory`, `flashyflashy` and `walkthisway` show their
  messages; their other effects are not reproduced yet (KNOWN_ISSUES).
- **Ctrl+Alt+F no longer wrecks your own left leg.** The port had given CRACK_MODE (Ctrl+Alt+F) the action of an unbound
  debug key; in the original it is the time compression key, live only after `ontimeeverytime`.
- **F10 (the missile camera) works.** Every shot you fired counted as your "last missile", so with lasers or autocannon
  firing after the missiles F10 had nothing to follow and did nothing. Only missiles count now, as in the original. The
  F9 weapon view follows the same missile.
- **A game folder copied from Windows works on Linux.** Windows ignores letter case, so a folder can hold `CD`,
  `Mercs` or `Product.ini` where the port looked for `cd`, `MERCS` and `PRODUCT.INI`. On Linux the port then reported
  "The requested DOS data is missing or invalid". Every part of the game folder is now found whatever its case. And
  when the look you last chose is not in the folder (a 3Dfx-only disc, say), the game opens with one that is instead
  of stopping.
- **The mission fades in after the "Synchronizing Neurohelmet Interface" screen, not under it.** The first mission
  frames can take a second or more while shaders are built, and since v1.2.12 that time counted on the mission clock,
  so the fall and the fade ran ahead and the picture came up as the loading screen left. Opening frames now count for
  at most 1/20 s, and the fade starts no sooner than 0.44 s after the loading screen has gone, as in DOS.

## v1.2.12: the drop-in falls as fast as DOS, Alt and Speed show from the start — 2026-11-16

- **The Instant Action drop no longer looks like moon gravity.** A tester's DOS recording, read frame by frame, gives
  the same fall as the port: 0.8 g on that planet from a 100 m start (DOS's "m" readout is the height in centimetres
  x 1000 / 65536, about 1.53 times metres). The difference was when the fall starts. In DOS the mission clock starts
  a quarter second before the drop screen fades out, and the cockpit fades in about 1.55 s into the mission, with the
  mech already falling at 22 m/s. The port held the mission until the drop screen was gone and faded in from the
  start of the fall, so you watched all 5 seconds of it instead of DOS's 3.5. The mission now runs under the drop
  screen's fade-out and the fade from black starts 1.55 s in, so the mech lands about 3.5 s after the picture
  appears, as in the recording.
- **Alt and Speed show while the mech starts up.** In DOS the altitude and speed readouts (with the throttle bar)
  come up with the first faded-in frame and read out the fall; the rest of the HUD stays dark until start-up ends.
  The port had kept them dark until then.

## v1.2.11: a crashed mission says so — 2026-11-16

- **When a mission stops with an error, the notice says why.** Windows reports a crash as a large negative exit
  status (-1073741819 is 0xC0000005, an access violation). The campaign and Instant Action notices now name the crash,
  show the code, and give the last message the mission wrote to `MERCS-MISSION.LOG` in the installation folder.
  Before, the campaign notice gave only the raw number (GitHub report: on one Windows 11 machine with an AMD
  Radeon RX 9070 XT every mission stops this way; not reproduced here, including under Wine with Direct3D 12 and
  Vulkan. Workaround to try: Combat Variables -> GPU -> Vulkan.)

## v1.2.10: the mission fades in from black again at high frame rates — 2026-11-16

- **Missions fade in from black again on fast machines.** The DOS look's opening fade took one step a frame, with
  the number of steps worked out from the third frame's length, as the original does at its own frame rate. At the
  port's frame rates a frame shorter than one tick (above 182 fps), or one that ran no simulation step, gave 10 or 20
  steps, so the fade was over in a tenth of a second and the mission seemed to start at full brightness (a tester's
  macOS recording). The fade now runs on the simulation's time: 0x16a ticks, 2.0 s, at any frame rate. With v1.2.8's
  drop the mech now falls in during that fade, as in DOS.

## v1.2.9: Instant Action no longer fails to launch when the generator draws an AeroTech — 2026-11-16

- **"Instant Action ended with status 1" on some launches is fixed.** The original mission generator sometimes draws
  an enemy the Instant Action roster has no entry for: an AeroTech (aro00std, a Stuka). The launch looked its chassis
  up in the roster's 62 mechs, found none and stopped. It now takes the skeleton from the generator's own unit record,
  so the Stuka flies in that battle. About one launch in twenty hit it (5 of 108 seeds checked); changing the mission
  parameters drew a new seed, which is why that got past it. (GitHub report.)

## v1.2.8: Instant Action drops in, Enter leaves a weapon group, mission errors explained — 2026-11-16

- **The mech drops in from its start point, as in DOS.** Instant Action (and generated contracts) start the player at
  the RMG's "Dustoff Site", 100 m up: in DOSBox the mech falls while the mission fades in from black and lands as the
  cockpit comes up. The port had stood every elevated start on the ground; it now drops from it, in campaign missions
  with raised starts too (GRA4, IVA3, SOL5, SPA1/2 ...), whose earlier DOSBox check had only looked once the HUD was
  up, after the landing. (GitHub report.)
- **Enter steps through the weapons in panel order, whatever their group,** as in DOS: with two weapons in one group,
  Enter no longer flips between them forever. Checked in DOSBox. The chain-fire advance after a shot still stays inside
  its group. (GitHub issue #6.)
- **A mission that stops with an error now says why.** The shell keeps the mission's messages in MERCS-MISSION.LOG in
  the installation folder and shows the last one in the "ended with status" notice, instead of only the number (a
  tester's Instant Action ended with status 1; it could not be reproduced here with an Awesome on any look).
- The shell's game-menu test now expects the system name in FLEE TO (v1.2.7 changed the label but not the test).

## v1.2.7: command computer stays open, DOS turning eases out, far mechs keep their detail, Flee to your OS — 2026-11-16

- **The COMMAND COMPUTER stays up after an order,** as in DOS: an order or formation picked from a page opened from
  the root returns to the root; a page opened by its own key (Ctrl+F2 / F3) closes after the order. Traced in DOSBox
  with two starmates. (GitHub report.)
- **DOS look: the mech eases into and out of a turn,** as in DOS, instead of stopping dead when the arrow key is
  released. Measured in DOSBox at 60 fps: a held turn coasts on about 13 degrees after the release, a tap about 5. The
  port fits this with a 0.3 s lag on the turn rate (INFERRED from the recording; the DOS routine is not traced). The 3D
  looks keep their stop on release. (GitHub report.)
- **Far mechs no longer drop to their crudest model in large windows.** DOS uses the same distances as the port (traced:
  450 m at 640 x 480), but they scale with the screen's width, so at 640 x 480 a far mech is a few pixels tall. The
  drawn level of detail now follows the window's size; the simulation and hits keep the 640 x 480 values. (GitHub
  report.)
- **"Flee to DOS" / "Flee to Windows" name the system the port runs on:** Windows, macOS or Linux, in the shell's game
  menu and the in-mission menu.
- Still open from the same report: enemies notice the player as soon as a locked volley is fired, where DOS waits for
  the hit (see KNOWN_ISSUES).

## v1.2.6: Instant Action generates a new battle after each mission — 2026-11-16

- **Launching Instant Action again no longer replays the same battle.** The scenario was generated once, when the
  screen opened, and every later launch reused it. After each mission the shell now generates a new one with a fresh
  seed. Your slots, custom designs and chosen parameters stay; a planet or mission type left on random is drawn again.
  (GitHub report from macOS; it affected every platform.) How the original shell reseeds here was not traced
  (INFERRED).

## v1.2.5: DOS look ground textured in Instant Action and generated contracts — 2026-11-16

- **The DOS look's ground has its texture again in Instant Action and generated contracts.** SKYGND.PAR has no line
  for their generated RAN<n> scenes. MW2.EXE (0x49cc4) then keeps its starting values: tile 5000, ground_max 160000,
  gclip 10000 / 30000 / 50000. The port fell back to gclip 0 / 0 / 0, so it drew no textured ground band at all and
  the ground was one flat colour. Campaign missions all have SKYGND lines and are unchanged; the 3Dfx and Titanium
  looks were not affected.

## v1.2.4: MW2 port fixes checked against Mercs: wrecks, formations, HUD — 2026-11-16

The MechWarrior 2 port's November fixes were checked against Mercenaries. Four applied:

- **Destroyed variants no longer stand in the world from the start.** A destructible thing's destroyed object (the
  second object of its GT chunk) and everything under it now wait for the thing to be destroyed, whatever the models are
  called. The port only hid models named SA*, so dropship wrecks (VA1DROPC), crashed aircraft (VA1AEROA) and their
  debris (VC*) stood inside or beside the intact objects, 250 parts under 126 GT entries (GRA3-5, IVA1-5, LUT3-6,
  MCC1/4 and more). Parts under a dummy node of the wreck now show with it when the thing is destroyed.
- **Mission formation tables are read as the engine reads them** (MERCSW.DLL 0x100323e1 / 0x1004d0e5): a 16-byte name,
  then slots whose first is the leader's own, subtracted from every follower's. Changed: MCC2's turret group
  (mcc2tur2, followers 150 m out of place), MCC3's and MCC6's platoon (the first follower stood on the leader) and
  REV1's group1form (4 m). Every other spawn is unchanged (all 79 scenes diffed).
- **Mission tables (MTBL) are found by their number**, not their order in the scene. Every shipped scene stores them in
  order, so nothing changes there; generated or edited scenes are safe.
- **HUD weapon list:** a weapon destroyed by a critical hit now shows dark, as the original (state -1), not red as if
  recycling.

Checked and already matching: the player record (Mercs always uses USERSTAR), torso / pitch objects (THNG #1 / #2, the
torso set last when both name one node, no door class in Mercs), the view at half the torso pitch, the Endo / Ferro
mass (Mercs' Mech Lab sets them once every critical is placed, as DOS), the lower-display toggles.

## v1.2.3: archives with stale record checksums load — 2026-11-15

- **A game folder whose MW2.PRJ has records with stale checksums now plays.** A tester's copy stopped the first
  contract (TRA1) with "Cannot read BWD id 1490" (TRA1PLT1). The port refused any record whose stored checksum wasn't
  its byte sum, apart from the 26 known shipped ones; the originals never check. The game now reads such records as the
  originals do and writes a warning naming the archive and record. Malformed records (wrong id, size or type) are
  still refused, and the tools and tests keep the strict check.
- Record read errors now name the record, the archive file and the reason (for example
  "Cannot read BWD TRA1PLT1 (id 1490) from .../titanium/MW2.PRJ: checksum mismatch").

## v1.2.2: DOS look texture spans and coverage, TRA1 trace — 2026-11-12

- **DOS look textures are walked as DOS's spans:** textured polygons now pick their texels the way MW2.EXE does
  (0x49e48 -> 0x7b43e / 0x7d7f0): perspective-correct every 16 pixels, stepped in 16.16 between, nearest texel. Port
  geometry whose UVs aren't whole texels inside the texture (the ground's repeats) keeps the GPU's sampling.
- **Textured world polygons cover exactly the pixels DOS's span walk covers**, as Gouraud polygons already did: they
  are grown slightly on their own plane and trimmed back to the walk, so texture mapping is unchanged. This brings
  back DOS's bottom row where far terrain meets the ground. The shader's camera transform is now the original's Q27
  integer one, near-plane corners follow 0x4cd65 and 0x4a0d5, and the backface test is made once per polygon at its
  first corner (0x4d3c9).
- DOSBox sweep over 44 missions: summed difference 217.04 -> 214.32.
- **TRA1's instructor Catapult** (still open): DOS's move and slope handling (0x280d0, from the unit move 0x30c5d)
  was traced and matches the port's. The difference is the Catapult's route: in DOS it takes a line west of the dune,
  while the port's reaches the dune face, where its goal steering and obstacle avoidance cancel out. See KNOWN_ISSUES.
- Still open in the DOS look: LUT1's dither phase in two foreground polygons, MED1's near lower wall, and camo in
  external views, which sit about one pixel lower than DOSBox's (see KNOWN_ISSUES).

## v1.2.1: README - Titanium files for the Salvage Yard — 2026-11-12

- The README's game-folder section now lists the extra Titanium disc files dynamic salvage needs
  (`titanium/DATABASE.MW2` and `titanium/SMK/`) and what happens without them.

## v1.2.0: Salvage follow-ups, DOS light levels, damage outlines, AI traces — 2026-11-12

- **Damaged salvaged items behave as in Titanium** (its arms dealer and Mech Lab): they can't be installed until
  repaired, they sell for 15% of their value and are scrapped, and the dealer's Repair button (Titanium's) fixes them
  for 15%. Items without the damaged mark keep their DOS prices. The trading list shows the damaged count.
- **A career saved during the debrief keeps its Salvage Yard wrecks** when loaded again (stored beside the native save;
  the original save bytes and `mersaveN.sav` exports are unchanged). The ammunition type of a salvaged bin is now
  traced from Titanium's code.
- **Damage outlines grade locations as DOS and Mercs for Windows do:** remaining structure counts as well as armour
  against the location's baseline, so a location no longer turns yellow on its first hit or red as soon as its armour
  is gone. The target viewer, target outline and mech damage shading use the same levels. Damage itself was compared
  hit by hit with DOS (about 1,400 hits in GRA1) and already matched.
- **DOS look light levels:** polygons are now cut to the screen edges the way DOS does before their light and dither
  are worked out (MW2.EXE 0x7fe9c), and corners made at the near plane use DOS's integer maths (0x4cd65). On DOSBox
  level maps, pixels at DOS's exact level rose from 85% to 92% on LUT1, 74% to 97% on BET3 and 82% to 88% on MED1;
  the 44-mission sweep's summed difference 217.80 -> 217.04.
- **AI traced in DOSBox:** GRA1's Catapult and Hunchback stay powered down for the whole mission in DOS as in the port
  (the earlier report was wrong; the Crab does the killing in both, within DOS's run-to-run spread). In TRA1 the
  friendly star matches DOS; the instructor Catapult climbs a dune on the way to Nav Delta in DOS but sticks on its
  45-degree face in the port (open, see KNOWN_ISSUES).
- The accelerated looks' near plane is now documented exactly (Titanium: half the view width x 0.5 + 1, 161 cm at
  640 x 480; cockpit 8); the port keeps its own value.

## v1.1.0: Titanium's dynamic salvage - the Salvage Yard — 2026-11-11

Mercenaries Titanium salvages what you actually destroyed; the DOS and retail Windows games salvage only from each
contract's fixed list (both of their mission programs write the wreck file, but neither shell reads it). Traced from the
Titanium disc's mission engine and shell (Salvage.cpp), the port now has it:

- **Wrecks are recorded in the mission** as Titanium's engine does: every enemy mech the player kills and every mech of
  the player's star that is lost, with its armour and structure per location (armour divided by the difficulty's
  factor). They travel with the mission's return as Titanium's SALVAGE.MW2.
- **The debrief's Salvage button** (Titanium's layout: Aftermath, Salvage, leave) appears after a won mercenary contract
  whose mission allows salvage - Titanium's per-mission table, every generated contract, and OUT3, which always opens
  with its Kodiak. Otherwise the debrief says "No opportunity for salvage was available."
- **The Salvage Yard**, on Titanium's own background and art: pick a wreck, click a location on its diagram, and take its
  components into the dropship (200 critical slots); components roll against how badly their location was hit -
  intact, damaged (shown in red) or destroyed. Missiles, Energy, Projectile, Equipment, Ammo and Chassis pages list the
  dropship's stock; Leave puts items on the discard pile (Take brings them back); Recover Chassis takes a whole wreck
  when it is sound enough (Titanium's odds), up to 12 mechs; on the Chassis page Leave puts an owned mech back among the
  wrecks. Exit asks "Accept Salvage?" and the debrief continues.
- **Setting:** F10 -> Salvage: Auto (the Salvage Yard with the Titanium Direct3D look, the contract list otherwise, as
  the original editions had it), Contract List, or Salvage Yard for every look. The contract's own salvage list still
  applies on top, as in Titanium.
- It needs Titanium's shell files: `titanium/DATABASE.MW2` and `titanium/SMK/` (see FOLDER_SETUP).

## v1.0.4: Instant Action in the 3Dfx and Direct3D editions — 2026-11-11

- **The player's own mech is drawn again in Instant Action on the 3Dfx and Direct3D editions** (and with the Titanium
  textures): in the outside views it was missing altogether, and in the cockpit the arms and weapons the cockpit shows
  were gone. The accelerated renderer opens the edition's archive a second time for its models and texture table, and
  Instant Action's mission (RAN0SCN1) is generated at launch into the first one only. The second copy found no texture
  map for the mission, so the player's model had nothing to draw with, and the map fell back to a plain tiled ground
  and default sky. That copy now gets the same generated records: the mech, the sky, the planet's ground and the
  scenery all appear. The DOS edition and career missions were not affected.

## v1.0.3: enemy power-up message and rest nodes as DOS — 2026-11-11

Traced in DOSBox with breakpoints in MW2.EXE (GRA1SCN1):

- **"Enemy power-up detected" no longer plays when an enemy held at a rest node wakes.** MW2.EXE plays it from the
  mech's start-up step (0x32cbd) only while the unit's powered-down flag is still set, which happens after a heat
  shutdown. Waking from a rest node goes through the AI state setter (0x2c604), which clears that flag itself, so the
  unit comes up without the message; a breakpoint on the message path never fires in GRA1. The port played it on
  every wake.
- **Rest and shutdown nodes are matched exactly**, as MW2.EXE 0x2d5d4 does: kind 0x400 rests (state 10), 0x800 and
  0x10 shut down (state 11), any other kind - including one with those bits among others - goes on as an ordinary
  node. The port tested the bits.
- GRA1's Hunchback and Catapult: DOS rests them at the start and, with the player standing still, keeps them powered
  down where they stand, as the port does. Why DOS's Catapult engages earlier on the autopilot's route stays open
  (KNOWN_ISSUES).

## v1.0.2: DOS look - the original's light cosine and near plane — 2026-11-11

Continuing the DOSBox level maps of v1.0.1 (every LUMA row one plain colour):

- **The light's cosine as MW2.EXE works it out** (0x4d246): the light vector scaled so its largest component has 8
  bits, its length from the game's own square-root table (trunc(sqrt(i) x 1024), 0x486d4) and a dot product with the
  Q29 vertex normal - about 128 x the cosine, but for about one direction in five one more than the port's
  trunc(128 cos). Per-vertex light now uses it, in 64-bit integer steps written for the shader.
- **The world's near plane.** MW2.EXE clips world polygons at the view's near x 4 (camera z in quarter cm,
  0x504c1 -> 0x49fbc; 1.6 m at 640 x 480; the cockpit sets its own 8 around its draw, 0x10626) and lights the corners
  it makes there at that depth. The span walk of v1.0.1 clipped at the GPU's near plane; it now uses DOS's, which moves
  the near corners' levels on terrain that runs under the camera. Level maps: LUT1 79 % -> 85 % of pixels at DOS's
  level (none more than one off), MED1 75 % -> 82 % (pixels two or more levels off 18.5 % -> 9 %). Fragments nearer
  than DOS's near plane are no longer drawn.
- Fixed a crash on llvmpipe (Mesa's software Vulkan) in the span walk: it runs the code after a lane's early return
  too, so a polygon's corners are now worked out from its fan by formula instead of from per-lane arrays, and every
  array index is kept in range.

Across the 44 swept missions' cockpit frames the summed mean difference from DOSBox: 219.4 -> 217.8 (MED1 15.7 -> 14.1).

## v1.0.1: DOS look - textured light walked as the original's spans — 2026-11-10

Checked against DOSBox with a copy of the archive whose LUMA tables map each light level to one plain colour, so a
frame shows the level of every pixel (OUT3, BET3, LUT1, MED1 at HUD + 3 s, DOS and port side by side):

- **Light levels across large textured polygons.** The port let the GPU interpolate the corners' levels over each
  triangle and rounded the result. MW2.EXE walks the whole polygon: the texel spans first (0x7b43e / 0x7d7f0), then a
  light pass (0x7bd2c) that steps a 16.16 level down the left and right edges from the top corner and across each span
  in pixel pairs, reading the integer part - truncated, with a checkerboard dither (half a level on alternate pixels,
  swapped every row). The fragment shader now walks the polygon the same way, from the DOS camera's integer screen
  corners, the corners the near plane makes lit at their own position. Pixels at the same level as DOSBox: BET3 48 % ->
  96 %, LUT1 67 % -> 79 % (no pixel more than one level off now), OUT3 98.5 %. OUT3's hangar roof, listed in
  KNOWN_ISSUES, now matches (mean colour difference in the cockpit frame 10.0 -> 6.7, its brightness bias gone).
- **The ground's distance shading** has the same dither: DOS blends each step to the next over a band of
  checkerboard rows; the port's steps were hard lines (OUT3's ground bands: 76 % -> 92 % of pixels at DOS's level).
- With `dos_shading=smooth` both use the dither's average instead.

Across the 44 swept missions' cockpit frames the mean difference from DOSBox fell slightly (225.5 -> 219.4 summed);
MED1 and MCC5 moved a little the other way (their fog-table missions keep a separate difference, see KNOWN_ISSUES).

## v1.0: both 3D editions' careers play past IVA1; whole-career walk; release — 2026-11-10

- **The 3Dfx and Direct3D (Titanium) careers stopped at IVA1.** Accepting it, or NOVICE12 in the Mercenary career,
  failed with "Cannot read actor loadout mon00std". Those editions' archives shipped 26 records whose stored checksum
  is not their byte sum (MON00STD, the Mongoose in IVA1's ambush, among them; other MEKs, CELs, POLYs and MEKTABLE too),
  and the port refused every such record except two it already knew. The original does not check: MERCSW.DLL's
  record read (0x1001ead0) seeks past the header and reads the payload, with nothing summed. Each shipped record is
  now accepted by its exact SHA-256, so a record changed in any other way is still refused.
- **Whole careers walked to the end.** A new check (tests/test_mercs_career_walk.c, in run_campaign_checks.py) takes
  both careers in every edition through every contract with recorded wins - accept, return, debriefing, continue -
  until the original's career end: 36 contracts each, Mercenary and Commander, DOS, 3Dfx and Direct3D. It is what
  found the IVA1 stop. It checks the career graph, pay and the ending, not the missions' combat.
- **Every indexed record of every edition's archive loads** (tests/test_mercs_prj_checksum.c), apart from two
  directory entries in the 3Dfx and Titanium archives (BLD01STD, SCDCHRCC) that point at other data and that
  nothing names.

Investigated, not changed (see KNOWN_ISSUES): GRA1's lower-left box in DOS is the target viewer's static - display
damage - because DOS's Catapult engages the player about 15 s sooner, without the "Enemy power-up detected" call the
port plays. Why it wakes earlier needs a trace of the DOS AI.

## v0.1.6: shell side by side with DOS; Mercenary landing and first-mech assignment — 2026-11-10

The shell was walked through side by side with the DOS game in DOSBox, both careers: registration, the letter, the
DropShip, Mission Command, the Duty Roster and the Mech Lab for a Mercenary; the Office, its computer, contracts,
personnel, inventory and finances for a Commander. Everything matched except two things, now fixed:

- **A new Mercenary career skipped the DropShip landing.** MW2SHELL.EXE plays MLAND2 for both careers when transitions
  are on (0x6e038 Commander, 0x6e0ec Mercenary); the port played it for the Commander only.
- **The Mercenary pilot started with no 'Mech.** Entering Mission Command, the original gives a pilot without a 'Mech
  the unit's first one (0x3cb60 -> 0x3ca00; a Commander only when the unit owns exactly one, 0x3caa8). DOSBox opens the
  Duty Roster with the pilot "piloting COM-7X Commando"; the port showed "no mech assigned" until NEXT was pressed.

Also checked, no change needed:

- **Typing during a blocking sound cue** is dropped in DOS too (DOSBox with the SB16: MIKE typed while the terminal's
  click sound plays never reaches the call sign), as the port does.
- **Whole-mission sweep at HUD + 3 s**, cockpit and external, every fixed mission: cockpit frames within about 1 %, the
  larger gaps being the DOS start-up message bar. REC1/REC2's perched external camera shows the rocks beside it darker in
  DOS (open, see KNOWN_ISSUES).
- **TRA1 on autopilot at full throttle:** nav arrivals within about 5 s and the mission completes the same way. The
  instructor lines and the nav-point calls play within half a second of DOSBox's (SB16 capture).
- **GRA1 on autopilot:** the Commando walks the same speed and is caught by the ambush in both, dead about a minute in
  (DOS about 10 s earlier after brushing a wreck the port's mech passes clear of).

## v0.1.5: Windows run under Wine; shell artwork and movies on Vulkan; GPU fallback; GUI test — 2026-11-10

The Windows build was run for the first time (Wine 9, Mesa's software Vulkan driver, Xvfb): the shell from the intro
movie through registration, the letter, the DropShip, the Duty Roster and a launched career mission with its abort
and debriefing, and Instant Action out and back. A direct mission frame is pixel-identical to the Linux build's.
Fixed:

- **The shell would not start on SDL's Vulkan renderer** ("The Mercenaries registration or mission artwork could not
  be decoded"). Its backgrounds were 24-bit textures, a format SDL's Vulkan renderer does not have. They are 32-bit
  now. The movies had the same format: they now fall back to a 32-bit texture, filled from the same 24-bit frame,
  when the renderer has no 24-bit one.
- **A Direct3D 12 device that cannot build the shaders ended the game** at its first draw ("Could not create graphics
  pipeline state"). Every program's pipeline is now built once when the device is created; if that fails the next
  backend (Vulkan) is tried, and the game says so on the console. Seen with Wine's vkd3d; a broken Direct3D 12 driver
  on real Windows would be stepped over the same way.

The Linux GUI test (tests/run_mercs_gui.py) passes again, full and --profiles-only. SDL 3 reads input through
XInput2, which events sent with XSendEvent do not reach, so it now presses keys and the mouse through XTest; it starts
openbox when installed (SDL 3 asks the window manager for fullscreen); it waits out each page's opening clip before
clicking; and it follows the shell as it is now - the debriefing after each return, the game menu's New and Quit
(Escape no longer leaves a page or the game by itself), the returned transient MEK deleted after the return is
committed, and the Duty Roster checked through the launched mission's player line.

## v0.1.4: external camera glide; mission-opening differences explained — 2026-11-09

- **External camera on DOU1.** For its first two seconds after `c` the port's camera climbed 50 m and back, through
  the rocks; DOSBox glides straight out behind the mech. The camera's floor counted the DropShip leaving overhead (a
  moving object, its top 53 m over the start) as ground. It now takes fixed surfaces only. REC1's camera still perches
  on its rock as in DOS.
- **REC2's white shapes and MYB1's extra mech** (listed in v0.1.3) are not differences: both are timing. The earlier
  DOSBox frames were taken about 25 s into the mission, the port's at 3 s. The REC2 shapes are the DropShip's
  exhaust puffs, which the port draws too by 15-20 s; MYB1's is the allied Dragon, which walks off to its first nav
  point in both (gone from the view by 10 s in the port, as in DOSBox).

Tried and not kept (see KNOWN_ISSUES.md): walking a large textured polygon's light levels over its whole outline, and
remapping shadowed ground texel by texel; neither came closer to DOSBox.

## v0.1.3: DOS look - Gouraud cockpits, night ground, damage shading — 2026-11-09

Traced in MW2.EXE and checked against DOSBox with patched copies of the archive (see docs/DOSBOX_COMPARISON.md):

- **Cockpit panels too light** on IVA1-5, MCC3/6/7, MED1, REC1/2 and others. Mercenaries' Gouraud fill (0x495d0) draws
  a corner as its polygon's ramp + the corner's light level, counted down from the top of the ramp when the mission's
  LUMA table is a fog table (the fog palettes' ramps run from the colour to the fog). The port used MW2's rule (ramp +
  the corner's intensity scaled by the level), which made fog missions' cockpits pale. The re-captured cockpit frames
  went from 20-30 % of pixels off to under 3 % on those missions; BET and LUT are unchanged. With a fog table the
  mission's point lights are not added per vertex either (0x4f84a).
- **Night ground on BET2 and BET4.** The port showed TL1PLAIN's dim texture where DOS is black. DOS interpolates the
  vertex light levels in screen space, so on a huge ground polygon the far corners' level (0 at night, through the
  depth term) covers everything seen. The port now does the same (the corners it makes on the near plane are lit
  themselves, as 0x4cd65 / 0x4f6c8 do).
- **Alt on BET2:** the port stood the player on its 4 cm drawing lift of flat ground pieces (0.06 m); the lift is now
  left out of the collision (DOS: 0.00 m).
- **Damage shading in the DOS look:** a damaged mech location's light levels are scaled by (16 - n) / 16, or raised
  towards 15 when PLNT +52 is set (0x4689b). The port had applied this only to the 3D editions. (Traced; not yet
  captured in DOSBox.)

Shaders regenerated (glslangValidator 15.1.0, SPIRV-Cross, DXC 1.9 dev 4950: the unchanged sources reproduce the
previous src/rb_shaders.c byte for byte).

## v0.1.2: shell side-by-side with DOS; target display, Harris letter, registration keys, pointer — 2026-11-09

The shell was run side by side with the DOS game in DOSBox at 640 x 480 (both careers, from the main menu through
registration, the StarPort, the Office, the office computer and the contract pages), and the target display was
compared in a mission. Fixed:

- **Target display.** Mercenaries' DOS viewer draws the targeted unit as a solid silhouette in the display colour
  (DOSBox IVA3SCN1, the Mongoose: colour 7 fill, no edges); F4 then gives the shaded model, then off. The port drew
  MW2's black polygons with coloured outlines. It now fills them. A damaged location takes its damage colour
  (INFERRED: only an intact target was captured).
- **Colonel Harris's letter.** The Mercenary (novice) career accepts its first contract at once. The port's accept
  replaced the starting record's news, so the letter was gone. The original keeps it until the DropShip is boarded;
  the news text now survives the accept.
- **Registration keys.** In DOS, Return in the unit-name field and Tab do nothing; only ACCEPT registers. The port's
  Return registered the pilot and Tab switched fields. Both now follow DOS (Return in the pilot-name field still moves
  to the unit name).
- **Pointer recentring.** The DOS mouse driver reset puts the pointer in the middle of the screen after each movie and
  on entering the StarPort from the main menu. The port now does the same while its window has the mouse.

Checked and matching (no change): the main menu (pixel-identical apart from the pointer), its hover hints, the
registration screen, the StarPort hotspots and labels, the launch movie and DropShip, the Commander career's letter,
Office, office computer and first contract with its NEXT pages; in missions, the speed curve and top speed (COM00STD,
61 kph), the leg turn rate (90 degrees a second), heat and its dH/dT readout, and enemy starts above the ground (IVA3:
no fall damage in either).

## v0.1.1: DOSBox sweep of every mission; held enemies, spawn height, Alt readout — 2026-11-09

Every fixed mission's opening was captured in DOSBox (cockpit and external view, 640 x 480) and in the port, and the
differences were traced in the original MW2.EXE. Fixed:

- **Held enemy groups never woke.** 115 enemy star tables go from their start node straight to a hold node
  (kind 0x400, state 10, powered down). The port ran no AI rules at all for a powered-down unit, so a held group sat
  switched off for the whole mission unless the player shot it. In the original a held unit keeps its senses: a
  sighting reaches its leader, and the group assignment (DOS 0x2dc1c) picks members in any state but target/attack,
  powered-down ones included, which wakes them. DOSBox IVA3SCN1: the Mongoose 345 m away heads for the player from the
  first seconds; in the port it never moved. Held units now run their rules with movement and fire held off, and wake
  when their state changes. Shutdown (state 11) is unchanged. BET1 is unchanged too: in DOSBox and the port nothing
  attacks a player standing still there for 90 s.
- **Elevated player starts.** 12 missions put the player's start point above the ground (GRA4 40 m, IVA3 30 m, SOL5
  45 m, SPA1 and SPA2 12 m, ...). The port dropped the mech, which landed with leg damage. The original has the mech on
  the ground and undamaged from the first frame (DOSBox GRA4SCN1, IVA3SCN1: the Alt readout at the terrain height).
  The player now starts on the surface below the start point (the sim's own ground query, so a roof or bridge start
  keeps its roof or bridge). Enemies keep their authored starts; whether the original grounds them too is not yet
  checked.
- **The Alt readout.** The original prints (object +0x54 - unit +0x400) x 1000 / 65536 as "%.2f m" (DOS 0x3fa10,
  MERCSW 0x1002eded), i.e. the height in centimetres x 1000 / 65536, about 1.53 x the height in metres. DOSBox
  BUZ1SCN1 reads 2836.67 m where the mech stands 1859.04 m up. The port printed the height in metres. It now prints the
  original's number (unit +0x400 taken as 0, INFERRED: it is 0 standing on BUZ1's raised terrain).

Checked and matching (no change): the opening frames of BET1/3/5, BIG1, BUZ1, DOM1, DOW2, GRA2/3/5, LUT2/3/6, MCC2/4 within
a few levels per pixel; DOU1 (the player is killed within ~13 s standing still in both), GRA1, the BET1 automated
playthrough (won in 148 s), LUT1's start below zero (-1.42 m in both), the HUD message periods, the mission start
message, and the external camera at rest (REC1's view perched on a rock structure and DOU1's from behind are both
the original's). The DOSBox harness itself had a trap: the DOS sim writes the player's mech back to `MEK\PLY00MER.MEK` when a
mission ends, so after one death every later run starts with a wrecked mech. docs/DOSBOX_COMPARISON.md now says to
restore it before each run.

The 3dfx and Titanium effect cards (fire, smoke, jet and death cards, kind 7 with light nibble 0xf) were checked for
the black-flame bug fixed in the MW2 port: Mercs draws them as sprites, not through the lit model path, and they render
correctly.

## macOS app: lipo's argument order — 2026-11-06

- The app packaging failed on GitHub's macOS runner with "libSDL3.0.dylib lacks the executable's arm64
  architecture". The script ran `lipo -verify_arch arm64 FILE`, but real `lipo` reads every argument after
  `-verify_arch` as an architecture name, so the file came out as an unknown architecture. It now runs
  `lipo FILE -verify_arch arm64`. The packaging tests' mock `lipo` follows the real argument order, so the old form
  now fails 7 tests.

## Check programs link with libm — 2026-11-06

- `test_mercs_lance`, `test_mercs_bwdplace`, `test_mercs_gps_ai`, `test_mercs_environment` and `bwdtool` link
  `bwdplace.c`, which calls `sqrtl`, without `-lm`. Newer compilers inline it, so they linked anyway, but Ubuntu
  22.04 (the Linux CI) does not. All the check programs now link even with `-fno-builtin`.

## macOS packaging with the system awk — 2026-11-06

- `scripts/macos_mercs_app.sh` failed on macOS with "nonterminated character class". macOS's BWK awk ends a
  `/.../` regex at the `/` inside `[^/]`. The two checks that used it now match against string regexes. With BWK awk
  (`original-awk`) the packaging tests went from 11 failures to all passing.

## Game icon — 2026-11-06

- The Mercenaries icon is used everywhere:
  - **macOS app:** `packaging/macos/mercsport.icns`. The app had no icon before.
  - **Windows:** `packaging/windows/mercsport.ico`, built from the icon's 16-256 px frames, replaces the
    MechWarrior 2 icon in `mercs.exe`.
  - **Running window:** a 64 px copy in `src/mercsicon.h`, set with `SDL_SetWindowIcon` on the shell and mission
    windows. This is what Linux title bars and taskbars show.
  - **Fedora RPM:** a desktop entry plus a 256 px icon, so it appears in the application menu.
  - **Linux tarball:** carries both files.
- The MechWarrior 2 `.ico` and its 32 px source are removed. `packaging/windows/mw2port.rc` is renamed
  `mercsport.rc`.

## GitHub builds — 2026-11-06

- `.github/workflows/build.yml` replaces the release-only workflow. It builds the macOS app, the Linux tarball, the
  Fedora RPM and the Windows zip on every push to main, on pull requests and on demand. A `v*` tag also publishes
  them as a release.
- The Linux job compiles every check program (`make test-bins`, new). The macOS job runs `make check-packaging`.
- The RPM spec is renamed to `packaging/mercsport.spec`. It was missing `README.md`, `FOLDER_SETUP.md` and
  `THIRD_PARTY.md`: it listed them by their source paths, so rpmbuild stopped. They are now installed to
  `/usr/share/doc/mercsport`. Debuginfo is off, since the spec builds from the checked-out tree.
- The Windows cross-build was checked locally: `mercs.exe` links against SDL 3.4.18 (MinGW) and imports only
  `SDL3.dll` and system DLLs.

## DOS lighting traced: per-vertex light, mission point lights — 2026-11-06

All of this is traced in MW2.EXE and checked against DOSBox frames of BET1SCN1, LUT1SCN1 and IVA1SCN1 at 1024 x 768.

- **Per-vertex light.** Textured polygons are lit per vertex, and the level is interpolated across the polygon.
  - At load, DOS builds a normal for each vertex (0x46168). It goes through the object's polygons from the last,
    adds each face normal to its corners, and renormalises after every addition.
  - Each frame, every vertex is lit from that normal (0x4f6c8).
  - The textured span setup reads each vertex's level (0x49f20).
  - The port lit every polygon flat, which gave the mechs hard-edged, darker faces.
- **The x/z swap.** The per-vertex call (0x4f79f) passes the normal in the order z, y, x. As a result, a vertex
  sees the light's x against its normal's z, and z against x. The polygon path (0x4d20e) doesn't do this. The port
  reproduces the swap, which brings back the window grid on BET1's buildings.
- **Gouraud panels.** The cockpit's colour-ramp polygons take each corner at its own vertex level instead of the
  polygon's.
- **Mission point lights (MLIT chunks).** The port now reads these: position and box half-size (0x62ba9 → 0x4f4fc).
  - They are used only while Multiple Lights is on.
  - Each light whose box holds the polygon or vertex adds 128 × cosine, with no intensity scaling, until the
    light reaches 0x80.
  - BET1, BET2, MCC1, SIG3, SIG4 and SOL3 have one. BET1's sits 10 m up beside the player's start.
- **Unit shadows.** These now multiply each colour channel by the LUMA row's own darkening, so they take DOS's
  greenish tint.
- **Difference from DOSBox** (mean absolute difference per channel, 1024 x 768, before → after):

  | Mission | Cockpit | External |
  |---|---|---|
  | BET1 | 10.5 → 9.9 | 9.2 → 8.2 |
  | LUT1 | 7.6 → 6.9 | 7.8 → 7.5 |
  | IVA1 | 23.0 → 29.5 | 7.5 → 7.5 |

  IVA1's cockpit gets worse: its panels show the DOS band pattern, but with the brightness inverted (see
  KNOWN_ISSUES).

## DOSBox comparisons: unit shadows, radar nav blips — 2026-11-06

- Units now cast shadows in the DOS look when Shadows is on. As in MW2.EXE 0x509e8 / 0x507b4, each polygon
  whose normal does not point down is dropped straight to the ground under the unit (5 cm above it, unless the
  ground is at 0), and the pixels under it go through the LUMA row named by SKYGND.PAR `shadowtable`. The port
  draws that row as a multiply by its average darkening of the ground texture, so overlapping polygons darken
  again, as in DOS. Matches DOSBox BET1SCN1 in shape and position. The shade is an approximation: DOS's shadow
  is slightly greener.
- Radar nav blips now use the original sprite table (MW2.EXE 0xc9d14; MERCSW.DLL has the same one). Every nav is
  the 5 x 5 diamond (RTGTNP, RRTGTNP once reached). The selected nav gets RNP / RRNP drawn on top, after the
  units (0x12038, 0x11da0). The port had the two rows swapped. This now matches DOSBox pixel for pixel, before
  and after N.
- Removed the "ramp-3 texels take the polygon's ramp" plate rule from the first comparison. LUT1SCN1 showed it
  was wrong: DOS's grey panel lines came out yellow.
- Lighting is still darker than DOS. See docs/DOSBOX_COMPARISON.md section 4 for what has been ruled out.

## First DOSBox comparisons: camouflage by star — 2026-11-06

The original DOS sim now runs headless in DOSBox straight into a mission, at 320 x 200, 640 x 480 and 1024 x 768
(`scripts/dosbox/`, docs/DOSBOX_COMPARISON.md). Compared with the port on BET1SCN1:

- Units now wear their star's camouflage. The STAR value picks a set through the mission's CAMO chunks
  (MW2.EXE 0x62bf6 / 0x62e74), which remaps the plate slots; the insignia is slot 0x3f plus the star value. Every
  unit had been drawn in plate set 0, and the actors' star value never reached the renderer. This applies to the DOS
  and 3dfx looks; the player's mech gets its star too.
- On textured polygons whose colour ramp is 8-15 (the mechs' plates), the ramp-3 texels are drawn in the polygon's
  ramp, so the 'b'/'c' plates come out brown as in DOS.
- New test: test_mercs_camo. The check runner now skips, and names, the three tests that need the private
  captured-palette fixtures, instead of stopping on them.
- Open, from the same comparison: lighting levels (mechs, cockpit, buildings darker than DOS), mech shadows,
  and the radar blip's shape (docs/DOSBOX_COMPARISON.md section 4).

## SDL_GPU renderer migration — 2026-11-03

Replaced the active OpenGL backend with SDL3 GPU: Metal on macOS, Vulkan on
Linux, and selectable D3D12/Vulkan on Windows. Kept the Mercs-specific world,
cockpit, palette, particle, terrain and HUD rules behind `rb.h`. Converted
loading screens, screenshots, MFDs and low-resolution targets. Included
SPIR-V, MSL and signed DXIL shaders in source, added GPU settings to Combat
Variables, and updated Linux/Windows/macOS packaging. See
the migration report for exact validation
and remaining native-platform checks. No campaign progression is claimed by
this rendering change.

## Solaris 3 shot-path investigation — 2026-11-03

The reviewed medium-group and local terrain-flank input policy passes 118
controls and retains exact historical/prefix comparisons. The second SOL3
attempt still loses naturally. A third ordinary attempt uses the same setup
and input policy with three pre-existing read-only logging switches; all 4,989
inputs and all observed-state lines match the second attempt byte for byte.

The trace identifies 32 admitted medium-laser emissions terminating through
the native height fallback near the player. Static current/led eye-ray checks
explain only one of the eight suspect trigger groups. The original projectile
terrain consumer is being compared before any production change. All three
losses, normal restoration, and the 59-attempt/404-operation boundary remain
recorded; the career still has 18 unique wins.

The Sigurd lookahead corrects an older planning sentence about the protected
FRR Drop Ship: its GT AFFL 6 uses the established STAR first-word map and is
friendly alliance 0. The engine already uses the correct map.

## Dedicated particle colors and Solaris 3 preparation — 2026-11-03

Dedicated Mercs16 palette particles now use the original RGB6-times-four
expansion in a local submission buffer. The old index-3 output `(255,195,0)`
becomes the captured original `(252,192,0)`. Scene, HUD and other texture
palettes retain their ownership. DOS, Titanium, legacy texture modes and the
missing-primary-PALG fallback preserve their previous paths.

The same actual-loader/shot/GL fixture passes 968 checks versus 16 failures
on the exact old source. It covers three scene loads, ten framebuffer readback
cases and a real native class-5 launch. ASan/UBSan passes with leak detection
disabled; the inherited O1 formatting warning is retained separately. The
coordinated 18-case build passes with zero warnings or errors. Original hardware
pixels, general palette-phase policy and whole-frame equivalence remain open.

Normal SOL3 repair, purchases and accepted edits prepared the 78.50-ton
AC/10/four-medium-laser Stalker with 100 finite AC/10 rounds. The first attempt
destroyed two opponents before a natural saved loss; all receipts, damage,
ammunition use and return results remain recorded. The career has 18 unique
wins and is still being continued through ordinary controls.

## Cached HUD sprite palette and bounded particle proof — 2026-11-03

Dedicated 3dfx and Titanium now refresh cached SHP artwork from the submitted
shared palette. A new deferred entry marks affected sprites dirty and rebuilds
them at their next draw; existing eager callers retain their behavior. The
existing mapping, Scale3x, edge bleed, filtering, transparency and texture IDs
are preserved. A delayed legacy slot cannot overwrite the current bound palette.

Eighteen original draws of RETICLE6 supply the color/clip reference. The exact
preceding native source fails 64 of 387 checks; the deferred implementation
passes 485 checks and ASan/UBSan. Its 68 framebuffer render/readback cases cover
all seven sprite routes and scoped scratch-allocation retry. The coordinated
build passes 15 cases with zero diagnostics. Two fixed WOL1 HUD measurements
reduce uploads from 581,301,540 to 144,396 bytes over 120 frames, with identical
final images. These single-view software-GL timings are not platform benchmarks.

Five original dedicated particle draws separately establish that the tested
packed-HUD callback leaves their float RGB table unchanged. No world/effect
palette propagation patch is inferred. SOL2's paid energy preparation and
three natural losses are retained. A normal 29,375-C-bill armor upgrade and
ordinary input focus policy preceded its fourth-attempt success: native and
persisted outcome 2, final 144.73529 seconds and 555 health. The career now has
18 unique wins; its ending remains unvalidated by ordinary play.

## Accelerated HUD palette and Solaris 1 victory — 2026-11-03

Dedicated 3dfx and Titanium now feed their per-draw HUD colors from the shared
palette controller. Exact original executions establish the RGB6 transition,
selected RGB565/555 callback and software glyph consumption. The native route
keeps the font atlases and cached sprite artwork intact, shares admission with
damage/light/vision requests, and preserves accelerated begin-before-store
base changes separately from DOS. The bounded native gate passes 21,382 checks,
400 captured submissions and eight real-font GPU draws. ASan/UBSan and the
fourteen-case coordinated build pass. World texture changes and original
monitor pixels remain separate; canonical admission can change the timing of
the retained world tint carrier. See
`docs/research/mission-order-dispatch/nuclear-palette/accelerated-native/`.

Solaris 1 won on its third ordinary-input attempt, after two retained natural
losses. The first exposed a critical head-location loss; the second exposed a
test-pilot turn that exhausted torso aiming margin. A read-only historical
decision replay identified the withheld firing inputs. A narrower ordinary
turn, with the same paid loadout and unchanged production binary, completed
all three opponents. The saved success retains 491 health and is the
seventeenth distinct mission win. The successful debrief boundary has 52
attempts and 334 normal shell operations; the complete career remains open.

## Mission arrival coordinates and GRA3 ordinary victory — 2026-11-03

Arrival predicates now use the original current body/object centres, target
flag rejection and scenery-origin fallback. Existing radar/aim/guidance
eligibility remains intact. Sixty original predicates and sixty original
ready-node evaluators supply the bounded expected results. The native gate
passes 346 checks; exact old source fails 95. Independent byte/source review,
ASan/UBSan and the 17-case coordinated integration pass. Fixed-integer overflow,
missing native nodes and two artificial flag-zero visit controls remain
explicit limits. See `docs/research/arrival-coordinates/`.

The read-only campaign observer can now report exact eye-to-target world hits
without mutating the live query cache. Its 709 checks and byte comparisons
identified terrain obstruction missed by the prior box-only visibility test.
The next GRA3 ordinary-input attempt won on the preceding production binary,
with all three defenders destroyed and both allies alive. The checkpoint now
has sixteen distinct saved wins, 49 attempts and 292 normal shell operations.
The complete career ending remains open.

## DOS shared palette and prelaunch ammunition protection — 2026-11-02

The DOS frontend now uses one original-backed palette controller for nuclear,
damage, light, vision and time-of-day transitions. It preserves shared busy
admission, current-buffer interruption and the original frame-count return
quirk. Cached DOS effect cards keep indices and resolve the current palette in
the fragment shader, including the gray ramp and transparent key. Procedural
RGBA cards and non-DOS paths retain their existing behavior.

The controller matches 337 captured submissions in 9,222 checks. GPU and actual
frontend gates pass 84 and 165 checks, with retained preceding-source failures;
the focused coordinated build passes 18 cases with zero compiler diagnostics.
Original monitor colours and dedicated accelerated/Titanium nuclear palettes
are separate limits. See `docs/research/mission-order-dispatch/nuclear-palette/`.

An ordinary fourteen-bin GRA1 design exposed a late mission-return rejection.
Both original loaders overflow the shared pool even though the DOS editor
accepts the layout. The native shell now rejects more than ten bins of a type
before any owned-lance deployment writes. The guard preserves Mech Lab editing,
inventory and unused owned files in authored stock-player scenes. Its fixture
passes 252 checks across three archives; exact old source fails 90. See
`docs/research/ammo-pool-capacity/`.

The ordinary saved career has reached fifteen unique wins through GRA2. GRA1's
seventh attempt returned successfully with a ten-bin gun/laser design; its prior
losses and unsaved sixth native success remain recorded. GRA2 won first try
through normal Catapult inspection and the required pass targets. Original
repair executions reproduce its duplicate weapon rows and stored-mass quirk,
so no repair behavior was altered. The complete career ending remains open.

## Independent original nuclear damage wave — 2026-11-02

The nuclear-order producer now arms a separate expanding damage wave before
requesting its ordinary type-22 visual. It grows by 200 centimetres per raw
tick to a 100-metre cap, applies the recovered 4,096-Q16 damage coefficient with
zero unit heat, and retains the original full final frame delta. Allocation
refusal leaves this wave active; a second producer replaces it without deleting
already accepted ordinary effects. The wave advances before leader dispatch,
starting on the step after a nuclear command.

The bounded proof executes 48 original DOS/Windows operations. The native gate
passes 2,776 checks, including 986 retained dispatch checks; all 20 full-step
missing-wave controls fail against the exact preceding source. Address and
undefined-behavior sanitizer checks and the 16-case coordinated integration
gate pass. The dedicated palette flash, complete original-frame equivalence
and actual mission casualties remain separate from this proof. See
`docs/research/mission-order-dispatch/nuclear-wave/`.

## Original mission order and type-22 nuclear dispatch — 2026-11-02

The mission interpreter now evaluates each table once in ascending node order,
aggregates its result and publishes its next order before advancing to the next
table. A newly enabled earlier node can remain current until the following
update, as it does in the original DOS and Windows executables. Later-table
controls retain earlier tables' published orders until those tables are visited.

The leader consumes that published order before the next mission-table pass.
An admitted kind-0x1000 order requests the existing type-22 effect at the chosen
member's body point with source -2. It runs once per native frame, respects
rejected or pushed state transitions, and retains effect-pool refusal behavior.
The final fixture passes 986 checks; the preceding production source fails 223,
and the first candidate without the admission guard fails 20. The focused
coordinated build passes 15 integration cases with zero compiler diagnostics.

This checkpoint covers the scheduler and type-22 channel. A subsequent review
identified a separate original singleton expanding-damage wave and palette
state; their native consumers remain under investigation. The original whole
main loop and synchronized nuclear presentation are outside this bounded proof.
See `docs/research/mission-order-dispatch/` for the original executions,
negative controls, independent byte/source reviews and exact scope.

## Ordinary SPA2/SPA3 wins and original resource-return behavior — 2026-11-02

The saved career has now won thirteen unique missions through SPA3. SPA2's
two long harpoons were destroyed with ordinary laser fire at real near mesh
surfaces from supported ice. The first attempt then lost to the close Crab;
the retained retry defended against it before crossing to the eastern engines
and won with all protected structures alive. SPA3 won on its first attempt,
using the lower cave and three real combatants instead of the off-map latch.
Normal Continue, contract acceptance and paid repair have reached GRA1.

The Stalker's depleted-bin and 20-to-10 heat-sink return behavior was checked
against original code before considering a port correction. Both original
engines and shell cycles reproduce the exact-ID sink rule, and five complete
native return byte streams match. This adds evidence and input-driver
improvements; it requires no gameplay-engine change. The source retains every
actual loss and distinguishes declared geometry/policy probes from mission wins.

## Class-2 aircraft altitude and target selection — 2026-11-02

The supported SPA1 attempt exposed class-2 fighters omitted by the earlier
class-5/8 aircraft check. Their authored MGEO centre is 213000 cm, but the
simulation retained a 550-cm fallback; the accelerated pose also omitted the
centre. The original DOS and Windows loaders, root publication and movement
publication establish the correct absolute body altitude. Class-2 actors now
retain that centre in both visual profiles and publish their original altitude
after ground/vertical processing. Successful attached wreck movement shares
the correction; grounded and detached early exits stay distinct.

Human unit and thing selectors now use the shared current-body delta. The
original flags, alliance/shutdown gates, range bypass and inclusive 1750-metre
maximum remain. Original ordinary-flag fixtures distinguish the correct nearby
fighter from the historical bad coordinate. The expanded native gate passes
7602 checks across 71 class-2 resource records and both hip-motion modes; the
same fixture reports 4255 failures against the exact prior sources.

The coordinated consumer gate passes 19 cases. Its initial three ground-test
aborts exposed the old synthetic assumption that class-2 actors should be
raised onto terrain. That test now requires their authored baseline to stay
unchanged at initial world setup, matching the recovered class rule. Failed
fixtures, the initial report-collection error, and corrected results are
retained. Whole original flight physics and subsequent wreck contact-state
equivalence remain explicit limits. See `docs/research/aircraft-coordinates/`.

The subsequent ordinary-rule SPA1 attempt won, with matching native and saved
outcomes. All six aircraft were destroyed and the command centre and both
engines survived. This advances the saved career to eleven unique wins and
SPA2; the two earlier SPA1 losses and all input/source hashes remain recorded.
A fresh complete-source extraction builds the identical production executable
without diagnostics, with all 171 production inputs matched.

## Gameplay audio, controller pose and mission texture loading — 2026-11-02

Audited remaining gameplay sound producers against Mercenaries instead of
inherited Mech2 record numbers. Corrected individual cues and their original
online, jet-port, fuel, warning and guided-fire gates. Restored the separate
effect/ambience allocation budgets and original positional attenuation, range,
propagation and fixed-point stereo panning. Legitimate speech remains intact.

Restored authored THNG torso binding and controller pitch/convergence throughout
cockpit, model, eye, mounts and collision representations. The cockpit camera
and projected reticle follow their separate original pitch rules. Exact matrix
angle extraction also preserves the arm ray during near-vertical falls. Expanded
coverage includes every supplied cockpit model and short movement runs through
67 authored scenes per edition. GRA5 spawn recovery now chooses a surface that
runtime contact can support, and aircraft use one shared authored flight centre.

Implemented shared texture-slot animation clocks and the complete 32-object
muzzle pool. Scene and effect bindings now replay the original expanded BWD
chunk order, including repeated includes and later rate/mode changes. This fixes
actual scenery/effect slot selection in 14 DOS and 20 scenes in each accelerated
archive. Original numeric proximity and clock rules are retained.

Removed a campaign-return rejection for valid authored objective descriptions
longer than 31 characters. The result writer reproduces the original ordered
wire writes inside a bounded staged payload, retaining atomic failure for
invalid or overflowing input. An automated normal-rule input driver now records
real mission outcomes and production campaign persistence; it never injects a
win, damage, health, ammunition, funds or objective completion. See the current
follow-up report for the achieved playthrough scope and remaining limitations.

Restored authored stock-player mission launches for MCC4's Stalker, SIG2's
Pegasus and OUT3's Kodiak. The normal owned roster is still staged and validated;
unused deployment MEKs return unchanged through the original selective import.
The native envelope carries complete deployment trailers. SIG2 Situation text
now follows the original scene-derived name independently of its briefing movie.
Nine real child launches across the three editions and ordinary-launch return
regressions pass; these controlled checks do not count as campaign wins.

An actual MCC3 attempt exposed valid ammunition links remaining after the owned
Dragon's AC/5 was destroyed. Loaders now construct independent ammunition pools
before matching mounts, preserving orphan bins and original link order. Normal
fire, AMS, jettison and strict return capture share that state. Executed DOS and
Windows cases agree on the repaired path, including the exact private damaged
deployment; bounded-input and sanitizer checks cover the changed representation.

Corrected fractional terrain-quadtree bounds that could omit valid integer
ground positions. The index now uses the original rounded vertex domain and
wrapped-add/arithmetic-shift midpoint rule. Executed DOS and Windows trees,
ground queries and arithmetic edge cases provide the reference. A separate
read-only terrain observer assists the input-only campaign pilot and is compiled
only into its validation target; it never advances or edits mission state.

Separated the player's STAR ordinal alliance from the scenery affiliation map.
Repeated affiliation numbers had assigned the player the wrong side in eight
audited scenes per edition. Original DOS/Windows startup and getter executions,
a failing old-source control, and three-archive native checks establish the
correction for career side statistics and the alliance used by missile defense.
The scenery mapping and general AI/damage paths retain their existing behavior.

Corrected missile acquisition coordinates and the maximum-range boundary.
Player and AI locks share current controller body positions, with the original
AI behavior-3 foot-target exception and its Easy-difficulty normalization.
Executed original target producers and lock gates distinguish the correction
from the former render-height approximation. The old source fails 33 of 81
bounded lock comparisons; the corrected consumer passes those checks and 243
coordinate-component checks across three archive geometry inputs under the
retail LRM10 profile. Pre-fire visibility and projectile emission remain
separate consumers.

Corrected the ordinary AI pre-fire visibility query to use its published eye
pose, horizontal target range and nearest world/unit/debris collision. Selected
direct unit/thing hits permit firing; other obstructions hold it. Command
targets take precedence over stale node targets. The full native firing gate
checks decisions, following-frame emission and selection RNG order; the old
consumer fails 18 assertions across nine cases, while the staged correction
passed 49 including diagnostic classifications. The subsequent original Windows
startup ownership study supports two additional parent-before-child fixtures,
bringing the native gate to 53 checks per archive geometry input. The current
direct mapping agrees for those cases; later parent recreation and cross-list
ties remain explicit limits.

Recovered DOS364 versus retail Windows362 acquisition/decay duration through
1,556 original lock calls. The native duration getter preserves the existing
profile selection, partial progress and AI forced-lock branch. The native
sequence gate compares 1,556 flags and 1,556 timer values; its small reported
float conversion tolerance does not normalize or alter simulation timing.

An actual SPA1 launch exposed a large ice face with a sideways collision normal,
causing the stationary player to fall through the deck and naturally lose.
The normal executable independently reproduced the fall without the test
observer. Both original Mercs executables instead return an upward Q29 normal
using signed-64-bit cross arithmetic and a highest-bit candidate metric.
The collision constructor now shares that recovered routine with the cockpit,
preserving the original approximate magnitude. The old collision source fails
53 of 154 focused assertions; the correction passes all 154 across the three
archive geometry inputs and the associated consumer regressions. The normal
executable now lands and remains on the actual authored deck in the same
six-second no-input comparison. No mission-specific floor or spawn relocation
is added.

Evidence, reproduction commands and current validation are indexed in
`docs/GAMEPLAY_FIDELITY_FOLLOWUP.md`. MercNet remains excluded and broader native
platform certification remains tabled as requested.

## SDL3 turning audio and Combat Variables graphics — 2026-11-02

Replaced the inherited Mech2 torso-loop number316 (Mercs STAR3A1 speech) with
Mercs TORSLOOP341 and restored the original cockpit/player/two-degree torso
error gate. Leg heading changes no longer start the servo loop. The mission
menu now uses Mercs MECGCLX1/MECMENU1 records237/245, preserving ordinary
lancemate acknowledgement dispatch.

Added an original-art Graphics page to shell Combat Variables, with DOS,
Titanium Direct3D and dedicated3dfx choices, Original/Nearest/Smooth texture
filtering, native object/terrain switches, DOS shading and HUD layout.
Settings survive reopening and renderer changes while retaining active career
state and unknown native configuration bytes. The mission Combat Variables
menu also reaches Graphics; renderer changes are saved for the next launch,
and the shell handles the old result before adopting the requested profile.

DOS Smooth filtering resolves each of four samples through its LUMA/palette
before blending colors. Original filtering stays unchanged. DOS object and
terrain texture switches now use the authored palette fallback for their own
object classes instead of leaving those textured faces unaffected.

See `docs/AUDIO_GRAPHICS_FOLLOWUP.md` for original-code evidence, regression
coverage and platform limits. The source remains native SDL3.

## Native SDL3 migration — 2026-11-02

Ported the active shell, FMV player, mission window, input, mixer and test
harnesses to native SDL3. Replaced SDL2 device callbacks with owned SDL3 audio
streams while retaining original decoder and mixer arithmetic. Corrected bool
return handling, borrowed base-path ownership, per-window text/relative input,
float pointer coordinates, joystick ID enumeration and 64-bit animation clocks.
Movie restoration now preserves renderer state independently for each target;
physical-window input mapping avoids using a selected canvas as the output size.

The Makefile now discovers SDL3 through `pkg-config sdl3`; `make app` bundles
the linked SDL3 dylib or framework. Added nine packaging regression cases and
updated current build instructions. Existing three game looks, original UI,
DOS soundtrack and save formats are retained. Selected original/CRT movie frames
and three-profile cockpit captures match the preceding SDL2 port exactly.
See `docs/SDL3_MIGRATION.md` for full validation scope and remaining platform limits.

## Single-player completion and integrated regression pass — 2026-11-02

Restored the remaining original finance, inventory/trading, hiring, Mech Ops,
Mech Lab, roster/weapon-group and Instant Action screens. Procedural RAN/RND
contracts now use the original generator, authored templates and corrected
shared BWD transforms. Player plus two owned lancemates and optional AeroTech
support deploy through identity-bound launch/return records. Original DOS and
retail Windows saves can be imported/exported with their complete row layout
and unknown bytes preserved. The owned-fleet bound is the existing codec's 4,096
rather than an artificial 32-mech runtime view.

Cockpit Controls now uses the original devices/editor, four saved pages,
custom bindings and novice/expert setting. All fourteen MFD modes work in each
of seven windows. Original satellite class/terrain colors, map marks, zoom
permissions, HUD save/reset, weapon groups 4/5, alpha, fire-cycle and starmate
orders have runtime consumers. Expert +/-60-degree pitch and novice steering,
speed and auto-aim follow executed Mercs arithmetic.

Replaced first-record-only world rendering with original distance-dependent
WTBO selection. Implemented DOS textured ground and each accelerated edition's
own topology/depth bands/fog; preserved the dedicated H(0) factor and Titanium
interpolation. Corrected special weapons, original ammo-critical/cook-off
behavior, location branches, effect attachment, non-unit damage, debris and
scene-light lifetime. Hardware-edition numeric weapon tables now have their
own audited values instead of assuming identical tables.

Severed-leg falling and collision-triggered wreck breakup now use recovered
original state and contact rules. The body, cockpit, aiming direction, camera,
sky and horizon share the complete fall rotation. Auxiliary MFD cameras no
longer replace the main HUD projection cache. Final visual review also traced
a tan stripe across accelerated skies to an elevated road with an unassigned
bitmap: native material dispatch now follows the original missing-bitmap skip,
with deliberate texture-off shading and wire/map behavior preserved.

Earned Merc Lords scores now submit at the original bankruptcy, ending and
disbanding boundaries, with original qualification/tie sorting and a native
retry receipt that prevents duplicates. Native transactional save policy keeps
failed writes/imports from losing the current career or staged customization.

Final integration exposed a clock-dependent procedural offer change during
native resume. Saves now preserve every preview's seed and generation year;
original inactive offer exports also retain their history seeds. Accepted
mission identity, valid zero seeds and older companion decoding are preserved.
A deterministic clock test retains full-state equality and checks legacy
accepted mission resources. The final test fixtures also isolate both game
and install write roots so synthetic saves cannot reach supplied game data.

This continuation retains the reported cockpit, buried-spawn, walking/radio,
startup, shell-centering, sound and original-menu fixes below. Current checks,
original probe counts and exact remaining limits are indexed in
`docs/research/MERCS_COMPLETION_HANDOFF.md`. MercNet remains unimplemented;
native Mac/Windows and whole-campaign execution are not implied by the Linux
checks. Earlier entries below describe their own historical checkpoints.

## Combat Variables and gameplay regressions — follow-up revision

Restored the original Combat Variables screen, thirteen value controls and
three volume sliders. Actual DOS widget/font execution supplies the layout,
click boundaries, slider preview thresholds and Escape/right-click save rules.
Full 84-byte sound and 23-byte difficulty records preserve unknown fields and
extensions; the mission Audio menu no longer truncates the sound record.
Mission settings, room labels, transition movies and audio gain consumers are
connected. NATIVE render size remains an explicit port extension.
Restored the original DOS and dedicated 3dfx projectile palette particles,
including their different point counts and lifetimes, so PARTICLES controls
real effects in all three profiles. Titanium keeps its separate PID smoke.
Visual random state remains independent of combat; other particle producers
remain documented unfinished work.

Cold startup now returns to the original main menu after MINTRO instead of
loading the previous working checkpoint and its failed debrief. Explicit
Save/Load and normal mission-child returns retain their original routes.
Eighteen checkpoint/intro combinations preserve every saved byte. Continuing
an explicitly loaded failed BET1 report also exposed the original truncated
BET4 equipment suffix: an exact-identity native compatibility rule keeps its
33 complete authored items, refuses altered data and never invents the
fifteen undefined original rows.

Closed reproduced DOS Commando panel seams by synchronizing integer span and
raster projection at shared vertices, including genuinely near-clipped faces.
Accelerated cockpit and world geometry retain separate near clips but now
share a comparable depth-buffer mapping. Original meshes, EYEO and genuine
open panes remain unchanged. Controlled GPU checks and matched rest/stride/
twist views isolate the renderer correction.

Settled buried mobile ground units once at world installation. The reproduced
Thug started outside the original ground selector's vertical search window;
ordinary movement keeps that selector. Roofs, elevated starts, aircraft and
fixed objects are excluded from the native startup adaptation.

Replaced inherited movement sound IDs with executed Mercs mappings. Nearby
footfalls no longer use a ricochet, and gait changes no longer select speech
resources. Correct player footsteps and authored radio messages remain.
PCM instructor speech also keeps its independent Voice gain when Effects is
muted; the previous cross-division could produce a non-finite mixer value.

See `docs/research/MERCS_GAMEPLAY_FOLLOWUP.md` for the exact behavior, original
evidence, regression checks and remaining platform/gameplay limits. Earlier
entries describe their own checkpoints; their open-item statements may be
superseded by this revision.

## Accelerated terrain fog and backdrop ownership — follow-up revision

Fixed the black foreground wedges in accelerated TRA1. The affected terrain
face is valid and textured: the fault was fog evaluated before clipping and
then transported incorrectly across clipped triangles. The accelerated path
now clips at the near plane, computes the original visibility byte at the new
vertices and transports it explicitly for screen-linear interpolation.

The dedicated 3dfx world path applies the original per-vertex height factor as
well as the camera factor. Titanium retains its camera-only world factor and
uses Mercs' actual SKYGND Z multiplier of two, replacing inherited MW2 scaling.

Matched original `tl1skyd`/`tl1star` registration and unlink behavior: a usable
camera-relative backdrop owns those objects, so they are no longer also drawn
in the ordinary world pass. Discovery covers SKYDOM1 and SKYDOMF as well as
SKYDOME, including the seven previously missed authored scenes per archive.

Alternative WTBO detail levels remain separate. No terrain face was hidden,
no replacement texture was synthesized, and the cockpit shape is unchanged.
See `docs/research/MERCS_WORLD_RENDERING_FIXES.md` for original instruction
probes, actual GPU regressions, full-frame checks and remaining limits.

## Cockpit geometry, clipping, lighting and compass — 2026-11-02

Restored representation-specific OBJ classes and the selected head-subtree
cockpit pass. Ordinary body pieces retain world depth; head descendants use
the original 8 cm cockpit near plane. Dynamic visible-part/object storage removes
the inherited 16-part cutoff. The shader's span clipping and physical near
cutoff now agree with that cockpit plane.

Reconstructed the original polygon-plane normal selection and strict facing
test. Kept the original EYEO attachment and approximately 73.74-degree vertical
framing; authored cockpit openings and strut shapes are preserved.

Corrected DOS palette lighting: ambient plus positive light contribution,
mission-specific SKYGND global intensity, and raw quarter-centimetre fog before
material scaling. The compass tape now moves in the original Mercs direction;
DOS and Windows use the same checked whole-degree/Q16 arithmetic, without the
inherited accelerated one-pixel bias.

See `docs/research/MERCS_COCKPIT_FIXES.md` for original-code probes, real-resource
checks, actual shader fixtures, three-profile rendered comparisons and limits.
An all-WTBO upload experiment was rejected after original DOS loading and draw
selection confirmed that flagged records are alternative detail levels. The
renderer retains its first-record policy; the 512-entry cockpit order and
dynamic part storage remain. Accelerated foreground and backdrop defects,
including the existing world/terrain wedge, remain separate unfinished work.

## Original shell presentation, audio and menus — 2026-11-01

Corrected shell scaling and input mapping after the user's Mac screenshots
showed displaced/cropped rooms. Original artwork now composes into one fixed
640x480 target and is copied once to a centered drawable rectangle. Resizing,
fullscreen changes and movie returns rebuild the physical fit; input uses the
same rectangle and rejects letterbox bars. This is a verified Linux correction,
not a claim of native Mac execution or a fix for the separate mission cockpit.

Restored original DATABASE WAV speech, room loops, doors, menu/repair feedback,
spoken boarding refusals, idle samples and line-reveal audio. Decoding retains
8/16-bit PCM meaning and mono/stereo channels through the existing mixer;
embedded room movies also retain signed16 stereo. The DOS oracle covers 122
named executions and all 73 WAVs have independent PCM goldens. Native UI poll
cadence and its separate idle RNG seed remain explicit timing policies.

Replaced steady-state in-game OS alerts with the original dialog sprites,
fonts, button defaults and input rules. Added the original Escape/right-click
menu and wired the main Options button to it. Merc Lords and The First Circuit
use original assets and checked external DOS data. Combat Variables and Cockpit
Controls remain explicitly unfinished. F10 retains the separate port video
and three-edition settings; the native game-folder chooser remains available.

Corrected menu-backed confirmations, Save/New/Quit pending actions, hidden
Save/Load buttons, on-disk slot checks, Save return navigation and the original
description font. Repair departure now retains the correct parent context;
ordinary Save/EXIT recreates a fresh repair view, while loading resumes the
saved parent. Escape opens the original menu instead of discarding repairs.

See `docs/research/MERCS_SHELL_PRESENTATION_FIXES.md` for reproducible checks,
current evidence and remaining limits. Earlier entries below record their own
checkpoint behavior, including shortcuts superseded by this revision.

## Original debrief, careers and repair — 2026-11-01

Connected validated mission returns to the original debrief/aftermath screens,
MEJECT/MDEATH branches, compensation/expenses, automatic authored-candidate
salvage, guarded losses and campaign successors. Original bankruptcy, no-mech
and final rich/poor gates run before settlement. Type1 training chains retain
owned mechs; terminal training completion performs original cleanup and hall
boarding transfers the next authored roster.

Added original DOS save encoding/decoding, fourteen owned/shop/candidate lists,
complete authored initialization and persistent native continuation. Generation
writes preserve the previous save until commit. The working career recovers
pending returns without a second salvage roll or payment. Save/Load uses the
original ten slots, art, editable descriptions and controls; F5 is a native
shortcut. Switching graphics rehydrates resources while preserving the complete
progressed career. Names in current/reference arrays are paired by identity.

Restored the original Repair/Reload screen and transactions: armor/internals,
critical costs, real owned replacements, reservation/rollback, exact-funds
acceptance and the distinct strict Repair All gate. Original body sprites,
condition states, relative text geometry and inventory-dependent colors are used.

Corrected CAR startup/kill/star/alliance producers against both retail engines
and routed native once-only loss events into them. Extended authored CPGN loading
to follow original signed negative ammo counts and optional absent pilot/tech
resources, rather than rejecting valid later contracts. Original debrief glyph
and page-layout checks caught resource-index and authored-section append errors.

Evidence includes original execution/byte comparisons, three-archive controlled
career tests, actual frontend handlers with original-art captures, read-error
recovery, repair/cancel and edition preservation, plus the earlier engine and
mission-return regression. This is a complete source handoff, without game assets
or compiled builds. Full campaign gameplay and native Mac/Windows execution remain
open. See `docs/research/MERCS_CAMPAIGN_INTEGRATION.md`.

## Original mission-return integration — 2026-11-01

Connected simulator exit to complete Mercs CAR214/MSN2516 output, a launch-bound
native packet and the original DOS shell's selective owned-mech import. Added
exact DOS current/reference records, traced startup IDs, original deployment
serialization and preservation across graphics-profile changes. Stock data no
longer overwrites the current mech on every launch.

Corrected selected-star result timing, fresh DOS CAR status, activation/arming
and reset/rearm metadata, relative timeout and state8 failure handling using
executed original routines. Added packet corruption/stale/partial checks and
separate quit-after-publication-failure handling. Original debrief, counters,
financial/salvage settlement and full saved careers remain separate work.

Validation includes original-code goldens,30 controlled real-data cycles,
six profile preservation cases and three real SDL/OpenGL mission children.
See `docs/research/MERCS_MISSION_RETURN_INTEGRATION.md`.

## Interactive first-mission shell — 2026-11-01

Replaced the command-line-only default with native folder selection, remembered
data-folder discovery, actual intro playback, Mech Pilot Registration, original
initial contract and briefing text, briefing movies, and a Launch Mission button.
The shell prepares verified Mercs launch records and opens the native simulation;
the user proceeds entirely through the application menus.

Regular registration uses the original owned Commando and the two fixed initial
contracts. Training reads the original Commando/Jenner/Panther choice list and
requires an explicit Assign action. Added support for the original 58-byte MEK
configuration trailers while preserving existing 50-byte layouts. Original
loadouts, player GPS, actor weapons, and bounded mission steps have focused tests.

Integrated the scoped GBL movie filters and fullscreen presentation choices.
Movie playback owns its audio device, preserves the shared renderer, handles
skip/fullscreen/resize, and restores the shell. Settings saves preserve newer
simulation preferences. Added a per-edition launch lock and an in-memory star
encoder so concurrent shells cannot overwrite each other's launch files.

Added the user's three-choice Game Look selector: DOS, Windows Direct3D, and
3dfx. A change keeps pilot/mission/Training assignment selections and uses the
chosen edition's full archive for the next deployment. The Direct3D option uses
Titanium graphics; 3dfx uses the supplied dedicated disc. Both accelerated
archives now decode their actual palette-based 1.2x textures instead of using
the inherited MW2 packed-texture decoder. Their verified linear/reciprocal fog
paths remain distinct. The full retail/DOS soundtrack is shared by every look.

Added `make app` and a Finder-launchable macOS app wrapper with local SDL/font
bundling. Native macOS/Apple Silicon and Windows runtime validation remains open;
the integrated application is tested on Linux x86_64. This handoff contains an
ordinary source ZIP, not compiled release builds. Full campaign result handling,
save/reload, debrief, salvage, and repair transactions remain later work.

See `docs/research/SHELL_VALIDATION.md` for the actual GUI and fixture checks.

## Source handoffs and shell requirements — 2026-11-01

Recorded the user's hold on compiled build deliveries until the native
Mercenaries shell is ready, and the preference for ordinary extractable source
ZIPs during development. The user explicitly defines the first shell-ready
milestone as an executable that compiles, plays the in-game FMV, opens Mech Pilot
Registration, lets the user pull up missions, and launches a mission. Debrief,
salvage, repair and complete save/reload support follow this first gate.

Inspected the supplied GBL fullscreen movie and optional CRT-filter changes as
the user's explicit video presentation reference. Added a scoped integration
map in `docs/research/GBL_VIDEO_REFERENCE.md`; no GBL runtime code has been
transplanted yet. Recorded the complete retail/DOS soundtrack as the standard
across editions and the delivered MP3 folder naming.

This is a documentation and source-packaging update. Runtime implementation and
the first mission checkpoint's validation results are unchanged; no new build
was produced for this handoff.

## First native mission milestone — 2026-11-01

Created a separate Mercenaries source project from the supplied MW2 v1.0.2
foundation. Added the native mission launcher, Mercs game-folder checks,
configuration namespace, and separate writable edition overlays. Preserved the
original game data and the older ports' settings.

Reconstructed the Mercenaries GPS/star record writer, corrected AI level
normalization, extracted the 66-entry weapon table and equipment IDs, expanded
weapon mounts to fourteen, and implemented shared ammunition pools and the
extreme-cold cooling branch. Added focused tests against original records.

Retained exact DOS/Windows weapon timer differences, Mercs CPIT weapon windows,
startup/critical/weapon sound records, and the 190-command input name table.
Corrected INIT time-phase interpretation and DOS backdrop palette indices.
Restored original MW2-prefixed effect asset names while retaining a separate
MERCS environment/configuration namespace. Disabled the old clan-shell build
targets and kept their source/recipes as historical reference.

Ran the unmodified retail DOS engine with the full supplied BIN/CUE, and launched
the same embedded-player scene in the native program. The reference captures
establish concrete remaining HUD/rendering differences. The campaign, salvage,
and career persistence remain separate required work.

The foundation's release history is preserved in
`docs/mw2-foundation/CHANGELOG.md`; those versions are not Mercenaries releases.
