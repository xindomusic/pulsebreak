# Kestrel in Skybound

Start with `Play Pulsebreak Skybound.command` on macOS. Press Enter to play Skybound, or select Classic Arena. Both modes use the same cameras.

| Input | During play |
|---|---|
| V | Switch between the visor and tactical view |
| Mouse | Look around in visor view. WASD follows your heading. Auto-fire prioritizes visible directions near the reticle. |
| Hold right mouse | Focus the sight, slow movement and aim more precisely |
| [ and ] | Decrease or increase look speed. The default is 4 out of 10. Changes are saved locally. |
| C | Switch between the exterior mech view and tactical view |
| Mouse wheel | Change magnification in the exterior view |
| Esc or P | Open the pause menu, including Restart Run |

R is unbound. The results screen still offers a menu choice to try again.

## Model

The [reference](../../unreal/SrcAssets/Flight/Kestrel.png) shows the upper body. Kestrel.cpp builds the helmet, shield, chest, shoulders, actuators, arms, hands, lower body, flight pack, wings, turbines and carbine in C++. The lower body and carbine extend the poster design. The previous skeleton and procedural animation still drive the joints. The old render mesh stays hidden. The new parts and dash silhouettes use runtime geometry. The material generator is tools/kestrel/finish.py.

## First-person controls

Gold brackets show the machine selected for automatic fire. Its label measures horizontal distance in metres. The carbine can acquire a clear target within 28 metres of the camera. Holding focus narrows the targeting cone. Release it to move faster and see more of the surroundings.

Hold W and F to reach the first relay, then release both to stop. Follow the blue arrow toward the next relay. The view tilts down slightly in flight and returns to your original angle as you land.

## Checks

- Run `zsh tools/visor/review.sh local` for the first-person replay. It tests free look, focus, sensitivity adjustment, close and distant shots, cover, off-axis targeting and a relay landing. Keep the mouse still while this runs because live input can affect the simulated swipe.

- Run `zsh tools/kestrel/review.sh local` to build the Unreal editor target and capture a controller replay. The test sends a stray R, checks the model is instantiated once, tests C and wheel zoom, enters V, applies both mouse axes and switches back to tactical. It also checks 16 timed shots and a separate portrait. Combat is staged for these shots.
- Run `zsh tools/kestrel/package.sh` and `zsh tools/kestrel/test_package.sh` to build and check the standalone Mac app. The second command also verifies signing, the music and effects banks, a separate four-sector automated flight and Classic Arena combat.

The Mac build passed the input replay, signature check and Classic combat smoke test. The campaign pilot reached the fourth sector and banked with 12 relays, 44 kills and zero assists. Both Unreal regression tests passed. The model remains more angular than the illustrated poster.

[Full frame](full-body.png) · [Inspection](portrait.png) · [Visor](first-person.png) · [Combat](combat.png) · [Landing](landing.png)
