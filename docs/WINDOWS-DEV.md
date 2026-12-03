# Mario Kart 64 Ultimate — Windows development build

This branch is derived from android-assets-dev at c0ef0680590e6cadb5053b8e390e1e0b1c24806b. All shared gameplay modifications are retained. Windows x64 Release is the only supported build target of this branch.

## Installation

Extract the entire Windows artifact into a new directory and run Spaghettify.exe. Keep the executable, spaghetti.o2r, config.yml, yamls, meta, mods and kamehameha directories together. A supported US Mario Kart 64 ROM is required separately for the initial extraction. No original game archive, ROM or user save is supplied.

The nineteen pinned Ultimate v0.97 content packs are staged in the native Windows mods directory. The two Kamehameha audio files are staged beside the executable, where the desktop audio loader expects them.

## GitHub Actions

Open Actions > Windows Validation > Run workflow and select windows-dev. This manual workflow builds Release x64 with Visual Studio 2022, generates the matching port resource archive and verifies the packaged files. Download the Windows artifact from the successful run. No automatic release is published.

## Status

Experimental development branch. Windows compilation and gameplay must be validated independently of Android. In particular test the desktop interface, controllers, sound, added characters, tracks, new items, large CPU grids and multiplayer.

Original SpaghettiKart engine by HarbourMasters and its contributors; Ultimate customizations and content retain the upstream credits in README.md.
