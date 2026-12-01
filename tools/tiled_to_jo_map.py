#!/usr/bin/env python3
"""Export Tiled TMX tile layers as Jo Engine MAP sprite-placement files."""

from __future__ import annotations

import argparse
import gzip
import json
import re
import sys
import xml.etree.ElementTree as ET
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple


GID_MASK = 0x0FFFFFFF
JO_MAX_FILENAME_LENGTH = 12
JO_MAX_BASENAME_LENGTH = 8
JO_MAX_EXTENSION_LENGTH = 3
MAX_MODEL_PLACEMENTS = 32


class ExportError(Exception):
    """An input map cannot be represented by Jo Engine MAP files."""


@dataclass(frozen=True)
class Tileset:
    first_gid: int
    end_gid: int
    source_path: Path
    images: dict[int, str]
    properties: dict[int, dict[str, str]]
    has_atlas_image: bool


@dataclass(frozen=True)
class TileLayer:
    name: str
    entries: list[str]


@dataclass(frozen=True)
class ModelPlacement:
    filename: str
    x: int
    y: int


@dataclass(frozen=True)
class GameplayObjectPlacement:
    """A validated gameplay placement from an OBJ layer."""
    name: str
    x: int
    y: int
    object_type: str
    instance_id: int = 0
    enemy_type: int = 0


def _jo_filename(
    source: str,
    extension: str,
    override: str | None,
    property_name: str = "joengineName",
) -> str:
    if override:
        filename = override.strip().upper()
    else:
        filename = f"{Path(source).stem}{extension}".upper()

    if "/" in filename or "\\" in filename or filename.count(".") != 1:
        raise ExportError(
            f"invalid Jo Engine filename {filename!r}; use an 8.3 filename"
        )
    basename, file_extension = filename.rsplit(".", 1)
    if (
        not basename
        or len(basename) > JO_MAX_BASENAME_LENGTH
        or not file_extension
        or len(file_extension) > JO_MAX_EXTENSION_LENGTH
        or len(filename) > JO_MAX_FILENAME_LENGTH
        or not re.fullmatch(r"[A-Z0-9_]+", basename)
        or not re.fullmatch(r"[A-Z0-9]+", file_extension)
    ):
        raise ExportError(
            f"{filename!r} is not a valid Jo Engine 8.3 filename; "
            f"set a valid {property_name!r} property on the Tiled object or tile"
        )
    return filename


def _tile_properties(tile: ET.Element) -> dict[str, str]:
    properties = tile.find("properties")
    if properties is None:
        return {}
    return {
        prop.attrib["name"]: prop.attrib.get("value", prop.text or "")
        for prop in properties.findall("property")
        if "name" in prop.attrib
    }


def _load_tileset(map_path: Path, element: ET.Element) -> Tileset:
    first_gid = int(element.attrib["firstgid"])
    source = element.attrib.get("source")
    if source:
        tileset_path = (map_path.parent / source).resolve()
        try:
            root = ET.parse(tileset_path).getroot()
        except (OSError, ET.ParseError) as exc:
            raise ExportError(f"cannot read tileset {tileset_path}: {exc}") from exc
    else:
        tileset_path = map_path
        root = element

    images: dict[int, str] = {}
    properties: dict[int, dict[str, str]] = {}
    for tile in root.findall("tile"):
        tile_id = int(tile.attrib["id"])
        properties[tile_id] = _tile_properties(tile)
        image = tile.find("image")
        if image is not None and image.attrib.get("source"):
            images[tile_id] = image.attrib["source"]

    atlas_image = root.find("image") is not None
    tile_count = int(root.attrib.get("tilecount", "0"))
    if tile_count <= 0 and images:
        tile_count = max(images) + 1
    return Tileset(
        first_gid=first_gid,
        end_gid=first_gid + tile_count,
        source_path=tileset_path,
        images=images,
        properties=properties,
        has_atlas_image=atlas_image,
    )


def _decode_csv(text: str, expected_count: int, context: str) -> list[int]:
    try:
        values = [int(value.strip()) for value in text.split(",") if value.strip()]
    except ValueError as exc:
        raise ExportError(f"{context}: invalid CSV tile data") from exc
    if len(values) != expected_count:
        raise ExportError(
            f"{context}: expected {expected_count} tile values, found {len(values)}"
        )
    return values


