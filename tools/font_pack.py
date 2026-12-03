"""Subset app-supplied fonts into the TinyRT TRFNT001 bitmap section.

Every face is a (family, px) pair with its own code point set, so an app only
stores the characters each size actually draws. The host draws these glyphs
directly; adding a size or a typeface never requires a firmware or SDK change.
"""
from io import BytesIO
from pathlib import Path
import hashlib
import re
import struct


SECTION_KIND = 5
SECTION_LIMIT = 512 * 1024
SOURCE_LIMIT = 64 * 1024 * 1024
GLYPH_LIMIT = 8000
SCHEMA = 2
PX_MIN, PX_MAX = 12, 96
FAMILY_MAX = 15
FACES_MAX = 16
LEGACY_SIZES = (18, 24, 36, 48)
TITLE_PX = 28  # Hall and confirmation pages draw app names at the menu size.
TITLE_SOURCE = Path(__file__).resolve().parent / "fonts" / "example-titles.otf"
TITLE_LICENSE = TITLE_SOURCE.with_name("OFL.txt")
HEADER = struct.Struct("<8sHH5I")
FACE = struct.Struct("<HHhH6I")
GLYPH = struct.Struct("<IHBBbbH")
TOKEN = re.compile(r'/\*.*?\*/|//[^\r\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
FONT_KEYS = {"source", "license", "chars_file", "charset", "sizes", "faces"}
FACE_KEYS = {"px", "family", "source", "license", "chars", "chars_file"}


def _px(value, what):
    if type(value) is not int or not PX_MIN <= value <= PX_MAX:
        raise ValueError(f"{what} must be an integer px from {PX_MIN} to {PX_MAX}")
    return value


def _faces(spec):
    """Normalize sizes/faces into [(family, px, face_spec)] sorted by key."""
    faces = {}
    for px in spec.get("sizes", ()):
        key = (0, _px(px, "font sizes"))
        if key in faces:
            raise ValueError("font sizes must be unique")
        faces[key] = {}
    for face in spec.get("faces", ()):
        if not isinstance(face, dict) or "px" not in face or face.keys() - FACE_KEYS:
            raise ValueError(f"font faces entries accept {sorted(FACE_KEYS)} and require px")
        family = face.get("family", 0)
        if type(family) is not int or not 0 <= family <= FAMILY_MAX:
            raise ValueError(f"font face family must be 0..{FAMILY_MAX}")
        if "license" in face and "source" not in face:
            raise ValueError("font face license requires a face source")
        if "chars" in face and not isinstance(face["chars"], str):
            raise ValueError("font face chars must be a string")
        key = (family, _px(face["px"], "font face px"))
        if key in faces:
            raise ValueError(f"duplicate font face family {key[0]} px {key[1]}")
        faces[key] = face
    return sorted(faces.items())


def font_paths(root, spec, sources, local_file):
    """Validate the manifest and identify the app-local inputs it uses."""
    if spec is None:
        return {}
    if not isinstance(spec, dict) or spec.keys() - FONT_KEYS:
        raise ValueError(f"font accepts {sorted(FONT_KEYS)}")
    if "license" in spec and "source" not in spec:
        raise ValueError("font license requires source")
    titles_only = spec.get("charset") == "titles"
    if titles_only:
        if spec.keys() - {"source", "license", "charset"}:
            raise ValueError('font charset="titles" accepts only source and license')
    elif spec.get("charset", "auto") != "auto":
        raise ValueError('font charset must be "auto" or "titles"')
    else:
        if "sizes" in spec and (not isinstance(spec["sizes"], list) or not spec["sizes"]):
            raise ValueError("font sizes must be a nonempty list")
        if "faces" in spec and (not isinstance(spec["faces"], list) or not spec["faces"]):
            raise ValueError("font faces must be a nonempty list")
        if "sizes" not in spec and "faces" not in spec:
            raise ValueError('font requires sizes, faces or charset="titles"')
    faces = [] if titles_only else _faces(spec)
    keys = {key for key, _ in faces} | {(0, TITLE_PX)}
    if len(keys) > FACES_MAX:
        raise ValueError(f"font allows at most {FACES_MAX} faces including the {TITLE_PX}px title face")

    paths = {key: local_file(root, spec[key]) for key in ("source", "chars_file", "license") if key in spec}
    if "source" not in paths:
        paths.update(source=TITLE_SOURCE, license=TITLE_LICENSE)
    for index, (_, face) in enumerate(faces):
        for key in ("source", "chars_file", "license"):
            if key in face:
                paths[f"face{index}.{key}"] = local_file(root, face[key])
    for key, path in paths.items():
        if key.endswith("source") and path.suffix.lower() not in (".ttf", ".otf"):
            raise ValueError("font source must be an app-relative TTF or OTF file")
    paths.update(title_source=TITLE_SOURCE, title_license=TITLE_LICENSE)
    if titles_only:
        return paths
    candidates = set(sources)
    for candidate in (*root.glob("*.h"), *(root / "src").rglob("*.[ch]")):
        if candidate.is_file():
            candidates.add(candidate.relative_to(root).as_posix())
    paths["code"] = tuple(local_file(root, name) for name in sorted(candidates))
    if (root / "i18n" / "strings.csv").exists():
        paths["strings"] = local_file(root, "i18n/strings.csv")
    return paths


def licenses(paths):
    """License texts a release must carry, app font first."""
    keys = [key for key in paths if key == "license" or key.endswith(".license")] + ["title_license"]
    return tuple(dict.fromkeys(paths[key] for key in keys if key in paths))


def read_limited(path, limit):
    with Path(path).open("rb") as source:
        data = source.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f"{Path(path).name} exceeds {limit} bytes")
    return data


