#!/usr/bin/env python3
"""Make one folder of the editor and a game, for somebody without the repository.

Takes the toolchain's and the game's package of the same commit (a snapshot's two archives), and what they leave out
from that commit of this repository: the game's description for the editor, and what the game does not read of its
content. What is handed back is the folder bin/assets of it; the record written beside the zip says what each file was
(docs/architecture/target/v2/tools-handoff-declaration.zh-Hant.md, section 3; docs/releasing.zh-Hant.md).
"""

import argparse
import hashlib
import json
from pathlib import Path
import posixpath
import re
import subprocess
import sys
import tarfile
import time
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "build"), str(ROOT / "build/acceptance/common")]
from content_contract import CONTENT_JSON, decode_json, read_catalogs, validate_content
from package_contract import manifest_path, validate_manifest

TOP = "gyo-editor"
# The terrain's own files, and who made what: the author goes on from them.
AUTHORS = ("maps-src/", "LICENSES/")
# Where the editor looks for builds of the game, from the folder above games/ (tools/editor/foundation, FindBuild).
BUILD = "bin/build/target/_build/pack"

LAUNCHER = """@echo off
if not exist "%~dp0bin\\{editor}" (
  echo Unzip the whole folder first, then open Editor.cmd in the unzipped folder.
  pause
  exit /b 1
)
pushd "%~dp0bin"
{editor} open games/{product}
if not "%errorlevel%"=="0" pause
popd
"""

README = """GYO Editor  ({commit})

■ 日本語

1. この zip を、自分が書き込めるフォルダー（デスクトップなど）に全部展開して、Editor.cmd を開きます。
   署名がないので、Windows が一度止めます。「詳細情報」→「実行」を押してください。
2. 編集して Ctrl+S で保存します。Ctrl+P で、そのままゲームを試せます。
   ゲームの検査に通らない変更は「下書き」として残り、次に開いたときに続きから編集できます。
3. 終わったら、bin の中の assets フォルダーを丸ごと zip にして渡してください。
   保存していない変更は入りません。

・一緒に出る黒いウィンドウはそのままにしてください。閉じるとエディターも閉じます
  （保存していない変更は下書きに残ります）。
・新しい版を受け取ったら、先に今の assets を渡してから、新しい版で始めてください。
  古い assets を新しい版にコピーしないでください。
・道をふさぐ物（ドア、宝箱、撤離地点など）を動かしたり、地形を変えたり、新しいマップを作ったりすると、
  試したときにモンスターが道を間違えたり、まっすぐ向かってきたりします。壊れたのではありません。
  受け取ったあと、こちらで直します。
・モンスターのいるマップには、まだ小道具を置かないでください。モンスターは小道具をよけられません。

■ English

1. Unzip all of it into a folder you can write to (the desktop, say), and open Editor.cmd.
   It is not signed, so Windows stops it once: press "More info", then "Run anyway".
2. Edit, and save with Ctrl+S. Ctrl+P plays the game with what you made.
   What the game does not accept stays as a draft, and is there the next time you open the editor.
3. When you are done, zip the whole folder "assets" inside "bin" and send it back.
   Changes you did not save are not in it.

- Leave the black window beside the editor alone. Closing it closes the editor too
  (what you did not save is kept as a draft).
- When you get a new version, first send back the assets you have, then start from the new one.
  Do not copy old assets into it.
- After you move something that is in the way (a door, a chest, an extraction point), change the terrain or make a new map, monsters take
  wrong ways or come straight at you when you try it. You broke nothing: we put it right once you have sent it back.
- Do not put props in a map with monsters yet: they do not walk round them.
"""


class PackError(Exception):
    pass


def git(*arguments) -> bytes:
    done = subprocess.run(["git", "-C", str(ROOT), *arguments], capture_output=True)
    if done.returncode != 0:
        raise PackError(f"git {' '.join(arguments[:2])}: {done.stderr.decode(errors='replace').strip()}")
    return done.stdout


def committed(commit: str, folder: str) -> dict[str, bytes]:
    """Every file of the commit under the folder, by its path in there."""
    listed = git("ls-tree", "-r", "-z", "--name-only", commit, "--", folder).decode().split("\0")
    return {path.removeprefix(f"{folder}/"): git("cat-file", "blob", f"{commit}:{path}") for path in listed if path}


