"""Build and test a tagged release from a clean copy of the tracked source files."""
import argparse
import json
import os
import platform
import re
import shlex
import shutil
import subprocess
import tempfile
from pathlib import Path


VERSION = re.compile(r"(?:0|[1-9]\d*)(?:\.(?:0|[1-9]\d*)){2}(?:-[A-Za-z0-9]+(?:[.-][A-Za-z0-9]+)*)?", re.ASCII)


def stage_source(source, version):
    files = subprocess.check_output(["git", "ls-files", "-z"], text=True)
    for name in files.rstrip("\0").split("\0"):
        target = source / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(name, target)

    # Conan's version override alone leaves the installed macros and getVersion() stale.
    header = source / "include/styxe/version.hpp"
    text = header.read_text()
    for field, number in zip(("MAJOR", "MINOR", "BUILD"), version.split("-")[0].split(".")):
        define = f"#define STYXE_VERSION_{field}"
        text, count = re.subn(rf"^{define} \d+$", f"{define} {number}", text, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f"Expected one {define} in {header}")
    text, count = re.subn(r'^#define STYXE_VERSION_STRING ".*"$', f'#define STYXE_VERSION_STRING "{version}"',
                          text, flags=re.MULTILINE)
    if count != 1:
        raise ValueError(f"Missing version string in {header}")
    header.write_text(text)


def package(version, work, output):
    source = work / f"libstyxe-{version}"
    stage_source(source, version)
    if platform.system() == "Linux":
        shutil.make_archive(str(output / f"{source.name}-source"), "gztar", work, source.name)

    subprocess.run(["bash", "ci/export-deps.sh"], cwd=source, check=True)
    graph = subprocess.check_output([
        "conan", "create", ".", f"--version={version}", "-s", "compiler.cppstd=17",
        "--build=libstyxe/*", "--build=missing", "-c", "libsolace/*:tools.build:skip_test=True", "--format=json",
    ], cwd=source)
    nodes = json.loads(graph)["graph"]["nodes"].values()
    packages = {node["name"]: Path(node["package_folder"]) for node in nodes
                if node.get("name") in ("libstyxe", "libsolace")}

    # Include the exact static dependency used by this build and both licenses.
    bundle = work / f"{source.name}-{platform.system().lower()}-{platform.machine()}"
    for name in ("libstyxe", "libsolace"):
        root = packages[name]
        for folder in ("include", "lib"):
            shutil.copytree(root / folder, bundle / folder, dirs_exist_ok=True)
        shutil.copytree(root / "licenses", bundle / "licenses" / name)

    # Check the installed layout without access to Conan's CMake generators.
    pcdir = bundle / "lib/pkgconfig"
    # Conan normally generates this descriptor for consumers via PkgConfigDeps.
    solace = next(node["version"] for node in nodes if node.get("name") == "libsolace")
    (pcdir / "libsolace.pc").write_text(
        "prefix=${pcfiledir}/../..\nName: libsolace\nDescription: Solace C++ library\n"
        f"Version: {solace}\n"
        "Libs: -L${prefix}/lib -lsolace\nLibs.private: -lm\nCflags: -I${prefix}/include\n")
    env = dict(os.environ, PKG_CONFIG_PATH=str(pcdir), PKG_CONFIG_LIBDIR=str(pcdir))
    actual = subprocess.check_output(["pkg-config", "--modversion", "libstyxe"], env=env, text=True)
    if actual.strip() != version:
        raise ValueError(f"Expected {version}, found {actual.strip()}")
    flags = subprocess.check_output(["pkg-config", "--static", "--cflags", "--libs", "libstyxe"],
                                    env=env, text=True)
    subprocess.run(["c++", "-std=c++17", source / "test_package/example.cpp", *shlex.split(flags),
                    "-o", work / "consumer"], check=True)
    subprocess.run([work / "consumer", version], check=True)
    shutil.make_archive(str(output / bundle.name), "gztar", work, bundle.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    args = parser.parse_args()
    if not args.tag.startswith("v") or not VERSION.fullmatch(args.tag[1:]):
        parser.error("Expected vMAJOR.MINOR.PATCH with an optional prerelease suffix")
    destination = Path("build/dist").resolve()
    destination.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        package(args.tag[1:], Path(tmp), destination)