def all_input_paths(paths):
    files = [path for key, path in paths.items() if key != "code"]
    return tuple(dict.fromkeys(files + list(paths.get("code", ()))))


def snapshot_inputs(paths):
    sources = {path for key, path in paths.items() if key != "code" and key.endswith("source")}
    return {
        path: read_limited(path, SOURCE_LIMIT if path in sources else 1024 * 1024)
        for path in all_input_paths(paths)
    }


def _valid_codepoint(point):
    return 0x20 <= point <= 0x10FFFF and not 0xD800 <= point <= 0xDFFF


def _text_points(text):
    return {ord(char) for char in text if _valid_codepoint(ord(char))}


def _characters(paths, inputs):
    """Automatic set: printable ASCII, source string literals, strings.csv, chars_file."""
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
    return {point for point in points if _valid_codepoint(point)}


def _align(data):
    data.extend(bytes((-len(data)) % 4))
    return len(data)


def _plan(manifest, paths, inputs):
    """Plan faces in canonical order, with the title points and their fallback source."""
    spec = manifest["font"]
    faces = [] if spec.get("charset") == "titles" else _faces(spec)
    automatic = None
    plan = {}
    for index, ((family, px), face) in enumerate(faces):
        source = inputs[paths.get(f"face{index}.source", paths["source"])]
        if "chars" in face or "chars_file" in face:
            points = _text_points(face.get("chars", ""))
            if f"face{index}.chars_file" in paths:
                points |= _text_points(inputs[paths[f"face{index}.chars_file"]].decode("utf-8-sig"))
        else:
            automatic = _characters(paths, inputs) if automatic is None else automatic
            points = set(automatic)
        plan[(family, px)] = (source, points)
    title = _text_points(manifest["title"] + "".join(manifest.get("titles", {}).values()))
    title_face = (0, TITLE_PX)
    source, points = plan.get(title_face, (inputs[paths["source"]], set()))
    fallback = inputs[paths["title_source"]]
    if title_face not in plan and spec.get("charset") != "titles":
        # An implicit hall face uses the menu typeface; body fonts only fill missing title glyphs.
        source, fallback = fallback, source
    plan[title_face] = (source, points | title)
    faces = [(family, px, source, points) for (family, px), (source, points) in sorted(plan.items())]
    return faces, title, fallback


