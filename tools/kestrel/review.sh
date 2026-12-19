#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h:h}"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
engine='/Users/Shared/Epic Games/UE_5.8/Engine'
dir="$PWD/build/kestrel/$1"
mkdir -p "$dir"
"$engine/Build/BatchFiles/Mac/Build.sh" PulsebreakUEEditor Mac Development -Project="$PWD/unreal/PulsebreakUE.uproject" -NoHotReloadFromIDE -WaitMutex > "$dir/build.log" 2>&1 || { tail -40 "$dir/build.log"; exit 1; }
"$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/unreal/PulsebreakUE.uproject" -windowed -ResX=1120 -ResY=700 -PulsebreakAuto -SkyReview -KestrelReview -PulsebreakShotDir="$dir" -abslog="$dir/game.log" -nosplash -unattended -game > "$dir/stdout.log" 2>&1
python3 tools/kestrel/check.py "$dir"
