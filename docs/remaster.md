# Remaster

Turn on **Options → Look → Remaster**, or pass `--set remaster=on` for one run. The default is off. Set `remaster = on` in `settings.conf` to keep it on. See [Playing](playing.md) for the controls and the location of the file.

## What changes

The game decides where an object is, when it appears and what the player can touch. Remaster changes how the host draws it. The disc, collision meshes, level scripts, random numbers, character poses and memory card stay with the game. The console build does not use the new renderer.

- **Models.** The 345 Baku meshes include fruit, feathers, dream plants, butterflies, pines, lookout platforms and breakable geodes. The host matches a model by its name, material and shape. It fits the new mesh to the local bounds and applies the game's transform. A merged mountain contains five lookouts. Their decks are identified by connected triangles so the rest of the mountain can keep its own materials. Pines in the camera's way fade up to Tak's depth in each view. The new ground cover follows the slope and painted light. Its distribution is fixed in the level and independent of the game's random stream.
- **Alchemy.** Five geodes have chunky stone shells with four crystals growing out of each. The lake and rifts use green stone, the mountain uses dark granite and Pandemonium Gates uses slate. Each rock is sculpted in eight pieces. They draw together until impact, then follow the game's individual trajectories and fade. Loose shards, pickups and freestanding crystal veins keep their original models. The host enlarges their textures and preserves the veins' separate transparency maps.
- **Props.** Dream Bobs, cages, masked Woody doors, palisades, barrels, catapults and thorn vines break into pieces. The name, paint and position count distinguish intact models, reused names and parts with different numbering across levels. The masked door has painted bands around the stakes and vertical grain on the face. Its 22 loose pieces keep the same grain when the door breaks. The game still chooses which fragments to draw. Other carvings include the shrine and its elephant posts, four animal totems, rift eyes, teeth and curls, the Nightmare Tower and the Planetarium gondola and projectors. The original shrine eyes and floating symbols can still change with the puzzle. Each prop follows its instance fog setting.
- **Animation.** Each visible part of the catapult, hanging hive, barrel and thrown or cinematic bolas has a joint and a bind offset. The renderer transforms these through the real and intermediate cameras separately. It keeps the entire original rig if any part is missing. The loose bola head also has a new mesh. The twirl built into Tak and the separate model that includes an arm keep their game geometry.
- **Enemies.** The Woody grunt carries a carved spear and has new horns and teeth. The Nightmare Puffer has a ring of thorns and separate upper and lower teeth. The Nightmare Angler has new teeth, horns and eight sets of claws. The 15 Baku meshes from `grunt.js`, `puffer.js` and `angler.js` follow the original joints. The renderer checks the model, rig dimensions and full material counts before replacing any triangles. It keeps matrix loads for the surrounding skin, including the animated mouth and tongue.
- **Curves.** Nearby lit skins get cubic edges in their bind pose. An edge across a joint or a hard crease stays put. On Tak and Lok, rounded finger pads keep their narrow gaps. A second subdivision follows the brows and eyes without moving the original expression controls. The close-up eye model uses circular arcs for the iris and pupil, with shared positions across the two seams. Tak's cape and its shadow have up to 12 mm of extra shoulder clearance, tapering to zero at the clasp and first fold. On the standard Tak rig, two chains of three cloth joints trail the upper body with a slight ripple toward the hem. Only the draw matrices change, separately for the regular and intermediate poses. Gyre Mountain has a separate two-step subdivision of steep snow and rock faces. The camera and sunlight use the same new triangles. Open sector edges, paths and surfaces shared with the ice slide stay fixed. The original texture coordinates and baked colours are interpolated separately across seams.
- **Textures.** The host unpacks selected maps, including images with separate alpha, and makes larger versions with the original palette and new material detail. Selected portraits, panoramas and gauges use the same local enlarger as the main menu logo. Moon Juju's swirls and Tak's cape emblems keep their painted colours without an added weave. The dress gains local contrast along the painted spirals. Moon Juju’s glow layer keeps its original iris without a second catchlight. The lashes keep their separate coverage. A small filter blends the dithered shades on the 16-colour cape before enlargement. Textures have coverage-aware lower mip levels. Two workers paint in the background while playing. They see copies of the input bytes, never game pointers. The cache has a 160 MiB budget. Uploads follow demand in visible pictures so skipping ahead on a tape cannot queue an entire level in one frame.
- **Lighting.** In daylight a WebGPU shader traces parallel sun rays against projected triangles, including off-screen cliffs and trees. A grid narrows the intersections. A 1536 by 1536 tile covers 96 metres and moves in steps with the camera. Foliage admits diffuse light. The game also casts nearby moving silhouettes from bone matrices. Horizon-based screen-space ambient occlusion, contact shadows, reflected light and atmospheric scattering use the view depth. The original painted shade limits the added daylight. *Deep Shadows* sets the occlusion strength.
- **Water and air.** The game's water paths and meshes locate the ripples, caustics, foam and screen-space reflections. Adjacent stretches of river share surface normals so reflections follow the curve of a wave. The two layers of the rapids use the depth of the riverbed to keep their join clear of false shadows. A reflection can only show what the view contains. Waterfall streaks follow the painted width of each curtain. A steep drop ending at a pool raises a small cloud of spray that fades against the rocks. Gusts bend foliage above the roots and turn the leaf normals with the stems. Groups of fireflies blink around reeds, mushroom shelves and dream flowers. The dream sky, reflected stars, pollen, fireflies, sparks and snow follow the level and camera. The player's indicators and menus are drawn after the world passes.

