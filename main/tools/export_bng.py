"""Export Switchyard's CS-BNG effects from the local PB2 Flash and XFL libraries."""
import argparse
from pathlib import Path
from shutil import copyfile

from PIL import Image
from export_atom_skin import LIBRARY, TARGET, GUNS, bake


def pack_clip(directory, target, count, columns, width, height):
    frames = sorted(directory.glob("*.png"), key=lambda p: int(p.stem))
    if [int(p.stem) for p in frames] != list(range(1, count + 1)):
        raise ValueError(f"Incomplete clip in {directory}")
    atlas = Image.new("RGBA", (width * columns, height * ((count + columns - 1) // columns)))
    for i, path in enumerate(frames):
        with Image.open(path) as image:
            if image.size != (width, height):
                raise ValueError(f"Unexpected dimensions for {path}")
            atlas.paste(image.convert("RGBA"), (i % columns * width, i // columns * height))
    atlas.save(target)


def export(archive):
    destination = TARGET.parent
    bake(GUNS, destination / "guns.png", 144)
    for symbol, name in ((94, "bng_fire"), (482, "bng_impact")):
        copyfile(LIBRARY / f"Sound {symbol}.wav", destination / f"{name}.wav")
    sprites = archive / "sprites"
    with Image.open(sprites / "DefineSprite_1682_lazer/10.png") as image:
        image.crop((60, 60, 140, 140)).save(destination / "bng_orb.png")
    pack_clip(sprites / "DefineSprite_1690_explosion_bfg", destination / "bng_blast.png", 28, 7, 332, 332)
    pack_clip(sprites / "DefineSprite_2022_gun_bfg", destination / "bng_gun.png", 60, 10, 76, 33)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="PB2 1.37.2 archive with exported sprite frames")
    export(parser.parse_args().archive)
