"""Run real WAMR callbacks and rasterize their draw commands for desktop review."""
import hashlib
import io
import json
import os
import platform
from pathlib import Path
import subprocess

import font_pack
import tinyrt
import package


def runner_path(override=None):
    if override:return Path(override).resolve()
    if os.environ.get('TINYRT_RUNNER'):return Path(os.environ['TINYRT_RUNNER']).resolve()
    system=platform.system()
    host={'Windows':'windows','Linux':'linux','Darwin':'macos'}.get(system)
    arch={'amd64':'x64','x86_64':'x64','arm64':'arm64','aarch64':'arm64'}.get(platform.machine().lower())
    if not host or not arch:
        raise ValueError('unsupported desktop runner host; pass --runner for a local build')
    bundled=tinyrt.ROOT/'bin'/('tinyrt-run.exe' if system=='Windows' else 'tinyrt-run')
    pin_path=Path(__file__).parent/'toolchains'/f'desktop-{host}-{arch}.json'
    if not pin_path.is_file():
        raise ValueError('no published runner pin for this host; build the matching core with tools/toolchain/build.py --runner-only and set TINYRT_RUNNER')
    pin=json.loads(pin_path.read_text(encoding='utf-8'))
    target=bundled
    if not target.is_file():
        raise ValueError('SDK runner missing; reinstall the SDK or pass --runner')
    if target.stat().st_size!=pin['size'] or hashlib.sha256(target.read_bytes()).hexdigest()!=pin['sha256']:
        raise ValueError('desktop runtime size or hash mismatch')
    return target


def color(value):return (value>>16 & 255,value>>8 & 255,value & 255)


