# Libraries inside the game

`port/libraries.txt` names those that only a version for players has.

| Library | Version | Licence |
|---|---|---|
| zlib | 1.2.8 | zlib |
| FreeType | 2.5.0 | FreeType or GPL 2 |
| FTGL | 2.1.3-rc5 | MIT |
| UnRAR | 4.2.4 | UnRAR freeware |
| tcp4u | 3.31, as with Uplink 1.55 | LGPL 2 or later |
| irclib | as with Uplink 1.55, changed | none stated |
| wrapper around UnRAR | as with Uplink 1.55, changed | none stated |
| CrissCross | see README | see its COPYING |
| terra | rebuilt | unknown |

## Sources

SHA-256 values are in `manifests/libraries.sha256`. The archives go to
`inputs/lib/` in the workspace.

- zlib: https://www.zlib.net/fossils/zlib-1.2.8.tar.gz
- FreeType: https://download.savannah.gnu.org/releases/freetype/freetype-old/freetype-2.5.0.1.tar.gz
- FTGL: http://archive.ubuntu.com/ubuntu/pool/universe/f/ftgl/ftgl_2.1.3~rc5.orig.tar.gz
  (the download at SourceForge refuses scripts)
- UnRAR: https://www.rarlab.com/rar/unrarsrc-4.2.4.tar.gz
- tcp4u and irclib: `contrib` of the Uplink 1.55 source, not published here

## Notes

- FreeType uses only the modules autofit, truetype, raster, sfnt and smooth, see
  `container/shims/freetype/ftmodule.h`. Of FTGL only the bitmap fonts are used.
- irclib and the wrapper around UnRAR belong to Uplink 1.55, came without a licence, and are patched
  like the game. The wrapper has two functions of the class `CmdExtract` from UnRAR 4.2.4 with a few
  more lines, which UnRAR's licence allows with the notice that is in the file. Versions for players do
  not use UnRAR.
- terra, in `contrib/terra/src` of the patched tree, is a small library for files, texts, lists,
  sockets and screens. Its source was not found anywhere, so what the game needs of it was written
  again. Its origin and licence are unknown.
