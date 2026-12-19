# Pulsebreak · Motion and sound

Flight 19 gameplay at 46db128. Commit 306d340 adds the test harness only. The previous UI numbers measure a different task. For this three-attempt series the [fixed rubric](motion20/rubric.txt) uses four equally weighted screenshot sequence criteria and two equally weighted listening criteria, with 9 required on every paired criterion. Keep only a strictly higher mean of the six. Two independent AI reviewers per pass, A carrying earlier defects and B fresh. The jump and glide scores measure photographed phases of movement. Frame pacing, input feel and animation between samples remain unscored.

The same route runs each time at 960×600, sampling 138 frames at nominal 12 Hz. It taps F in the close camera, holds F and releases it, switches to the tactical camera, then stages an ordinary enemy, a Guardian sweep and destruction. Only the encounter, inputs and damage are scripted. Beam, jump, hit, sound and destruction code are the gameplay paths. Master bus recordings use the in-game sound mix. The clips are diagnostic previews with approximate audio timing because capture stalls vary. The five review sheets are ordered left to right. Grayscale checks use 25% samples. No new icons. Scores rounded for display.

|Attempt|Base|Direction|A|B|Mean|Decision|
|---|---|---|---:|---:|---:|---|
|0|306d340|Flight 19 [clip](motion20/baseline/review.mp4)|3.50|4.42|3.96|Baseline|
|1|306d340|Powered jump and landing [clip](motion20/one/review.mp4)|5.42|6.17|5.79|Accepted 57a1c2c|
|2|57a1c2c|Continuous energy and ray mix [clip](motion20/second/review.mp4)|6.75|7.02|6.88|Accepted aae4b91|
|3|aae4b91|Contact, glide jets and blast decay [clip](motion20/final/review.mp4)|8.33|7.92|8.13|Accepted e1c7219|

## Evidence

Order is tap jump, glide, ray, destruction, event sounds, mix.

### Baseline

A 2 / 2 / 5 / 3.5 / 3.5 / 5. B 3 / 2.5 / 5.5 / 4.5 / 5 / 6. Both reported the mech disappearing during the flip and held glide, little knee flexion, a disconnected flat sweep, clustered boss parts, interchangeable launch swishes and loud crackle masking the beam. The [grayscale sheet](motion20/baseline/check.jpg) confirms those silhouette failures. The preflight run used absolute spawn points that cropped encounters. The fixed baseline and all scored runs use positions relative to the hero.

### Loop 1 · Powered jump

A 7 / 6 / 5 / 3.5 / 5.5 / 5.5. B 7.3 / 5.8 / 5.7 / 5.6 / 6.1 / 6.5. The original animation multiplied 360 degrees by changing blend weights, rotating the rig through the floor. A short powered lift, ballistic coast, drag-controlled descent and compressed landing replaced it. The first framing clipped the wing tips. A wider three-quarter camera kept the hero in the [final sequence](motion20/one/check.jpg). The full sequence passed with 138 samples. Both reviewers distinguished the launch and landing, but saw the knee pose hold near the apex, a weak glide cue and repetitive impacts.

### Loop 2 · Continuous energy

A 8 / 7 / 7 / 3.5 / 7.5 / 7.5. B 7.7 / 7.1 / 7.9 / 4.7 / 7.2 / 7.5. Added a rising charge, sustained sweep, changing leg pose, bank and directional exhaust. A new moving shader links the Guardian eye and contact, and softer, less repetitive hits leave space for music. The [138-frame capture](motion20/second/check.jpg) shows a distinct directional warning and active ray. The elevated ray and its floor projection could disagree on apparent contact. Both reviewers still heard a missing glide cue. The original destruction still collapsed into a dark cluster.

### Loop 3 · Contact and decay

A 8.5 / 8.5 / 8 / 8.5 / 8.5 / 8. B 7.5 / 8.1 / 8.6 / 8.5 / 7.2 / 7.6. The beam endpoint now intercepts the hero on the frame damage registers. Testing also showed the glide audio trigger was checking velocity before movement and saving the new glide state after movement. Checking the transition after integration restores the turbine layer. Attached jets, deeper compression, a rolling smoke shader, bouncing fragments, secondary ignition and a delayed victory chord separate these events. In preflight, the trail broke into dots and cover prompts lingered over the victory scene. The [final 138-frame capture](motion20/final/check.jpg) shows continuous jets and a clear results transition.

## Result

**8.13/10** at e1c7219. Three accepted, zero rejected. No area reached 9. The [side-by-side clip](motion20/comparison.mp4) pairs original and final frames with the new mix. Reviewer audio was auditioned as a mono fold-down, which limits assessment of stereo placement. The recording and video files retain stereo.

|Area|Baseline|Final|Remaining issue|
|---|---:|---:|---|
|Tap jump|2.50|8.00|Short preload, abrupt torso pitch at contact|
|Held glide|2.25|8.30|Boots and exhaust overlap at the end|
|Ray|5.25|8.30|Endpoint snaps on contact and floor projection is offset|
|Destruction|4.00|8.50|Smoke hides later fragment travel|
|Event sounds|4.25|7.85|Shared metallic attack, light launch|
|Mix|5.50|7.80|Sweep masks detail, finale ringing competes with the chime|

## Validation

Unreal 5.8 Mac Development build. Python and shell checks passed. The Unreal regression suite passed piercing, pool reuse and automatic capture save isolation. The cook reported zero warnings and errors. The package passed codesign verification. The editor asset generator initially logged missing materials before creating them. The saved materials rendered in both builds.

The [packaged input test](motion20/packaged/review.mp4) exited zero and produced 138 frames. The [motion checks](../tools/motion20/verify.py) passed in editor and package. Both jumps had a single apex and returned to zero altitude and speed. Tap and hold were approximately 0.92 and 1.50 seconds in editor, 0.85 and 1.32 in package, estimated at 12 Hz. The editor mix measured −23.7 LUFS integrated and −6.9 dBTP. The package logged a CoreAudio sample-rate query warning. The actual master recording contained distinct stereo channels at 48 kHz with a sample peak of −6.95 dBFS. The movement, sweep and collapse were all audible. No new external audio generation was needed. The [nine effects](../tools/motion20/sound.py) are locally synthesized. The Flight 19 soundtrack remains.

### Play

[Play Pulsebreak Motion](../Play%20Pulsebreak%20Motion.command) opens the title screen. Press Enter to start, tap F to jump, hold it for a glide and release to descend. C switches to the close camera. [Watch Pulsebreak Motion](../Watch%20Pulsebreak%20Motion.command) runs the accelerated game demo with time skips and scripted boss damage. To rebuild the package on this Mac run `zsh tools/motion20/package.sh`. The separate Flight 19 package is unchanged.

The [full automated package run](motion20/packaged/run-result.txt) visited all 12 screens, reached both Guardian phases, recorded victory and exited zero. This verifies the scripted route. It does not measure a human player's success or subjective control feel.
