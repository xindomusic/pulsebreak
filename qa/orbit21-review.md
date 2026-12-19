# Pulsebreak · Orbit 21

[Compare the overhead camera before and after](orbit21/comparison.mp4) with the final stereo game recording. The left side uses Motion 20 gameplay and the overhead review route at a5c037d. Both sides use the same scripted inputs. The comparison uses the actual intervals between samples, so capture stalls and random variations in enemy timing can shift events slightly.

## Method

I used the three-pass format of [Motion 20](motion20-review.md) and the [Orbit rubric](orbit21/rubric.txt) already in this branch. Each run takes 138 screenshots at a nominal 12 Hz in a 960 × 600 window and records the stereo master. The scenario taps F, holds F while turning, then stages a gunner, a Guardian sweep and both destructions. The kills use scripted damage. Each review uses five sheets of twenty frames. The ray sheet samples every second frame. I checked the 25% grayscale sheets for contrast between the mech, ground ring and enemies against the deck. No new icons were introduced.

Two AI reviewers scored six equally weighted criteria using the sheets and stereo audio. A revisited earlier defects and B viewed each run independently. The final A reviewer received the prior defect list after a session restart. Scores measure the sampled poses, effects and sound. Controller feel, frame pacing and the motion between samples remain unscored. Only a higher mean across the twelve ratings qualified for a new checkpoint. Scores below are rounded for display.

|Pass|Base|Direction|A|B|Mean|Decision|
|---|---|---|---:|---:|---:|---|
|0|a5c037d|[Overhead baseline](orbit21/baseline/review.mp4)|5.17|5.52|5.34|Baseline|
|1|a5c037d|[Powered lift and banking](orbit21/lift/review.mp4)|6.32|7.33|6.83|Accepted 1bc0466|
|2|1bc0466|[Weapon contact and blast lighting](orbit21/combat/review.mp4)|6.90|7.72|7.31|Accepted 615cf88|
|3|615cf88|[Stereo flight and combat mix](orbit21/final/review.mp4)|8.37|7.83|8.10|Accepted 7a87e4e|

## Scores and observations

|Run|Reviewer|Height|Flight|Rays|Battle effects|Action sounds|Mix|
|---|---|---:|---:|---:|---:|---:|---:|
|Baseline|A|4.4|4.8|5.8|6.5|5.0|4.5|
|Baseline|B|4.4|5.1|5.9|6.5|5.7|5.5|
|Lift|A|8.2|7.9|5.8|6.5|5.0|4.5|
|Lift|B|8.2|8.3|7.0|7.6|6.5|6.4|
|Combat|A|8.2|7.9|8.1|7.5|5.2|4.5|
|Combat|B|8.0|8.4|8.2|8.1|6.9|6.7|
|Final|A|8.5|8.6|8.6|8.5|8.1|7.9|
|Final|B|8.1|8.3|8.1|7.9|7.6|7.0|
|Final|Mean|8.30|8.45|8.35|8.20|7.85|7.45|

**Baseline.** The [feet overlap the landing ring](orbit21/baseline/check.jpg) near both 2.24 m peaks. The walker warning looks like a bolt through the player. Both reviewers heard little difference between launch and glide, with a prominent beat throughout.

**Lift.** I resumed the uncommitted flight work. The early camera framing let the rifle cross the timer. The [repeated capture](orbit21/lift/check.jpg) keeps the mech and the deck marker visible through the turn. Camera lift, banking, twin jets and the altitude line separate the two maneuvers. The cast shadow leaves the frame at the apex and the legs show little compression on landing.

**Combat.** The [gunner sequence](orbit21/combat/break.jpg) distinguishes the directional warning, orange projectile and cyan return fire. The carbine fires from its modeled muzzle. A swept hit check includes hull height to keep descending shots from registering in midair above the target. Flashes, deck light and larger fragments preserve more of the silhouette in the [blast](orbit21/combat/check.jpg). The [pylon contact](orbit21/combat/ray.jpg) is brief and the projected danger lane can diverge from the elevated beam.

**Sound.** Seven [synthesized cues](../tools/orbit21/sound.py) add pressure at takeoff, a bank-sensitive turbine, a descent rush, carbine discharge, metal impact, sustained beam and delayed boss detonation. The soundtrack dips during flight, the sweep and victory. Music off and low retain their separate gain settings. Both reviewers heard a stronger climax. Repeated shots still sound similar and the mix conveys limited distance. The [final visuals](orbit21/final/check.jpg) use the same code as pass 2. Changes in visual scores on this pass include reviewer and capture variation.

