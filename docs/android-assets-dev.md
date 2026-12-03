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