class Package:
    """An archive of build/ci/common/archive_package.py, read whole: its files by their path under its top folder."""

    def __init__(self, archive: Path):
        self.files, self.programs = {}, set()
        with tarfile.open(archive, "r:gz") as members:
            for member in members:
                if member.isdir():
                    continue
                path = member.name.split("/", 1)[1]
                self.files[path] = members.extractfile(member).read()  # what a link names, for a link
                if member.mode & 0o100:
                    self.programs.add(path)
        metadata = json.loads(self.files["build_metadata.json"])
        self.commit, self.product, self.platform = (metadata[key] for key in ("source_revision", "product", "platform"))
        self.manifest = validate_manifest(json.loads(self.files[manifest_path(self.product)]), self.product, self.platform)

    def program(self, name: str) -> str:
        executable = self.manifest["executables"].get(name)
        if executable is None:
            raise PackError(f"the {self.product} package of {self.commit[:9]} has no program {name}")
        return executable["path"]

    def shared(self) -> dict[str, bytes]:
        """What the programs need beside them, and the licenses of what they are made with (build/cmake/GyoLicenses.cmake)."""
        native = set(self.manifest["native_files"])
        return {path: data for path, data in self.files.items()
                if path in native or (path.startswith("share/") and path != manifest_path(self.product))}


def as_committed(packed: bytes, source: bytes | None) -> bytes | None:
    """The file as the author's repository has it, when what was packaged is that one; None when it is another. The checkout
    that was packaged may have written its lines another way, which would look like a change once it is handed back."""
    if source is None:
        return None
    pointer = re.match(rb"version https://git-lfs\.github\.com/spec/v1\noid sha256:([0-9a-f]{64})\n", source)
    if pointer:
        return packed if hashlib.sha256(packed).hexdigest().encode() == pointer[1] else None
    return source if packed.replace(b"\r\n", b"\n") == source.replace(b"\r\n", b"\n") else None


def catalog_entries(read) -> tuple[set[str], dict[str, dict]]:
    """The content's catalogs, and every entry of them by id. read gives a content file's bytes."""
    content = decode_json(read(CONTENT_JSON).decode())
    validate_content(content)
    catalogs = read_catalogs(content, lambda name: decode_json(read(name).decode(), name))
    return set(catalogs), {entry["id"]: entry for catalog in catalogs.values() for entry in catalog["assets"]}


def processed_files(packed, source) -> tuple[set[str], set[str]]:
    """The catalogs, and the files the build made of the repository's (build/asset_processing.py): it writes their entries
    again, each still of the same file."""
    catalogs, deployed = catalog_entries(packed)
    _, written = catalog_entries(source)
    if [(name, entry["type"], entry["path"]) for name, entry in deployed.items()] != \
            [(name, entry["type"], entry["path"]) for name, entry in written.items()]:
        raise PackError("the package's catalog does not list what the commit's does")
    return catalogs, {entry["path"] for name, entry in deployed.items() if entry != written[name]}


def text(value: str, *, mark: bool = False) -> bytes:
    return value.replace("\n", "\r\n").encode("utf-8-sig" if mark else "utf-8")


def document(value) -> bytes:
    return (json.dumps(value, indent=2, ensure_ascii=False) + "\n").encode()


def compose(tools: Package, game: Package, source: dict[str, bytes]) -> tuple[dict[str, bytes], set[str]]:
    """The folder's files, and those of them that are programs. source is the content as the commit has it."""
    product, commit = game.product, game.commit
    editor = tools.program("editor.main")
    game.program(f"{product}.inspect")  # without it the editor has nobody to ask
    programs = {executable["role"]: executable["path"] for executable in game.manifest["executables"].values()}
    files = {**tools.shared(), editor: tools.files[editor], **game.shared(), **{path: game.files[path] for path in programs.values()}}

    content = f"bin/assets/{product}/"
    for path, data in game.files.items():
        if path.startswith(content):
            files[path] = as_committed(data, source.get(path.removeprefix(content))) or data
    files.update({content + path: data for path, data in source.items() if path.startswith(AUTHORS)})
    files[content + "_editor/version.json"] = document({"schema": "gyo.editor_package", "version": 1, "source_revision": commit})
    description = f"games/{product}/editor/description.json"
    files[f"bin/{description}"] = git("cat-file", "blob", f"{commit}:{description}")

    bake = f"{BUILD}/content/{product}/bake.json"
    where = {role: posixpath.relpath(path, posixpath.dirname(bake)) for role, path in sorted(programs.items())}
    files[bake] = document({"version": 1, "product": product, "programs": where})
    files["Editor.cmd"] = text(LAUNCHER.format(editor=posixpath.basename(editor), product=product))
    files["README.txt"] = text(README.format(commit=commit[:9]), mark=True)
    return files, (tools.programs | game.programs) & files.keys()