**Best score** was 8.10/10 at 7a87e4e with three accepted passes and zero rejections. No paired criterion reached 9. The previous series used a different camera route and rubric.

## Validation

The [input and stereo checks](../tools/orbit21/verify.py) passed for all three accepted editor runs. The final capture peaked at 10.17 m for the tap and 14.12 m for the hold. Airborne time was approximately 1.24 s and 2.17 s. Both maneuvers had one apex and returned to zero height and velocity. The 48 kHz stereo master measured −20.3 LUFS integrated and −5.4 dBTP. The comparison uses the final mix. The individual review videos play back at a fixed 12 Hz with approximate audio sync.

Unreal's Pulsebreak.Regression.PiercingAndCaptureSave passed, including the new checks for overhead shots, contact at hull height and crossing a target between frames. The suite also covers piercing, pooled projectile reuse and preserving personal records during automatic tests. Python and shell syntax checks passed. The full editor returned a nonzero status on exit after importing the sounds. Reimport with the headless PythonScript commandlet completed with zero errors and warnings. The game confirmed all seven assets loaded.

### Mac build

Unreal 5.8 Mac Development packaged successfully into its own 876 MB app. The cook reported zero errors and warnings. The build emitted existing warnings about a missing MetalShaderConverter include directory and deprecated CompositeFont access. The app passed `codesign --verify --deep --strict`.

The first packaged capture could not write the WAV or images to the project because the app runs in a Mac sandbox. Running with the capture directory inside the app container saved the [packaged clip](orbit21/packaged/review.mp4) and [138-frame check](orbit21/packaged/check.jpg). Despite a CoreAudio sample rate query warning, the recorded master was 48 kHz with distinct stereo channels, a sample peak of −5.54 dBFS and audible flight, carbine, beam and blast cues. The game loaded all seven Orbit effects and exited with status zero.

|Packaged input|Sampled peak|Time airborne|Glide samples|
|---|---:|---:|---:|
|Tap F|10.44 m|~1.17 s|0|
|Hold F and steer|14.04 m|~2.17 s|13|

The [full 1440 × 900 demo](orbit21/packaged/route.jpg) exited successfully. The [run log](orbit21/packaged/run-result.txt) records both Guardian phases and victory, 17 harvests, seven pulses and zero assist heals. The demo skips time, grants upgrades and scripts boss damage, so this does not establish human difficulty. The second screenshot showed the selected How to Play menu item. A separate 960 × 600 quick run verified the [open manual](orbit21/packaged/manual.png).

### Play and reproduce

[Play Pulsebreak Orbit](../Play%20Pulsebreak%20Orbit.command) opens the title screen. Press Enter to start. Tap F to jump or hold F and steer to glide. Release F to descend. Space dashes and E spends pulse charge. [Watch Pulsebreak Orbit](../Watch%20Pulsebreak%20Orbit.command) runs the accelerated demo and exits after results. The Motion 20 and Flight 19 launchers still point at their own builds.

To rebuild on this Mac run `zsh tools/orbit21/package.sh`. The imported audio assets are included. To regenerate the sounds and rerun the short packaged test, use the following commands from the project root. Run the package command after any audio changes.

```zsh
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
editor="/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
python3 tools/orbit21/sound.py
"$editor" "$PWD/unreal/PulsebreakUE.uproject" -run=pythonscript \
  -script="$PWD/tools/orbit21/import_fx.py" -nullrhi -nosound -unattended -nop4 -nosplash
zsh tools/orbit21/package.sh

out="build/orbit21/packaged"
mkdir -p "$out"
capture="$HOME/Library/Containers/com.YourCompany.PulsebreakUE/Data/tmp/orbit21-$$"
build/orbit21-release/Mac/PulsebreakUE.app/Contents/MacOS/PulsebreakUE \
  -windowed -ResX=960 -ResY=600 -PulsebreakAuto -MotionReview -OrbitReview \
  -PulsebreakShotDir="$capture" > "$out/game.log" 2>&1
cp "$capture"/f???.png "$capture"/mix.wav "$out/"
python3 tools/orbit21/verify.py "$out"
python3 tools/orbit21/sheets.py "$out"
```
