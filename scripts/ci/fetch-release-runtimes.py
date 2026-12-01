"""Stage the GPU runtimes the original's release package ships and this one did not.

The source tree compiles DLSS SR/FG, the NVIDIA NR layer, RTX Video SR, TrueHDR,
FSR, XeSS frame generation, the beauty node, Magewell capture and the startup
music, but each finds its runtime file next to the program at run time and is
switched off in the interface when the file is absent. The author takes those
files from many places (SDKs, NVIDIA App, community builds, model zoos), several
of them local to his machine, and publishes the result in his release ZIP
together with release-runtime-manifest.json: one row per file with size,
SHA-256, version, signer and source.

This takes them from that ZIP, pinned by size and digest, and checks every file
against the manifest row inside it. It takes nothing else: the program, Qt, the
FFmpeg DLLs and the shaders are this fork's own build. runtime/nvidia-vfg comes
from NVIDIA's wheel through fetch-nvidia-vfx.py, so it is skipped here.

Two rows deserve a look before trusting the package:
- runtime/experimental/nr-ampere/nvngx_dlssnr.dll is a community build
  (ShortFuse compat-fp16, NotSigned) that makes the NR layer run on RTX 20-40.
  Only nr-original (RTX 50) is NVIDIA-signed.
- Several of these runtimes are not licensed for public redistribution. The
  package that carries them is for the channel's own machines; it is not
  published as a release or a CI artifact. windows-build.yml does not call this.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import urllib.request
import zipfile

MUSIC = {
    "media/startup-music.mp3": (1847011, "3005aa601f06a97d3968fd9fa171e870fceb4ec47586f1e950c9ed3c7875fb6a"),
    "media/startup-music-notice.txt": (317, "c961be50b667ed691f687aacf57e09f0d02f2d02620683ea1291292e9ba11ef3"),
    "media/startup-music-manifest.json": (308, "408fbe3527c58fcee2e600b748d4165c405e4b80dbf6af15a8914494f8dffc89"),
}
# One pinned release ZIP per flavour. EXTRA holds files the manifest does not cover but the
# program reads. The AMD ZIP's NR runtimes (lmxxf and the RDNA3 path) carry NVIDIA's network
# weights and nvngx_dlssnr.dll, so they are as local-only as the NVIDIA ones.
FLAVORS = {
    "NVIDIA": dict(
        archive="Veyra-2.2.1-NVIDIA-win64-portable.zip", tag="v2.2.1", size=762771397,
        sha256="e09150d1594aa9416fa27457a42b4d50b5d814e05471216bef95b9303544386b",
        prefix="Veyra-2.2.1-NVIDIA-win64-portable/versions/2.2.1/", skip=("runtime/nvidia-vfg/",),
        extra=dict(MUSIC, **{"runtime/config/ngx-local.json": (151, "a768d74b16aedf98da1c85ba2696c5085aefa1499566ad6641028cc91091d54d")})),
    "AMD": dict(
        archive="Veyra-2.2.2-AMD-win64-portable.zip", tag="v2.2.2", size=751611067,
        sha256="782f71034a224b9b43ef9941cf0dd4455231c5feb5477a7d6d8a7c76dfcdfddd",
        prefix="Veyra-2.2.2-AMD-win64-portable/versions/2.2.2/", skip=(), extra=MUSIC),
}
KEPT_FIELDS = ("fileVersion", "signer", "classification", "source", "authenticode", "experimental")


def digest_file(path):
    sha = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            sha.update(block)
    return sha.hexdigest()


def fetch(destination, pin):
    if destination.is_file() and destination.stat().st_size == pin["size"] and digest_file(destination) == pin["sha256"]:
        print(f"archive already staged: {destination}")
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    print(f"downloading {pin['url']}")
    with urllib.request.urlopen(pin["url"], timeout=1800) as response, destination.open("wb") as handle:
        shutil.copyfileobj(response, handle, 1 << 20)
    size, found = destination.stat().st_size, digest_file(destination)
    if size != pin["size"] or found != pin["sha256"]:
        raise SystemExit(f"Unexpected archive identity {size} bytes sha256={found}")


def safe(relative):
    path = PurePosixPath(relative)
    if path.is_absolute() or ".." in path.parts:
        raise SystemExit("Refusing archive member " + relative)
    return Path(*path.parts)


def copy_member(archive, prefix, relative, output, size, sha256):
    target = output / safe(relative)
    target.parent.mkdir(parents=True, exist_ok=True)
    with archive.open(prefix + relative) as source, target.open("wb") as handle:
        shutil.copyfileobj(source, handle, 1 << 20)
    found_size, found = target.stat().st_size, digest_file(target)
    if found_size != size or found != sha256.lower():
        raise SystemExit(f"Identity mismatch for {relative}: {found_size} bytes sha256={found}")
    return {"path": relative, "size": size, "sha256": found}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True, help="Where to keep the release ZIP")
    parser.add_argument("--flavor", default="NVIDIA", choices=sorted(FLAVORS))
    args = parser.parse_args()
    pin = dict(FLAVORS[args.flavor])
    pin["url"] = f"https://github.com/Likely7/Veyra-NRVideo/releases/download/{pin['tag']}/{pin['archive']}"
    PREFIX = pin["prefix"]

    fetch(args.cache, pin)
    print(f"archive identity verified: {pin['archive']} {pin['size']} bytes")
    if args.output.exists():
        shutil.rmtree(args.output)
    rows = []
    with zipfile.ZipFile(args.cache) as archive:
        manifest = json.loads(archive.read(PREFIX + "release-runtime-manifest.json"))
        for row in manifest["files"]:
            if pin["skip"] and row["path"].startswith(pin["skip"]):
                continue
            entry = copy_member(archive, PREFIX, row["path"], args.output, row["size"], row["sha256"])
            entry.update({"name": row["name"]}, **{k: row[k] for k in KEPT_FIELDS if k in row})
            rows.append(entry)
            print(f"  {row['path']}  {row['size']} bytes  {row.get('authenticode', '')}")
        for relative, (size, sha256) in pin["extra"].items():
            rows.append(copy_member(archive, PREFIX, relative, args.output, size, sha256))
        # Licence and notice texts for the components above; the packager adds
        # only those the fork's own stage does not already carry.
        licences = 0
        for info in archive.infolist():
            if info.is_dir() or not info.filename.startswith(PREFIX + "licenses/"):
                continue
            relative = info.filename[len(PREFIX):]
            target = args.output / safe(relative)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.read(info.filename))
            licences += 1
    (args.output / "release-runtimes-manifest.json").write_text(json.dumps({
        "source": pin["url"], "sourceSha256": pin["sha256"], "sourceSize": pin["size"],
        "files": rows,
    }, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    print(f"staged {len(rows)} runtime files and {licences} licence files in {args.output}")


if __name__ == "__main__":
    main()
