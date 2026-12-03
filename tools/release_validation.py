"""Offline v2 bundle checks shared by release creation and ZIP self-inspection."""
import hashlib
import io
import json
from pathlib import Path
import re
import stat
import struct
import zipfile

from PIL import Image
import package
import tinyrt

DOCS = ('README.md', 'CHANGELOG.md', 'LICENSES.md')
POSTER_MAX_BYTES = 512000
# Local decoding budget for untrusted PNGs, independent of the website's file limit.
POSTER_MAX_PIXELS = 16 * 1024 * 1024
# 包本身只受 SDK 格式上限约束；其余文件合计最多约 7 MiB，ZIP 再留 1 MiB 头部余量。
MAX_EXPANDED = package.MAX_PACKAGE_SIZE + 8 * 1024 * 1024
MAX_ZIP = MAX_EXPANDED + 1024 * 1024


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2, allow_nan=False) + '\n').encode('utf-8')


def text_bytes(raw, name, limit):
    if not 1 <= len(raw) <= limit:
        raise ValueError(f'{name}: empty or exceeds {limit} bytes')
    if raw.startswith(b'\xef\xbb\xbf') or b'\r' in raw:
        raise ValueError(f'{name}: use UTF-8 without BOM and LF line endings')
    raw.decode('utf-8', errors='strict')
    return raw


def read_json(raw, name, limit=32768):
    text_bytes(raw, name, limit)
    def invalid(value): raise ValueError(f'{name}: invalid JSON number {value}')
    return json.loads(raw, object_pairs_hook=tinyrt.unique_object, parse_constant=invalid)


def check_schema(value, name):
    try:
        from jsonschema import Draft202012Validator
    except ImportError as error:
        raise ValueError('release needs requirements.txt dependencies (jsonschema)') from error
    schema = json.loads((tinyrt.ROOT/'specs'/name).read_bytes())
    errors = list(Draft202012Validator(schema).iter_errors(value))
    if errors:
        error = errors[0]
        field = '/'.join(map(str, error.absolute_path))
        raise ValueError(f'{name}/{field}: {error.message}')
    if name == 'release-v2.schema.json':
        package.required_api_level(None, value['package']['permissions'])