def _layer_values(
    layer: ET.Element, map_width: int, map_height: int, context: str
) -> list[tuple[int, int, int]]:
    data = layer.find("data")
    if data is None:
        raise ExportError(f"{context}: tile layer has no data")
    encoding = data.attrib.get("encoding", "")
    compression = data.attrib.get("compression")
    if encoding not in ("", "csv", "base64"):
        raise ExportError(
            f"{context}: unsupported tile data encoding {encoding!r}"
        )
    if compression not in (None, "", "zlib", "gzip"):
        raise ExportError(
            f"{context}: unsupported tile data compression {compression!r}"
        )

    values: list[tuple[int, int, int]] = []
    chunks = data.findall("chunk")
    if chunks:
        for chunk in chunks:
            width = int(chunk.attrib["width"])
            height = int(chunk.attrib["height"])
            x = int(chunk.attrib["x"])
            y = int(chunk.attrib["y"])
            if encoding == "csv":
                gids = _decode_csv(
                    chunk.text or "", width * height, f"{context} chunk ({x}, {y})"
                )
            elif encoding == "base64":
                gids = _decode_base64(
                    chunk.text or "",
                    width * height,
                    compression,
                    f"{context} chunk ({x}, {y})",
                )
            else:
                gids = [
                    int(tile.attrib["gid"])
                    for tile in chunk.findall("tile")
                ]
                if len(gids) != width * height:
                    raise ExportError(
                        f"{context} chunk ({x}, {y}): "
                        f"expected {width * height} tile values, found {len(gids)}"
                    )
            values.extend(
                (x + col, y + row, gids[row * width + col])
                for row in range(height)
                for col in range(width)
            )
        return values

    width = int(layer.attrib.get("width", map_width))
    height = int(layer.attrib.get("height", map_height))
    if encoding == "csv":
        gids = _decode_csv(data.text or "", width * height, context)
    elif encoding == "base64":
        gids = _decode_base64(data.text or "", width * height, compression, context)
    else:
        gids = [int(tile.attrib["gid"]) for tile in data.findall("tile")]
        if len(gids) != width * height:
            raise ExportError(
                f"{context}: expected {width * height} tile values, found {len(gids)}"
            )
    return [
        (col, row, gids[row * width + col])
        for row in range(height)
        for col in range(width)
    ]


def _decode_base64(
    text: str, expected_count: int, compression: str | None, context: str
) -> list[int]:
    import base64

    try:
        raw = base64.b64decode("".join(text.split()), validate=True)
        if compression == "zlib":
            raw = zlib.decompress(raw)
        elif compression == "gzip":
            raw = gzip.decompress(raw)
    except (ValueError, zlib.error, OSError) as exc:
        raise ExportError(f"{context}: invalid base64 tile data") from exc
    expected_bytes = expected_count * 4
    if len(raw) != expected_bytes:
        raise ExportError(
            f"{context}: expected {expected_bytes} bytes of tile data, "
            f"found {len(raw)}"
        )
    return [
        int.from_bytes(raw[offset : offset + 4], "little")
        for offset in range(0, expected_bytes, 4)
    ]


def _find_tileset(gid: int, tilesets: list[Tileset], context: str) -> tuple[Tileset, int]:
    for tileset in reversed(tilesets):
        tile_id = gid - tileset.first_gid
        if tile_id >= 0 and (tileset.end_gid <= tileset.first_gid or gid < tileset.end_gid):
            return tileset, tile_id
    raise ExportError(f"{context}: GID {gid} does not belong to a listed tileset")


