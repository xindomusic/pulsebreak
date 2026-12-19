# Pulsebreak Skybound • five-pass review

User target 9/10. The starting sound rating from the player was 4/10. The independent ratings below are review estimates with different criteria. They cannot substitute for the player's rating.

## Method

Each pass starts from the strongest accepted version. The six axes, in order, are level progression, machine design, world and lighting, action clarity, combat audio and music. All have equal weight. A returned to reassess previous defects. B was a different reviewer each time. Each saw four sheets of 16 fixed shots in total and heard the entire recorded stereo mix. Keep only a strict improvement in the unrounded mean of 12 scores. See [review instructions](sky22/rubric.txt).

For a 10, destinations would have unmistakable architecture, traversal and encounters even without labels. Every machine would communicate its role, construction and articulation both in close-up and at play scale. The surroundings would show orbital depth, surface variation and motivated lighting. Threats, pickups and objectives would stay distinct even at peak effects density. Every shot, impact and flight transition would sound physical, located and varied. The score would carry a recognizable theme through contrasting scenes and land the resolution without masking play cues.

| Pass | Base | Direction | A | B | Mean | Decision |
|---|---|---|---|---|---|---|
| [0](sky22/base/) | 61dbc25 | Arena baseline | 6.15 | 5.48 | 5.82 | Reference |
| [1](sky22/route/) | 61dbc25 | Relay campaign, gates, upgrades and banking | 6.62 | 6.12 | 6.37 | Keep 5bacf03 |
| [2](sky22/worlds/) | 5bacf03 | Three decks, orbital vista, shutter cover | 7.13 | 7.15 | 7.14 | Keep 2dbd1b9 |
| [3](sky22/models/) | 2dbd1b9 | C++ hard-surface assemblies and attack facing | 7.33 | 7.22 | 7.28 | Keep e329ca0 |
| [4](sky22/score/) | e329ca0 | Three orchestral cues, in-game crossfades | 7.65 | 7.45 | 7.55 | Keep 690c5f8 |
| [5](sky22/final/) | 690c5f8 | Spatial combat mix and distinct flight cues | 7.93 | 7.62 | 7.78 | Keep dca5777 |

| Pass | A by axis | B by axis |
|---|---|---|
| 0 | 3.8 / 6.9 / 5.6 / 7.8 / 7.0 / 5.8 | 3.5 / 6.5 / 4.5 / 7.5 / 6.0 / 4.9 |
| 1 | 6.7 / 6.9 / 5.6 / 7.7 / 7.0 / 5.8 | 6.0 / 6.6 / 5.5 / 7.1 / 6.7 / 4.8 |
| 2 | 7.9 / 6.9 / 7.0 / 8.2 / 7.0 / 5.8 | 7.9 / 7.2 / 6.9 / 8.0 / 7.1 / 5.8 |
| 3 | 7.9 / 8.0 / 7.0 / 8.3 / 7.0 / 5.8 | 7.3 / 8.0 / 6.7 / 8.1 / 7.3 / 5.9 |
| 4 | 7.9 / 8.0 / 7.0 / 8.3 / 7.0 / 7.7 | 7.2 / 7.6 / 6.7 / 8.0 / 7.5 / 7.7 |
| 5 | 7.9 / 8.0 / 7.0 / 8.5 / 8.2 / 8.0 | 7.6 / 7.8 / 6.6 / 8.2 / 8.0 / 7.5 |

**Best checkpoint dca5777 scored 7.78/10 after five attempts. Zero rejections.** The 9/10 target remains unmet. Mean audio ratings ended at 8.10 for combat and 7.75 for music. Reviewers still heard repeated launch sweeps and some overlapping blasts. The main visual limits were repeated level structures, little orbital depth in the overhead view, and simplified armor surfaces.

## Findings

- Baseline played entirely on deck 07, with no onward route. Pass 1 restored flight, checkpoint choices, progression and a way to leave with the score. Both reviewers still saw the same deck.
- Pass 2 gave the runway, foundry and reactor different patterns, light and framing. Shots now hit shutters. The Guardian hint cleared, but lightning during Stormbreak obscured the pilot.
- Pass 3 added procedural machine parts to the existing rig and six enemy classes. Frontal blocking now follows the visible facing. Local impact rings stay visible during the pulse. Reviewers still found smooth armor and a repetitive perimeter.
- Pass 4 established the piano, flight and boss themes. Both listeners heard the new arc but reported that the old laser and whine obscured the climax.
- Pass 5 cut, layered and mixed 15 source effects into 19 cues plus six directional variants. Distance attenuates impacts and enemy fire, the carbine alternates breech samples, and the exit latch replaces a duplicate fanfare. The dash hint clears there.

## Capture limitations

Each check.jpg shows the 16-shot grayscale sheet at quarter scale. Before scoring, the initial framing was widened and the center announcement moved out of the relay path. Checked for readable silhouettes, objective labels, sector framing and checkpoint layout. The ring can still sit close to the hull meter and effect labels crowd together during bursts. No new icon family. All sets retained the wide and close cameras and the same timing. Enemy motion, impact timing and particles can vary slightly. Motion and feel are unscored.

SkyReview stages positions, encounters, relay counts, damage, exit and boss defeat for comparison. The baseline has no sectors, so its corresponding shots remain in Classic. SkyPilot separately drives traversal, combat and banking using the real game rules, including automated aiming. It can heal when critically low and logs each assist. These runs do not establish difficulty across every seed or human playability. No human rating is implied.

## Reproduction

Run `zsh tools/sky22/review.sh sample` on the configured UE 5.8 Mac. The stereo PCM and source screenshots are under build/sky22/sample. The compressed sheets and sound are under qa/sky22/sample. The harness requires Python with NumPy, Pillow and ffmpeg. The cooked Mac package uses `zsh tools/sky22/package.sh`. The project cooks all assets.

The approved ElevenLabs generation yielded 3 instrumental tracks and 15 effects. Source MP3s are archived under docs/audio/sky22. Use `python3 tools/sky22/prepare.py` and the Unreal PythonScript commandlet with tools/sky22/import_audio.py to regenerate from those takes offline. The separate score.py contains the prompts. Its generation flag spends credits. The included game needs no API key or service.

## Packaged verification

The Mac Development build at dca5777 completed and passed deep, strict codesign verification. Both Pulsebreak.Regression tests passed, including generated route invariants on three seeds across 250 levels each and the existing piercing and save test. The automated playthrough in the packaged build reached sector four, captured 12 relays, scored 45 kills, reached four checkpoints, banked successfully and logged zero assists. Classic Arena reached its timed combat HUD in a separate smoke test. The existing Orbit app was left in place.

[Packaged captures](sky22/packaged/) include all 16 shots and a 25.43-second stereo recording at 48 kHz with a peak of −8.30 dBFS. The game reported all 25 effects and three tracks loaded. Unreal logged the same CoreAudio device sample-rate query warning as the prior Orbit build. The stereo mixer initialized and its recording was audible. Physical speaker output was not independently measured. Run `zsh tools/sky22/test_package.sh` after packaging to repeat the checks.
