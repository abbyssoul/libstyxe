"""Add one release to a checkout of conan-center-index without rewriting older recipes."""
import argparse
import hashlib
import re
import shutil
from pathlib import Path

import yaml

from package import VERSION


def prepend(path, section, version, entry):
    if path.exists():
        text = path.read_text()
        if version in yaml.safe_load(text)[section]:
            raise ValueError(f"{version} already exists in {path}")
    else:
        text = f"{section}:\n"

    # Preserve existing formatting, comments, patches and version mappings.
    text, count = re.subn(rf"^{section}:\s*$", f"{section}:\n{entry}", text, count=1, flags=re.MULTILINE)
    if not count or version not in yaml.safe_load(text)[section]:
        raise ValueError(f"Could not extend {path}")
    path.write_text(text.rstrip() + "\n")


def prepare(index, archive, version, local=False):
    if not VERSION.fullmatch(version):
        raise ValueError("Invalid release version")
    if archive.name != f"libstyxe-{version}-source.tar.gz":
        raise ValueError("Source archive must match the release version")

    url = f"https://github.com/abbyssoul/libstyxe/releases/download/v{version}/{archive.name}"
    if local:
        url = archive.resolve().as_uri()
    checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
    recipe = index / "recipes/libstyxe"
    folder = recipe / "all"
    if not recipe.exists():
        folder.mkdir(parents=True)
        shutil.copyfile("ci/conancenter/conanfile.py", folder / "conanfile.py")
        tests = folder / "test_package"
        tests.mkdir()
        for name in ("CMakeLists.txt", "conanfile.py", "example.cpp"):
            shutil.copyfile(Path("test_package") / name, tests / name)
    elif not (folder / "conanfile.py").is_file():
        raise ValueError("Existing recipe uses a different layout")

    prepend(recipe / "config.yml", "versions", version, f'  "{version}":\n    folder: all')
    prepend(folder / "conandata.yml", "sources", version,
            f'  "{version}":\n    url: "{url}"\n    sha256: "{checksum}"')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("index", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("version")
    parser.add_argument("--local", action="store_true", help="Use the local archive for a pre-publication test")
    args = parser.parse_args()
    prepare(args.index, args.archive, args.version, args.local)