def _export_layer(
    layer: ET.Element,
    layer_name: str,
    parent_tile_x: int,
    parent_tile_y: int,
    parent_pixel_x: float,
    parent_pixel_y: float,
    origin_x: int,
    origin_y: int,
    tile_width: int,
    tile_height: int,
    map_width: int,
    map_height: int,
    tilesets: list[Tileset],
    image_extension: str,
    image_names: dict[str, str],
) -> TileLayer:
    context = f"layer {layer_name!r}"
    tile_x = parent_tile_x + int(layer.attrib.get("x", "0"))
    tile_y = parent_tile_y + int(layer.attrib.get("y", "0"))
    pixel_x = parent_pixel_x + float(layer.attrib.get("offsetx", "0"))
    pixel_y = parent_pixel_y + float(layer.attrib.get("offsety", "0"))
    if not pixel_x.is_integer() or not pixel_y.is_integer():
        raise ExportError(f"{context}: pixel offsets must be whole numbers")

    entries: list[str] = []
    for cell_x, cell_y, raw_gid in _layer_values(
        layer, map_width, map_height, context
    ):
        if raw_gid == 0:
            continue
        gid = raw_gid & GID_MASK
        if gid == 0:
            continue
        if gid != raw_gid:
            raise ExportError(
                f"{context}: flipped/rotated tiles are not supported by Jo MAP files"
            )

        tileset, tile_id = _find_tileset(gid, tilesets, context)
        source = tileset.images.get(tile_id)
        if source is None:
            if tileset.has_atlas_image:
                raise ExportError(
                    f"{context}: tileset {tileset.source_path.name} uses a single "
                    "atlas image. Jo MAP files require one image per tile; use "
                    "an image-collection tileset."
                )
            raise ExportError(
                f"{context}: tile ID {tile_id} in {tileset.source_path.name} "
                "has no per-tile image"
            )

        filename = _jo_filename(
            source,
            image_extension,
            tileset.properties.get(tile_id, {}).get("joengineName")
            or image_names.get(Path(source).name.lower()),
        )
        attribute_value = tileset.properties.get(tile_id, {}).get(
            "joengineAttribute"
        )
        attribute = ""
        if attribute_value:
            try:
                parsed_attribute = int(attribute_value)
            except ValueError as exc:
                raise ExportError(
                    f"{context}: joengineAttribute must be an integer from 0 to 255"
                ) from exc
            if not 0 <= parsed_attribute <= 255:
                raise ExportError(
                    f"{context}: joengineAttribute must be an integer from 0 to 255"
                )
            attribute = f"\t{parsed_attribute}"
        x = (cell_x + tile_x - origin_x) * tile_width + int(pixel_x)
        y = (cell_y + tile_y - origin_y) * tile_height + int(pixel_y)
        if not (-32768 <= x <= 32767 and -32768 <= y <= 32767):
            raise ExportError(f"{context}: tile coordinate ({x}, {y}) is out of range")
        entries.append(f"{filename}\t{x}\t{y}{attribute}")
    return TileLayer(layer_name, entries)


def _tile_layer_specs(
    root: ET.Element,
) -> list[tuple[ET.Element, str, int, int, float, float]]:
    specs: list[tuple[ET.Element, str, int, int, float, float]] = []

    def visit(
        parent: ET.Element,
        group_name: str,
        parent_tile_x: int,
        parent_tile_y: int,
        parent_pixel_x: float,
        parent_pixel_y: float,
    ) -> None:
        for child in parent:
            if child.tag == "layer":
                name = "/".join(
                    filter(None, (group_name, child.attrib.get("name", "Layer")))
                )
                specs.append(
                    (
                        child,
                        name,
                        parent_tile_x,
                        parent_tile_y,
                        parent_pixel_x,
                        parent_pixel_y,
                    )
                )
            elif child.tag == "group":
                name = "/".join(
                    filter(None, (group_name, child.attrib.get("name", "Group")))
                )
                visit(
                    child,
                    name,
                    parent_tile_x + int(child.attrib.get("x", "0")),
                    parent_tile_y + int(child.attrib.get("y", "0")),
                    parent_pixel_x + float(child.attrib.get("offsetx", "0")),
                    parent_pixel_y + float(child.attrib.get("offsety", "0")),
                )

    visit(root, "", 0, 0, 0.0, 0.0)
    return specs


def _nonempty_tile_layer_specs(
    specs: list[tuple[ET.Element, str, int, int, float, float]],
    map_width: int,
    map_height: int,
) -> list[tuple[ET.Element, str, int, int, float, float]]:
    return [
        spec
        for spec in specs
        if any(
            gid & GID_MASK
            for _, _, gid in _layer_values(
                spec[0], map_width, map_height, f"layer {spec[1]!r}"
            )
        )
    ]


def _map_tile_origin(root: ET.Element) -> tuple[int, int]:
    map_width = int(root.attrib["width"])
    map_height = int(root.attrib["height"])
    specs = _nonempty_tile_layer_specs(
        _tile_layer_specs(root),
        map_width,
        map_height,
    )
    if not specs:
        raise ExportError("map has no non-empty tile layers")

    origins: list[tuple[int, int]] = []
    for layer, _, parent_x, parent_y, _, _ in specs:
        layer_x = parent_x + int(layer.attrib.get("x", "0"))
        layer_y = parent_y + int(layer.attrib.get("y", "0"))
        data = layer.find("data")
        chunks = data.findall("chunk") if data is not None else []
        if chunks:
            origins.extend(
                (layer_x + int(chunk.attrib["x"]), layer_y + int(chunk.attrib["y"]))
                for chunk in chunks
            )
        else:
            origins.append((layer_x, layer_y))
    return min(x for x, _ in origins), min(y for _, y in origins)