def png(raw, name, size, limit, *, return_rgba=True):
    if not 1 <= len(raw) <= limit or raw[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError(f'{name}: invalid PNG or exceeds size limit')
    if len(raw) < 33 or struct.unpack_from('>II', raw, 16) != size:
        raise ValueError(f'{name}: PNG must be {size[0]}x{size[1]}')
    with Image.open(io.BytesIO(raw)) as image:
        if image.format != 'PNG' or image.size != size or getattr(image, 'n_frames', 1) != 1 or getattr(image, 'is_animated', False):
            raise ValueError(f'{name}: requires a single-frame PNG')
        image.verify()
    with Image.open(io.BytesIO(raw)) as image:
        image.load()
        if size == (210, 210) and image.mode not in ('RGB', 'RGBA'):
            raise ValueError(f'{name}: cover must be RGB or RGBA')
        if return_rgba:
            return image.convert('RGBA')


def check_poster(raw):
    if not 33 <= len(raw) <= POSTER_MAX_BYTES or raw[:16] != b'\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR':
        raise ValueError('poster.png: requires a PNG of at most 512000 bytes')
    width, height = struct.unpack_from('>II', raw, 16)
    if width < 640 or height < 400 or width * 10 != height * 16:
        raise ValueError('poster.png: requires a 16:10 image of at least 640x400')
    if width * height > POSTER_MAX_PIXELS:
        raise ValueError('poster.png: exceeds the SDK pixel decoding limit')
    try:
        png(raw, 'poster.png', (width, height), POSTER_MAX_BYTES, return_rgba=False)
    except (OSError, SyntaxError, EOFError, struct.error) as error:
        raise ValueError('poster.png: invalid PNG data') from error


def sections(raw):
    result = {}
    for i in range(struct.unpack_from('<I', raw, 20)[0]):
        kind, _, offset, size = struct.unpack_from('<4I', raw, 256 + i*16)
        result[kind] = raw[offset:offset+size]
    return result


def file_record(path, raw, **extra):
    return dict(path=path, size=len(raw), sha256=digest(raw), **extra)


def core_contract_revision():
    revision=json.loads((tinyrt.ROOT/'contracts/source.json').read_bytes())['core_revision']
    if not isinstance(revision,str) or re.fullmatch('[0-9a-f]{40}',revision) is None:
        raise ValueError('SDK core contract revision is pending; finalize the committed contract pin before release')
    return revision


def inspect_package(raw):
    info = package.validate_envelope(raw)
    parts = sections(raw)
    if 1 not in parts: raise ValueError('website bundle requires Wasm fallback')
    version, abi, permissions, pages, budget, actual_key = struct.unpack_from('<6I', raw, 32)
    metadata = file_record('package.trpkg', raw, format_version=info['format_version'],
                           abi_version=abi, permissions=permissions, memory_pages=pages,
                           budget=budget, key_id=actual_key)
    if info['min_api_level'] >= 5:
        metadata['min_api_level'] = info['min_api_level']
    if 'font' in info:
        font = info['font']
        if font['schema'] == 1:
            # Preserve the release.json representation used by schema 1 packages.
            metadata['font'] = dict(size=font['size'], sha256=font['sha256'],
                                    faces=[{k: face[k] for k in ('px', 'glyph_count', 'bitmap_bytes')}
                                           for face in font['faces']])
        else:
            metadata['font'] = font
    if 'titles' in info:
        metadata['titles'] = info['titles']
    aot = info['aot']
    requirements = dict(core_contract_revision=core_contract_revision(),
                        imports=package.wasm_imports(parts[1], permissions),
                        aot={name:aot[name] for name in ('target_arch','target_cpu','compat_id')} if aot else None)
    return info, parts, metadata, requirements


def check_report(raw):
    report = read_json(raw, 'build/report.json', 262144)
    if not isinstance(report, dict) or set(report) != {'schema', 'steps', 'warnings'} or report['schema'] != 'tinyrt.build-report.v1':
        raise ValueError('invalid build report')
    if not isinstance(report['steps'], list) or not isinstance(report['warnings'], list):
        raise ValueError('invalid build report steps/warnings')
    for step in report['steps']:
        if (not isinstance(step, dict) or not {'name','result'} <= step.keys()
                or step.keys()-{'name','result','detail'} or not isinstance(step['name'], str)
                or step['result'] not in ('passed','not-run','failed')
                or ('detail' in step and not isinstance(step['detail'],str))):
            raise ValueError('invalid build report step')
    if any(not isinstance(warning,str) for warning in report['warnings']):
        raise ValueError('invalid build report warning')
    return report


def validate_bundle(raw, *, require_current_core=True, allow_missing_poster=False):
    """Validate a release. Only opt into a missing poster when checking historical ZIPs."""
    if len(raw) > MAX_ZIP: raise ValueError('ZIP exceeds %d MiB' % (MAX_ZIP >> 20))
    try:
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            entries = archive.infolist()
            if not 7 <= len(entries) <= 14: raise ValueError('invalid ZIP entry count')
            names = [entry.filename for entry in entries]
            if len(set(name.casefold() for name in names)) != len(names):
                raise ValueError('duplicate ZIP paths')
            if 'poster.png' in names and max(entries, key=lambda item: item.header_offset).filename != 'poster.png':
                raise ValueError('poster.png must be the final ZIP member')
            files = {}; total = 0
            for entry in entries:
                name = entry.filename
                if not re.fullmatch(r'(release\.json|package\.trpkg|cover\.png|poster\.png|README\.md|CHANGELOG\.md|LICENSES\.md|screenshots/0[1-6]\.png|build/report\.json)', name):
                    raise ValueError('ZIP path not allowed: '+name)
                mode = entry.external_attr >> 16
                if (entry.flag_bits & 1 or entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)
                        or entry.is_dir() or (stat.S_IFMT(mode) not in (0, stat.S_IFREG))
                        or entry.create_version >= 45 or entry.extract_version >= 45):
                    raise ValueError('unsupported ZIP entry: '+name)
                limit = {'package.trpkg': package.MAX_PACKAGE_SIZE, 'poster.png': POSTER_MAX_BYTES,
                         'build/report.json': 262144, 'release.json': 32768}.get(
                             name, 1048576 if name.startswith('screenshots/') else 65536)
                with archive.open(entry) as stream:
                    data = stream.read(limit+1)
                    if len(data) > limit or stream.read(1): raise ValueError('ZIP file exceeds limit: '+name)
                total += len(data)
                if total > MAX_EXPANDED: raise ValueError('ZIP exceeds %d MiB expanded' % (MAX_EXPANDED >> 20))
                files[name] = data
    except (zipfile.BadZipFile, RuntimeError, NotImplementedError) as error:
        raise ValueError('invalid ZIP: '+str(error)) from error
    if 'release.json' not in files: raise ValueError('missing release.json')
    manifest = read_json(files['release.json'], 'release.json')
    check_schema(manifest, 'release-v2.schema.json')
    shots = manifest['screenshots']
    expected = ['release.json','package.trpkg','cover.png',*DOCS] + [f'screenshots/{i:02d}.png' for i in range(1,len(shots)+1)]
    if manifest['build']['report'] is not None: expected.append('build/report.json')
    if 'poster.png' in files:
        expected.append('poster.png')
        check_poster(files['poster.png'])
    elif not allow_missing_poster:
        raise ValueError('missing required poster.png')
    if names != expected: raise ValueError('ZIP files missing, unregistered or out of order')
    records = [manifest[key] for key in ('package','cover','readme','changelog','licenses')] + shots
    if manifest['build']['report'] is not None: records.append(manifest['build']['report'])
    for record in records:
        data = files.get(record['path'])
        if data is None or file_record(record['path'],data) != {key:record[key] for key in ('path','size','sha256')}:
            raise ValueError('file size/hash mismatch: '+record['path'])
    for name in DOCS: text_bytes(files[name],name,65536)
    png(files['cover.png'],'cover.png',(210,210),65536)
    for i, shot in enumerate(shots, 1):
        if shot['path'] != f'screenshots/{i:02d}.png': raise ValueError('screenshot numbering must be continuous')
        png(files[shot['path']],shot['path'],(466,466),1048576)
    info, parts, metadata, requirements = inspect_package(files['package.trpkg'])
    for key in ('app_id','title','version'):
        if manifest[key] != info[key]: raise ValueError('package metadata mismatch: '+key)
    # Replacing our own output may span SDK upgrades. The old revision is
    # provenance, already checked by the release schema, not part of the package header.
    if not require_current_core:
        requirements['core_contract_revision'] = manifest['requirements']['core_contract_revision']
    if manifest['package'] != metadata or manifest['requirements'] != requirements:
        raise ValueError('package metadata/imports/AOT/core revision mismatch')
    if manifest['variant'] != ('wasm-aot' if 2 in parts else 'wasm'):
        raise ValueError('package variant mismatch')
    if parts.get(4) != package.encode_cover_png(files['cover.png']):
        raise ValueError('cover does not match package')
    if 'build/report.json' in files:
        report = check_report(files['build/report.json'])
        steps = {step['name']:step['result'] for step in report['steps']}
        for name, field in (('native-tests','native'),('wamr-preview','wamr')):
            if steps.get(name) != manifest['verification'][field]:
                raise ValueError('verification disagrees with build report')
    for name in ('release.json','build/report.json'):
        if name in files and re.search(r'[A-Za-z]:[\\/]|/Users/|/home/|\\Users\\', files[name].decode('utf-8')):
            raise ValueError('local absolute path in '+name)
    return manifest
