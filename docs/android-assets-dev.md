# Android asset development

This branch is for experiments with locally extracted game resources.
Do not commit the original ROM, extracted resources or ROM-derived archives to this public repository.

## Extract the original item icons

Install Python 3 and Pillow, then run from the repository root:

```sh
python -m pip install Pillow
python tools/extract_item_icons.py baserom.us.z64
```

The script verifies the supported USA revision and decompresses the common-data MIO0 segment. It exports all sixteen original 40x32 CI8 item-window icons with RGBA5551 palette decoding into `local-assets/item-icons/`, plus a preview sheet. That directory is gitignored.

The existing Torch/CMake targets ExtractAssets and GenerateO2R are available for full archive generation in an appropriately configured build environment. Full archive generation and Android integration are not yet tested on this branch.

## Extended race positions

The game now generates native-format 128x64 I4 place labels from the loaded original place textures for ranks 9–64, retaining the original first eight. It extracts the digit and ordinal suffix masks, reconstructs the missing 0 and 9, and composes two-digit places at a common height. No ROM-derived textures are tracked. The existing 9–16 textures and tiny native digits remain fallbacks.

The Android test workflow accepts the android-assets-dev branch and still requires the user's original game ROM separately.

## Captrain EURO 4001 prototype

The Kalimari Desert locomotive uses an original vertex-colored low-poly approximation of the Captrain EURO 4001 by default. The native train actor, track, collisions, sounds, tender and passenger cars are retained. The exhaust position is moved to the new roof. Set the CVar gCaptrainEuro4001 to 0 to restore the original engine model. This first mesh has static wheels and has not been validated in an Android build.

## Textured Captrain

The locomotive uses five original atlas crops in native RGBA5551 format on eleven mapped surfaces. The Enhancements > Rulesets menu option Captrain EURO 4001 is enabled by default and can be switched off to restore the original locomotive. No wagon changes. The launcher uses the normal user-supplied USA ROM extraction flow; personal APK bundling experiments have been reverted.

## Modern freight consist (2.0.26)

The Captrain option is latched at track load. Its central body is extended by 48 units without widening the cab, covered grey wagons with dark red frames and a stylized Vittel wordmark replace the passenger cars, and no tender is spawned. Train counts and multiplayer limits remain unchanged. The native path is retained, with 7 waypoints of spacing between engine and nearest wagon and 6 between wagons; collision half-lengths are adjusted. Turning the option off restores the original consist on the next race. In-game testing is still needed.

## Kamehameha (2.0.27)

New human race item, same rank-dependent draw weight as the other special items. Original 40x32 CI8 pixel-art icon. One Z press charges for 30 simulation ticks, then fires for 36 ticks. The 600-unit long, 48-unit diameter straight beam follows the kart's heading and is clipped by sampled terrain collisions. Each unprotected opponent in its path is hit once per cast with full high-tumble physics and maximum vertical launch speed; stars and Boo still protect. Custom audio is pending: the two phase events currently use native placeholder sounds. Not enabled in battle draws. Android build and in-game validation pending.

## Kamehameha custom sound pack (2.0.28)

Place kame_charge.mp3 and basicbeam_fire.mp3 in android/app/src/main/assets/kamehameha/ before building, or in the installed app's external files/kamehameha/ directory for private use. The launcher stages optional bundled samples, and the engine preloads them through HMAS on dedicated per-player channels. The supplied decoded durations are 6.20 and 5.70 seconds (372 and 342 ticks). Missing or undecodable files retain short native fallback effects. The beam and charging orb follow the same phase timers, and audio is stopped on cancellation, completion and race reset. Pause/resume is handled with the race loop. The MP3s themselves are not committed by this change; build/runtime validation pending.

## Native special item icons and test selector (2.0.29)

The six shell and banana variants are composed at runtime from the ROM-extracted native CI8 textures and original frame. The old drawn textures remain a fallback if the assets cannot be read. Kamehameha keeps its original custom pixel art. Both supplied MP3s are present under the Android asset directory. Enhancements > Bonus > Test items with L (default on) grants the next item immediately, cycling after the last and retaining the cursor across consumption. It clears the current reserve and repeats, cancels an active beam or shell burst, and does not change standard item-box pickups. Existing held/dragged/orbiting items still release normally before a new Z activation. Not available in Time Trials; Kamehameha excluded in Battle. Build and runtime verification pending.

## Freight train item (2.0.30)