def floor_scale(image,width,height):
    """Match Host source=floor(destination*source_size/destination_size)."""
    from PIL import Image
    sw,sh=image.size;source=image.tobytes()
    columns=[x*sw//width for x in range(width)]
    rows={}
    for y in {y*sh//height for y in range(height)}:
        start=y*sw*3
        rows[y]=b''.join(source[start+x*3:start+x*3+3] for x in columns)
    return Image.frombytes('RGB',(width,height),b''.join(rows[y*sh//height] for y in range(height)))


def protect_artifact(path,inputs,kind):
    """Only update our own preview artifacts; never follow output file links."""
    requested=Path(path)
    if requested.is_symlink():raise ValueError('preview output must not be a symbolic link')
    path=requested.resolve()
    for item in inputs:
        if item is None:continue
        item=Path(item).resolve()
        if path==item or (path.exists() and item.exists() and path.samefile(item)):
            raise ValueError('preview output must not overwrite an input')
    if path.exists():
        if not path.is_file():raise ValueError('preview output must be a regular artifact file')
        try:
            if kind=='png':
                from PIL import Image
                with Image.open(path) as image:
                    owned=image.format=='PNG' and image.info.get('tinyrt_preview')=='1'
                    image.verify()
            else:
                if path.stat().st_size>16*1024*1024:raise ValueError('preview report is too large')
                value=json.loads(path.read_text(encoding='utf-8'))
                owned=isinstance(value,dict) and value.get('producer')=='tinyrt-preview' and value.get('schema')==1
        except (OSError,ValueError,UnicodeError) as error:
            raise ValueError('existing preview output is not a valid owned artifact; choose a new directory') from error
        if not owned:raise ValueError('existing preview output is not owned by this tool; choose a new directory')
    return path



def preview_faces(raw):
    from struct import unpack_from
    faces = {}
    for index in range(font_pack.HEADER.unpack_from(raw)[4]):
        px, height, baseline, family, count, unicode, glyph, *_ = font_pack.FACE.unpack_from(
            raw, font_pack.HEADER.size + index * font_pack.FACE.size)
        glyphs = {
            unpack_from("<I", raw, unicode + 4 * i)[0]:
            font_pack.GLYPH.unpack_from(raw, glyph + font_pack.GLYPH.size * i)
            for i in range(count)
        }
        faces[(family, px)] = (height, baseline, glyphs)
    return faces


def wrapped_lines(text, width, advance):
    lines = []
    for paragraph in text.split("\n"):
        start = 0
        while start < len(paragraph):
            end = start
            split = start
            used = 0
            while end < len(paragraph):
                size = advance(paragraph[end])
                if end > start and used + size > width:
                    break
                used += size
                end += 1
                if paragraph[end - 1].isspace():
                    split = end
            if end < len(paragraph) and split > start:
                end = split
            lines.append(paragraph[start:end].rstrip())
            start = end
        if not paragraph:
            lines.append("")
    return lines


def render_level5_text(canvas, command, color, system, bundled, faces):
    from PIL import Image, ImageDraw
    x, y, w, h = (command[key] for key in ("x", "y", "w", "h"))
    boxed = command["kind"] == 6
    flags = command["align"] if boxed else 0
    font = command["font_px"] if boxed else 24
    key = ((font >> 8) & 0xff, font & 0xff)
    # Like the device: an exact packaged (family, px) face, otherwise system glyphs.
    if faces and key in faces:
        height, descent, glyphs = faces[key]
    else:
        ascent, descent = system.getmetrics()
        height, glyphs = ascent + descent, {}

    def advance(char):
        glyph = glyphs.get(ord(char))
        return glyph[1] / 16 if glyph is not None else system.getlength(char)

    if boxed:
        region = canvas.crop((x, y, x + w, y + h))
    else:
        region = canvas
    draw = ImageDraw.Draw(region)
    lines = wrapped_lines(command["text"], w, advance) if flags & 0x10 else [command["text"]]
    for index, line in enumerate(lines):
        offset = sum(map(advance, line))
        align = flags & 3
        pen = (w - offset) / 2 if align == 1 else w - offset if align == 2 else 0
        baseline = (height - descent) + index * height
        if boxed and not flags & 0x10:
            baseline += (h - height) // 2
        if boxed and baseline - (height - descent) >= h:
            break
        if not boxed:
            pen += x
            baseline += y
        for char in line:
            glyph = glyphs.get(ord(char))
            if glyph is None:
                draw.text((round(pen), baseline), char, font=system, fill=color, anchor="ls")
            else:
                offset, _, gw, gh, dx, dy, _ = glyph
                if gw and gh:
                    coverage = bundled[offset:offset + (gw * gh + 1) // 2]
                    mask = bytes(
                        alpha for byte in coverage for alpha in ((byte >> 4) * 17, (byte & 15) * 17))
                    px0, py0 = round(pen) + dx, baseline - dy - gh
                    region.paste(color, (px0, py0, px0 + gw, py0 + gh),
                                 Image.frombytes("L", (gw, gh), mask[:gw * gh]))
            pen += advance(char)
    if boxed:
        canvas.paste(region, (x, y))


def raster(frame, bundled=None, faces=None):
    from PIL import Image,ImageDraw,ImageFont
    canvas=Image.new('RGB',(466,466));draw=ImageDraw.Draw(canvas)
    for command in frame['frame']:
        c=command;kind=c['kind'];x,y,w,h=(c[k] for k in ('x','y','w','h'));rgb=color(c['rgb'])
        if kind==1:draw.rectangle((0,0,465,465),fill=rgb)
        elif kind in (2,4):
            if w>0 and h>0:
                if kind==4:draw.rounded_rectangle((x,y,x+w-1,y+h-1),radius=c['radius'],fill=rgb)
                else:draw.rectangle((x,y,x+w-1,y+h-1),fill=rgb)
        elif kind in (7,8):
            sw,sh=(c['source_w'],c['source_h']) if kind==8 else (w,h)
            raw=bytes.fromhex(frame['pixels_hex'])
            offset=c.get('pixel_offset',0)
            if offset<0 or offset+sw*sh*2>len(raw):raise ValueError('runtime pixel payload does not match command')
            raw=raw[offset:offset+sw*sh*2]
            image=Image.frombytes('RGB',(sw,sh),raw,'raw','BGR;16',0,1)
            if kind==8:image=floor_scale(image,w,h)
            canvas.paste(image,(x,y))
        elif kind==9:
            if 'raster_pixels_hex' not in frame:
                raise ValueError('desktop runner lacks graphics capture; use a matching SDK 0.0.2 runner')
            raw=bytes.fromhex(frame['raster_pixels_hex'])
            if len(raw)!=466*466*2:raise ValueError('runtime raster payload must be 466x466 RGB565')
            canvas.paste(Image.frombytes('RGB',(466,466),raw,'raw','BGR;16',0,1),(0,0))
        elif kind==5:
            r=c['radius'];draw.arc((x-r,y-r,x+r,y+r),c['start_angle'],c['end_angle'],fill=rgb,width=c['thickness'])
        elif kind in (3,6):
            px=(c['font_px'] if kind==6 else 24)&0xff
            fonts=[Path(os.environ.get('WINDIR','C:/Windows'))/'Fonts/seguiemj.ttf',Path('DejaVuSans.ttf')]
            font=None
            for candidate in fonts:
                try:font=ImageFont.truetype(str(candidate),px);break
                except OSError:pass
            if font is None:font=ImageFont.load_default(size=px)
            if faces or (kind==6 and c['align'] & 0x10):
                render_level5_text(canvas, c, rgb, font, bundled, faces)
                continue
            text=c['text'];tx=x
            if kind==6:
                length=draw.textlength(text,font=font)
                if c['align']==1:tx+=(w-length)/2
                elif c['align']==2:tx+=w-length
                box=Image.new('RGB',(w,h),rgb)
                # Crop the actual background so text-box clipping is preserved.
                box=canvas.crop((x,y,x+w,y+h));ImageDraw.Draw(box).text((tx-x,0),text,font=font,fill=rgb,anchor='lt');canvas.paste(box,(x,y))
            else:draw.text((tx,y),text,font=font,fill=rgb,anchor='lt')
    mask=Image.new('L',(466,466));ImageDraw.Draw(mask).ellipse((0,0,465,465),fill=255)
    canvas.putalpha(mask);return canvas


def run(app,events=None,frames='0,330',output=None,runner=None,step_ms=None,mic=None,locale=None,https_response=None):
    manifest=tinyrt.manifest_path(app);m=tinyrt.load_manifest(manifest)
    wasm=manifest.parent/'build'/(m['app_id']+'.wasm')
    if not wasm.is_file():raise ValueError('build the app before running the preview')
    if step_ms is not None:tinyrt.integer(step_ms,1,1000,'step ms')
    captures=sorted(set(int(value) for value in frames.split(',')))
    if not captures or captures[0]<0 or captures[-1]>60000 or len(captures)>120:raise ValueError('capture times must be 0..60000 ms, at most 120')
    scripted=json.loads(Path(events).read_text(encoding='utf-8-sig')) if events else []
    if not isinstance(scripted,list) or len(scripted)>2000:raise ValueError('events must be a list with at most 2000 entries')
    points={ms:[] for ms in captures}
    for event in scripted:
        if not isinstance(event,dict):raise ValueError('event must be an object')
        hardware_fields={
            'mic_level':(('peak',0,32767),('rms',0,32767),('flags',0,65535)),
            'rtc':(('epoch',0,0xffffffff),('offset',-840,840),('valid',0,1)),
            'battery':(('pct',0,100),('charging',0,1),('full',0,1),('mv',0,6000)),
            'gyro':(('x',-20480,20480),('y',-20480,20480),('arg',-20480,20480)),
            'gesture':(('x',1,5),('y',0,0),('arg',0,0)),
        }
        hardware=hardware_fields.get(event.get('kind'))
        if hardware:
            if set(event)!={'ms','kind',*(name for name,_,_ in hardware)}:
                raise ValueError('unexpected hardware event fields')
            ms=tinyrt.integer(event['ms'],0,captures[-1],'event time')
            values=[tinyrt.integer(event[name],low,high,name) for name,low,high in hardware]
            points.setdefault(ms,[]).append(event['kind']+' '+' '.join(map(str,values)))
            continue
        pad_fields=('buttons','lx','ly','rx','ry','lt','rt','connected')
        expected={'ms','kind','x','y','arg'} if event.get('kind')=='motion' else \
            {'ms','kind',*pad_fields} if event.get('kind')=='gamepad' else {'ms','kind','x','y'}
        if set(event)!=expected:raise ValueError('event has missing or unexpected fields')
        ms=tinyrt.integer(event['ms'],0,captures[-1],'event time')
        if event['kind']=='gamepad':
            # 与宿主相同：bit16..23 由宿主保留（HOME），摇杆 -127..127，扳机 0..255。
            buttons=tinyrt.integer(event['buttons'],0,0xFFFFFFFF,'buttons')
            if buttons&0x00FF0000:raise ValueError('gamepad buttons bit16..23 are reserved')
            values=[tinyrt.integer(event[name],-127,127,name) for name in ('lx','ly','rx','ry')]
            values+=[tinyrt.integer(event[name],0,255,name) for name in ('lt','rt')]
            values.append(tinyrt.integer(event['connected'],0,1,'connected'))
            points.setdefault(ms,[]).append('gamepad '+' '.join(map(str,[buttons,*values])));continue
        if event['kind']=='motion':
            values=[tinyrt.integer(event[name],-16000,16000,name) for name in ('x','y','arg')]
            points.setdefault(ms,[]).append('motion '+' '.join(map(str,values)));continue
        if event['kind'] in ('key_press','key_release'):
            x=tinyrt.integer(event['x'],1,1,'key identity')
            pressed=1 if event['kind']=='key_press' else 0
            y=tinyrt.integer(event['y'],pressed,pressed,'key state')
            points.setdefault(ms,[]).append(f'key {x} {y}');continue
        kind={'press':3,'move':4,'release':1,'cancel':5}.get(event['kind'])
        if kind is None:raise ValueError('unknown pointer event')
        x=tinyrt.integer(event['x'],0,465,'x');y=tinyrt.integer(event['y'],0,465,'y')
        points.setdefault(ms,[]).append(f'pointer {kind} {x} {y}')
    if step_ms is not None:
        for ms in range(step_ms,captures[-1]+1,step_ms):points.setdefault(ms,[]).insert(0,f'tick {ms}')
    lines=[]
    for ms,commands in sorted(points.items()):
        lines += [f'{"advance" if step_ms is None else "time"} {ms}',*commands]
        if ms in captures:lines.append('capture')
    runtime=runner_path(runner)
    inputs=[manifest,wasm,runtime,events,mic,https_response,*[tinyrt.local_file(manifest.parent,name) for name in m['sources']]]
    asset=tinyrt.resource_file(manifest.parent,m.get('assets'))
    if asset:inputs.extend([asset,*tinyrt.asset_inputs(manifest.parent,m.get('assets'))])
    translations=tinyrt.translation_file(manifest.parent)
    if translations: inputs.append(translations)
    font_paths=font_pack.font_paths(manifest.parent,m.get('font'),m['sources'],tinyrt.local_file)
    inputs.extend(font_pack.all_input_paths(font_paths))
    bundled,_=font_pack.encode(m,font_paths,font_pack.snapshot_inputs(font_paths)) if font_paths else (None, [])
    faces=preview_faces(bundled) if bundled else None
    destination=Path(output or manifest.parent/'build/preview').resolve()
    paths={ms:protect_artifact(destination/f'frame-{ms:06d}.png',inputs,'png') for ms in captures}
    report_path=protect_artifact(destination/'report.json',inputs,'report')
    level=package.required_api_level(package.read_bounded(wasm),m['permissions'],m.get('min_api_level',1),
                                     has_font=bundled is not None)
    command=[str(runtime),str(wasm),'--min-api-level',str(level),'--pages',str(m['memory_pages']),
             '--permissions',str(m['permissions']),'--budget',str(m['budget'])]
    if locale is not None:
        if locale not in ('en','zh','ja','ko'):raise ValueError('preview locale must be en, zh, ja or ko')
        command+=['--locale',locale]
    if https_response:command+=['--https-response',str(https_response)]
    if mic:command+=['--mic',str(mic)]
    if asset:command+=['--assets',str(asset)]
    result=subprocess.run(command,input='\n'.join(lines)+'\n',capture_output=True,text=True,encoding='utf-8',timeout=120)
    records=[json.loads(line) for line in result.stdout.splitlines() if line.startswith('{')]
    errors=[item for item in records if item['status']]
    if result.returncode or errors:
        detail=json.dumps(errors or result.stderr)
        if level<4 and any(msg in detail for msg in ('frame command limit exceeded','image count limit exceeded','text bounds or length invalid')):
            detail+='; check the API level quotas, set min_api_level: 4 for extended limits'
        raise ValueError('desktop runtime rejected app: '+detail)
    actual_captures=[record['now_ms'] for record in records if record['phase']=='capture']
    if actual_captures!=captures:raise ValueError('desktop runtime did not return the requested capture times')
    destination.mkdir(parents=True,exist_ok=True)
    images=[]
    for record in records:
        if record['phase']!='capture':continue
        from PIL.PngImagePlugin import PngInfo
        pixels=raster(record,bundled,faces) if bundled else raster(record);path=protect_artifact(paths[record['now_ms']],inputs,'png')
        metadata=PngInfo();metadata.add_text('tinyrt_preview','1')
        encoded=io.BytesIO();pixels.save(encoded,format='PNG',pnginfo=metadata)
        tinyrt.write_atomic(path,encoded.getvalue());images.append(str(path))
    timings=[dict(phase=item['phase'],ms=item['now_ms'],elapsed_ms=item['elapsed_ms'],heap_bytes=item['heap_bytes'])
             for item in records if item['phase'] not in ('capture','shutdown')]
    report=dict(producer='tinyrt-preview',schema=1,engine='WAMR classic interpreter',device_performance=False,
                scheduling='guest_clock' if step_ms is None else 'fixed_injection',
                step_ms=step_ms,images=images,timings=timings)
    report_path=protect_artifact(report_path,inputs,'report')
    tinyrt.write_atomic(report_path,(json.dumps(report,indent=2)+'\n').encode('utf-8'))
    return dict(images=images,report=str(report_path),device_performance=False,scheduling=report['scheduling'])
