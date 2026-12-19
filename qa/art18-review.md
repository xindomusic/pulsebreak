# Art18: five Blender mecha improvement attempts, target 9/10

|Attempt|Base|Direction|A|B|Average|Verdict|
|---|---|---|---:|---:|---:|---|
|0|0951f60|Baseline|5.425|5.200|5.3125|Baseline|
|1|0951f60|Ivory/navy layered shoulders|5.580|5.515|5.5475|Accept|
|2|9c815d0|Mechanical armor and animated hand grip|5.710|5.945|5.8275|Accept|
|3|94b6bf3|Industrial enemy armor, cooling decks and material separation|5.975|6.380|6.1775|Accept|
|4|07ef72c|Face optics/chest detailing|6.045|6.080|6.0625|Reject|
|5|07ef72c|Exposed bearings, rubber/metal and reduced spill|6.115|6.160|6.1375|Reject|

New art-focused series requested by user; prior UI17 unfinished attempt2 is the starting state, preserved separately. Fixed evidence: 12 native Unreal screenshots. Realtime capture positions vary; no pixel-identical combat claim. Fixed rubric in art18/reviewer-prompt.txt. Reviewers: independent screenshot-only history and fresh per attempt. Strict win accepted, otherwise targeted restore. Motion unscored.

Research: Blender Bevel/Weighted Normal manual; Epic Physically Based Materials (https://dev.epicgames.com/documentation/unreal-engine/physically-based-materials?application_version=4.27). Paint is dielectric; exposed alloy metallic. Roughness and cavity variation establish construction. Design target: original Gundam-inspired heroic machine with ivory armor, navy structural mass, restrained red service panels, gold antenna, recessed optics, articulated knees and armored shoulders. Enemies retain hostile industrial roles with connected mechanisms.

10 definitions: silhouette = strong tapered torso and independent shoulder/hip armor readable at thumbnail; construction = layered shells over connected frame with credible pivots, no floating weapon; materials = matte dielectric paint, polished joint metal, rubber seals, restrained wear; enemies = distinct grounded machine roles; readability = player and enemy discernible in grayscale at 25%.

Baseline checkpoint 0951f60: A5.425 B5.200 average5.3125. Main deficits: primitive enemy masses, disconnected mechanisms, uniform hero surfaces. Attempt1: ivory/navy dielectric armor, layered angular shoulder shields, reduced cyan outline. Targets hero construction/material definitions.

Reference breakdown: Bandai's RG2.0 design notes (https://en.gundam-official.com/feature/rg/rx-78-2_ver2/) explain semi-monocoque framing, armor that protects joints through articulation, functional panel divisions, two-tone armor and visible ducts. These guide original silhouette and construction, not a claim that this prototype matches that finish. First generated hero:20 bone meshes,30,879 triangles. Blender project saved separately as hero_art18.blend, preserving prior user's hero_mk9.blend.
Attempt1 prescore:12/12 frames captured 1440x900, no new layout changes. Grayscale/25% check: ivory hero stands out from dark enemies; effects still mask limbs in harvest/late frames (preexisting weakness, not considered solved). No new icons,24px icon gate N/A. Shoulder silhouette is distinct but broad blank shields need secondary form development.


Attempt2 responds to both reviews: blank shields and unconvincing joints. Add segmented shoulder insets, exposed knee actuators and hip skirt armor; correct weapon grip attachment. This aims at functional articulation and secondary-form definitions, not decorative noise.
Loop2 pre-score correction: first capture lost rifle due inherited FBX bone scale applied to hand offset. Changed offset to TransformPositionNoScale, retaining scaled static mesh grip center. Entire fixed set must be regenerated before score; initial screenshots not review evidence.
Loop2 prescore corrected capture:12/12, no layout changes; grayscale player remains distinct in quiet frames, combat effects still mask anatomy. No icon changes. Weapon now visibly meets hand in title and hero camera. Animation quality remains unscored.

Attempt3: enemy family hard-surface rebuild. Replace inflated hulls and spherical shoulder/turret shells with sloped beveled cast armor, retain ball joints, change painted oxide to dielectric and steel to metallic. Preserve existing Godot GLBs by exporting Unreal variants separately. Targets enemy construction and physical material axes.
Enemy Blender export triangle estimates: gunner15900, charger14140, bruiser12672, splitter18776, mite11544, guardian25124. 465-part manifest rebuilt,75 imported material instances restyled. All six GLBs saved in assets/blender/art18_enemies, source scene enemies_art18.blend. Existing assets/models used by Godot untouched.
Loop3 pre-score refinement: initial matte hull swap exposed box-like masses. Before reviewer scoring, increased taper and bevels, added inset cooling decks and service fasteners on large shells. Full native set recaptured. This is within-attempt gate refinement, not an accepted intermediate.
Loop3 corrected prescore:12/12 complete, grayscale clearly separates ivory player and dark enemies. Angular enemy silhouette differs visibly from baseline; new top insets are visible in boss views. Combat bloom remains a known readability ceiling, no claim solved. No new icons. Enemy motion not scored.

Attempt4: hero identity and purposeful surface construction. Dual recessed optics replace blank visor, brow/cheek/chin layers, chest cooling vanes, service latches and restrained red panels. Targets face silhouette and functional secondary surfaces. Responds to flat/under-described armor noted by both reviews.
Loop4 prescore:12/12 frames, no layout breakage introduced; paired optics, face/chest details visible in title, silhouette preserved at thumbnail. Grayscale still exposes effect washout, known unresolved defect. No new icons.

Rejection diagnosis: A hero improved6.8→7.0, but B hero6.8→6.6, physical5.8→5.4, enemy5.8→5.6, readability7.3→6.8. B: "Armor hierarchy remains coarse" and "Material separation depends chiefly on color"; "Broad uniform highlights and strong edge brightness flatten the white parts". Added micro-details missed structural-construction definition of10; they did not resolve load paths, material response or washout. Combat compositions vary, so numeric drop is noisy, but fixed strict-win rule applies. Entire attempt restored to07ef72c; new accent asset and Blender scene archived outside runtime. No silent salvage.

Attempt5 starts07ef72c. Different direction informed by rejection: visibly exposed elbow/knee/ankle bearing housings and rubber bellows, metallic axle caps and stronger metal/rubber response; reduce underfoot luminous fill and reactor spill so physical construction can read. Rejected face/vent/accent work not retained.
Loop5 prescore:12/12 complete, no UI changes; joints readable in title and hero view; grayscale player still separates from enemies, underfoot fill reduced. Harvest trails still obscure the body, not claimed solved. No new icons. Hero41,143 triangles,20 bone meshes. This pass starts from07ef72c; rejected loop4 detail is absent.

Audio integration is separately validated and not credited to screenshot scores. Nine ElevenLabs assets (two music,seven effects) generated earlier with saved provider receipts, imported to AudioUI17 and mapped to runtime cues. Measured prepared true peaks below0dBFS; music about−20LUFS. No subjective listening score: audio perception unavailable in this session. Automated combat is scripted, not human balance validation.

Rejection diagnosis: A physical5.8→6.1 and readability6.3→6.5 improved; B total6.38→6.16 lowered average below6.1775. A: "discs without supporting mechanisms"; B: "underspecified load-bearing joints" and effects still obscuring detail. The execution added visible bearing caps without resolving load paths, missing the physical-construction definition of10. The small numeric loss is within likely reviewer/capture variance, but strict-win rule is unchanged. Revert all loop5 model/material/lighting changes to07ef72c. No salvage. Future work should replace the joint assembly with complete connected clevis/actuator geometry, rather than add more cap details. Five-attempt cap reached.

Final best: attempt3,07ef72c,6.1775/10. Baseline5.3125. Three accepted,two rejected. Target9.0 NOT reached. Art source/runtime restored to best; separate audio/packaging completion does not alter scored geometry.

## Deliverables

- Editable retained hero: `assets/blender/hero_art18.blend` (generated from best checkpoint; rejected face/bearing variants absent).
- Editable enemy family: `assets/blender/art18_enemies/enemies_art18.blend` and six GLBs.
- Best native preview: `qa/art18/attempt3/01_title.png`, `09_hero.png`, `10_boss.png`.
- Original audio auditions: `qa/ui17/audio/stormrunner_combat.mp3`, `stormrunner_hangar.mp3`; effects under `qa/ui17/audio/sfx`.
- Audio technical metrics: `qa/ui17/audio/prepared/levels.json`.
- Reproduction: `tools/art18/README.md`.

## Verification and limits

Mac Development package built successfully (`qa/art18/package.log`). First archive omitted staged resources because the UAT `-package` step was missing; corrected script includes it, rebuilt archive contains Content/UE, and packaged app completed automated combat, boss, victory/results and exit0. Runtime result in `qa/art18/packaged/run-result.txt`. The package is `build/art18/Mac/PulsebreakUE.app`.

Packaged screenshot requests were logged but files were not found at requested path. CUA screenshot attempt failed with invalid capture size(0,0) and a prolonged tool delay. Therefore native editor-game screenshots, not packaged screenshots, support the five scored comparisons. No human gameplay feel or audio listening claim.

Updater injection regression passed again. Earlier full Godot validation:651 checks,0 failures. Unreal piercing/capture-save regression passed. Scored source and runtime art match07ef72c; final separate commit adds audio wiring, packaging settings, reproducibility scripts, editable hero scene, and evidence.