These are shader effects. They require no hardware ray-tracing extension. The depth effects use Aurora's reversed depth buffer. Full-scene path tracing and off-screen water reflections are outside this renderer. Split screen keeps separate cameras and depth regions. At 60 pictures a second the host also records scenery, poses and lights for the intermediate view.

## Art tools

Regular builds embed `assets/scenery.mesh` and `assets/brushes.tiles` with Python's standard library. These files contain the new art. The player's disc supplies the game's own maps at run time.

The scripts in `tools/baku` create the models in Blender through Baku. Each uses `studio.js` to export indexed triangles, normals and vertex colours from the scene. Run them in fresh, dedicated sessions. **Each script clears its working scene.** A set produces the mesh exports, an editable Blender file and a studio render. Of the 356 exports, the packer leaves 11 early alchemy studies in the studio. The 45 exports from `geodes.js` include the five intact rocks and their 40 fragments. A vertex can have a tenth value from 0 to 1 for luminous paint. The packer stores it in the fourth normal byte, leaving the vertex stride at 16 bytes. The totem inlays and tower lenses use this value to keep their colours in shadow without lighting neighbouring surfaces.

The door and arena mask have a point attribute named `Grain`. The first two values map the brush to the whole carving. The third controls its strength and keeps the eyes clear. The exporter puts one triple per vertex in `grain`. The packer stores both coordinates in the spare 16-bit position component and the strength in the colour alpha byte. The game samples the bark and stone tiles with those coordinates. The editable Blender material previews the grain with a wave texture.

Use the Baku 0.6.1 CLI as `ba` and run from the repository root.

```sh
set -eu
art="$PWD/build/art"
mkdir -p "$art"
for script in tools/baku/*.js; do
    setname=$(basename "$script" .js)
    case "$setname" in studio|idol) continue ;; esac
    out="$art/$setname"
    mkdir -p "$out"
    (
        session="jibolba-$setname-$$"
        trap 'ba --session "$session" session.shutdown' EXIT
        ba --session "$session" session.reset
        params=$(python3 -c 'import json, sys; print(json.dumps({"out":sys.argv[1]}))' "$out")
        ba --session "$session" script --root "$out" --module_paths "$PWD/tools/baku" --params "$params" - < "$script"
    )
done
python3 tools/baku/pack.py pack "$art" "$art/scenery.mesh"
```

To repaint the twelve seamless material layers, install NumPy and Pillow in the art environment. Run `python3 tools/brushes.py paint build/art/brushes.tiles build/art/brushes.png`. Inspect the renders and preview before replacing the two files under `assets`. Keep extracted disc data and gameplay captures out of version control.

## Checks

With a configured Aurora build, `cmake --build build/native/opt -j4 --target remaster_test picture_run` builds both checks.

- `python3 tests/test_baku.py` checks the grain data and packed vertex layout with Python alone.
- `build/native/opt/remaster_test` tests prop and fragment selection, matching paint across a break, joint attachment, texture formats, painted colours, alpha filtering, upload pacing, terrain seams, subdivision, cape fit and motion, shadows, river crests, waterfall spray, firefly placement and retained bone loads without a disc or graphics device.
- `python3 tests/aurora/remaster.py` needs the disc and the ST1D1 reference tape. It checks the state log and exact frame bytes across both settings changes and 30 and 60 Hz. Pass a level name such as `ST2RAA` for just that case. `ST1N4` and `d_Pult` cover the catapult and a split-screen view. See `tests/aurora/places.py` for `TAK2_ISO`, `REF` and `BUILD`.
- `JOBS=1 python3 tests/aurora/look.py` checks the existing looks independently. For a manual comparison, run `picture_run` with the same tape, retrace, size and aspect using `--look full` and `--look full,remaster`. Start at the beginning to include the texture uploads.