def export_map(
    map_path: Path,
    image_extension: str = ".TGA",
    image_names: dict[str, str] | None = None,
) -> list[TileLayer]:
    try:
        root = ET.parse(map_path).getroot()
    except (OSError, ET.ParseError) as exc:
        raise ExportError(f"cannot read map {map_path}: {exc}") from exc
    if root.tag != "map":
        raise ExportError("input file is not a Tiled TMX map")
    if root.attrib.get("orientation") != "orthogonal":
        raise ExportError("only orthogonal Tiled maps are supported")

    tile_width = int(root.attrib["tilewidth"])
    tile_height = int(root.attrib["tileheight"])
    map_width = int(root.attrib["width"])
    map_height = int(root.attrib["height"])
    if tile_width <= 0 or tile_height <= 0:
        raise ExportError("map tile dimensions must be positive")

    tilesets = sorted(
        (_load_tileset(map_path, item) for item in root.findall("tileset")),
        key=lambda tileset: tileset.first_gid,
    )
    if not tilesets:
        raise ExportError("map has no tilesets")
    for index, tileset in enumerate(tilesets[:-1]):
        if tileset.end_gid <= tileset.first_gid:
            tilesets[index] = Tileset(
                first_gid=tileset.first_gid,
                end_gid=tilesets[index + 1].first_gid,
                source_path=tileset.source_path,
                images=tileset.images,
                properties=tileset.properties,
                has_atlas_image=tileset.has_atlas_image,
            )

    layer_specs = _tile_layer_specs(root)
    if not layer_specs:
        raise ExportError("map has no tile layers")
    layer_specs = _nonempty_tile_layer_specs(layer_specs, map_width, map_height)
    if not layer_specs:
        raise ExportError("map has no non-empty tile layers")

    origin_x, origin_y = _map_tile_origin(root)

    result = [
        _export_layer(
            layer,
            name,
            parent_x,
            parent_y,
            parent_pixel_x,
            parent_pixel_y,
            origin_x,
            origin_y,
            tile_width,
            tile_height,
            map_width,
            map_height,
            tilesets,
            image_extension,
            image_names or {},
        )
        for (
            layer,
            name,
            parent_x,
            parent_y,
            parent_pixel_x,
            parent_pixel_y,
        ) in layer_specs
    ]
    return [layer for layer in result if layer.entries]


