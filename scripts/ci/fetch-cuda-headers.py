"""Stage the CUDA driver headers that turn on NVIDIA VFG and RTX Video SR.

CMakeLists.txt only defines VEYRA_HAVE_CUDA_DRIVER_HEADERS when
VEYRA_CUDA_DRIVER_INCLUDE_DIR holds cuda.h. Without it VfgBackend and
VfxSrBackend compile to stubs that report the runtime as absent, so the package
carries the Video Effects DLLs and the interface still says they are missing.
The author's machine has the CUDA toolkit; a clean machine and the CI runner do
not, so the build silently loses both features.

The headers come from NVIDIA's own `nvidia-cuda-runtime-cu12` wheel on PyPI,
checked by size and digest before anything is extracted. They are a build input
only: nothing from this wheel enters the package or the repository.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import urllib.request
import zipfile

WHEEL = "nvidia_cuda_runtime_cu12-12.9.79-py3-none-win_amd64.whl"
URL = ("https://files.pythonhosted.org/packages/59/df/"
       "e7c3a360be4f7b93cee39271b792669baeb3846c58a4df6dfcf187a7ffab/" + WHEEL)
SIZE = 3591604
SHA256 = "8e018af8fa02363876860388bd10ccb89eb9ab8fb0aa749aaf58430a9f7c4891"
INCLUDE = "nvidia/cuda_runtime/include/"


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            sha.update(block)
    return sha.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True,
                        help="Directory that receives cuda.h and its siblings")
    parser.add_argument("--cache", type=Path, help="Where to keep the downloaded wheel")
    args = parser.parse_args()

    wheel = args.cache or (args.output.parent / WHEEL)
    if not (wheel.is_file() and wheel.stat().st_size == SIZE and digest(wheel) == SHA256):
        wheel.parent.mkdir(parents=True, exist_ok=True)
        print(f"downloading {URL}")
        with urllib.request.urlopen(URL, timeout=300) as response, wheel.open("wb") as handle:
            shutil.copyfileobj(response, handle, 1 << 20)
    size, found = wheel.stat().st_size, digest(wheel)
    if size != SIZE or found != SHA256:
        raise SystemExit(f"Unexpected wheel identity {size} bytes sha256={found}")
    print(f"wheel identity verified: {WHEEL} {size} bytes")

    args.output.mkdir(parents=True, exist_ok=True)
    count = 0
    with zipfile.ZipFile(wheel) as archive:
        for name in archive.namelist():
            if not name.startswith(INCLUDE) or name.endswith("/"):
                continue
            relative = Path(name[len(INCLUDE):])
            if relative.is_absolute() or ".." in relative.parts:
                raise SystemExit("Refusing wheel member " + name)
            target = args.output / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            with archive.open(name) as source, target.open("wb") as handle:
                shutil.copyfileobj(source, handle)
            count += 1
    if not (args.output / "cuda.h").is_file():
        raise SystemExit("The wheel did not carry cuda.h")
    print(f"staged {count} headers in {args.output}")


if __name__ == "__main__":
    main()
