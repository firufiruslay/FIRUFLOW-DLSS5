"""Stage AMD FidelityFX SDK 2.3.0's signed DX12 runtime: FSR upscaling and frame generation.

The program looks for these three DLLs in runtime_local/amd/fidelityfx (Hardware.cpp) and turns
FSR off in the interface without them. AMD publishes them signed in the SDK repository under
Kits/FidelityFX/signedbin; its licence (Kits/FidelityFX/docs/license.md) grants redistribution,
so unlike the original's NR runtimes they can go into a public package of either flavour.

Each file is taken from the commit the v2.3.0 tag points at and pinned by size and SHA-256. The
digests are the same ones the original's 2.2.2 AMD release manifest records for these files.

  --output  receives runtime_local/amd/fidelityfx/*.dll, licenses/AMD-FIDELITYFX-LICENSE.md and
            fidelityfx-runtime-manifest.json
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import urllib.request

COMMIT = "60f4ea81909200d8542eca14dccb2628b763a9a3"  # tag v2.3.0
BASE = f"https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/{COMMIT}/Kits/FidelityFX/"
FILES = {
    "signedbin/amd_fidelityfx_loader_dx12.dll":
        (26376, "e2d85aa05a9bd9ed8b38935fdf5199372cca6f74c12015143bb6f945ee1608aa"),
    "signedbin/amd_fidelityfx_upscaler_dx12.dll":
        (28761864, "d0dcccc74a43c44ba435b7a369b456e0970d8a4464e4bd683119b374f2c9fb46"),
    "signedbin/amd_fidelityfx_framegeneration_dx12.dll":
        (40085776, "02297beedd285e822d3a64f314cf00faf378dcec0edc47ff0c4dd71b3a8c2f18"),
}
LICENCE = ("docs/license.md", 60891, "6757f2fec461238da6f84f83536ec195e8c036b1773a06f6f34301b9ed8c0963")
TARGET = "runtime_local/amd/fidelityfx/"


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            sha.update(block)
    return sha.hexdigest()


def fetch(relative, size, sha256, destination):
    if destination.is_file() and destination.stat().st_size == size and digest(destination) == sha256:
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    print(f"downloading {relative}")
    with urllib.request.urlopen(BASE + relative, timeout=600) as response, destination.open("wb") as handle:
        shutil.copyfileobj(response, handle, 1 << 20)
    if destination.stat().st_size != size or digest(destination) != sha256:
        raise SystemExit(f"Unexpected identity for {relative}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True, help="Where downloads are kept")
    args = parser.parse_args()

    rows = []
    for relative, (size, sha256) in FILES.items():
        cached = args.cache / Path(relative).name
        fetch(relative, size, sha256, cached)
        target = args.output / TARGET / cached.name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(cached, target)
        rows.append({"path": TARGET + cached.name, "name": cached.name, "size": size, "sha256": sha256,
                     "signer": "Advanced Micro Devices, Inc.", "source": f"AMD FidelityFX SDK v2.3.0 ({COMMIT[:10]})"})
        print(f"identity verified: {cached.name}")
    relative, size, sha256 = LICENCE
    cached = args.cache / "license.md"
    fetch(relative, size, sha256, cached)
    (args.output / "licenses").mkdir(parents=True, exist_ok=True)
    shutil.copyfile(cached, args.output / "licenses/AMD-FIDELITYFX-LICENSE.md")
    (args.output / "fidelityfx-runtime-manifest.json").write_text(json.dumps({
        "source": BASE, "files": rows,
    }, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    print(f"staged {len(rows)} FidelityFX runtime files in {args.output}")


if __name__ == "__main__":
    main()
