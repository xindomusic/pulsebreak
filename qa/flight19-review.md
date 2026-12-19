# Pulsebreak UE · Flight 19

Three attempts from e5c6138. Two independent reviewers examine the same twelve 1440×900 game screens each round using [the fixed rubric](flight19/rubric.txt). A rechecks the prior defects and B has no history. Each area has 20% weight. Keep only a strictly higher mean. A 9 across all areas requires every paired axis to reach 9. Motion, game feel and audio are outside the screenshot score. Runtime timing varies, particularly when shots are harvested.

|Round|Base|Direction|A|B|Mean|Decision|
|---|---|---|---:|---:|---:|---|
|0|e5c6138|New baseline|6.72|6.44|6.58|Baseline|
|1|e5c6138|Kestrel armor and stance|6.90|7.12|7.01|Accepted ac80003|
|2|ac80003|Illustrated menus and Flight score|7.26|7.00|7.13|Accepted 0fed7da|
|3|0fed7da|Breakwater Guardian and combat readability|7.90|7.44|7.67|Accepted 8e19926|

## Evidence

Axes in order are hero, enemies and arena, combat, menus, art direction. Compare each to the definition of 10 in the rubric. [Project research](../docs/ui-9-design-research.md) informed the silhouette, value and color tests. The menu review also used Microsoft's [text display](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/101) and [contrast](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/102) guidance. This is a design review, not a formal accessibility audit.

### Baseline

12/12, [25% grayscale](flight19/baseline/grayscale-sheet.jpg). Bright foot light and overlapping energy rings obscure the player. No new icons. A 6.2 / 6.3 / 6.1 / 8.3 / 6.7. B 5.8 / 6.0 / 5.7 / 8.1 / 6.6. Both see rigid legs, socket hands, shin glare in 09, similar heavy and boss silhouettes, loss of player in effects and behind the boss bar, tiny resonance labels, health bars on 06 and a vertical navigation legend for horizontal results controls.

### Loop 1 · Kestrel

Aim for an unmistakable hero with connected joints. A swept mask, mirrored feather armor, red flight stripes, knuckles, knee forks and extended wing vanes replace the old design. 20/20 meshes imported. Unreal discarded a duplicate triangle on the left knee. Exporter and JSON now deduplicate it, leaving the same 44,347 triangles. Corrected a clipped boot before scoring. The second pass switched pause state early, so frames 07 and 08 come from the first run with identical combat/pause code. Only title camera and title pose changed between runs. [12/12 grayscale](flight19/attempt1/final/grayscale-sheet.jpg) shows a clear idle figure and glare around harvest. No icon changes. A 6.5 / 6.3 / 6.7 / 8.0 / 7.0, B 6.5 / 6.8 / 6.6 / 8.3 / 7.4. Both liked the fins. Debris over 09, redundant feedback in 03, health bars on cards and reference text size remained concerns. Accepted ac80003.

### Loop 2 · Flight

The menu target was consistent hierarchy and legible controls from title through results. A new [Kestrel painting](../unreal/SrcAssets/Flight/Kestrel.png) and [module atlas](../unreal/SrcAssets/Flight/Modules.png) frame live controls. The [built-in imagegen prompts](../tools/flight19/prompts.md) accompany the art. Bars no longer float over the cards and horizontal results choices now use A/D. [12/12 grayscale](flight19/attempt2/grayscale-sheet.jpg) shows a readable title and upgrade comparison. No new combat icons. Harvest glare remained high.

A 7.5 / 6.3 / 6.3 / 9.0 / 7.2, B 6.7 / 5.7 / 7.0 / 8.7 / 6.9. Menus averaged 8.85. The lit progress diamond at zero and low contrast rank label still gave mixed signals. The pylon in 09 covered both feet. In 10 the boss hid the pilot. The ability panel obscured lower threats in 05 and 07. Paintings raised expectations for the still sparse deck. Accepted 0fed7da.

### Soundtrack

Two original instrumentals were generated once through ElevenLabs. First Light uses piano and strings on the title. Cloud Racer adds a breakbeat for combat. [Generation prompts](../tools/flight19/score.py) and [offline preparation](../tools/flight19/prepare.py) document the 40 and 80 second sources. Equal-power overlaps produced loops of 37 and 78.5 seconds. The prepared files measured −20.1 and −19.0 LUFS integrated with true peaks of −7.9 and −7.2 dBTP. Short source excerpts were auditioned. The cooked game uses local audio and needs no API key. Press M for normal, low or muted music. The game remembers this setting outside automatic captures.

### Loop 3 · Breakwater

