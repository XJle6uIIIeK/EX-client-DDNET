from pathlib import Path
import sys
import zipfile

build = Path("build-ex")
archive = Path(sys.argv[1])
excluded = {"qm-soda-helper.exe", "qm-nmt-hook64.dll", "qm-nmt-helper.exe",
            "qm-nmt-bootstrap.dll", "qm-music-helper.exe", "BestClient-LICENSE.txt"}
release_dir = Path(__file__).with_name("release_files")
excluded.update({"ex-nmt-hook64.dll", "ex-nmt-bootstrap.dll"})
root_files = {name: (release_dir / name).read_bytes()
              for name in ("storage.cfg", "license.txt", "steam_appid.txt")}
files = {p.relative_to(build): p for p in (build / "DDNet.exe", build / "DDNet-Server.exe", *build.glob("*.dll"))
         if p.name not in excluded}
for path in (build / "data").rglob("*"):
    relative = path.relative_to(build)
    # An incremental build can still contain assets from before the EX rename.
    if path.name.startswith("qm_") or path.name == "qmclient.metal":
        continue
    if path.is_file() and relative.parts[1] not in {"wiki", "qmclient", "exclient"}:
        files[relative] = path

# Use the tracked assets so stale files from previous builds cannot leak into the release.
files[Path("data/languages/russian.txt")] = Path("data/languages/russian.txt")
for directory in (Path("data/wiki"), Path("data/exclient")):
    for path in directory.rglob("*"):
        if path.is_file() and path.name != "notices.txt":
            files[path] = path

with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED, compresslevel=2) as out:
    for relative, source in sorted(files.items()):
        out.write(source, "exclient/" + relative.as_posix())
    for name, contents in root_files.items():
        out.writestr("exclient/" + name, contents)

with zipfile.ZipFile(archive) as release:
    assert release.testzip() is None
    assert len(release.namelist()) == len(set(release.namelist()))
    assert not excluded.intersection(Path(name).name for name in release.namelist())
    for name, contents in root_files.items():
        assert release.read("exclient/" + name) == contents
    assert "exclient/data/exclient/gui_logo.png" in release.namelist()
    assert all("/qmclient/" not in n and "/qm/" not in n and not n.endswith("/notices.txt") for n in release.namelist())
    assert release.read("exclient/DDNet.exe") == (build / "DDNet.exe").read_bytes()
    assert release.read("exclient/DDNet-Server.exe") == (build / "DDNet-Server.exe").read_bytes()
    print(archive, len(release.namelist()), archive.stat().st_size)