def export_gameplay_object_placements(
    map_path: Path,
    origin_x: int = 0,
    origin_y: int = 0,
    tile_width: int = 0,
    tile_height: int = 0,
) -> list[GameplayObjectPlacement]:
    """Export OBJ layer objects as gameplay placements.

    Supported object names:
        - Start: sets player start position
        - End: marks level completion target
        - Checkpoint_N: checkpoint respawn points (N is a positive integer)
        - Enemy1_N: Enemy Type 1 enemy placements (N is an instance number)
        - Enemy2_N: Enemy Type 2 enemy placements (N is an instance number)

    Only point objects are supported. Unknown object names are rejected.
    """
    try:
        root = ET.parse(map_path).getroot()
    except (OSError, ET.ParseError) as exc:
        raise ExportError(f"cannot read map {map_path}: {exc}") from exc
    if root.tag != "map":
        raise ExportError("input file is not a Tiled TMX map")

    if tile_width <= 0:
        tile_width = int(root.attrib["tilewidth"])
    if tile_height <= 0:
        tile_height = int(root.attrib["tileheight"])

    placements: list[GameplayObjectPlacement] = []
    seen_checkpoints: set[int] = set()
    seen_enemies: set[tuple[int, int]] = set()
    start_count = 0
    end_count = 0
    obj_layer_count = 0

    def parse_object_name(
        name: str,
    ) -> tuple[str, str, int, int] | None:
        if name == "Start":
            return "START", "start", 0, 0
        if name == "End":
            return "END", "end", 0, 0

        match = re.fullmatch(r"(?:Checkpoint|Check)_(\d+)", name)
        if match:
            instance_id = int(match.group(1))
            if instance_id > 0:
                return (
                    f"CHECKPOINT_{instance_id}",
                    "checkpoint",
                    instance_id,
                    0,
                )
            return None

        match = re.fullmatch(r"Enemy([12])_(\d+)", name)
        if match:
            enemy_type = int(match.group(1))
            instance_id = int(match.group(2))
        else:
            legacy_match = re.fullmatch(r"Enemy_(\d+)", name)
            if legacy_match:
                enemy_type = 1
                instance_id = int(legacy_match.group(1))
            else:
                return None
        if instance_id <= 0:
            return None
        return (
            f"ENEMY{enemy_type}_{instance_id}",
            "enemy",
            instance_id,
            enemy_type,
        )

    def visit(parent: ET.Element, parent_pixel_x: float, parent_pixel_y: float) -> None:
        nonlocal start_count, end_count, obj_layer_count
        for child in parent:
            if child.tag == "objectgroup" and child.attrib.get("name") == "OBJ":
                obj_layer_count += 1
                if obj_layer_count > 1:
                    raise ExportError("map contains more than one OBJ object layer")
                pixel_x = parent_pixel_x + float(child.attrib.get("offsetx", "0"))
                pixel_y = parent_pixel_y + float(child.attrib.get("offsety", "0"))
                for obj in child.findall("object"):
                    obj_name = obj.attrib.get("name", "").strip()
                    parsed = parse_object_name(obj_name)
                    if parsed is None:
                        raise ExportError(
                            f"unknown OBJ object name {obj_name!r}; "
                            "use Start, End, Checkpoint_N, Enemy1_N, or Enemy2_N"
                        )
                    object_shapes = [
                        item for item in obj if item.tag != "properties"
                    ]
                    if len(object_shapes) != 1 or object_shapes[0].tag != "point":
                        raise ExportError(
                            f"OBJ object {obj_name!r} must be a point object"
                        )
                    try:
                        raw_x = float(obj.attrib["x"]) + pixel_x
                        raw_y = float(obj.attrib["y"]) + pixel_y
                    except (KeyError, ValueError) as exc:
                        raise ExportError(
                            f"object {obj.attrib.get('name', 'unnamed')!r} "
                            "has invalid coordinates"
                        ) from exc
                    x = round(raw_x - (origin_x * tile_width))
                    y = round(raw_y - (origin_y * tile_height))
                    if not (-32768 <= x <= 32767 and -32768 <= y <= 32767):
                        raise ExportError(
                            f"object {obj.attrib.get('name', 'unnamed')!r} "
                            f"coordinate ({x}, {y}) is out of range"
                        )

                    name, object_type, instance_id, enemy_type = parsed
                    if object_type == "start":
                        start_count += 1
                        if start_count > 1:
                            raise ExportError("OBJ layer contains more than one Start")
                    elif object_type == "end":
                        end_count += 1
                        if end_count > 1:
                            raise ExportError("OBJ layer contains more than one End")
                    elif object_type == "checkpoint":
                        if instance_id in seen_checkpoints:
                            raise ExportError(
                                f"duplicate checkpoint ID {instance_id} at "
                                f"({x}, {y}); previous at unknown position"
                            )
                        if len(seen_checkpoints) >= 16:
                            raise ExportError("OBJ layer exceeds 16 checkpoints")
                        seen_checkpoints.add(instance_id)
                    else:
                        enemy_key = (enemy_type, instance_id)
                        if enemy_key in seen_enemies:
                            raise ExportError(
                                f"duplicate Enemy{enemy_type} ID {instance_id} at "
                                f"({x}, {y}); previous at unknown position"
                            )
                        if len(seen_enemies) >= 16:
                            raise ExportError("OBJ layer exceeds 16 enemies")
                        seen_enemies.add(enemy_key)

                    placements.append(
                        GameplayObjectPlacement(
                            name,
                            x,
                            y,
                            object_type,
                            instance_id,
                            enemy_type,
                        )
                    )

            elif child.tag == "group":
                visit(
                    child,
                    parent_pixel_x + float(child.attrib.get("offsetx", "0")),
                    parent_pixel_y + float(child.attrib.get("offsety", "0")),
                )

    visit(root, 0.0, 0.0)
    if obj_layer_count and start_count != 1:
        raise ExportError("OBJ layer must contain exactly one Start object")
    return placements