def encode(manifest, paths, inputs):
    """Create canonical section bytes and list code points left to system fallback."""
    try:
        from fontTools.ttLib import TTFont, TTLibError
        from PIL import Image, ImageFont
    except ImportError as error:
        raise ValueError("font packaging requires Pillow and fonttools from requirements.txt") from error

    coverage = {}

    def supported(raw):
        if raw not in coverage:
            try:
                with TTFont(BytesIO(raw), lazy=True) as font:
                    coverage[raw] = {point for point, glyph in (font.getBestCmap() or {}).items()
                                     if glyph != ".notdef"}
            except (TTLibError, OSError) as error:
                raise ValueError("font source is not a supported TTF or OTF file") from error
        return coverage[raw]

    faces, title_points, title_fallback = _plan(manifest, paths, inputs)
    missing = set()
    data = bytearray(HEADER.pack(b"TRFNT001", SCHEMA, 4, HEADER.size, len(faces), HEADER.size, 0, 0))
    data.extend(bytes(FACE.size * len(faces)))
    for index, (family, px, source, requested) in enumerate(faces):
        own = supported(source)
        is_title = (family, px) == (0, TITLE_PX)
        if is_title:
            unavailable = sorted(title_points - own - supported(title_fallback))
            if unavailable:
                missing_titles = ", ".join(f"U+{point:04X}" for point in unavailable)
                raise ValueError(f"title glyphs unavailable: {missing_titles}; supply a font.source covering them")
        borrowed = (title_points - own) if is_title else set()
        missing |= requested - own - borrowed
        points = sorted((requested & own) | borrowed)
        if not 1 <= len(points) <= GLYPH_LIMIT:
            raise ValueError(f"font face family {family} px {px} requires 1..{GLYPH_LIMIT} supported glyphs")
        try:
            font = ImageFont.truetype(BytesIO(source), px, layout_engine=ImageFont.Layout.BASIC)
            fallback = (ImageFont.truetype(BytesIO(title_fallback), px, layout_engine=ImageFont.Layout.BASIC)
                        if borrowed else None)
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
            selected = fallback if point in borrowed else font
            mask, (x, y) = selected.getmask2(char, mode="L", anchor="ls")
            bounds = mask.getbbox()
            if bounds:
                left, top, right, bottom = bounds
                width, height = right - left, bottom - top
                mask = Image.frombytes("L", mask.size, bytes(mask)).crop(bounds).tobytes()
                x, y = x + left, -(y + bottom)
            else:
                width = height = x = y = 0
                mask = b""
            if width > 2 * px or height > 2 * px or width > 255 or height > 255 \
                    or not (-128 <= x <= 127 and -128 <= y <= 127):
                raise ValueError(f"font glyph U+{point:04X} exceeds {px}px face bounds")
            advance = round(selected.getlength(char) * 16)
            if not 0 <= advance <= 0xFFFF:
                raise ValueError(f"font glyph U+{point:04X} has an invalid advance")
            GLYPH.pack_into(data, glyph_offset + i * GLYPH.size, len(data), advance, width, height, x, y, 0)
            for pixel in range(0, len(mask), 2):
                low = mask[pixel + 1] >> 4 if pixel + 1 < len(mask) else 0
                data.append((mask[pixel] & 0xf0) | low)
            if len(data) > SECTION_LIMIT:
                raise ValueError("font section exceeds 512 KiB; give large sizes their own chars or drop faces")
        FACE.pack_into(data, HEADER.size + index * FACE.size,
                       px, ascent + descent, descent, family, len(points), unicode_offset,
                       glyph_offset, bitmap_offset, len(data) - bitmap_offset, 0)
    result = bytes(data)
    decode(result)
    return result, [f"U+{point:04X}" for point in sorted(missing)]


def decode(raw):
    """Validate the wire layout and report only metadata needed by packaging."""
    if not HEADER.size <= len(raw) <= SECTION_LIMIT:
        raise ValueError("invalid font section size")
    magic, schema, bpp, size, count, table, reserved0, reserved1 = HEADER.unpack_from(raw)
    limit = FACES_MAX if schema == 2 else len(LEGACY_SIZES)
    if (magic, bpp, size, table, reserved0, reserved1) != (
        b"TRFNT001", 4, HEADER.size, HEADER.size, 0, 0
    ) or schema not in (1, 2) or not 1 <= count <= limit or table + count * FACE.size > len(raw):
        raise ValueError("invalid font header or face table")
    regions = [(0, table + count * FACE.size)]
    faces = []
    previous_key = (-1, -1)
    for i in range(count):
        px, height, _, family, amount, unicode, glyph, bitmap, bitmap_size, last = FACE.unpack_from(
            raw, table + i * FACE.size)
        valid_size = (px in LEGACY_SIZES and not family) if schema == 1 else (
            PX_MIN <= px <= PX_MAX and family <= FAMILY_MAX)
        if (
            not valid_size or (family, px) <= previous_key
            or not height
            or last or not 1 <= amount <= GLYPH_LIMIT
        ):
            raise ValueError("invalid font face metrics or glyph count")
        previous_key = (family, px)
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
        faces.append({"family": family, "px": px, "glyph_count": amount, "bitmap_bytes": bitmap_size})
    regions.sort()
    if any(left[1] > right[0] for left, right in zip(regions, regions[1:])):
        raise ValueError("overlapping font regions")
    return {"size": len(raw), "sha256": hashlib.sha256(raw).hexdigest(), "schema": schema, "faces": faces}
