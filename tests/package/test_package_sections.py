"""Malformed inputs with a correct payload hash must fail on structure alone."""
import hashlib
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from unittest.mock import patch
import package
import font_pack
from preview import preview_faces

WASM=b'\0asm\x01\0\0\0\0\x01\0'
KW=dict(app_id='demo.fixture',title='Fixture',version=1,abi_version=1,permissions=15,
        memory_pages=2,budget=100000)

def rehashed(raw):
    raw=bytearray(raw);raw[152:184]=hashlib.sha256(raw[256:]).digest()
    return bytes(raw)

def meta(wasm):
    raw=bytearray(256);struct.pack_into('<HHII',raw,0,1,256,5,7)
    raw[16:32]=b'riscv32'.ljust(16,b'\0');raw[32:48]=b'generic-rv32'.ljust(16,b'\0')
    raw[48:216]=bytes(range(1,169));raw[216:248]=hashlib.sha256(wasm).digest()
    return bytes(raw)

class SectionEnvelope(unittest.TestCase):
    def test_custom_font_adds_a_title_face_with_every_translation(self):
        root = Path(__file__).resolve().parents[2] / 'examples' / 'voice_assistant'
        manifest = dict(title='A', titles={'zh':'语线','ko':'성'},
                        font={'source':'dialogue.ttf','sizes':[36]})
        paths = font_pack.font_paths(root, manifest['font'], [], lambda base, name: base / name)
        inputs = font_pack.snapshot_inputs(paths)
        raw, _ = font_pack.encode(manifest, paths, inputs)
        faces = font_pack.decode(raw)['faces']
        self.assertEqual([face['px'] for face in faces], [28, 36])
        count, offset = font_pack.FACE.unpack_from(raw, font_pack.HEADER.size)[4:6]
        self.assertEqual(struct.unpack_from(f'<{count}I', raw, offset),
                         tuple(sorted(map(ord, 'A语线성'))))
        title = preview_faces(raw)[(0, 28)]
        # Both fonts cover 语. The menu font advances 28 px; dialogue.ttf advances 24.
        self.assertEqual(title[2][ord('语')][1], 28 * 16)
        for explicit in ({'charset':'titles'}, {'sizes':[28]},
                         {'faces':[{'px':28, 'source':'dialogue.ttf', 'chars':'语'}]}):
            with self.subTest(explicit=explicit):
                custom = dict(manifest, font={'source':'dialogue.ttf', **explicit})
                files = font_pack.font_paths(root, custom['font'], [], lambda base, name: base / name)
                raw_custom, _ = font_pack.encode(custom, files, font_pack.snapshot_inputs(files))
                glyph = preview_faces(raw_custom)[(0, 28)][2][ord('语')]
                self.assertEqual(glyph[1], 24 * 16)
        manifest['titles']['zh'] = '\U0001f9d1'
        with self.assertRaisesRegex(ValueError, 'U\\+1F9D1'):
            font_pack.encode(manifest, paths, inputs)

    def test_required_api_level_combines_import_permissions_and_manifest(self):
        contract=package.abi_contract()
        contract['imports'].append(dict(name='future',since_level=2,permission=0))
        record=b'\x01\x06tinyrt\x06future\x00\x00'
        wasm=WASM[:8]+bytes([2,len(record)])+record
        with patch.object(package,'abi_contract',return_value=contract):
            for source,permissions,declared,want in [
                    (WASM,0,1,1),(wasm,0,1,2),(WASM,64,1,3),(wasm,64,1,3),(wasm,64,4,4),
                    (WASM,1024,1,6),(WASM,1088,1,6),(WASM,2048,1,7)]:
                options=dict(KW,permissions=permissions,min_api_level=declared)
                data=package.build_package(source,b'',**options)
                self.assertEqual(struct.unpack_from('<I',data,184)[0],0 if want==1 else want)
                self.assertEqual(package.validate_envelope(data)['min_api_level'],want)
            damaged=bytearray(data)
            struct.pack_into('<I',damaged,184,2)
            with self.assertRaisesRegex(ValueError,'lower API level'):
                package.validate_envelope(damaged)
            with self.assertRaisesRegex(ValueError,'exceeds the highest published API level'):
                package.build_package(WASM,b'',**dict(KW,min_api_level=contract['api_level']+1))

    def test_wifi_imports_require_wifi_config_permission_and_level_seven(self):
        for name in (b'wifi_configure', b'wifi_status'):
            record = b'\x01\x06tinyrt' + bytes([len(name)]) + name + b'\x00\x00'
            wasm = WASM[:8] + bytes([2, len(record)]) + record
            with self.subTest(name=name):
                with self.assertRaisesRegex(ValueError, 'missing permission'):
                    package.build_package(wasm, b'', **dict(KW, permissions=1024))
                data = package.build_package(wasm, b'', **dict(KW, permissions=2048))
                self.assertEqual(package.validate_envelope(data)['min_api_level'], 7)

    def test_remote_input_permission_probe_and_level(self):
        for name in (b'link_open', b'link_close', b'link_status', b'text_prompt', b'text_read'):
            record=b'\x01\x06tinyrt'+bytes([len(name)])+name+b'\x00\x00'
            wasm=WASM[:8]+bytes([2,len(record)])+record
            with self.subTest(name=name):
                data=package.build_package(wasm,b'',**dict(KW,permissions=4096))
                self.assertEqual(package.validate_envelope(data)['min_api_level'],8)
                if name==b'link_open':
                    self.assertEqual(package.required_api_level(wasm,0),8)
                else:
                    with self.assertRaisesRegex(ValueError,'missing permission'):
                        package.required_api_level(wasm,0)
                damaged=bytearray(data)
                struct.pack_into('<I',damaged,184,7)
                with self.assertRaisesRegex(ValueError,'lower API level'):
                    package.validate_envelope(damaged)

    def verify(self,raw):return package.validate_envelope(raw)

    def test_table_header_padding_and_tail_rejections(self):
        good=package.build_wasm_package(WASM,b'asset',**KW)
        self.verify(good)
        changes=[(8,'H',3),(10,'H',255),(12,'I',len(good)+1),(16,'I',260),(20,'I',0),(20,'I',4),
            (24,'I',20),(28,'I',1),(36,'I',2),(40,'I',1024),(44,'I',17),(48,'I',0),
            (256,'I',0),(256,'I',4),(260,'I',1),(264,'I',256),(264,'I',289),(268,'I',0),(268,'I',0xffffffff),
            (272,'I',1),(272,'I',4),(276,'I',1),(280,'I',296),(280,'I',304),(284,'I',0),(284,'I',0xffffffff),
            (299,'B',1)]
        for offset,kind,value in changes:
            raw=bytearray(good);struct.pack_into('<'+kind,raw,offset,value)
            with self.subTest(offset=offset),self.assertRaises(ValueError):self.verify(rehashed(raw))
        raw=bytearray(good+b'\0');struct.pack_into('<I',raw,12,len(raw))
        with self.assertRaises(ValueError):self.verify(rehashed(raw))
        for offset in (56,88,152,288,300):
            raw=bytearray(good);raw[offset]^=255
            with self.assertRaises(ValueError):self.verify(raw)

    def test_aot_claims_source_identity_and_native_header(self):
        native=b'\0aot\x05\0\0\0'+b'x'*21
        good=package._assemble(WASM,b'',native=native,native_metadata=meta(WASM),**KW)
        checked=self.verify(good);self.assertEqual(checked['aot_validation'],'not_performed')
        offset=struct.unpack_from('<I',good,280)[0]
        for position,kind,value in ((0,'H',2),(2,'H',255),(4,'I',0),(8,'I',3),(12,'B',1),(16,'B',65),
                                    (23,'B',1),(216,'B',255),(248,'B',1),(256,'B',1),(260,'I',6)):
            raw=bytearray(good);struct.pack_into('<'+kind,raw,offset+position,value)
            with self.subTest(position=position),self.assertRaises(ValueError):self.verify(rehashed(raw))
        for begin,end in ((48,68),(68,88),(88,120),(120,152),(152,184),(184,216),(216,248)):
            raw=bytearray(good);raw[offset+begin:offset+end]=bytes(end-begin)
            with self.assertRaises(ValueError):self.verify(rehashed(raw))

    def test_total_cap_counts_only_included_sections(self):
        native=b'\0aot\x05\0\0\0'+b'x'*21
        wasm=WASM+bytes(1048576)
        # The omitted compiler input does not consume package storage.
        assets=bytes(package.MAX_PACKAGE_SIZE-(256+32+256+len(native)+3))
        raw=package._assemble(wasm,assets,native=native,native_metadata=meta(wasm),include_wasm=False,**KW)
        self.assertEqual(len(raw),package.MAX_PACKAGE_SIZE);self.verify(raw)
        with self.assertRaises(ValueError):
            package._assemble(wasm,assets+b'x',native=native,native_metadata=meta(wasm),include_wasm=False,**KW)

if __name__=='__main__':unittest.main()