def write_zip(output: Path, files: dict[str, bytes], programs: set[str]) -> None:
    now = time.localtime()[:6]
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path, data in sorted(files.items()):
            entry = zipfile.ZipInfo(f"{TOP}/{path}", now)
            entry.external_attr = (0o100755 if path in programs else 0o100644) << 16
            archive.writestr(entry, data, zipfile.ZIP_DEFLATED)


def check(output: Path, product: str, commit: str, source: dict[str, bytes]) -> dict:
    """Reads what was written as the editor would; the record of its content (docs/releasing.zh-Hant.md)."""
    with zipfile.ZipFile(output) as archive:
        files = {name.removeprefix(f"{TOP}/"): archive.read(name) for name in archive.namelist()}
    bake = f"{BUILD}/content/{product}/bake.json"
    for role, relative in json.loads(files[bake])["programs"].items():
        path = posixpath.normpath(posixpath.join(posixpath.dirname(bake), relative))
        if not files.get(path):
            raise PackError(f"bake.json's {role} is not in the package: {path}")
    if missing := {f"share/gyo/products/{one}/THIRD_PARTY_NOTICES.txt" for one in ("toolchain", product)} - files.keys():
        raise PackError(f"the licenses are not in the package: {sorted(missing)}")
    description = f"bin/games/{product}/editor/description.json"
    content = posixpath.normpath(posixpath.join(f"bin/games/{product}", json.loads(files[description])["content"]))
    if f"{content}/{CONTENT_JSON}" not in files:
        raise PackError(f"the description's content is not in the package: {content}")
    if files["Editor.cmd"].count(b"\n") != files["Editor.cmd"].count(b"\r\n"):
        raise PackError("Editor.cmd has lines that do not end as Windows wants them")

    packed = {path.removeprefix(f"{content}/"): data for path, data in files.items() if path.startswith(f"{content}/")}
    packed.pop("_editor/version.json")
    catalogs, processed = processed_files(packed.__getitem__, source.__getitem__)
    differs = {path for path, data in packed.items() if as_committed(data, source.get(path)) is None}
    if differs - catalogs != processed:
        raise PackError(f"these differ from {commit[:9]} for no known reason: {sorted((differs - catalogs) ^ processed)}")
    return {"schema": "gyo.editor_package_record", "version": 1, "source_revision": commit, "files": [
        {"path": f"{product}/{path}", "sha256": hashlib.sha256(data).hexdigest(), **({"processed": True} if path in processed else {})}
        for path, data in sorted(packed.items())]}


def pack(tools_archive: Path, game_archive: Path, folder: Path) -> Path:
    tools, game = Package(tools_archive), Package(game_archive)
    if (tools.commit, tools.platform) != (game.commit, game.platform):
        raise PackError("the packages are not of one commit and platform: "
                        f"{tools.product} {tools.commit} {tools.platform}, {game.product} {game.commit} {game.platform}")
    source = committed(game.commit, f"assets/{game.product}")  # an error when the commit is not here
    output = folder / f"gyo-editor-{game.platform}-{game.commit[:9]}.zip"
    record = output.with_suffix(".record.json")
    for path in (output, record):
        if path.exists():
            raise PackError(f"it is there already: {path}")
    folder.mkdir(parents=True, exist_ok=True)
    # Under another name until all of it is right.
    made, written = (path.with_name(f"{path.name}.part") for path in (output, record))
    try:
        write_zip(made, *compose(tools, game, source))
        written.write_bytes(document(check(made, game.product, game.commit, source)))
        written.rename(record)
        made.rename(output)
    finally:
        for path in (made, written):
            path.unlink(missing_ok=True)
    return output


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tools", type=Path, required=True, help="gyo-toolchain-<platform>.tar.gz")
    parser.add_argument("--game", type=Path, required=True, help="gyo-<game>-<platform>.tar.gz")
    parser.add_argument("--output", type=Path, required=True, help="the folder the zip and its record go to")
    arguments = parser.parse_args()
    try:
        print(pack(arguments.tools, arguments.game, arguments.output))
    except (PackError, OSError, LookupError, ValueError, EOFError, tarfile.TarError) as error:
        print(f"pack_editor: {type(error).__name__}: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
