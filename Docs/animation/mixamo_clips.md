# Mixamo clips to download (for Jaymin)

These clips give Ananse's combos and dodges, and the enemies' attacks and reactions, real motion.
Mixamo is free with an Adobe account. Downloading needs your sign-in, so this part is yours. Everything
after the download is mine: retargeting from the Mixamo rig to SK_Mannequin with a retarget profile
in the project, and hooking the clips into the combo and hit-reaction systems, which already exist and
wait for them.

## How to download each clip
1. Go to mixamo.com, sign in, open **Characters** and pick **Y Bot**, the plain grey robot.
2. Open **Animations**, type the search term from the table, and pick the clip that matches the name. A thumbnail check is enough.
3. Tick **In Place** whenever the option appears (it's marked "yes" in the table).
4. Click **Download** with these settings:
   - Format: **FBX for Unity (.fbx)** (Mixamo's naming; it imports into Unreal fine)
   - Skin: **With Skin** for the first clip only, then **Without Skin** for the rest
   - Frames per second: **30**
   - Keyframe reduction: **none**
5. Save all the files in one folder, for example `Documents/AnanseMixamo/`, keeping Mixamo's file names. Tell me the folder when you're done.

The clips stay out of the repo (a gitignored folder), like the other third-party assets.

## The clips (28)

| # | Search term | Clip to pick | In Place | Used for |
|---|---|---|---|---|
| 1 | standing melee attack horizontal | Standing Melee Attack Horizontal | yes | Light 1 (Square) |
| 2 | standing melee attack backhand | Standing Melee Attack Backhand | yes | Light 2 |
| 3 | standing melee attack downward | Standing Melee Attack Downward | yes | Light 3 |
| 4 | standing melee combo attack | Standing Melee Combo Attack Ver. 1 | yes | Light 4 / combo ender |
| 5 | standing melee combo attack | Standing Melee Combo Attack Ver. 2 | yes | Alternate light string |
| 6 | great sword slash | Great Sword Slash | yes | Heavy finisher 1 (Triangle) |
| 7 | great sword high spin attack | Great Sword High Spin Attack | yes | Charged staff sweep (hold Square) |
| 8 | standing melee attack 360 | Standing Melee Attack 360 High | yes | Heavy finisher 2 / spin |
| 9 | great sword jump attack | Great Sword Jump Attack | yes | Air slam (attack after a jump) |
| 10 | uppercut | Uppercut (or "Standing Melee Uppercut") | yes | Launcher |
| 11 | jump attack | Standing Melee Run Jump Attack | yes | Air combo strike |
| 12 | sword and shield kick | Sword And Shield Kick | yes | Heavy break (Composure damage) |
| 13 | standing dodge backward | Standing Dodge Backward | yes | Slip back (Circle) |
| 14 | standing dodge left | Standing Dodge Left | yes | Slip left |
| 15 | standing dodge right | Standing Dodge Right | yes | Slip right |
| 16 | quick roll | Quick Roll To Run | yes | Slip with the stick held forward |
| 17 | throw | Throw (overhand) | yes | Staff throw (R2) |
| 18 | catch | Catch (or "Receive Ball") | yes | Staff recall catch (R1) |
| 19 | hit reaction | Hit Reaction | yes | Hit from the front |
| 20 | head hit | Head Hit | yes | Hit from the front, heavy |
| 21 | big side hit | Big Side Hit (left and right) | yes | Hit from the side |
| 22 | big kidney hit | Big Kidney Hit | yes | Hit from behind |
| 23 | knocked down | Knocked Down | no | Knockdown (heavy / boss signature) |
| 24 | getting up | Getting Up (or "Stand Up") | yes | Get up after a knockdown |
| 25 | stunned | Stunned (or "Dizzy Idle") | yes | Broken Composure (dazed) |
| 26 | zombie attack | Zombie Attack | yes | Hungry ghost claw |
| 27 | mutant swiping | Mutant Swiping | yes | Grave-Keeper / Herald wide swipe |
| 28 | mutant punch | Mutant Punch | yes | Heavy enemy strike / slam wind-up |

If a name isn't found exactly, pick the closest match for the same search term and note it next to the file.
Two that are nice to have if you have time: **Taunt** (Ananse's palm-branch taunt) and **Sword And Shield Block** (a later parry).

## What happens next (my part)
- Import into `/Game/ThirdParty/Mixamo` (gitignored). Retarget with an IK Retargeter from the Mixamo rig to SK_Mannequin, using root motion off and the clips in place.
- Each clip goes into the combo table in `AnanseCharacter` (move name, clip, hit window, reach, damage, Composure damage, hit-stop and shake) or into the enemy hit-reaction table. Each one replaces a template placeholder, so nothing else changes.
- The real-input bot performs every combo and checks that each one connects.
