# Tiled to Jo Engine MAP exporter

Export the tile layers in a Tiled TMX map as separate Jo Engine `.MAP` files:

```sh
python3 tools/tiled_to_jo_map.py projFiles/maps/z1a1.tmx \
  --output-dir cd/LVL/ZONE1/MAP \
  --image-names tools/z1a1_image_names.json
```

By default, output names use the first four characters of the TMX filename and
a layer name:

- A layer named `Graphics` exports to `Z1A1G.MAP`.
- A layer named `Collision` exports to `Z1A1C.MAP`.

Other layer names retain the two-digit fallback, such as `Z1A1_03.MAP`.
Empty tile layers are skipped. The exporter prints the source layer name and
non-empty tile count for each output. Use `--prefix` to choose another
one-to-four-character filename prefix.

The exporter reads external TSX tilesets and CSV, XML, or base64 (optionally
zlib/gzip-compressed) tile data. It preserves relative infinite-map chunk
positions, layer grid positions, group offsets, and whole-pixel offsets. The
combined tile origin is shifted to `(0, 0)`, since Jo Engine maps are placed
relative to the level origin. Blank GID 0 cells are omitted. Tilesets must be
image collections with one image per tile; single-image atlas tilesets cannot
be represented by a Jo Engine `.MAP` tile entry.

Jo Engine expects sprite filenames in ISO 8.3 form. The exporter uses each
tileset tile image's basename, uppercases it, and changes its extension to
`.TGA` by default. For converted or shortened runtime filenames, set a string
custom property named `joengineName` on that Tiled tileset tile, or use the
optional JSON image-name mapping (keys are source image basenames). The tile
property takes precedence over the JSON mapping. For example, map
`underground.png` to `UNDERG.TGA`. The referenced sprite images must also be
loaded in the game's texture pack.

Tile custom integer properties named `joengineAttribute` are exported as the
optional fourth MAP field. Z1A1 uses `1` for flat collision, `2` for a
right-rising slope, and `3` for a left-rising slope.

Only orthogonal tile layers are exported to `.MAP` files. Object layers named
`MOD` and `OBJ` are handled separately below; other object and image layers are
not exported. Flipped/rotated tiles, fractional tile-layer offsets,
unsupported encodings, and names that exceed Jo Engine's filename limits are
reported as errors.

Point objects in a Tiled object layer named `MOD` are exported as a separate
`.MODMAP` file in the sibling `MOD` directory (or `--mod-output-dir`). The filename is
`<prefix>.MODMAP`, such as `Z1A1.MODMAP`. `House_1` maps to `HOUSE.JOM`;
instances with a numeric or descriptive suffix use the text before `_`.
Set a custom `joengineModel` property on an object to override the JOM
filename. Each line is:

```text
HOUSE.JOM	97	415
```

Gameplay placements from an object layer named `OBJ` are exported to a
separate `.OBJMAP` beside the `.MODMAP` (or to `--obj-output-dir`). The filename
is `<prefix>.OBJMAP`, such as `Z1A1.OBJMAP`. Supported names are `Start`,
`End`, `Checkpoint_N`, and `Enemy1_N`/`Enemy2_N`. The existing test map's
`Check_N` and `Enemy_N` names are accepted as aliases for `Checkpoint_N` and
`Enemy1_N`. If an `OBJ` layer exists, it must contain exactly one `Start`;
`End` is optional and unique. Checkpoint and enemy IDs must be positive and
unique within their type, and at most 16 of each may be exported. Both object
layers are optional, but each may appear at most once. Any object in either
layer must be a named point object of a supported type.

Each `.OBJMAP` line is:

```text
START	100	200
```

Object coordinates are normalized against the same infinite-map origin used
for the exported tile MAP files. Objects without an `OBJ` layer produce no
`.OBJMAP`; a playable level must provide its own start placement.

Run the exporter tests with:

```sh
python3 -m unittest discover -s tests
```

## Convert transparent PNGs to keyed TGA

Install Pillow into the Python environment you will use to run the converter:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install Pillow
```

Convert editable PNG sources from `projFiles/cd/LVL/<ZONE>/TEX/` into runtime
TGAs in `cd/LVL/<ZONE>/TEX/`:

```sh
image-tools/bin/python tools/png_to_keyed_tga.py \
  projFiles/cd/LVL/ZONE1/TEX \
  --output-dir cd/LVL/ZONE1/TEX
```

The script preserves the PNG's RGB pixels wherever alpha is greater than zero;
alpha at or below zero becomes the color key. Use `--alpha-threshold 127` to
make pixels with alpha 0 through 127 transparent. TGA is written in 24-bit RGB,
so partial transparency is flattened rather than preserved. The output name is
the input basename plus `.TGA`; existing files are left untouched unless
`--overwrite` is given. Use `--key-color RRGGBB` to choose another key color.

## Convert PNG sprites to Jo Engine BIN

Convert a PNG spritesheet into Jo Engine's 16-bit Saturn RGB555 `.BIN` format:

```sh
python3 tools/png_to_jo_bin.py "path/to/sprite.png" \
  --output cd/CHAR/REI/IDLE.BIN
```

The file starts with little-endian 16-bit width and height values, followed by
one 16-bit pixel per image pixel. Bit 15 marks opaque pixels; transparent
pixels are zero. RGB channels are reduced to five bits each, matching Jo
Engine's `JO_COLOR_RGB` and BIN loader. Partial alpha is opaque by default;
use `--alpha-threshold 127` to treat alpha values 0 through 127 as transparent.
Pass a directory instead of a file and `--output-dir` to batch-convert PNGs.
Existing output files are not overwritten unless `--overwrite` is given.
Use `--output` for a single file when you need to choose the runtime filename.

Run the converter tests with:

```sh
python3 -m unittest discover -s tests -p test_png_to_jo_bin.py
```
