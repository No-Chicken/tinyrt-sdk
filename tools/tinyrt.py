#!/usr/bin/env python3
"""Standalone TinyRT SDK: create, build, pack and inspect ABI 1 applications.

validate checks only the package envelope. TinyRT core remains
responsible for full Wasm structure, imports/exports, limits and actual execution.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

import font_pack

ROOT = Path(__file__).resolve().parents[1]
REQUIRED = {'app_id','title','version','abi_version','permissions','memory_pages','budget','sources'}
OPTIONAL = {'assets','defines','cover','font','graphics','min_api_level','titles'}


def integer(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f'{name} must be an integer in {low}..{high}')
    return value


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result: raise ValueError(f'duplicate manifest field: {key}')
        result[key] = value
    return result


def manifest_path(path):
    path = Path(path).resolve()
    return path / 'app.json' if path.is_dir() else path


def local_file(root, name):
    if not isinstance(name,str) or not name or Path(name).is_absolute():
        raise ValueError('manifest paths must be nonempty relative paths')
    target = (root / name).resolve()
    if not target.is_relative_to(root.resolve()) or not target.is_file():
        raise ValueError(f'manifest file must exist inside the app directory: {name}')
    return target


def translation_file(root):
    path = root / 'i18n' / 'strings.csv'
    return local_file(root, 'i18n/strings.csv') if path.exists() else None


def asset_inputs(root, spec):
    if isinstance(spec, list):
        import asset_pipeline
        return [item[0] for item in asset_pipeline.entries(root, spec, local_file)]
    return [local_file(root, spec)] if spec is not None else []


def resource_file(root, spec):
    if isinstance(spec, list):
        import asset_pipeline
        return asset_pipeline.generate(root, spec, local_file, write_atomic)
    return local_file(root, spec) if spec is not None else None


def load_manifest(path):
    path = manifest_path(path)
    if path.stat().st_size > 16384: raise ValueError('manifest exceeds 16 KiB')
    value = json.loads(path.read_text(encoding='utf-8-sig'),object_pairs_hook=unique_object)
    if not isinstance(value,dict): raise ValueError('manifest must be an object')
    missing, extra = REQUIRED - value.keys(), value.keys() - REQUIRED - OPTIONAL
    if missing or extra: raise ValueError(f'missing fields: {sorted(missing)}; unknown fields: {sorted(extra)}')
    if not isinstance(value['app_id'],str) or re.fullmatch(r'[a-z0-9._-]{1,31}',value['app_id']) is None:
        raise ValueError('app_id must be 1..31 ASCII [a-z0-9._-] bytes')
    title = value['title']
    if not isinstance(title,str) or not 1 <= len(title.encode('utf-8')) <= 63 or '\0' in title:
        raise ValueError('title must be 1..63 UTF-8 bytes without NUL')
    for key,low,high in [('version',1,0xffffffff),('abi_version',1,1),('permissions',0,0xffffffff),
                         ('memory_pages',1,0xffffffff),('budget',1,0xffffffff)]:
        integer(value[key],low,high,key)
    integer(value.get('min_api_level',1),1,0xffffffff,'min_api_level')
    if translation_file(path.parent):
        value['min_api_level'] = max(value.get('min_api_level', 1), 5)
    import package
    if 'titles' in value:
        package.encode_titles(value['titles'])
        value['min_api_level'] = max(value.get('min_api_level', 1), 5)
    package.validate_quotas(value['memory_pages'], value['budget'], value.get('min_api_level',1))
    known_permissions=sum(item['value'] for item in package.abi_contract()['permissions'].values())
    if value['permissions'] & ~known_permissions: raise ValueError('unknown permission bits')
    sources = value['sources']
    if not isinstance(sources,list) or not 1 <= len(sources) <= 64:
        raise ValueError('sources must contain 1..64 local C source paths')
    resolved = []
    for source in sources:
        item=local_file(path.parent,source)
        if item.suffix != '.c' or item in resolved: raise ValueError('sources must be unique C files')
        resolved.append(item)
    asset_inputs(path.parent,value.get('assets'))
    if value.get('cover') is not None: local_file(path.parent,value['cover'])
    if 'font' in value:
        if value['font'] is None: raise ValueError('font must be an object')
        font_pack.font_paths(path.parent, value['font'], sources, local_file)
        value['min_api_level'] = max(value.get('min_api_level', 1), 11)
    if value.get('graphics','immediate') not in ('immediate','raster','framebuffer'):
        raise ValueError('unsupported graphics requirement; use immediate, raster or framebuffer')
    defines=value.get('defines',{})
    if not isinstance(defines,dict) or len(defines)>32: raise ValueError('defines must be an object with at most 32 entries')
    for name,number in defines.items():
        if re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*',name) is None: raise ValueError('invalid define name')
        integer(number,-2147483648,4294967295,'define value')
    return value


def package_metadata(manifest):
    fields = {key: manifest[key] for key in REQUIRED - {'sources'}}
    fields['min_api_level'] = manifest.get('min_api_level', 1)
    return fields


def protect_output(output, inputs, suffix, magic):
    """Limit replacements to expected artifacts, including resolved link targets.

    Header dependencies need not appear in sources, so protecting only declared
    files is insufficient. This format guard protects other existing files while
    preserving ordinary rebuilds; it is not full Wasm/package validation.
    """
    requested=Path(output)
    output=requested.resolve()
    if requested.suffix.lower()!=suffix or output.suffix.lower()!=suffix:
        raise ValueError(f'output must use {suffix} extension (including resolved link target)')
    for source in inputs:
        if source is None: continue
        source=Path(source).resolve()
        if output==source or (output.exists() and source.exists() and output.samefile(source)):
            raise ValueError('output must not overwrite an input')
    if output.exists():
        if not output.is_file(): raise ValueError('output must be a regular artifact file')
        accepted=magic if isinstance(magic,tuple) else (magic,)
        with output.open('rb') as stream:
            prefix=stream.read(max(map(len,accepted)))
            if prefix not in accepted:
                raise ValueError(f'existing output is not a {suffix} artifact; choose a new path')
            if prefix==b'TRPKG001':
                import package
                header=prefix+stream.read(248)
                if (len(header)!=256 or struct.unpack_from('<HH',header,8)!=(1,256)
                        or struct.unpack_from('<I',header,12)[0]!=output.stat().st_size
                        or not 272<=output.stat().st_size<=package.MAX_PACKAGE_SIZE):
                    raise ValueError('existing format-1 output has an incomplete or inconsistent header')
    return output


def write_atomic(output,data):
    output.parent.mkdir(parents=True,exist_ok=True)
    fd,temp=tempfile.mkstemp(prefix=output.name+'.',dir=output.parent)
    try:
        with os.fdopen(fd,'wb') as stream: stream.write(data)
        os.replace(temp,output)
    finally:
        if os.path.exists(temp): os.unlink(temp)


def check_graphics_imports(wasm):
    """Reject unknown graphics requirements before packing; core validates ABI.

    Requirement names remain in Wasm imports, so package format stays 1.
    An older runtime rejects unsupported imports during preflight installation.
    """
    if not wasm.startswith(b'\0asm\x01\0\0\0'):raise ValueError('invalid Wasm magic')
    contract=json.loads((ROOT/'contracts/abi-v1.json').read_text(encoding='utf-8'))
    known={entry['name'] for entry in contract['imports']}
    def number(raw,at):
        result=0
        for shift in range(0,35,7):
            if at>=len(raw):raise ValueError('truncated Wasm graphics import section')
            byte=raw[at];at+=1;result|=(byte&127)<<shift
            if not byte&128:return result,at
        raise ValueError('oversized Wasm import integer')
    def name(raw,at):
        size,at=number(raw,at)
        if size>len(raw)-at:raise ValueError('truncated Wasm import name')
        return raw[at:at+size].decode('utf-8'),at+size
    offset=8
    while offset<len(wasm):
        kind=wasm[offset];size,start=number(wasm,offset+1);offset=start+size
        if offset>len(wasm):raise ValueError('truncated Wasm section')
        if kind!=2:continue
        raw=wasm[start:offset];count,at=number(raw,0)
        for _ in range(count):
            module,at=name(raw,at);field,at=name(raw,at)
            if at>=len(raw):raise ValueError('truncated Wasm import kind')
            import_kind=raw[at];at+=1
            if module=='tinyrt' and (field.startswith('gfx_') or field.startswith('fb_')) and field not in known:
                raise ValueError(f'unsupported graphics import {field}; update the SDK/core contract')
            if import_kind!=0:
                raise ValueError('non-function Wasm imports are unsupported')
            _,at=number(raw,at)
        if at!=len(raw):raise ValueError('trailing bytes in Wasm import section')


def build(path,cc=None,output=None):
    path=manifest_path(path);m=load_manifest(path)
    cc=cc or os.environ.get('TINYRT_CC') or shutil.which('clang') or shutil.which('zig')
    if not cc: raise ValueError('pass --cc pointing to clang with Wasm support, or Zig 0.13.0')
    resolved_cc=shutil.which(cc)
    if resolved_cc: cc=resolved_cc
    cc=str(Path(cc).resolve())
    sources=[local_file(path.parent,name) for name in m['sources']]
    assets=resource_file(path.parent,m.get('assets'))
    cover=local_file(path.parent,m['cover']) if m.get('cover') is not None else None
    translations=translation_file(path.parent)
    output=protect_output(output or path.parent/'build'/(m['app_id']+'.wasm'),[path,*sources,assets,cover,translations],'.wasm',b'\0asm\x01\0\0\0')
    output.parent.mkdir(parents=True,exist_ok=True)
    command=([cc,'cc','-target','wasm32-freestanding'] if Path(cc).stem.lower()=='zig'
             else [cc,'--target=wasm32-unknown-unknown'])
    command+=['-std=c11','-O2','-nostdlib','-fno-builtin','-Wall','-Wextra','-Werror',
              '-Wno-unused-parameter','-I',str(ROOT/'include'),'-Wl,--no-entry',
              '-Wl,--export=tinyrt_init','-Wl,--export=tinyrt_event','-Wl,--export=tinyrt_render',
              '-Wl,-z,stack-size=16384',
              f'-Wl,--max-memory={m["memory_pages"]*65536:#x}','-Wl,--strip-all']
    # Zig 0.13 rejects --export-if-defined. The bundled guest declaration uses
    # export_name only when compiling Wasm; a declaration alone emits no export.
    if Path(cc).stem.lower()!='zig': command+=['-Wl,--export-if-defined=tinyrt_stop']
    if isinstance(m.get('assets'), list): command += ['-I',str(assets.parent)]
    command += [f'-D{name}={value}' for name,value in m.get('defines',{}).items()]
    env=os.environ.copy();env.setdefault('ZIG_GLOBAL_CACHE_DIR',str(output.parent/'zig-cache'))
    with tempfile.TemporaryDirectory(prefix='tinyrt-build-',dir=output.parent) as temp:
        compiled=Path(temp)/'app.wasm'
        if translations:
            import locale_strings
            strings=locale_strings.header(font_pack.read_limited(translations,1024*1024))
            (Path(temp)/'tinyrt_strings.h').write_text(strings,encoding='ascii',newline='\n')
            command += ['-I',temp]
        subprocess.run(command+list(map(str,sources))+['-o',str(compiled)],check=True,env=env)
        compiled_bytes=compiled.read_bytes();check_graphics_imports(compiled_bytes)
        write_atomic(output,compiled_bytes)
    return {'app_id':m['app_id'],'wasm':str(output),'wasm_size':output.stat().st_size}


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--version',action='version',version='TinyRT SDK '+(ROOT/'VERSION').read_text(encoding='ascii').strip())
    commands=parser.add_subparsers(dest='command',required=True)
    new=commands.add_parser('new',help='create an app from a template in a new directory')
    new.add_argument('directory',type=Path);new.add_argument('--app-id',help='default: derived from the directory name');new.add_argument('--title',default='TinyRT app')
    new.add_argument('--template',choices=('minimal','game','watchface','wifi_input'),default='minimal')
    compile_cmd=commands.add_parser('build',help='compile freestanding C to Wasm without ESP-IDF')
    compile_cmd.add_argument('app',type=Path);compile_cmd.add_argument('--cc');compile_cmd.add_argument('--output',type=Path)
    preview_cmd=commands.add_parser('run',help='real WAMR desktop preview; timings are not device performance')
    preview_cmd.add_argument('app',type=Path);preview_cmd.add_argument('--events',type=Path)
    preview_cmd.add_argument('--frames',default='0,330');preview_cmd.add_argument('--output',type=Path)
    preview_cmd.add_argument('--runner',type=Path)
    preview_cmd.add_argument('--locale',choices=('en','zh','ja','ko'),help='preview system language on a Level 5 runner')
    preview_cmd.add_argument('--https-response',type=Path,help='local HTTPS response body (0..8192 bytes); guest must supply Wi-Fi credentials for this session')
    preview_cmd.add_argument('--mic',type=Path,help='16 kHz mono PCM16 WAV for microphone input')
    preview_cmd.add_argument('--step-ms',type=int,help='explicit fixed CLOCK injection; default honors guest clock_interval')
    pack=commands.add_parser('pack',help='package a built app; compiles AOT for the target by default')
    pack.add_argument('app',type=Path);pack.add_argument('--wasm',type=Path);pack.add_argument('--output',type=Path)
    pack.add_argument('--wasm-only',action='store_true',help='skip AOT; S31 firmware will not run such a package')
    pack.add_argument('--target',choices=('esp32s31',),default='esp32s31',help='AOT device target')
    pack.add_argument('--wamrc',type=Path,help='compiler override; must match the SDK-pinned SHA-256')
    release=commands.add_parser('release',help='offline build, preview and export a website v2 ZIP')
    release.add_argument('app',type=Path);release.add_argument('--cc');release.add_argument('--runner',type=Path)
    release.add_argument('--target',choices=('esp32s31',),default='esp32s31',help='AOT device target')
    release.add_argument('--variant',choices=('wasm','wasm-aot'),default='wasm-aot',help='default wasm-aot for the selected target; wasm is for interpreter diagnostics')
    release.add_argument('--output',type=Path,help='destination directory; default <app>/release')
    release.add_argument('--channel',choices=('development','beta','stable'),default='development')
    release.add_argument('--preview-ms',type=int,default=60000,help='maximum preview/script time, 0..60000 ms')
    release.add_argument('--wamrc',type=Path)
    release.add_argument('--sdk-revision',help='SDK commit for a source distribution without Git metadata')
    release.add_argument('--built-at',help='fixed UTC timestamp YYYY-MM-DDTHH:MM:SSZ; default SOURCE_DATE_EPOCH or SDK commit time')
    validate=commands.add_parser('validate',help='check package envelope ONLY; no Wasm loading or execution')
    validate.add_argument('package',type=Path)
    validate.add_argument('--rebuild-aot',action='store_true',help='also recompile the Wasm and require identical AOT bytes')
    validate.add_argument('--wamrc',type=Path,help='compiler override for --rebuild-aot')
    logs_cmd=commands.add_parser('logs',help='print application logs from the EEDB debug console')
    logs_cmd.add_argument('--port')
    logs_cmd.add_argument('--seconds',type=float)
    text_cmd=commands.add_parser('text',help='edit the focused text field through development firmware USB')
    text_cmd.add_argument('--port',help='USB serial port (default: the only connected board)')
    text_cmd.add_argument('--stdin',action='store_true',help='submit one UTF-8 line from a private pipe and exit')
    install_cmd=commands.add_parser('install',help='install a package through USB or BLE')
    install_cmd.add_argument('package',type=Path)
    dev_cmd=commands.add_parser('dev',help='build, pack, install and launch an application')
    dev_cmd.add_argument('app',type=Path)
    dev_cmd.add_argument('--cc')
    dev_cmd.add_argument('--watch',action='store_true')
    info_cmd=commands.add_parser('info',help='show the last guest crash reported by the device')
    for cmd in (install_cmd,dev_cmd,info_cmd):
        cmd.add_argument('--transport',choices=('auto','usb','ble'),default='auto')
        cmd.add_argument('--port')
        cmd.add_argument('--address')
    args=parser.parse_args(argv)
    try:
        if args.command=='new':
            if args.directory.exists(): raise ValueError('destination already exists')
            app_id=args.app_id or re.sub(r'[^a-z0-9._-]+','-',args.directory.resolve().name.lower()).strip('-')[:31]
            with tempfile.TemporaryDirectory(prefix='tinyrt-new-') as temp:
                staged=Path(temp)/'app'
                shutil.copytree(ROOT/'templates'/args.template,staged,
                                ignore=shutil.ignore_patterns('build','release','zig-cache','__pycache__','*.pyc'))
                m=json.loads((staged/'app.json').read_text(encoding='utf-8-sig'))
                m.update(app_id=app_id,title=args.title)
                (staged/'app.json').write_bytes((json.dumps(m,indent=2)+'\n').encode('utf-8'))
                load_manifest(staged)
                shutil.copytree(staged,args.directory)
            result={'app':str(args.directory.resolve()),'app_id':app_id}
        elif args.command=='info':
            import asyncio
            import device
            print(asyncio.run(device.crash_info(args)))
            return 0
        elif args.command=='logs':
            import device
            device.print_logs(args.port,seconds=args.seconds)
            return 0
        elif args.command=='text':
            import device
            device.edit_text(args.port,args.stdin)
            return 0
        elif args.command in ('install','dev'):
            import asyncio
            import device
            action=device.develop(args) if args.command=='dev' else device.deploy(args,args.package,False)
            result=asyncio.run(action)
        elif args.command=='build':result=build(args.app,args.cc,args.output)
        elif args.command=='run':
            import preview
            result=preview.run(args.app,args.events,args.frames,args.output,args.runner,args.step_ms,args.mic,args.locale,args.https_response)
        elif args.command=='release':
            import release_bundle
            result=release_bundle.make_release(args)
        else:
            import package
            import release_validation
            if args.command=='pack':
                path=manifest_path(args.app);m=load_manifest(path)
                wasm=args.wasm or path.parent/'build'/(m['app_id']+'.wasm')
                if not Path(wasm).is_file():raise ValueError(f'找不到 {wasm}；先运行 python tools/tinyrt.py build {args.app}')
                raw_wasm=package.read_bounded(wasm);check_graphics_imports(raw_wasm)
                assets=resource_file(path.parent,m.get('assets'))
                cover=local_file(path.parent,m['cover']) if m.get('cover') is not None else None
                inputs=[path,wasm,assets,cover,*[local_file(path.parent,s) for s in m['sources']]]
                font_paths = font_pack.font_paths(path.parent, m.get('font'), m['sources'], local_file)
                inputs.extend(font_pack.all_input_paths(font_paths))
                output=protect_output(args.output or path.parent/'build'/(m['app_id']+'.trpkg'),inputs,'.trpkg',b'TRPKG001')
                if not args.wasm_only:
                    import aot
                    result=aot.pack_aot(path,wasm,output,args.wamrc,target=args.target)
                    print(json.dumps(result,sort_keys=True));return 0
                print('警告：S31 设备无法运行此 Wasm 诊断包。',file=sys.stderr)
                if args.wamrc:raise ValueError('--wamrc cannot be combined with --wasm-only')
                font, missing = font_pack.encode(m, font_paths, font_pack.snapshot_inputs(font_paths)) if font_paths else (None, [])
                data=package.build_package(raw_wasm,package.read_bounded(assets) if assets else b'',
                    font=font, titles=m.get('titles'),
                    cover=package.read_cover_png(cover) if cover else None,
                    **package_metadata(m))
                write_atomic(output,data)
                info=package.validate_envelope(data)
                result={'abi':info['abi'],'package':str(output),'app_id':m['app_id'],'package_size':len(data),
                        'sha256':hashlib.sha256(data).hexdigest()}
                if font is not None:
                    result.update(font=info['font'], missing_font_codepoints=missing)
            else:
                data=package.read_bounded(args.package);result=package.validate_envelope(data)
                if args.rebuild_aot:
                    import aot
                    result.update(aot.check_rebuild(data,args.wamrc))
                elif args.wamrc:raise ValueError('--wamrc requires --rebuild-aot')
        print(json.dumps(result,sort_keys=True));return 0
    except KeyboardInterrupt:
        return 130
    except (OSError,RuntimeError,ValueError,TypeError,UnicodeError,subprocess.SubprocessError) as error:
        parser.exit(2,f'tinyrt: {error}\n')

if __name__=='__main__':raise SystemExit(main())
