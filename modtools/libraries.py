"""The libraries inside the game, and what each is built from."""

from dataclasses import dataclass
from pathlib import Path

from modtools.inputs import public_root
from modtools.objects import Cache

TREE = "{tree}/"  # stands for the source tree in paths that otherwise start in the workspace
C55 = "inputs/uplink155/contrib"


@dataclass(frozen=True)
class Library:
    name: str
    root: str  # where the compiler runs, sources and includes start here
    sources: tuple[str, ...]  # patterns
    flags: tuple[str, ...]
    includes: tuple[str, ...]  # below root, or with {tree}/ or inputs/ or public/ in front
    compiler: str = "g++-7"

    def files(self, ws: Path, tree: Path) -> dict[str, str]:
        """Every source below root, by the name its object gets."""
        root = _place(self.root, ws, tree)
        prefix = self.root.removeprefix(TREE) if self.root.startswith(TREE) else self.name
        found = dict.fromkeys(
            path.relative_to(root).as_posix()
            for pattern in self.sources
            for path in sorted(root.glob(pattern))
        )
        return {f"{prefix}/{name}": name for name in found}


OPTIMIZED = ("-O2", "-fno-strict-aliasing", "-w")
TERRA = Library(
    "terra",
    "{tree}/contrib/terra/src",
    ("*.c", "*/*.c"),
    ("-O2", "-fno-strict-aliasing"),
    (".",),
    "gcc-7",
)
CRISSCROSS = Library(
    "CrissCross", "inputs/crisscross/source", ("*.cpp",), OPTIMIZED, ("public/container/shims", ".")
)
TCP4U = Library(
    *("tcp4u", f"{C55}/tcp4u.331", ("src/*.c",), (*OPTIMIZED, "-DUNIX", "-DLinux")),
    *(("Include",), "gcc-7"),
)
IRC_FILES = (
    *("irc.cpp", "socket.cpp", "CrossThreadsMessagingDevice.cpp"),
    *("linux/windows.cpp", "linux/missing.cpp", "linux/winsock.cpp"),
)
LIB = "inputs/lib"
FREETYPE = f"{LIB}/freetype-2.5.0.1/freetype-2.5.0.1"
UNRAR = f"{LIB}/unrarsrc-4.2.4/unrar"
# See lists/libraries.md
LIBRARIES = (
    CRISSCROSS,
    TERRA,
    Library(
        *("zlib", f"{LIB}/zlib-1.2.8/zlib-1.2.8"),
        tuple(f"{n}.c" for n in "adler32 crc32 deflate trees zutil inflate inftrees inffast".split()),
        (*OPTIMIZED, "-D_LARGEFILE64_SOURCE=1", "-DHAVE_HIDDEN"),
        *((".",), "gcc-7"),
    ),
    Library(
        *("freetype", FREETYPE),
        (
            *(f"src/base/{n}.c" for n in "ftbase ftbitmap ftinit ftsystem".split()),
            *(f"src/{n}/{n}.c" for n in "autofit raster sfnt smooth truetype".split()),
        ),
        (*OPTIMIZED, "-DFT2_BUILD_LIBRARY", "-DFT_CONFIG_MODULES_H=<ftmodule.h>"),
        ("public/container/shims/freetype", "include"),
        "gcc-7",
    ),
    Library(
        *("FTGL", f"{LIB}/ftgl-2.1.3-rc5/ftgl-2.1.3~rc5"),
        (
            *(f"src/FTFont/{n}.cpp" for n in ("FTFont", "FTBitmapFont")),
            *(f"src/FTGlyph/{n}.cpp" for n in ("FTGlyph", "FTBitmapGlyph")),
            *(f"src/{n}.cpp" for n in "FTCharmap FTFace FTGlyphContainer FTLibrary FTSize".split()),
        ),
        (*OPTIMIZED, "-fpermissive"),
        ("src", ".", f"{FREETYPE}/include", "public/container/shims/ftgl"),
    ),
    Library(
        *("unrar", UNRAR),
        tuple(
            f"{n}.cpp"
            for n in (
                "arcread archive cmddata consio crc crypt encname errhnd extinfo extract filcreat"
                " file filefn filestr find getbits global list match options pathfn rarvm rawread"
                " rdwrfn recvol resource rijndael rs savepos scantree secpassword sha1 smallfn"
                " strfn strlist system timefn ulinks unicode unpack volume"
            ).split()
        ),
        (*OPTIMIZED, "-fpermissive", "-DUNRAR"),
        (".",),
    ),
    TCP4U,
    Library(
        *("irclib", "{tree}/contrib/irclib"),
        IRC_FILES,
        (*OPTIMIZED, "-fpermissive"),
        ("linux", "{tree}/lib/mmgr"),
        ),
    Library(
        *("archive reader", "{tree}/contrib/unrar", ("*.cpp",)),
        (*OPTIMIZED, "-fpermissive", "-DUNRAR"),
        (".", UNRAR),
        ),
)


def _place(name: str, ws: Path, tree: Path) -> Path:
    if name.startswith(TREE):
        return tree / name.removeprefix(TREE)
    return public_root() / name.removeprefix("public/") if name.startswith("public/") else ws / name


# The system's libraries, by the names the linker knows
SYSTEM = tuple("SDL_image SDL_mixer SDL sqlite3 png16 GLU GL Xrandr X11 pthread".split())


def compile_libraries(
    ws: Path, tree: Path, libraries: tuple[Library, ...] = LIBRARIES
) -> tuple[dict[str, Path], dict[str, str]]:
    """Objects and errors by source. Those inside the tree have their paths in it."""
    cache = Cache(ws / "private/analysis/objects")
    objects, errors = {}, {}
    for library in libraries:
        includes, mounts = [], {}
        for n, include in enumerate(library.includes):
            if include.startswith((TREE, "inputs/", "public/")):
                mounts[f"/library/{n}"] = _place(include, ws, tree)
                include = f"/library/{n}"
            includes.append(include)
        files = library.files(ws, tree)
        root = _place(library.root, ws, tree)
        built, failed = cache.build(
            root, list(files.values()), library.flags, includes, mounts, library.compiler
        )
        names = {name: shown for shown, name in files.items()}
        objects |= {names[name]: path for name, path in built.items()}
        errors |= {names[name]: text for name, text in failed.items()}
    cache.prune()
    return objects, errors
