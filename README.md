# The Legend of Ananse

An Akan-inspired, third-person mythic action-adventure built in Unreal Engine 5. Play as Kweku Ananse, a weak mortal with a sharp mind, who out-thinks beasts, spirits and gods to win the Sky God's stories and become the Spider God. A solo, zero-budget passion project.

## What's in this repo

- C++ source (`Source/`), config (`Config/`) and the `.uproject`.
- Design docs (`docs/`).
- Original assets made for this game, as Git LFS pointers. The files themselves are kept on the developer's own drive, not on GitHub.

## What isn't

- **Third-party assets** from Fab, Quixel Megascans, the Game Animation Sample, MetaHuman and Mixamo. Their licences allow them in the finished game but not in a public repo, so they live in the ignored folders listed in `.gitignore`. Download them yourself, free, into those folders.
- **Unreal Engine itself.** Install it from the Epic Games Launcher.

## Setup

1. Install Unreal Engine 5.7.4 (the project stays on 5.7.4; do not upgrade) and Xcode (Mac) or Visual Studio Community (Windows).
2. Install Git LFS: `brew install git-lfs && git lfs install`.
3. Clone this repo and point Git LFS at a local store, so art never uploads to GitHub. The store must be a bare git repository:
   `git init --bare /Volumes/<drive>/ananse-lfs && git config lfs.url file:///Volumes/<drive>/ananse-lfs`
4. **Setup after cloning:** run `Tools/install-hooks.sh` once. It adds a pre-commit check that stops editor-generated tokens (such as an Android File Server `SecurityToken`) being committed in `Config/*.ini`.
5. Generate project files from `Ananse.uproject` and build.

## Controls

Keyboard & mouse, and PlayStation (DualShock 4) controller. Other gamepads use the same positions
(Square = left face button, Circle = right, Triangle = top, Cross = bottom).

| Action | Keyboard & mouse | PS4 controller |
|---|---|---|
| Move | W A S D | Left stick |
| Camera | Mouse | Right stick |
| Jump | Space | Cross |
| Light staff attack (3-hit combo) | Left click, or J | Square |
| Throw staff | Right click (two-finger click), or K | R2 |
| Recall staff | R | R1 |
| Silk Pull (zip / yank / lever) | F | L1 |
| Silk Bind (tie enemy to enemy / pot / anchor; tie objects) | G | L2 |
| Slip (dodge) | Left Option (Alt), or Left Shift | Circle |
| Twist (broken enemy) | V | Triangle |
| Lock on / off | Middle click, or Tab | R3 (press right stick) |
| Switch target | Q / E | D-pad left / right |
| Show / hide controls hint | H | Share |
| Pause menu (resume, restart from checkpoint, VSync, quit) | Esc or P | Options |

Every button can be remapped, for the pad and the keyboard: Settings > Controls (select a control with
Cross, then press the new button or key). The table shows the defaults.

## Menus and settings

The game opens on the main menu: **Continue** (from the last shrine lit - the save is called Ananse
Ntontan, the spider's web), **New Game**, **Settings** and **Quit**. In play, Options / Esc opens the
pause menu: Resume, Restart from shrine, Settings, Main menu, Quit. Everything works with the pad alone
(D-pad or left stick to move, Cross to select, D-pad left / right to change a setting, Circle to go back).

Settings (saved between launches): difficulty (Story, Easy, Normal, Hard - easier settings take a wave
off each gauntlet and soften blows, Hard adds an elite to the gauntlet), graphics quality (Low, Medium,
Custom), resolution scale, camera sensitivity, invert Y, subtitles with speaker names, camera shake,
colour-blind-safe danger markers, hold-to-repeat strikes, VSync, name labels, the control legend and
remapping, and a Twi glossary.

Every action gives feedback even with placeholder art: a staff swing, white hit flash and
knockback, floating damage / Composure numbers (toggle with the console: `Ananse.ShowNumbers 0`),
slip afterimages, "BROKEN" over broken enemies, camera shake on explosions, and simple synthesised
sound cues (volume: `Ananse.SfxVolume 0.6`).

On a MacBook trackpad there is no middle click: use Tab to lock on. The DualShock 4 works over
Bluetooth or USB (macOS pairs it in System Settings > Bluetooth: hold Share + PS until the light flashes).

## Cultural note

The game is a loose reimagining of Akan mythology and Anansesem. Names, symbols and rituals are reviewed by Akan cultural advisers, who are credited in the game.

## Licence

All rights reserved. The code is public to read, but you may not reuse it, or the game's story, characters and art, without permission.
