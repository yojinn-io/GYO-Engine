"""Guard of the include boundaries between engine/, the Plugins and SDL (docs/architecture/target/v2/sdl.zh-Hant.md).

engine-includes-plugin   a file under engine/ includes a file of plugins/ (the Engine does not include plugins/;
                         a lower layer does not refer to a higher one, AGENTS.md 1.3).
sdl-outside-adapter      an SDL header is included outside the adapter directories (Design Invariant SDL-1,
                         AGENTS.md 1.4); under engine/ it is reported as such, since engine/ has no SDL at all.
adapter-included-outside a file outside the adapter directories includes a file inside them (SDL-1: the
                         adapter's interface headers sit outside them).

The adapter directories are src/adapters/sdl/ and tests/adapters/sdl/ of every sdl* Plugin: each row of
config/plugins.csv named sdl or sdl_<...>, under plugins/<dir>/. The list comes from the register, so a Plugin
added or removed there changes it.

Where an include points: a quoted include that names a file next to the including one is that file (as the
compiler looks there first; "../" included); a backslash is read as "/". engine-includes-plugin judges that file, or
else the written path (plugins/<...>, the way a Plugin's headers are included). adapter-included-outside also looks
for the scanned files whose path ends with the written name (a name found through an include directory): the text
alone does not know a target's include directories, so a name that matches files both inside and outside the adapter
directories is not judged as pointing into them.

Every root of build/cmake/GyoSourceRoots.txt is scanned. engine/ must exist and hold sources; plugins/ and the other
roots may be absent (a tree without Plugins passes) and are named in the output when they are. A file that cannot be
read as UTF-8 or a register without its columns is an error, never a clean result.

Usage: python3 plugin_boundary_guard.py [--root REPOSITORY]
Exit status 0 when clean; 1 with one line per finding; 2 on an error.
"""
import argparse
import csv
import posixpath
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "support"))
from source_roots import source_roots  # noqa: E402
from source_text import DIRECTIVE, SUFFIXES, TARGET, line_of, strip_comments_and_strings  # noqa: E402

# The shared suffixes plus Objective-C++ and Objective-C: Apple's adapters (a Metal layer) are .mm files.
SCANNED_SUFFIXES = SUFFIXES | {".m", ".mm"}
REGISTER = "config/plugins.csv"
REQUIRED_ROOT = "engine"
ADAPTER_SUBDIRECTORIES = ("src/adapters/sdl/", "tests/adapters/sdl/")
SDL_PLUGIN_NAME = re.compile(r"^sdl(?:_[a-z0-9_]+)?$")
# SDL's headers and those of its satellite libraries (SDL3_image/, SDL3_shadercross/, ...), and SDL's flat names.
SDL_HEADER = re.compile(r"^(?:SDL3/|SDL2/|SDL3_|SDL\.h$|SDL_[^/]*\.h$)")


class GuardError(Exception):
    """The guard cannot give a result: the tree or the register is not what it reads."""


def sdl_adapter_directories(root):
    """The adapter directories of the sdl* Plugins of root's register, as repository-relative prefixes."""
    path = root / REGISTER
    try:
        with path.open(encoding="utf-8", newline="") as stream:
            reader = csv.DictReader(stream)
            columns = reader.fieldnames or ()
            rows = list(reader)
    except (OSError, UnicodeDecodeError) as error:
        raise GuardError(f"{REGISTER}: cannot be read ({error})") from error
    missing = {"name", "dir"} - set(columns)
    if missing:
        raise GuardError(f"{REGISTER}: no column {', '.join(sorted(missing))}")
    directories = []
    for row in rows:
        if SDL_PLUGIN_NAME.match(row["name"] or ""):
            if not row["dir"]:
                raise GuardError(f"{REGISTER}: row '{row['name']}' has no dir")
            directories.extend(f"plugins/{row['dir']}/{sub}" for sub in ADAPTER_SUBDIRECTORIES)
    return tuple(directories)


def scanned_files(root, roots, absent):
    """{relative path: path} of the C, C++ and Objective-C files under roots; each root with none goes to absent."""
    if REQUIRED_ROOT not in roots:
        raise GuardError(f"{REQUIRED_ROOT} is not among the source roots {', '.join(roots)}")
    files = {}
    for top in roots:
        base = root / top
        found = [path for path in sorted(base.rglob("*")) if path.suffix in SCANNED_SUFFIXES and path.is_file()] \
            if base.is_dir() else []
        if not found:
            if top == REQUIRED_ROOT:
                raise GuardError(f"{top}: no C/C++ source found; is --root the repository?")
            absent.append(top)
        for path in found:
            files[path.relative_to(root).as_posix()] = path
    return files


