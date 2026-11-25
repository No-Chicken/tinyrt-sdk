"""Compile AOT with the SDK's pinned toolchain and check existing AOT against it."""
import hashlib
import json
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import urllib.request

import package
import tinyrt

TOOLCHAINS=Path(__file__).resolve().parent/'toolchains'
def target_options(target):
    if target != 'esp32s31':
        raise ValueError('unsupported AOT target: ' + str(target))
    return ['--target=riscv32', '--cpu=generic-rv32', '--bounds-checks=1',
            '--stack-bounds-checks=1', '--opt-level=3', '--size-level=3',
            '--disable-simd', '--disable-ref-types', '--enable-loop-poll',
            '--target-abi=ilp32f', '--cpu-features=+m,+a,+c,+f,-d']


def profile_path(target):
    target_options(target)
    return TOOLCHAINS/(target+'.json')


def bundled_compiler(target):
    target_options(target)
    return TOOLCHAINS / target / 'windows-x64/wamrc.exe'


def sha(raw):return hashlib.sha256(raw).hexdigest()


def compiler_path(pin, override=None):
    if override:
        compiler=Path(override).resolve()
    else:
        if platform.system()!='Windows' or platform.machine().lower() not in ('amd64','x86_64'):
            raise ValueError('自动获取编译器只支持 Windows x64；其他系统请用 --wamrc 指定 SDK 固定的 wamrc')
        compiler=tinyrt.ROOT/'bin/wamrc.exe'
        if not compiler.exists():
            compiler=Path.home()/'.cache/tinyrt'/pin['compiler']['sha256']/'wamrc.exe'
            if not compiler.exists():
                compiler.parent.mkdir(parents=True,exist_ok=True)
                if not pin['compiler'].get('url'):
                    raise ValueError('这个目标没有随 SDK 提供编译器；用 --wamrc 指定，或加 --wasm-only 只打 Wasm 包')
                with urllib.request.urlopen(pin['compiler']['url'],timeout=60) as response:
                    data=response.read(64*1024*1024+1)
                if sha(data)!=pin['compiler']['sha256']:
                    raise ValueError('downloaded compiler SHA-256 does not match SDK pin')
                tinyrt.write_atomic(compiler,data)
    if not compiler.is_file() or sha(compiler.read_bytes())!=pin['compiler']['sha256']:
        raise ValueError('wamrc 与 SDK 固定版本不一致；换用 tools/toolchains 下的编译器')
    return compiler


def compile_module(compiler, options, source):
    with tempfile.TemporaryDirectory(prefix='tinyrt-aot-') as directory:
        staged=Path(directory);input_wasm=staged/'input.wasm';native=staged/'output.aot'
        input_wasm.write_bytes(source)
        command=[str(compiler),*options,'-o',str(native),str(input_wasm)]
        with compiler.open('rb') as stream:
            windows_executable=stream.read(2)==b'MZ'
        if windows_executable and sys.platform in ('linux','darwin'):
            wine=shutil.which('wine') or shutil.which('wine64')
            if not wine:
                raise ValueError('S31 AOT packaging requires Wine to run the SHA-verified Windows x64 wamrc on this host')
            # Wine maps the current working directory. Relative guest paths
            # also work when the host temp directory has spaces or no Z: drive.
            command=[wine,str(compiler),*options,'-o',native.name,input_wasm.name]
        subprocess.run(command,cwd=staged,
                       check=True,capture_output=True,timeout=300)
        if native.is_symlink() or not native.is_file():raise ValueError('compiler did not produce a regular AOT artifact')
        code=package.read_bounded(native)
        if input_wasm.read_bytes()!=source:raise ValueError('compiler modified its Wasm input')
    return code


def target_of(aot):
    if (aot['target_arch'], aot['target_cpu']) == ('riscv32', 'generic-rv32'):
        return 'esp32s31'
    raise ValueError('unsupported AOT target: '+aot['target_arch'])