def _output_prefix(value: str) -> str:
    prefix = re.sub(r"[^A-Za-z0-9_]", "", value).upper()
    if not prefix or len(prefix) > 4:
        raise ExportError("output prefix must be 1 to 4 letters, digits, or underscores")
    return prefix


def _output_filename(prefix: str, layer_name: str, index: int) -> str:
    leaf_name = layer_name.rsplit("/", 1)[-1].strip().lower()
    suffix = {"graphics": "G", "collision": "C"}.get(leaf_name)
    if suffix is not None:
        return f"{prefix}{suffix}.MAP"
    return f"{prefix}_{index:02}.MAP"


def _object_properties(obj: ET.Element) -> dict[str, str]:
    properties = obj.find("properties")
    if properties is None:
        return {}
    return {
        prop.attrib["name"]: prop.attrib.get("value", prop.text or "")
        for prop in properties.findall("property")
        if "name" in prop.attrib
    }


def _model_filename(obj: ET.Element) -> str:
    override = _object_properties(obj).get("joengineModel")
    name = override.strip() if override else obj.attrib.get("name", "").strip()
    if not name:
        raise ExportError("Tiled object in the MOD layer has no name")
    if not override:
        name = name.split("_", 1)[0]
    if not name.lower().endswith(".jom"):
        name = f"{name}.JOM"
    return _jo_filename(name, ".JOM", name, "joengineModel")


def export_model_placements(
    map_path: Path,
    origin_x: int = 0,
    origin_y: int = 0,
    tile_width: int = 0,
    tile_height: int = 0,
) -> list[ModelPlacement]:
    try:
        root = ET.parse(map_path).getroot()
    except (OSError, ET.ParseError) as exc:
        raise ExportError(f"cannot read map {map_path}: {exc}") from exc
    if root.tag != "map":
        raise ExportError("input file is not a Tiled TMX map")

    if tile_width <= 0:
        tile_width = int(root.attrib["tilewidth"])
    if tile_height <= 0:
        tile_height = int(root.attrib["tileheight"])

    placements: list[ModelPlacement] = []
    mod_layer_count = 0

    def visit(parent: ET.Element, parent_pixel_x: float, parent_pixel_y: float) -> None:
        nonlocal mod_layer_count
        for child in parent:
            if child.tag == "objectgroup" and child.attrib.get("name") == "MOD":
                mod_layer_count += 1
                if mod_layer_count > 1:
                    raise ExportError("map contains more than one MOD object layer")
                pixel_x = parent_pixel_x + float(child.attrib.get("offsetx", "0"))
                pixel_y = parent_pixel_y + float(child.attrib.get("offsety", "0"))
                for obj in child.findall("object"):
                    object_shapes = [
                        item for item in obj if item.tag != "properties"
                    ]
                    if len(object_shapes) != 1 or object_shapes[0].tag != "point":
                        raise ExportError(
                            f"MOD object {obj.attrib.get('name', 'unnamed')!r} "
                            "must be a point object"
                        )
                    try:
                        raw_x = float(obj.attrib["x"]) + pixel_x
                        raw_y = float(obj.attrib["y"]) + pixel_y
                    except (KeyError, ValueError) as exc:
                        raise ExportError(
                            f"object {obj.attrib.get('name', 'unnamed')!r} "
                            "has invalid coordinates"
                        ) from exc
                    x = round(raw_x - (origin_x * tile_width))
                    y = round(raw_y - (origin_y * tile_height))
                    if not (-32768 <= x <= 32767 and -32768 <= y <= 32767):
                        raise ExportError(
                            f"object {obj.attrib.get('name', 'unnamed')!r} "
                            f"coordinate ({x}, {y}) is out of range"
                        )
                    if len(placements) >= MAX_MODEL_PLACEMENTS:
                        raise ExportError(
                            f"MOD layer exceeds {MAX_MODEL_PLACEMENTS} models"
                        )
                    placements.append(ModelPlacement(_model_filename(obj), x, y))
            elif child.tag == "group":
                visit(
                    child,
                    parent_pixel_x + float(child.attrib.get("offsetx", "0")),
                    parent_pixel_y + float(child.attrib.get("offsety", "0")),
                )

    visit(root, 0.0, 0.0)
    return placements


