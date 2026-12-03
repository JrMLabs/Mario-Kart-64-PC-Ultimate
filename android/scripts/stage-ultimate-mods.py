"""Stage the official Ultimate v0.97 content packs, excluding PC binaries and base assets."""

import argparse
import hashlib
from pathlib import Path
import shutil
from zipfile import ZIP_DEFLATED, ZipFile


RELEASE_SHA256 = "030ca1d6dde6bceb41ac45f0b95108fcf6887768db83779334679f5ddda08dab"
RELEASE_MODS = "Mario-Kart-64-PC-Ultimate-v0.97-windows-x64/mods/"
AMPED_FOLDER = RELEASE_MODS + "AmpedUpExtras/"
AMPED_ARCHIVE = "AmpedUpExtras.o2r"
RACER_ARCHIVES = (
    "birdsRacers.o2r",
    "birdsVoices.o2r",
    "evaRacers.o2r",
    "evaVoices.o2r",
    "evarebuildRacers.o2r",
    "evarebuildVoices.o2r",
    "ExtraRacers.o2r",
    "ExtraRacerVoices.o2r",
    "GTARacers.o2r",
    "GTAVoices.o2r",
    "SimpsonsRacers.o2r",
    "SimpsonsVoices.o2r",
    "SlasherRacers.o2r",
    "SlasherVoices.o2r",
    "DIORacer.o2r",
    "DIOVoices.o2r",
    "JotaroRacer.o2r",
    "JotaroVoices.o2r",
)


def stage_packs(source: Path, destination: Path) -> None:
    with source.open("rb") as download:
        if hashlib.file_digest(download, "sha256").hexdigest() != RELEASE_SHA256:
            raise SystemExit("The Ultimate v0.97 release archive failed SHA-256 verification.")

    with ZipFile(source) as release:
        amped_files = {
            entry.filename.removeprefix(AMPED_FOLDER): entry
            for entry in release.infolist()
            if entry.filename.startswith(AMPED_FOLDER) and not entry.is_dir()
        }
        required = {"mods.toml"}
        for number in range(1, 17):
            track = f"tracks/amped_{number:02d}"
            required.update(f"{track}/{name}" for name in (
                "scene.json", "data_track_sections", "data_paths",
                "section_view_01", "section_view_xlu_01",
            ))
        if missing := required - amped_files.keys():
            raise SystemExit("Incomplete Amped Up pack: " + ", ".join(sorted(missing)))

        destination.mkdir(parents=True, exist_ok=True)
        for name in RACER_ARCHIVES:
            with release.open(RELEASE_MODS + name) as pack, (destination / name).open("wb") as target:
                shutil.copyfileobj(pack, target)

        # The PC release ships Amped Up as a folder. An O2R with paths relative
        # to that folder keeps startup from unpacking thousands of loose files.
        with ZipFile(destination / AMPED_ARCHIVE, "w", ZIP_DEFLATED) as amped:
            for name, entry in sorted(amped_files.items()):
                amped.writestr(name, release.read(entry))

        (destination / "revision.txt").write_text(f"v1:{RELEASE_SHA256}\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    stage_packs(args.source, args.destination)
