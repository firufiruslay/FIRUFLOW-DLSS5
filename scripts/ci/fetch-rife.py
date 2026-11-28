"""Stage RIFE frame generation: ONNX Runtime + DirectML headers and runtime, and its models.

docs/RIFE_DIRECTML.md lists what RifeDmlBackend needs. The build needs only the
two NuGet packages' headers (VEYRA_ORT_DML_ROOT); without them the backend
compiles to a stub. At run time runtime/rife must hold the three DLLs and the
two fp16 models that tools/rife_models/make_rife_models.py builds from
vs-mlrt's ONNX exports of Practical-RIFE.

Every download is pinned: the NuGet packages by the SHA-512 nuget.org publishes,
the model archives by the SHA-256 they had when this was written (the release
publishes no digest). The conversion needs onnx and onnxruntime, so --python
names an interpreter that has them; nothing is installed by this script.

  --headers  receives ort/build/native/include and dml/include (VEYRA_ORT_DML_ROOT)
  --runtime  receives the runtime/rife files, rife-runtime-manifest.json and the
             NuGet licence texts under licenses/ (the packager puts them in licenses/rife)
"""
import argparse
import base64
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[2]
NUGET = {
    "ort": ("https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.directml/1.24.4/"
            "microsoft.ml.onnxruntime.directml.1.24.4.nupkg", 12458649,
            "ZjOyv495vhfVXoTJp2utRyn8ir1TFIvCj0B9JP8QZGBXS0oFx+lY7ZCZqSdnVShQX6EtxYi2T3VOtYXcmBTV4A=="),
    "dml": ("https://api.nuget.org/v3-flatcontainer/microsoft.ai.directml/1.15.4/"
            "microsoft.ai.directml.1.15.4.nupkg", 202292617,
            "/edn9WkEq8kP1T9l2HKckYq39uPF4ezdR5kI/AK0U1zysIYPerKsubcx1suAm3LD1dTQKFP7j16gIqR7xE7yhQ=="),
}
HEADERS = {"ort": "build/native/include/", "dml": "include/"}
LICENCES = {
    "ort": {"LICENSE": "ONNXRUNTIME-LICENSE.txt", "ThirdPartyNotices.txt": "ONNXRUNTIME-ThirdPartyNotices.txt"},
    "dml": {"LICENSE.txt": "DIRECTML-LICENSE.txt", "ThirdPartyNotices.txt": "DIRECTML-ThirdPartyNotices.txt"},
}
DLLS = {
    "ort": ["runtimes/win-x64/native/onnxruntime.dll", "runtimes/win-x64/native/onnxruntime_providers_shared.dll"],
    "dml": ["bin/x64-win/DirectML.dll"],
}
MODELS_URL = "https://github.com/AmusementClub/vs-mlrt/releases/download/external-models/"
MODELS = {
    "rife_v4.26.7z": (19591599, "dfdabd84a2a3db773f87604b8cc255e94a6a72f13550d910ccd3b4ee2606cd4f"),
    "rife_v4.22_lite.7z": (16745789, "e7c3872fd217663911f0b89a5940bdc314f5a061fd5fa8639fd1674d31d2f1cf"),
}
OUTPUTS = ("rife_v4.26_fp16.onnx", "rife_v4.22_lite_fp16.onnx")


def hashed(path, algorithm):
    sha = hashlib.new(algorithm)
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            sha.update(block)
    return sha


def fetch(url, destination, check):
    if not (destination.is_file() and check(destination)):
        destination.parent.mkdir(parents=True, exist_ok=True)
        print(f"downloading {url}")
        with urllib.request.urlopen(url, timeout=1800) as response, destination.open("wb") as handle:
            shutil.copyfileobj(response, handle, 1 << 20)
        if not check(destination):
            raise SystemExit(f"Unexpected identity for {destination.name}")
    print(f"identity verified: {destination.name}")


def member(archive, name, target):
    if PurePosixPath(name).is_absolute() or ".." in PurePosixPath(name).parts:
        raise SystemExit("Refusing archive member " + name)
    target.parent.mkdir(parents=True, exist_ok=True)
    with archive.open(name) as source, target.open("wb") as handle:
        shutil.copyfileobj(source, handle, 1 << 20)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--headers", type=Path, required=True)
    parser.add_argument("--runtime", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True, help="Where downloads are kept")
    parser.add_argument("--python", type=Path, help="Interpreter with onnx and onnxruntime; without it models are skipped")
    args = parser.parse_args()

    args.runtime.mkdir(parents=True, exist_ok=True)
    rows = []
    for key, (url, size, sha512) in NUGET.items():
        package = args.cache / url.rsplit("/", 1)[1]
        fetch(url, package, lambda p, s=size, h=sha512: p.stat().st_size == s and
              base64.b64encode(hashed(p, "sha512").digest()).decode() == h)
        with zipfile.ZipFile(package) as archive:
            for name in archive.namelist():
                if name.startswith(HEADERS[key]) and not name.endswith("/"):
                    member(archive, name, args.headers / key / name)
            for name, renamed in LICENCES[key].items():
                member(archive, name, args.runtime / "licenses" / renamed)
            for name in DLLS[key]:
                member(archive, name, args.runtime / PurePosixPath(name).name)
                rows.append(PurePosixPath(name).name)

    if args.python:
        import py7zr  # noqa: PLC0415 - only needed for the models
        source = args.cache / "rife-models"
        for archive_name, (size, sha256) in MODELS.items():
            archive_path = args.cache / archive_name
            fetch(MODELS_URL + archive_name, archive_path,
                  lambda p, s=size, h=sha256: p.stat().st_size == s and hashed(p, "sha256").hexdigest() == h)
            with py7zr.SevenZipFile(archive_path) as archive:
                archive.extractall(source)
        subprocess.run([str(args.python), "-I", str(ROOT / "tools/rife_models/make_rife_models.py"),
                        str(source), str(args.runtime)], check=True)
        rows += list(OUTPUTS)
    else:
        print("no --python: models skipped, RIFE stays unavailable at run time")

    files = []
    for name in rows:
        path = args.runtime / name
        files.append({"path": f"runtime/rife/{name}", "name": name, "size": path.stat().st_size,
                      "sha256": hashed(path, "sha256").hexdigest()})
    (args.runtime / "rife-runtime-manifest.json").write_text(json.dumps({
        "source": "NuGet Microsoft.ML.OnnxRuntime.DirectML 1.24.4, Microsoft.AI.DirectML 1.15.4; "
                  "vs-mlrt external-models rife_v4.26 and rife_v4.22_lite through make_rife_models.py",
        "files": files,
    }, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    print(f"staged {len(files)} RIFE runtime files in {args.runtime}")


if __name__ == "__main__":
    sys.exit(main())
