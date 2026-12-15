"""Local, non-destructive import. One new content directory per installation."""
import hashlib
import json
from pathlib import Path
import tempfile
import sys

from archive import Archive, MAPS, VLOS
from textures import Library
from lily import playable
from music import export_music, TRACKS
from level_art import export_level_art


def unpack(archive, target, examples, progress, music=None, retro_music=None, retro_second=None, zone_music=None, sub_zone_music=None):
    target.mkdir(parents=True, exist_ok=True)
    libraries = {}
    for index, name in VLOS.items():
        if name == "ARN":
            continue
        progress(f"Decoding {name} images")
        library = Library(archive, target, index, name.lower())
        for image in library.headers:
            library.image(image)
        libraries[name] = library
    (target / "maps").mkdir(exist_ok=True)
    levels = [{"scene": name + ".ffs"} for name in MAPS.values() if not name.endswith("M")]
    progress("Reading level select artwork")
    art_count, titles = export_level_art(archive,target,levels)
    streams = {f"L_TUNES{i}.STR": stream for i, stream in enumerate(
        (music, retro_music, retro_second, zone_music, sub_zone_music), 1)}
    music_files = {}
    for key, (filename, *_) in TRACKS.items():
        stream = streams[filename]
        if stream:
            progress(f"Decoding {key} from {filename}")
        music_files[key] = export_music(stream, target, key) if stream else ""
    progress("Preparing single-player levels")
    playable(archive, target, libraries, examples, titles, levels, music_files, progress)
    original = target / "original"
    original.mkdir(exist_ok=True)
    (original / "FROGPSX.MWD").write_bytes(archive.data)
    (original / "FROGPSX.MWI").write_bytes(archive.mwi)
    manifest = {"source": archive.version, "sha256": hashlib.sha256(archive.data).hexdigest(),
                "startup": "maps/SUB1.ffs", "levels": levels,
                "playable": [entry["scene"] for entry in levels],
                "retroMusic": music_files["original1"], "retroSecondMusic": music_files["original2"],
                "music": music_files["suburbia1"], "suburbiaSecondMusic": music_files["suburbia2"],
                "images": art_count+sum(len(lib.exported) for lib in libraries.values())}
    (target / "project.json").write_text(json.dumps(manifest, indent=2), encoding="utf8")
    return manifest


def install(archive, destination, examples, progress=print, music=None, retro_music=None, retro_second=None, zone_music=None, sub_zone_music=None):
    destination = Path(destination).absolute()
    if destination.exists():
        raise FileExistsError(f"Choose a new folder. {destination} already exists.")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix=".lilypad-") as temp:
        stage = Path(temp) / "content"
        manifest = unpack(archive,stage,Path(examples),progress,music,retro_music,retro_second,zone_music,sub_zone_music)
        if destination.exists():
            raise FileExistsError(f"Destination already exists: {destination}")
        stage.rename(destination)
    return manifest


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("destination", type=Path)
    parser.add_argument("--mwd", type=Path)
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--music", type=Path, help="Optional L_TUNES1.STR XA stream")
    parser.add_argument("--retro-music", type=Path, help="Optional L_TUNES2.STR XA stream")
    parser.add_argument("--retro-second", type=Path, help="Optional L_TUNES3.STR XA stream")
    parser.add_argument("--zone-music", type=Path, help="Optional L_TUNES4.STR XA stream")
    parser.add_argument("--sub-zone-music", type=Path, help="Optional L_TUNES5.STR XA stream")
    parser.add_argument("--source", type=Path, help="Development only: original project with separate MWI")
    args = parser.parse_args()
    if args.source and not (args.mwd or args.exe):
        from source_data import SourceData
        source = SourceData(args.source)
        track = args.source/"merge"/"L_TUNES1.STR"
        if args.music is None and track.is_file():
            args.music = track
        retro = args.source/"merge"/"L_TUNES2.STR"
        if args.retro_music is None and retro.is_file():
            args.retro_music = retro
        second = args.source/"merge"/"L_TUNES3.STR"
        if args.retro_second is None and second.is_file():
            args.retro_second = second
        zone = args.source/"merge"/"L_TUNES4.STR"
        if args.zone_music is None and zone.is_file():
            args.zone_music = zone
        sub_zone = args.source/"merge"/"L_TUNES5.STR"
        if args.sub_zone_music is None and sub_zone.is_file():
            args.sub_zone_music = sub_zone
    elif args.mwd and args.exe and not args.source:
        source = Archive(args.mwd, args.exe)
    else:
        parser.error("Provide both --mwd and --exe, or --source.")
    install(source, args.destination, Path(__file__).resolve().parents[1]/"examples",
            music=args.music, retro_music=args.retro_music, retro_second=args.retro_second,
            zone_music=args.zone_music, sub_zone_music=args.sub_zone_music)
