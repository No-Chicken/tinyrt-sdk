"""Subset an app-supplied font into the TinyRT TRFNT001 bitmap section."""
from io import BytesIO
from pathlib import Path
import hashlib
import re
import struct


SECTION_KIND = 5
SECTION_LIMIT = 512 * 1024
SOURCE_LIMIT = 64 * 1024 * 1024
GLYPH_LIMIT = 8000
SIZES = (18, 24, 36, 48)
HEADER = struct.Struct("<8sHH5I")
FACE = struct.Struct("<HHhH6I")
GLYPH = struct.Struct("<IHBBbbH")
TOKEN = re.compile(r'/\*.*?\*/|//[^\r\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)


def font_paths(root, spec, sources, local_file):
    """Validate the manifest and identify the app-local inputs it uses."""
    if spec is None:
        return {}
    if (
        not isinstance(spec, dict)
        or not {"source", "sizes"} <= spec.keys()
        or spec.keys() - {"source", "sizes", "chars_file", "charset", "license"}
        or spec.get("charset", "auto") != "auto"
    ):
        raise ValueError('font requires source, sizes and optionally chars_file, charset="auto", license')
    sizes = spec["sizes"]
    if (
        not isinstance(sizes, list) or not sizes
        or any(type(px) is not int or px not in SIZES for px in sizes)
        or len(set(sizes)) != len(sizes)
    ):
        raise ValueError("font sizes must be unique values from 18, 24, 36, 48")

    paths = {key: local_file(root, spec[key]) for key in ("source", "chars_file", "license") if key in spec}
    if paths["source"].suffix.lower() not in (".ttf", ".otf"):
        raise ValueError("font source must be an app-relative TTF or OTF file")
    candidates = set(sources)
    for candidate in (*root.glob("*.h"), *(root / "src").rglob("*.[ch]")):
        if candidate.is_file():
            candidates.add(candidate.relative_to(root).as_posix())
    paths["code"] = tuple(local_file(root, name) for name in sorted(candidates))
    if (root / "i18n" / "strings.csv").exists():
        paths["strings"] = local_file(root, "i18n/strings.csv")
    return paths


def read_limited(path, limit):
    with Path(path).open("rb") as source:
        data = source.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f"{Path(path).name} exceeds {limit} bytes")
    return data


def all_input_paths(paths):
    return tuple(path for key, path in paths.items() if key != "code") + paths.get("code", ())


def snapshot_inputs(paths):
    return {
        path: read_limited(path, SOURCE_LIMIT if path == paths["source"] else 1024 * 1024)
        for path in all_input_paths(paths)
    }


def _valid_codepoint(point):
    return 0x20 <= point <= 0x10FFFF and not 0xD800 <= point <= 0xDFFF


def _characters(paths, inputs):
    points = set(range(0x20, 0x7F))
    for path in paths["code"]:
        source = inputs[path].decode("utf-8-sig")
        for token in TOKEN.findall(source):
            if token.startswith('"'):
                literal = token[1:-1]
                points.update(ord(char) for char in literal if ord(char) > 0x7F)
                points.update(
                    int(match.group(1) or match.group(2), 16)
                    for match in re.finditer(r'(?<!\\)\\(?:u([0-9a-fA-F]{4})|U([0-9a-fA-F]{8}))', literal)
                )
    if "chars_file" in paths:
        points.update(map(ord, inputs[paths["chars_file"]].decode("utf-8-sig")))
    if "strings" in paths:
        import locale_strings
        for row in locale_strings.read_strings(inputs[paths["strings"]]).values():
            for value in row:
                points.update(map(ord, value))
    return sorted(point for point in points if _valid_codepoint(point))


def _align(data):
    data.extend(bytes((-len(data)) % 4))
    return len(data)


