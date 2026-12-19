# Art18 reproduction

This series uses the existing Courier skeleton and Blender procedural armor pipeline. Blender5.2 and Unreal5.8 are installed at the paths in the scripts. The enemy generator uses the existing local bpy_helpers installation specified at its top.

1. Run Blender with `-b --python-exit-code 1 --python assets/blender/build_hero_mk9.py -- export save`.
2. Rebuild PulsebreakUEEditor when C++ changes.
3. `python3 tools/art18/capture.py N` imports the hero and captures twelve native screenshots. `--skip-import` captures already imported assets.
4. For enemy regeneration, run Blender on `assets/blender/build_enemies2.py`, then Unreal Editor with `-ExecutePythonScript=tools/art18/import_enemies.py` (absolute path).
5. `python3 tools/art18/check_captures.py qa/art18/attemptN` creates a grayscale contact sheet. This does not automatically judge quality.
6. `zsh tools/art18/package.sh` builds/cooks/stages a Mac Development game.

Reviewer instructions and individual reports live under qa/art18. Acceptance is the average of two independent screenshot-only scores, strictly above the prior best. Automatic capture is not human gameplay/balance validation. Logs may show Unreal Editor's observed exit-time crash after a completed asset save; import completion is explicitly checked before capture.

Final package: `build/art18/Mac/PulsebreakUE.app`. The retained art is attempt3 (07ef72c),6.1775/10; attempts4/5 rejected. See qa/art18-review.md for limitations.
