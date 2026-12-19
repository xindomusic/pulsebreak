# Pulsebreak Skybound

Pilot Kestrel through an orbital shipyard. Dash into enemy fire to steal its energy, then spend it on a shockwave that clears the deck.

**[Download 3.0.0 for Apple Silicon](https://github.com/xindomusic/pulsebreak/releases/download/v3.0.0/Pulsebreak-3.0.0-macOS-arm64.zip)** · [Gameplay trailer](https://github.com/xindomusic/pulsebreak/releases/download/v3.0.0/Pulsebreak-Skybound-Gameplay-Trailer.mp4) · [Release notes and checksums](https://github.com/xindomusic/pulsebreak/releases/tag/v3.0.0)

[![Pulsebreak Skybound title screen with Kestrel above the foundry](qa/kestrel/title.png)](https://github.com/xindomusic/pulsebreak/releases/tag/v3.0.0)

## Play on Mac

The standalone app requires **Apple Silicon and macOS 14 or later**. Unzip the download, move **Pulsebreak Skybound.app** to Applications, and open it. The app is ad-hoc signed and has no Apple notarization. The game runs offline and includes its soundtrack.

This Unreal Engine edition installs separately from the Godot game. For Intel Macs, the [universal 2.0.0 build](https://github.com/xindomusic/pulsebreak/releases/tag/v2.0.0) remains available.

## Your first flight

Press **Enter** on **Begin Skybound**. Hold **W + F** to fly through the first blue relay, then follow the marker to the next one. A glide relay requires you to keep holding **F** as you cross. Clear the remaining machines and fly north through the open gate.

At each checkpoint, pick an upgrade to keep going or press **E** to bank your run. The first three sectors take you through Skyport, Solar Foundry and Tempest Core. Later sectors vary the route, gates and hazards.

For a single arena fight, select **Classic Arena**. Survive five minutes, then defeat the Reactor Guardian.

| First-person combat | Reactor Guardian |
| --- | --- |
| ![Kestrel aiming at a gunner through the visor](qa/kestrel/combat.png) | ![Tactical view of the Guardian fight](qa/kestrel/guardian.png) |

## Controls

| Input | Action |
| --- | --- |
| W A S D or arrows | Move |
| Space or left Shift | Dash through orange projectiles to absorb them |
| E | Release a charged pulse during combat, or bank at a Skybound checkpoint |
| F | Jump, then hold to glide |
| V | Switch between tactical and first-person views |
| Mouse / hold right mouse | Look around / focus for precision aiming |
| [ and ] | Lower or raise first-person look speed. The default is 4 of 10 |
| C / mouse wheel | Toggle the exterior mech camera / zoom in that view |
| 1, 2, 3 | Choose an upgrade |
| W and S / Enter | Select a menu item / confirm |
| M | Cycle music volume |
| Esc or P | Pause or resume. Choose Restart Run from the pause menu |

Kestrel fires automatically. In first person, bring a machine near the reticle to acquire it within 28 metres. Gold brackets show your target. Hold right mouse to narrow the field of view and slow both turning and movement. The game saves your look speed locally.

## Build from source

The current project is [unreal/PulsebreakUE.uproject](unreal/PulsebreakUE.uproject). The Mac scripts expect Unreal Engine 5.8 at `/Users/Shared/Epic Games/UE_5.8` and Xcode at `/Applications/Xcode.app`. From the repository root, build and launch the development app with the following commands.

```sh
zsh tools/kestrel/package.sh
zsh "Play Pulsebreak Skybound.command"
```

Run `zsh tools/kestrel/test_package.sh` with Python 3 installed to check the signature, both game modes, camera controls and flight replay. See [the replay guide](qa/kestrel/README.md) for the individual tests.

For a release ZIP, run `zsh tools/kestrel/package.sh shipping` followed by `zsh tools/kestrel/archive.sh`. The archive and SHA-256 checksum go into `build/release-3.0.0/`.

[Changelog](CHANGELOG.md) · [Asset and engine notices](LICENSES.md) · [Original score](docs/audio/sky22/) · [Earlier releases](https://github.com/xindomusic/pulsebreak/releases)