def encode(spec, paths, inputs):
    """Create canonical section bytes and list codepoints left to system fallback."""
    try:
        from fontTools.ttLib import TTFont, TTLibError
        from PIL import Image, ImageFont
    except ImportError as error:
        raise ValueError("font packaging requires Pillow and fonttools from requirements.txt") from error

    source = inputs[paths["source"]]
    try:
        with TTFont(BytesIO(source), lazy=True) as font:
            cmap = font.getBestCmap() or {}
    except (TTLibError, OSError) as error:
        raise ValueError("font source is not a supported TTF or OTF file") from error
    requested = _characters(paths, inputs)
    points = [point for point in requested if point in cmap and cmap[point] != ".notdef"]
    if not 1 <= len(points) <= GLYPH_LIMIT:
        raise ValueError(f"font requires 1..{GLYPH_LIMIT} supported glyphs per face")
    missing = [f"U+{point:04X}" for point in requested if point not in cmap or cmap[point] == ".notdef"]
    sizes = sorted(spec["sizes"])
    data = bytearray(HEADER.pack(b"TRFNT001", 1, 4, HEADER.size, len(sizes), HEADER.size, 0, 0))
    data.extend(bytes(FACE.size * len(sizes)))
    for index, px in enumerate(sizes):
        try:
            font = ImageFont.truetype(BytesIO(source), px, layout_engine=ImageFont.Layout.BASIC)
        except OSError as error:
            raise ValueError("cannot rasterize font") from error
        ascent, descent = font.getmetrics()
        unicode_offset = _align(data)
        for point in points:
            data.extend(struct.pack("<I", point))
        glyph_offset = _align(data)
        data.extend(bytes(GLYPH.size * len(points)))
        bitmap_offset = _align(data)
        for i, point in enumerate(points):
            char = chr(point)
            mask, (x, y) = font.getmask2(char, mode="L", anchor="ls")
            bounds = mask.getbbox()
            if bounds:
                left, top, right, bottom = bounds
                width, height = right - left, bottom - top
                mask = Image.frombytes("L", mask.size, bytes(mask)).crop(bounds).tobytes()
                x, y = x + left, -(y + bottom)
            else:
                width = height = x = y = 0
                mask = b""
            if width > 2 * px or height > 2 * px or not (-128 <= x <= 127 and -128 <= y <= 127):
                raise ValueError(f"font glyph U+{point:04X} exceeds {px}px face bounds")
            advance = round(font.getlength(char) * 16)
            if not 0 <= advance <= 0xFFFF:
                raise ValueError(f"font glyph U+{point:04X} has an invalid advance")
            GLYPH.pack_into(data, glyph_offset + i * GLYPH.size, len(data), advance, width, height, x, y, 0)
            for pixel in range(0, len(mask), 2):
                low = mask[pixel + 1] >> 4 if pixel + 1 < len(mask) else 0
                data.append((mask[pixel] & 0xf0) | low)
            if len(data) > SECTION_LIMIT:
                raise ValueError("font section exceeds 512 KiB; reduce glyph count or sizes")
        FACE.pack_into(data, HEADER.size + index * FACE.size,
                       px, ascent + descent, descent, 0, len(points), unicode_offset,
                       glyph_offset, bitmap_offset, len(data) - bitmap_offset, 0)
    result = bytes(data)
    decode(result)
    return result, missing


def decode(raw):
    """Validate the wire layout and report only metadata needed by packaging."""
    if not HEADER.size <= len(raw) <= SECTION_LIMIT:
        raise ValueError("invalid font section size")
    magic, schema, bpp, size, count, table, reserved0, reserved1 = HEADER.unpack_from(raw)
    if (magic, schema, bpp, size, table, reserved0, reserved1) != (
        b"TRFNT001", 1, 4, HEADER.size, HEADER.size, 0, 0
    ) or not 1 <= count <= len(SIZES) or table + count * FACE.size > len(raw):
        raise ValueError("invalid font header or face table")
    regions = [(0, table + count * FACE.size)]
    faces = []
    for i in range(count):
        px, height, _, reserved, amount, unicode, glyph, bitmap, bitmap_size, last = FACE.unpack_from(
            raw, table + i * FACE.size)
        if (
            px not in SIZES or (faces and px <= faces[-1]["px"])
            or not height
            or reserved or last or not 1 <= amount <= GLYPH_LIMIT
        ):
            raise ValueError("invalid font face metrics or glyph count")
        for offset, length in ((unicode, 4 * amount), (glyph, GLYPH.size * amount), (bitmap, bitmap_size)):
            if offset % 4 or offset < regions[0][1] or offset + length > len(raw):
                raise ValueError("font region outside aligned section bounds")
            if length:
                regions.append((offset, offset + length))
        previous = -1
        for j in range(amount):
            point, = struct.unpack_from("<I", raw, unicode + j * 4)
            offset, _, w, h, _, _, zero = GLYPH.unpack_from(raw, glyph + j * GLYPH.size)
            if (
                not _valid_codepoint(point) or point <= previous or zero or w > 2 * px or h > 2 * px
                or not bitmap <= offset <= bitmap + bitmap_size
                or (w * h + 1) // 2 > bitmap + bitmap_size - offset
            ):
                raise ValueError("invalid font glyph order, metrics or bitmap bounds")
            previous = point
        faces.append({"px": px, "glyph_count": amount, "bitmap_bytes": bitmap_size})
    regions.sort()
    if any(left[1] > right[0] for left, right in zip(regions, regions[1:])):
        raise ValueError("overlapping font regions")
    return {"size": len(raw), "sha256": hashlib.sha256(raw).hexdigest(), "faces": faces}
