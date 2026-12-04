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

1. Install Unreal Engine 5.7 and Xcode (Mac) or Visual Studio Community (Windows).
2. Install Git LFS: `brew install git-lfs && git lfs install`.
3. Clone this repo and point Git LFS at a local store, so art never uploads to GitHub. The store must be a bare git repository:
   `git init --bare /Volumes/<drive>/ananse-lfs && git config lfs.url file:///Volumes/<drive>/ananse-lfs`
4. **Setup after cloning:** run `Tools/install-hooks.sh` once. It adds a pre-commit check that stops editor-generated tokens (such as an Android File Server `SecurityToken`) being committed in `Config/*.ini`.
5. Generate project files from `Ananse.uproject` and build.

## Cultural note

The game is a loose reimagining of Akan mythology and Anansesem. Names, symbols and rituals are reviewed by Akan cultural advisers, who are credited in the game.

## Licence

All rights reserved. The code is public to read, but you may not reuse it, or the game's story, characters and art, without permission.