def includes(text):
    """Yields (line, written name) per include directive outside comments and literals."""
    code = strip_comments_and_strings(text)
    # The blanking keeps every offset, so the directive found in code is read back from the text at the same place.
    for match in re.finditer(r"(?m)^.*$", code):
        directive = DIRECTIVE.match(match.group(0))
        if not directive:
            continue
        target = TARGET.match(text, match.start() + directive.end(), match.end())
        if target:
            # A backslash separator (Windows) names the same path.
            yield line_of(text, match.start()), target.group(1), target.group(2).replace("\\", "/")


class Resolver:
    """Where a written include points among the scanned files."""

    def __init__(self, files):
        self.files = files
        self.by_name = defaultdict(list)
        for relative in files:
            self.by_name[posixpath.basename(relative)].append(relative)

    def beside(self, including, kind, name):
        """The file a quoted include names next to the including one, or None."""
        if kind == '"':
            path = posixpath.normpath(posixpath.join(posixpath.dirname(including), name))
            if path in self.files:
                return path
        return None

    def __call__(self, including, kind, name):
        beside = self.beside(including, kind, name)
        if beside:
            return [beside]
        written = posixpath.normpath(name)
        if written.startswith("../"):
            return []
        return [relative for relative in self.by_name.get(posixpath.basename(written), ())
                if relative == written or relative.endswith("/" + written)]


def findings(files, adapters, read):
    """Yields one finding line per broken boundary; read(path) gives a file's text."""
    resolve = Resolver(files)

    def in_adapter(relative):
        return relative.startswith(adapters)

    for relative, path in files.items():
        in_engine = relative.startswith(REQUIRED_ROOT + "/")
        outside = not in_adapter(relative)
        for line, kind, name in includes(read(path)):
            where = f"{relative}:{line}:"
            if in_engine and (resolve.beside(relative, kind, name) or posixpath.normpath(name)).startswith("plugins/"):
                yield f"{where} engine-includes-plugin {name} (the Engine does not include plugins/)"
            pointed = resolve(relative, kind, name)
            if outside and SDL_HEADER.match(name):
                reason = "engine/ has no SDL" if in_engine else "only the sdl* Plugins' adapter directories include SDL"
                yield f"{where} sdl-outside-adapter {name} ({reason}, SDL-1)"
            elif outside and pointed and all(in_adapter(p) for p in pointed):
                yield (f"{where} adapter-included-outside {name} -> {', '.join(pointed)} "
                       f"(the adapter's interface headers sit outside its directory, SDL-1)")


def read_utf8(path):
    try:
        # utf-8-sig: a byte order mark (an editor's "UTF-8 with signature") would hide a directive on line 1.
        return path.read_text(encoding="utf-8-sig")
    except (OSError, UnicodeDecodeError) as error:
        raise GuardError(f"{path}: cannot be read as UTF-8 ({error})") from error


def check(root, roots=None, absent=None):
    """The finding lines of the tree at root (empty when clean); raises GuardError when it cannot tell."""
    adapters = sdl_adapter_directories(root)
    try:
        files = scanned_files(root, source_roots() if roots is None else roots, [] if absent is None else absent)
    except OSError as error:
        raise GuardError(f"the source roots cannot be listed ({error})") from error
    return list(findings(files, adapters, read_utf8))


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    args = parser.parse_args(argv)
    absent = []
    try:
        problems = check(args.root.resolve(), absent=absent)
    except GuardError as error:
        print(f"Plugin boundary guard: error: {error}", file=sys.stderr)
        return 2
    for top in absent:
        print(f"Plugin boundary guard: root {top} holds no C/C++ source; nothing to scan there")
    for line in problems:
        print(f"Plugin boundary guard: {line}")
    if problems:
        print(f"Plugin boundary guard: {len(problems)} findings (see docs/architecture/target/v2/sdl.zh-Hant.md)")
        return 1
    print("Plugin boundary guard: engine/ includes no Plugin; SDL is included only in the sdl* adapter directories")
    return 0


if __name__ == "__main__":
    sys.exit(main())
