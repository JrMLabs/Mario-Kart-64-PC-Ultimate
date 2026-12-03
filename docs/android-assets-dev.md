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