The target was immediate threat separation with a distinct boss silhouette and physical scale. Breakwater has an inclined turbine eye and four outriggers. Four fan housings, panel fasteners and service lanes give the lift deck identifiable landmarks. The HUD moves action meters to the edge, puts charge feedback beside them and marks facing. Smaller debris and lower glare protect the center of play. The initial capture revealed a mirrored deck number in 03. Corrected its material coordinates and repeated the full set before review.

[12/12 grayscale](flight19/attempt3/final/grayscale-sheet.jpg) at 25% shows distinct walkers and boss, brighter player, a readable charge ring, and clear menu layouts. The effect trail still competes with the hero in 04. Small drops remain harder to pick out in grayscale. The [24 px facing symbol](flight19/attempt3/directions.png) was checked in eight directions with a black and white geometry test. The wedges point unambiguously in isolation. In context, the indicator can get lost in the ring effects. The fixed 05 capture occurs after a Pulse and can miss its peak. Timing and enemy placement vary between runs.

A 7.8 / 7.4 / 7.4 / 9.2 / 7.7, B 7.3 / 6.4 / 7.1 / 8.8 / 7.6. Both reviewers recognized the winged silhouette and clearer combat center. Exhaust still masks the lower legs in 09, and the raised shoulder hides the arm joint. In 10 and 11 the deck rail crosses the HUD and overlapping boss rings make the cyan outline difficult to follow. Both reviewers found the minor walkers boxy and the deck repetitive. The paintings still show much richer surfaces than the geometry. Accepted 8e19926.

## Outcome

Three accepted, zero rejected. The best mean is **7.67/10** at **8e19926**. Only the menu axis reached 9. The reviewers are independent AI assessments, with different fresh reviewers each round. Treat small differences cautiously.

|Area|Baseline|Best checkpoint|Change|
|---|---:|---:|---:|
|Hero|6.00|7.55|+1.55|
|Enemies and arena|6.15|6.90|+0.75|
|Combat legibility|5.90|7.25|+1.35|
|Menus|8.20|9.00|+0.80|
|Art direction|6.65|7.65|+1.00|

The next high-value pass would give smaller enemies distinct shapes and traversal styles, replace repeating floor fixtures with functional hangar machinery and weather the surfaces to match the paintings. Retest when the Guardian overlaps the player at the edge of the deck.

## Verification

The Unreal 5.8 Mac editor game completed all 12 states, including the two boss phases and results. The final capture reported 26 harvests and 10 pulses. The regression suite passed Pulsebreak.Regression.PiercingAndCaptureSave, including repeated contact, pool reuse and personal record protection. Python compilation and shell syntax checks passed. Unreal logged temporary missing material inputs as the editor script rewired the deck shader. The final game capture rendered the corrected 07 and logged no shader compilation failures.

The Development package built with Unreal AutomationTool and passed macOS codesign verification. The cook finished with zero warnings or errors. Build warnings included an engine MetalShaderConverter path and deprecated CompositeFont access. The first packaged demo reached victory with 22 harvests and 11 pulses and exited zero. macOS sandboxing blocked its custom output path. The demo launcher now uses Unreal's default Saved/Shots folder. Both music cues and ten effect mappings loaded. CoreAudio reported a sample-rate query warning. A system audio sample during the second packaged run confirmed audible music, impacts and electronic feedback.

The [second packaged run](flight19/packaged/run-result.txt) reached results and exited zero. All [12 packaged captures](flight19/packaged/grayscale-sheet.jpg) were saved at 1440×900. The [hero](flight19/packaged/09_hero.png), [Guardian](flight19/packaged/10_boss.png), deck and [title](flight19/packaged/01_title.png) are present. The upper rail competes with the boss label here as well. These captures verify the package and do not change the earlier scores.

### Play locally

- Double-click [Play Flight 19](../Play%20Flight%2019.command) to start at the title screen. Press Enter to begin. Move with WASD, dash through orange shots with Space, use E for Pulse and hold F to glide. Press C to switch cameras, Esc to pause and M to cycle music.
- [Watch Flight 19](../Watch%20Flight%2019.command) runs the accelerated demo and exits on its own. The script skips time and applies boss damage. Its victory and frame statistics cannot establish human playability or difficulty.
- To recreate the local package from the included Unreal content on this Mac, run `zsh tools/flight19/package.sh`. This needs Unreal 5.8 and Xcode with the Metal toolchain. No audio regeneration is needed.
- The original [First Light](../docs/audio/flight19/first_light.mp3) and [Cloud Racer](../docs/audio/flight19/cloud_racer.mp3) sources are included for listening. For another mix, copy the MP3s to `build/flight19-audio/` and run `tools/flight19/prepare.py` using Python with NumPy and FFmpeg installed.