Human race draws add a new item with the same rank-dependent weight as the blue spiny shell. The L test selector and per-item multiplier include the train. Uses the shared Captrain/Vittel mesh at 65% scenery size, no tender, with 0–74 wagons from gNumCarriages (default 5), on the driver's current track path. Spawns ahead with owner immunity, each car appearing at the same entry point as the engine advances. On reaching the leader's progress, cars disappear sequentially at the engine's endpoint. Green-shell low tumble with 35% higher vertical launch (engine cap 15) and a small forward push, including CPU racers; star/Boo protection retained. Per-target cooldown permits successive cars to hit without per-tick stun lock. One active train per owner; no actor slots consumed. First-place L tests travel 600 units; a 60-second engine timeout prevents endless travel. Forked paths, collision and rendering performance at extreme wagon counts need runtime verification. Not available in Battle or Time Trials.

## L selector and freight wordmark (2.0.31)

Capture the mapped N64 L button directly when controller pads are read, latch rising edges per player and consume each pending press once in the race item logic. The Android virtual LB and default physical left shoulder map to N64 L. The item window is allocated at race initialization; reinitialize it before directly granting an item, with a pickup sound and diagnostic log. Normal debug/reset chords are preserved and the default-on option remains unchanged. The Vittel wordmark is resampled directly from the supplied red lettering (no blue tagline) to a transparent 64x32 RGBA5551 texture, preserving the original proportions on both wagon sides. Both scenery and bonus trains share it. Compilation and device testing pending.

## Freight train second pass and thinner beam (2.0.32)

Train speed reduced from 22 to 18 world units per simulation tick (18% reduction). After the first leader interception, the engine and all wagons remain active; the engine completes at least one additional circuit before intercepting the then-current leader again and despawning the consist sequentially. Physical leader impacts use the existing green-shell collision effect; course-progress fallback is retained for wide or branching tracks. The safety timeout is doubled to 7200 ticks. Owner immunity and configured wagon count are unchanged. Kamehameha radius decreases from 24 to 16 world units for both rendering and hit detection; maximum range remains 600 and audio timings and impact strength are unchanged. Runtime verification pending.

## Terrain-following Kamehameha (2.0.33)

The beam still follows kart yaw, without lateral homing. Its height follows nearby continuous drivable terrain sampled every 10 world units; sudden height jumps, missing surfaces and walls stop it. A segmented visual mesh follows the same profile, merging nearly straight portions. The visual diameter remains 32 and horizontal hit radius 16; the vertical hit radius is 24 plus the kart radius. Range is still 600 units, and audio and impact power are unchanged. Terrain detection and rendering need real-device testing, especially bridges and crests.

## Thwomp item (2.0.34)

Race-only human item with the same rank-based weight and availability as lightning (including lightning exclusion). Each eligible opponent receives a following Thwomp above their kart, excluding the caster, then a short fall, native squash effect and brief shrink-out. The original Bowser's Castle archive model, animated face CI8 textures and impact sound are used across tracks. Star/Boo protection and Lakitu/finished-racer exclusions remain; simultaneous CPU impact sounds are coalesced. Independent per-racer states avoid scenery object slots and double stacking. Original custom 40x32 roulette icon, L selector and per-item multiplier. No game assets copied into the repo. Compilation and cross-course runtime validation pending.

## Independent item selection (2.0.35)

Enhancements > Bonus selection contains one persistent default-on checkbox for every one of the 22 item types, plus enable/disable all buttons. The existing Bonus settings are unchanged. The common weighted roll filters disabled entries for human and CPU tables, including reserve pickups and GP Boo draws; forced pickup overrides and multiplayer Boo selection also respect availability. Special item weights still derive from the underlying original tables independently of the new enable flags, so disabling lightning or blue shells does not disable Thwomp or Train. Thwomp now also shares the existing large-field lightning reduction. Roulette preview and the L test selector skip unavailable items; bounded traversal returns no item when all are off. Already-awarded items, reserve items and active effects finish normally rather than being deleted mid-race. Custom human-only items are not added to CPU tables by this change. Android compile and runtime testing pending.

## French / English menu (2.0.36)

Settings > Language provides drawn French and UK flags and immediate persistent language switching. English remains the default. The shared overlay menu translates headers, sidebar labels, standard widgets, dropdown choices, search text and tooltips using a central English/French dictionary; original CVars and menu navigation keys remain unchanged. The dictionary covers the main PortMenu settings, multiplayer, enhancements (including all items), rulesets and developer settings. Unknown or dynamic strings fall back to English; standalone tools, external binding editors and original N64 game textures are not fully localized. Compilation and on-device layout checks pending.