def _read_image_names(path: Path | None) -> dict[str, str]:
    if path is None:
        return {}
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ExportError(f"cannot read image-name mapping {path}: {exc}") from exc
    if not isinstance(value, dict) or any(
        not isinstance(key, str) or not isinstance(name, str)
        for key, name in value.items()
    ):
        raise ExportError("image-name mapping must be a JSON object of strings")
    return {key.lower(): name for key, name in value.items()}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Export Tiled TMX tile layers as Jo Engine MAP files."
    )
    parser.add_argument("map", type=Path, help="source .tmx map")
    parser.add_argument(
        "-o",
        "--output-dir",
        type=Path,
        default=None,
        help="destination directory (defaults to the map's directory)",
    )
    parser.add_argument(
        "--prefix",
        default=None,
        help="up to four-character MAP filename prefix (defaults to map filename)",
    )
    parser.add_argument(
        "--image-extension",
        default=".TGA",
        help="runtime sprite extension to use (default: .TGA)",
    )
    parser.add_argument(
        "--image-names",
        type=Path,
        default=None,
        help="JSON mapping from tileset image basenames to runtime filenames",
    )
    parser.add_argument(
        "--mod-output-dir",
        type=Path,
        default=None,
        help="destination for .MODMAP files (default: sibling MOD directory)",
    )
    parser.add_argument(
        "--obj-output-dir",
        type=Path,
        default=None,
        help="destination for .OBJMAP files (default: sibling MOD directory)",
    )
    args = parser.parse_args(argv)

    extension = args.image_extension.upper()
    if extension.startswith("."):
        extension = extension[1:]
    if not re.fullmatch(r"[A-Z0-9]{1,3}", extension):
        parser.error("--image-extension must be 1 to 3 letters/digits")

    try:
        prefix = _output_prefix(args.prefix or args.map.stem[:4])
        layers = export_map(
            args.map,
            f".{extension}",
            _read_image_names(args.image_names),
        )
        output_dir = args.output_dir or args.map.parent
        output_dir.mkdir(parents=True, exist_ok=True)
        for index, layer in enumerate(layers, start=1):
            output_path = output_dir / _output_filename(prefix, layer.name, index)
            output_path.write_text(
                "".join(f"{entry}\n" for entry in layer.entries),
                encoding="ascii",
                newline="\n",
            )
            print(f"{output_path}: {layer.name} ({len(layer.entries)} tiles)")

        root = ET.parse(args.map).getroot()
        tile_width = int(root.attrib["tilewidth"])
        tile_height = int(root.attrib["tileheight"])
        origin_x, origin_y = _map_tile_origin(root)

        placements = export_model_placements(
            args.map,
            origin_x,
            origin_y,
            tile_width,
            tile_height,
        )
        mod_output_dir = args.mod_output_dir or (output_dir.parent / "MOD")
        mod_output_path = mod_output_dir / f"{prefix}.MODMAP"
        if placements:
            mod_output_dir.mkdir(parents=True, exist_ok=True)
            mod_output_path.write_text(
                "".join(
                    f"{placement.filename}\t{placement.x}\t{placement.y}\n"
                    for placement in placements
                ),
                encoding="ascii",
                newline="\n",
            )
            print(
                f"{mod_output_path}: "
                f"{len(placements)} 3D model placement(s)"
            )
        elif mod_output_path.exists():
            mod_output_path.unlink()

        obj_placements = export_gameplay_object_placements(
            args.map,
            origin_x,
            origin_y,
            tile_width,
            tile_height,
        )
        if obj_placements:
            obj_output_dir = args.obj_output_dir or (
                mod_output_dir
            )
            obj_output_dir.mkdir(parents=True, exist_ok=True)
            obj_output_path = obj_output_dir / f"{prefix}.OBJMAP"
            obj_output_path.write_text(
                "".join(
                    f"{placement.name}\t{placement.x}\t{placement.y}\n"
                    for placement in obj_placements
                ),
                encoding="ascii",
                newline="\n",
            )
            print(
                f"{obj_output_path}: "
                f"{len(obj_placements)} gameplay object placement(s)"
            )
        else:
            obj_output_dir = args.obj_output_dir or mod_output_dir
            obj_output_path = obj_output_dir / f"{prefix}.OBJMAP"
            if obj_output_path.exists():
                obj_output_path.unlink()

    except (ExportError, OSError, ValueError, KeyError) as exc:
        print(f"tiled_to_jo_map: error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
