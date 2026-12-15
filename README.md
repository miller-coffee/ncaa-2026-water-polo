# NCAA 2026 Water Polo

A Windows water polo game built in Unreal Engine 5.9. Take one of 16 college teams through a knockout tournament, play couch co-op, or face a friend in local versus. The game switches from an overhead broadcast view to a slow-motion, over-the-shoulder shot. Draw the keeper toward one post, then flick your aim across the goal.

[Download the 48-second trailer](https://github.com/miller-coffee/ncaa-2026-water-polo/releases/download/v0.1.0/WaterPoloTrailer.mp4) · [Controls](#first-match) · [Tournament rules](#tournament-and-rules) · [Asset credits](#assets-and-limits)

![The arena, crowd, match ball and goal in the Windows build](Docs/ArenaPreview.png)

This independent fan project has no affiliation with the NCAA or the schools depicted. Team ratings and tournament seeding are gameplay choices.

## Play on Windows

[Download the Windows x64 game](https://github.com/miller-coffee/ncaa-2026-water-polo/releases/latest) from the latest release. Choose the ZIP ending in **Windows-x64.zip**, extract it fully, and open **WaterPolo.exe**. Keep both folders next to the executable. The game runs offline without installing Unreal Engine.

Press A or Enter to skip the opening trailer. For local co-op or versus, press Menu on the second controller to join. The ZIP includes controls in PLAY.txt and the Visual C++ runtime installer in `Engine/Extras/Redist/en-us`.

![Swimmer celebrations, both referee signals and the crowd in the game](Docs/RosterPreview.png)

## Build on Windows

The repository includes the Unreal project, source, Blender files, game assets and tests. Install Unreal Engine 5.9 with Windows support and the [C++ prerequisites](#development). Blender is only needed to edit the models.

1. Clone the repository and open PowerShell in the project root.
2. Optionally run `.\Tools\GetTrailer.ps1` to install the 1080p opening video from the release. The script checks its SHA-256 hash. Without the video the game opens directly on the title screen.
3. Set the engine path below to your installation. Run these commands to build and package the game.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$project = (Resolve-Path .\WaterPolo.uproject).Path
& "$engine\Build\BatchFiles\Build.bat" WaterPoloEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE) { throw 'Editor build failed' }
& "$engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -noP4 -unattended -platform=Win64 -clientconfig=Development -build -cook -stage -pak -prereqs -map=/Engine/Maps/Entry "-stagingdirectory=$PWD\Builds"
if ($LASTEXITCODE) { throw 'Packaging failed' }
.\Builds\Windows\WaterPolo.exe
```

Keep the Windows folder together. The game runs offline. To work in the editor, open `WaterPolo.uproject` after the editor build. To test gameplay without Unreal, run `.\Tests\Check.cmd` with the Visual Studio C++ tools installed.

The 48-second trailer plays once on launch. Press **A** on either Xbox controller or **Enter** on the keyboard to skip to the title screen. Release the button and press it again to select a menu item. Use `-NoIntro` to launch directly into the menu.

The game reads `Content/League/WaterPoloTrailer.mp4` from the existing loose content directory. Tools/MakeTrailer.ps1 refreshes both the project and packaged copies after checking the export. The development build accepts `-IntroCheck` and `-IntroSkipCheck` to test playback and a held A press. These modes capture frames under Saved and exit after the title screen appears.

## Tournament arena

[Art/Arena.blend](Art/Arena.blend) contains the hall, one master cage and a linked opposite cage, the competition ball, 48 spectator models and linked seat placements. Distances use metres with +X toward the home attacking end. The water, officials, swimmers, clocks and animated net response are supplied at runtime. The spectators share rest and Cheer shapes. The game sets the shirt colour and timing at each seat. Keep the master mesh KitIndex, Surface UVs, Finish and Pigment attributes. Apply geometry changes in mesh edit mode on the masters. The western cage uses a 180° rotation at runtime. The exporter reads seat positions, Z rotation, uniform scale, Shirt and Shade.

After editing the Blender file, save it and run the following in PowerShell from the project root. Restart the game to reload the new cache.

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b Art/Arena.blend --python-exit-code 1 --python Tools/ExportArena.py
python Tests/ArenaChecks.py
Copy-Item Content/League/Arena.bin Builds/Windows/WaterPolo/Content/League/ -Force
```

Tools/VenuePrint.py generates Circuit.png, Current.png and Grip.png using NumPy, Pillow and Windows fonts. Tools/MakeArena.py regenerates and **overwrites** the Blender file from these images and the existing MPFB head sources in Intermediate/research. Tools/VenueMaterials.py is the Unreal Python commandlet script for Tools/AssetPrep.uproject. After rebuilding materials, copy the Circuit, Current, Grip, EndStand, VenueFinish and MatchRubber assets from Tools/Content into Content and recook. The crowd uses the existing Swimmerdiffuse skin map. The game keeps the original simple venue as a fallback when the new cache is missing.

Run the packaged game with `-ArenaCheck -RenderOffscreen -windowed -ResX=1440 -ResY=810 -unattended` for 12 stills under WaterPolo/Saved/Venue, or substitute `-ArenaStudy` for the full 360-frame tour. These modes share filenames. The normal match uses the simulation's clock, shot clock, period and team scores.

## Swimmers and officials

All 16 teams use the same Blender motion library. Each school and cap slot has a persistent generated face and build. These are original character designs. Roster names and cap numbers are independent of facial appearance. The first school's fourth slot is the reference sculpt. Choose **Shooting practice** to see a close view.

Four.cpp evaluates the 14 swimmers independently. Both levels of detail use the same animation, water contacts and ball attachment. Cast.bin supplies the face basis, the full and reduced triangle sets, and curved numerals for both sides of each cap. Officials.inl reuses face, eye, arm and hand geometry from this export, with two male profiles, separate hair and uniforms, and procedural arm animation for the whistle and flag.

Run the Windows build with `-CastCheck -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -unattended` for 14 goal portraits, five frames of each referee making an exclusion call and a crowd view. Look for Cast00.png through Cast24.png in WaterPolo/Saved. Add `-AllSchools` to this command to capture School000.png through School111.png in team and lineup order instead.

Open [Art/Four.blend](Art/Four.blend) in Blender 5.3 to edit the packed model and 54-bone animation. The markers start at frames 1 (tread), 35 (crawl), 87 (possession), 121 (load), 138 (shot), 158 (pass), 174 (block), 188 (celebrate), 384 (appeal) and 478 (aiming hold). The paired Raise and Reach shape keys coordinate the shoulder, chest and back. Each Hinge bone orients the lower end of the upper arm to the elbow plane. The Ulna bends in this plane and the distal forearm turns with the wrist. The Axilla bones let the underarms slide along the ribs as the shoulders elevate. These helpers bake into the posed mesh and keep the 18 runtime joints. Run Tests/FourRig.py from Blender with Art/Four.blend open to verify the elbow axes and shoulder motion across all clips. The celebration has 193 samples at 30 fps. Call opens the jaw and JawArc corrects its path around the hinge. The upper teeth stay fixed to the skull. Stretch, Seal, Sneer, Dimple, Chin and Tongue layer with the smile, cheek lift, eye movement and blink. The cheek tension curve in the Blender skin material previews the animated relief. The cap trim mesh carries the lash lines, corneas, dental arches and tongue. Each cup has two rows of recessed vents. Negative UV0.x values on team-colour geometry encode their shading. The webbing follows Call and JawArc, with separate TieLeft and TieRight keys for motion at the loose ends. The game supplies the ball. Keep the armature, clip map, mesh attributes and cap trim vertex ordering intact when editing. The base mesh and skin use the CC0 MPFB and Aksel resources credited below.

After saving the Blender file, run these commands from the project directory in PowerShell. The test uses Python with NumPy.

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background Art/Four.blend --python-exit-code 1 --python Tools/ExportFour.py
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background Art/Four.blend --python-exit-code 1 --python Tools/ExportCast.py
python Tests/FourChecks.py
python Tests/CastChecks.py
Copy-Item Content/League/Four.bin,Content/League/Cast.bin Builds/Windows/WaterPolo/Content/League/ -Force
```

Restart the game after copying. Source/WaterPolo/Four.cpp reads the WPF4 and WPC3 caches. Export both from the same Blender file to keep the vertex order in sync. Each sample stores eight contact points, 18 joint frames, two expression values and the posed mesh. Transitions rotate the limbs around their joints using up to four weights per vertex. The right wrist passes through a sculling orientation between possession and crawl. If the cache is missing, the game falls back to the standard swimmer. Tools/MakeFour.py regenerates and overwrites the Blender source from local Intermediate/research assets. It is unnecessary for normal edits or exports.

### Goal celebration

The first angle frames the rising fist. From 1.46 to 3.79 seconds the camera follows the animated eye line with a 30-degree field of view. The final angle pulls back to show the player turning toward teammates. The key, rim, fill and depth of field changes apply during every scorer’s goal celebration. The game restores the regular match lighting at the next cut.

For an offscreen review, run the game executable with `-FourFaces -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended`. This writes 18 portraits under WaterPolo/Saved. The numeric suffix gives the time in frames at 30 fps from the goal. The longer `-FourStudy` capture includes the approach, shot and goal. Tests/FourChecks.py checks eye closure and motion, head-local camera focus, dental width, arch depth, upper and lower tooth motion, tongue travel, expression continuity, tie travel, ear guard fit, the chest UVs and elbow surface stability in the exported performance.

### Skin and facial detail

The packed Blender material and the cooked Unreal FourSkin material use the same microdetail map. Tools/FourSurface.py generates Art/FourSurface.png with NumPy. Red and green encode tangent slopes, blue stores roughness and alpha adds pigment variation. Run Tools/FourComplexion.py with NumPy to regenerate Art/FourComplexion.png and Art/FourChest.png. The second UV set lays the map across the whole face so both sides have independent pigment and stubble. The green channel controls how the folds respond to expression. The second UV tile below the face carries the chest hair, so the strands stay on the moving skin. The Unreal material varies subsurface colour and opacity across the lids, nose, lips and cheeks. Refresh packed maps in Blender if editing the textures. Run Tools/FaceBuild.py with the Unreal Python commandlet in Tools/AssetPrep.uproject to run FourSkin.py and FourDetail.py. Copy FourSkin.uasset, FourSurface.uasset, FourComplexion.uasset, FourChest.uasset and FourDetail.uasset from Tools/Content to Content before cooking. The exporter stores iris coordinates in UV0 and encodes the material response in negative surface tags. Four.cpp maps these to vertex alpha. Rebuild the shader with the AssetPrep project, copy it into Content and recook when changing the material. The fallback models use Dermis and WetSkin.

## First match

Connect Xbox controllers before playing. Use the D-pad to navigate, A to select, and B to return. Press X on the home screen to toggle the menu music, *Stadium to Lobby*. Select Solo, Couch co-op, Local versus or Shooting practice. For two people, press Menu on the second pad, use its left/right buttons to choose a side, and press A on P1. P2 chooses the away school in versus. In solo and co-op, change Quick Match to Tournament to enter the bracket. Starting a new bracket replaces the previous one.

Swim toward midfield and hold RB for the opening sprint. Your team attacks to the right as P1. Steer with the left stick. The right stick picks a receiver. A makes a dry pass or attempts a steal. Y leads a swimmer or raises an arm on defense. Tap LB to change swimmers, or aim with the right stick and press LB. Off-ball selections last for the possession. The other human keeps their swimmer.

Swim with the ball to dribble it on the surface. Slow down to gather it. The default attack lines up in two rows of three. Teammates rotate to fill space as the carrier drives. The broadcast camera follows the ball with a small dead zone.

Hold RT for the shoulder view. Aim at a post with the right stick long enough to draw the AI keeper across. Flick toward the other post just before releasing RT as the white line crosses the green zone. Switching early lets the keeper recover. A human keeper stays under manual control. The game runs at 26% speed during windup and flight. The camera tracks the ball until it scores, hits the frame, goes out, is blocked or saved, or becomes a loose ball. Press B to cancel. Timing assist widens the window. The second player can still swim and contest. The Menu button pauses. Press X on the pause menu to toggle both commentary voices. Your choice lasts for the session.

Goal celebrations run 6.4 seconds. Press A to skip to the restart. Both teams line up on their own side of halfway, with goalkeepers at their goals. The conceding team gets the ball and the clocks stay stopped for a 2.4-second lineup until the whistle. Shooting practice returns to the practice spot. The restart follows the own-half and whistle provisions in [NCAA Rule 5-25](https://ncaaorg.s3.amazonaws.com/championships/sports/waterpolo/rules/PRXWP_RulesBook.pdf#page=44). The lineup spacing, timing and automatic return to live play are game choices.

In the overhead view, teal labels identify the home team and white labels identify the away team. The lines point to active swimmers. P1 and P2 mark human control, A marks the pass target, and the bar shows stamina. The position codes are GK (goalkeeper), ATT (attacker), CTR (center), DEF (defender), DR (driver), UT (utility), W (wing) and PT (point). A missing position uses the lineup slot. During the shot, the shooter and keeper move to the top right of the HUD.

Press X on team selection to view roster cards. Left and right cycle through schools, up and down turn pages, and B returns to team selection. The lineup uses names from these rosters. Positional slots use the first exact numeric cap from 1 through 7, with the first matching goalkeeper when a school lists several. The three missing slots use USC caps 8 and 9 and Santa Clara cap 8. This is a seven-player selection for gameplay. It does not claim to represent official starters. The in-game models are generic.

| D-pad | Attack | Defense |
| --- | --- | --- |
| Up | Drive | Exchange assignments |
| Right | Pick and roll | Press |
| Left | Clear out | Drop |
| Down | Reset | Reset |

Keyboard fallback for P1 uses arrows and Enter in menus, X for music, rosters or early restarts, Backspace to return, WASD to swim, Shift to sprint, IJKL to aim, E and R for A and Y, Tab for LB, Space for RT, Q to cancel and P to pause.

## Tournament and rules

The field uses the [December 9 CWPA poll](https://collegiatewaterpolo.org/polls/2026-mens-varsity-polls-week-15-december-9-final/) with ties in table order. Ratings are gameplay estimates. Edit Content/League/teams.csv in the source or WaterPolo/Content/League/teams.csv inside the Windows build. Preserve the 16 rows in seed order. Autosaves live under WaterPolo/Saved/SaveGames in the development build.

This prototype draws on the [NCAA rules](https://www.ncaa.org/championships/playing-rules/water-polo-playing-rules/). Choose one, two or eight minutes per quarter. It models a 30-second possession clock, 20-second exclusions, simplified five-meter penalties, two overtime periods capped at three minutes each and sudden victory. It compresses stoppages, resets formations after out-of-bounds calls and uses fixed attacking ends. Tournament results for other teams use rating-weighted simulation.

### Defending and restarting

Stay between your opponent and the goal. Contest with Y and reserve A for a close reach at an exposed ball. Misses can draw an ordinary foul. Reaching or pressing into a swimmer from behind at contact range brings a 20-second exclusion. Stopping a clear chance inside six meters from behind instead awards a five-meter penalty. Simply trailing the carrier is legal.

The whistle freezes play and the clocks for three seconds while defenders retreat. Either attacking player can tap X to cut the wait short and allow immediate pressure on a free throw. Two officials follow play along opposite decks. The cutaway shows the call and the offender's reaction. The score graphic identifies the listed player, school, cap and event for both goals and fouls.

The [NCAA rules book](https://ncaaorg.s3.amazonaws.com/championships/sports/waterpolo/rules/PRXWP_RulesBook.pdf) distinguishes holding, sinking or pulling back a player without the ball (Rule 7-7) from denying an open chance from behind inside six meters (Rule 8-9). A play on the ball alone can be legal. The game treats a close rear challenge as contact. The three-second timer and red flag for a kickout are gameplay and broadcast choices. Reentry, offside, free throws, corners, substitutions, personal foul limits, timeouts and referee decisions are simplified or omitted.

## Development

Use Unreal Engine 5.9, Visual Studio 2026 C++ Build Tools with MSVC 14.50, Windows SDK 10.0.26100.0 and .NET Framework 4.8 SDK. The generated materials are included. Tools/Materials.py is their source. Tests/Check.cmd compiles the independent simulation and menu checks. One test supplies final scores to verify each route through the bracket. A separate test plays four complete matches using scripted controller input with one-minute quarters. The development executable accepts -PoloCheck -RenderOffscreen to capture menu and gameplay frames under Saved and then exit.

Run the development executable with -WakeStudy -RenderOffscreen -windowed -ResX=1280 -ResY=720 to capture a fixed 30 fps sequence with a turn, sprint and stop in Saved/Wake. Tests/Check.cmd also exercises wave travel, decay, pausing, ball impacts and a sprint at 30, 60 and 120 simulated frames per second.

Use -ShotProfile -RenderOffscreen -windowed -ResX=1600 -ResY=900 -NoVSync to exercise shooting five times with 14 players. Each ShotPerf log entry gives frame number, frame duration in ms, pool rendering CPU time in ms and camera blend. Frames 28–52 of each 90-frame cycle cover entry, using zero-based frame numbers. Discard the first cycle to exclude warm-up.

Run with -ShotStudy -RenderOffscreen to capture 353 frames of the two-player keeper fake and restart in Saved/Shots. The MP4 uses a separate mix of game sounds and the logged commentary cues.

Run with -BroadcastStudy -RenderOffscreen to record a scripted possession, call, goal and restart at 30 simulated frames per second. Saved/Broadcast holds the frames. The log tracks which commentary cues played. The preview uses the event timeline and a separate mix of the game sounds.

The development build uses direct Windows XInput. Tests use scripted input. The launch option -PoloRosterCheck -RenderOffscreen cycles through the gallery and reports decoded images in the log.

## Assets and limits

The pool uses [Unreal Single Layer Water](https://dev.epicgames.com/documentation/unreal-engine/single-layer-water-shading-model-in-unreal-engine) over a separate 2.32 m deep tiled basin. The shader models transmission, absorption, reflections and refraction. The floor has animated caustics. Hands, elbows, feet, body displacement and ball impacts drive a persistent 324 × 240 cell height field. The solver steps at 60 Hz, interpolates the moving contact points, and reflects some wave energy at the pool walls. Crests, foam, refraction and short-lived spray respond to each stroke. The water is a visual simulation. Swimmer speed and ball physics still use the match simulation's flat waterline.

The field players use original faces. The WPR2 rig baked by Tools/BakeAthlete.py includes facial muscle weights, shoulder weights and a closed fist pose built from the finger joints. The game animates the jaw, lip corners, cheeks, eyelids, eyebrows and gaze in response to exertion, shooting, fouls and celebrations. In head-up crawl the neck bends in a continuous arc from the shoulders into a rigid head, keeping the swimmer's eyes above water. Their full-body meshes combine [MPFB joint weights](https://static.makehumancommunity.org/mpfb/developer/rigging_and_posing.html) with procedural spine roll, shoulder and elbow motion, kick cycles and sculling. The stroke reference is the [CWPA aquatics manual](https://collegiatewaterpolo.org/wp-content/uploads/2023/05/Snyder-water-polo-book.pdf). [3D Swimming Reconstruction](https://github.com/adrien-bdl/3D-Swimming-Reconstruction) and the [motion studies](https://github.com/htlin222/walk-cycle-animation) were visual references for the high-elbow catch and throwing sequence. An 18-pose cycle controls the elbow and forearm during entry, catch, pull, push and recovery. A six-beat kick, shoulder reach and delayed hip roll follow the stroke phase. The game drives trunk rotation and throwing follow-through procedurally. Motion is generated in the game and can still show clipping in close contact. The crowds are stylized.

Each school supplies seven published heights to size its generic swimmers. The selection favors the corresponding cap and draws another measured field player when a cap is missing. All 112 slots use listed heights. No demographic estimates are used. Where weight is published, it also informs body width. The dimensions are visual and do not increase a player's scoring or interception radius. The final two columns in Content/League/roster.tsv contain height in centimeters and weight in kilograms, with blank values for unknown measurements. The gallery shows listed heights in feet and inches.

* Content/League/roster.tsv lists names, roster sources and photo URLs. School headshots are excluded from this repository. The gallery shows names, roles, and heights with a placeholder for each missing photo.
* Content/League/Freestyle.bin contains five close-range builds and a shared distant mesh derived from the [MakeHuman MPFB base mesh, targets and weights](https://github.com/makehumancommunity/mpfb2/tree/master/src/mpfb/data), CC0. The original data credits Data Collection AB, Joel Palmius and Jonas Hauquier.
* Mindfront's [Aksel skin from the MakeHuman skins02 pack](https://static.makehumancommunity.org/assets/assetpacks/skins02.html) provides the CC0 diffuse, normal and specular textures for the Dermis material. The cooked game includes the required assets. Tools/Aquatics.py and Tools/BakeAthlete.py are the material and mesh builders. Rebuilding the game from the Unreal project uses the supplied assets directly.
* Both commentary voices use [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) via [Kokoro ONNX](https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.1). The game reads 726 pre-rendered cues from Content/League/Audio/Booth.bin. Captions and audio use the team and cap in Content/League/lineup.tsv. Calls combine surnames with phrases as needed. Pronunciations are approximate. The game never needs a speech service.
* Tools/Commentary.ps1 optionally regenerates the lineup and voice bank. In Intermediate/Voices it expects kokoro-v1.0.onnx and voices-v1.0.bin from the above release, config.json from hexgrad/Kokoro-82M and onnxruntime_c_api.h from Microsoft ONNX Runtime v1.17.3. The renderer uses the PC's Windows ONNX Runtime. If you edit pronunciations in Tools/Booth.py, move the affected .f32 files out of Intermediate/Voices/cache before rendering again.
* [Recording credits](Content/League/Audio/Sources.txt) list the CC0 Freesound sources. The game mixes these with synthesized whistle and ball-release sounds. The stadium ambience, splashes, shouts and reactions play offline. The menu uses the full supplied song *Stadium to Lobby* by melancholicgeneration694. Tools/Score.py generates the interface sounds and the archived *Breakwater* theme.

## Trailer production

The trailer uses HUD-free, scripted footage from the packaged game and a separate mix of the last 48 seconds of *Stadium to Lobby*, game effects and original percussion. Tools/TrailerCuts.txt contains cut times in the source song. A, F and P select the ArenaStudy, FourStudy and TrailerStudy takes. Tools/Trailer.cs composites the graphics and Tools/TrailerMix.py mixes the soundtrack. Run Tools/MakeTrailer.ps1 from the project folder to rebuild the video using existing takes. Add -Capture to recapture all three takes at 1080p. This overwrites the previous take frames and trailer. Rendering uses Python with NumPy, the .NET Framework compiler, and FFmpeg with Intel Quick Sync. Adjust the executable paths in the script for your PC.

To regenerate the menu audio from the original MP3, run `ffmpeg -i "Stadium to Lobby.mp3" -map 0:a:0 -ar 48000 -ac 2 -f s16le Content/League/Audio/StadiumToLobby.pcm` and copy the PCM into the matching League/Audio folder in the Windows build.