def check_rebuild(raw, wamrc=None):
    """Prove the AOT section is what the pinned compiler makes from the package's Wasm."""
    info=package.validate_envelope(raw)
    if not info['aot']:raise ValueError('package has no AOT section')
    parts={}
    for i in range(struct.unpack_from('<I',raw,20)[0]):
        kind,_,offset,size=struct.unpack_from('<4I',raw,256+i*16)
        parts[kind]=raw[offset:offset+size]
    if 1 not in parts:raise ValueError('AOT cannot be checked without its source Wasm')
    target=target_of(info['aot']);pin=json.loads(profile_path(target).read_bytes())
    if info['aot']['compat_id']!=pin['compat_id']:raise ValueError('AOT compat_id is not this SDK pin')
    compiler=compiler_path(pin,wamrc or (bundled_compiler(target) if bundled_compiler(target).is_file() else None))
    if compile_module(compiler,target_options(target),parts[1])!=parts[2][256:]:
        raise ValueError('AOT does not match recompiled Wasm')
    return dict(aot_rebuild='identical',target=target,compat_id=pin['compat_id'])


def pack_aot(manifest, wasm, output, wamrc=None, target='esp32s31'):
    manifest=tinyrt.manifest_path(manifest);app=tinyrt.load_manifest(manifest)
    options=target_options(target)
    profile=profile_path(target)
    pin=json.loads(profile.read_bytes())
    if pin['schema']!=1 or pin['options']!=options or pin['options_sha256']!=sha(json.dumps(options,separators=(',',':')).encode()):
        raise ValueError('SDK toolchain profile must enable bounds, stack and loop-poll checks')
    compiler=compiler_path(pin,wamrc or (bundled_compiler(target) if bundled_compiler(target).is_file() else None))
    paths=[manifest,Path(wasm).resolve(),profile,compiler]
    paths += [tinyrt.local_file(manifest.parent,name) for name in app['sources']]
    asset=tinyrt.resource_file(manifest.parent,app.get('assets'))
    if asset:paths.append(asset)
    cover=tinyrt.local_file(manifest.parent,app['cover']) if app.get('cover') is not None else None
    if cover:paths.append(cover)
    import font_pack
    font_paths=font_pack.font_paths(manifest.parent,app.get('font'),app['sources'],tinyrt.local_file)
    font_inputs=font_pack.snapshot_inputs(font_paths)
    snapshots={p.resolve():package.read_cover_source(p) if p==cover else p.read_bytes() for p in paths}
    snapshots.update(font_inputs)
    paths.extend(font_inputs)
    source=snapshots[Path(wasm).resolve()];assets=snapshots[asset] if asset else b''
    tinyrt.check_graphics_imports(source)
    cover_bytes=package.encode_cover_png(snapshots[cover]) if cover else None
    metadata=tinyrt.package_metadata(app)
    font, missing=font_pack.encode(app['font'],font_paths,font_inputs) if font_paths else (None, [])
    package.metadata_header(source,assets,has_font=font is not None,**metadata)
    if len(source)>package.MAX_PACKAGE_SIZE or len(assets)>package.MAX_PACKAGE_SIZE:
        raise ValueError('Wasm or resources exceed the package format limit')
    output=tinyrt.protect_output(output,paths,'.trpkg',b'TRPKG001')
    code=compile_module(compiler,options,source)
    for path,raw in snapshots.items():
        if (package.read_cover_source(path) if path==cover else path.read_bytes())!=raw:raise ValueError('input changed during compilation: '+path.name)
    header=bytearray(256);struct.pack_into('<HHII',header,0,1,256,pin['aot_format'],7)
    header[16:32]=options[0].split('=',1)[1].encode().ljust(16,b'\0')
    header[32:48]=options[1].split('=',1)[1].encode().ljust(16,b'\0')
    for start,name in ((48,'wamr_commit'),(68,'llvm_commit'),(88,'patch_sha256'),
                       (120,'compat_id'),(152,'options_sha256')):
        header[start:start+(20 if start<88 else 32)]=bytes.fromhex(pin[name])
    header[184:216]=bytes.fromhex(pin['compiler']['sha256']);header[216:248]=hashlib.sha256(source).digest()
    data=package._assemble(source,assets,native=code,native_metadata=header,cover=cover_bytes,font=font,titles=app.get('titles'),**metadata)
    info=package.validate_envelope(data)
    output=tinyrt.protect_output(output,paths,'.trpkg',b'TRPKG001');tinyrt.write_atomic(output,data)
    result=dict(abi=info['abi'],package=str(output),package_size=len(data),sha256=sha(data),
                compat_id=pin['compat_id'],compiler_sha256=pin['compiler']['sha256'],backend='aot')
    if font is not None:
        result.update(font=info['font'], missing_font_codepoints=missing)
    return result
