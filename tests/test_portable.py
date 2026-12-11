"""Standard-library regressions runnable from a clean public checkout; no game files."""
import bootstrap  # Configure shared build-tool imports for direct test execution.
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

from build_plugin import tool, toolchain
from build_mod import inputs
from create_mod import create
from generate_bindings import DEFAULT_PROFILE, profile_bindings, write_target_identity
from inspect_mod import inspect_bindings
from native_query import search
from nso import decode_nso, lz4_block, segments
from report_summary import summarize
from runtime_limits import definitions, build_defaults, render, validate, module_requirements, HEADER

class PortableTests(unittest.TestCase):
    def test_speedometer_skin(self):
        generator = Path(__file__).resolve().parents[1] / 'examples/speedometer/create_skin.py'
        sizes = {f'{n}.png': (48, 80) for n in range(10)}
        sizes.update({'panel.png': (320, 112), 'kmh.png': (92, 28), 'mph.png': (68, 28)})
        with tempfile.TemporaryDirectory() as name:
            def generate(path, check=True):
                return subprocess.run([sys.executable, generator, '--output', path],
                                      capture_output=True, check=check)

            first, second = Path(name) / 'first', Path(name) / 'second'
            generate(first)
            generate(second)
            self.assertEqual({f.name for f in first.iterdir()}, set(sizes) | {'layout.ini'})
            self.assertEqual(len({f.read_bytes() for f in first.glob('*.png')}), len(sizes))
            for file, size in sizes.items():
                data = (first / file).read_bytes()
                self.assertEqual(data, (second / file).read_bytes())
                self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
                self.assertEqual(struct.unpack_from('>IIBB', data, 16), (*size, 8, 6))
            config = first / 'layout.ini'
            self.assertIn('vehicle_only=false', config.read_text())
            config.write_text('custom')
            self.assertNotEqual(generate(first, check=False).returncode, 0)
            self.assertEqual(config.read_text(), 'custom')

    def test_static_initialization_requires_owner_heap(self):
        from build_plugin import build
        with self.assertRaisesRegex(ValueError, 'requires c_runtime'):
            build([], None, static_initialization=True)
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod'
            create('hello','static-example',folder)
            project=folder/'project.json'
            data=json.loads(project.read_text())
            data['static_initialization']=True
            project.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError, 'requires c_runtime'):
                inputs(project)
            data['c_runtime']=True
            project.write_text(json.dumps(data))
            self.assertTrue(inputs(project)[0]['static_initialization'])

    def test_target_identity_uses_validated_profile(self):
        with tempfile.TemporaryDirectory() as name:
            output = Path(name)
            metadata = profile_bindings(output, DEFAULT_PROFILE)
            write_target_identity(output, DEFAULT_PROFILE, metadata)
            header = (output / 'target_identity.hpp').read_text(encoding='utf-8')
            profile = json.loads((DEFAULT_PROFILE / 'profile.json').read_text())
            self.assertIn(f'UINT64_C(0x{profile["title_id"]})', header)
            self.assertIn(f'"{metadata["main_build_id"]}"', header)
            for bad in ('1' * 64, metadata['main_build_id'][:40] + 'z' * 24):
                with self.subTest(build=bad), self.assertRaises(ValueError):
                    write_target_identity(output, DEFAULT_PROFILE, {**metadata, 'main_build_id': bad})
            self.assertEqual((output / 'target_identity.hpp').read_text(encoding='utf-8'), header)

    def test_json_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','json-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                path.write_text(json.dumps({**base,'c_runtime':True,'json_runtime':enabled}))
                self.assertEqual(inputs(path)[0]['json_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':True,'json_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            for extra in ({'json_runtime':True},{'json_runtime':True,'c_runtime':True,'kind':'nsc'}):
                path.write_text(json.dumps({**base,**extra}))
                with self.assertRaises(ValueError):inputs(path)

    def test_json_runtime_build_validation(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            for kwargs in ({'json_runtime':'yes'},{'json_runtime':True}):
                out=Path(name)/'out'
                with self.assertRaises(ValueError):build([],out,**kwargs)
                self.assertFalse(out.exists())

    def test_pinned_json_dependency(self):
        root=HEADER.parent.parent/'sdk/third_party/yyjson'
        meta=json.loads((root/'provenance.json').read_text())
        self.assertEqual(meta['commit'],'6447536015f3d600f3d65323b10976103b337ca7')
        self.assertEqual(meta['version'],'0.13.0')
        for relative,digest in meta['sha256'].items():
            self.assertEqual(hashlib.sha256((root/relative).read_bytes()).hexdigest(),digest)
        self.assertIn('MIT License',(root/'LICENSE.txt').read_text())

    def test_stdio_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','stdio-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                path.write_text(json.dumps({**base,'c_runtime':True,'stdio_runtime':enabled}))
                self.assertEqual(inputs(path)[0]['stdio_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':True,'stdio_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            for extra in ({'stdio_runtime':True},{'stdio_runtime':True,'c_runtime':True,'kind':'nsc'}):
                path.write_text(json.dumps({**base,**extra}))
                with self.assertRaises(ValueError):inputs(path)

    def test_stdio_runtime_build_validation(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            for kwargs in ({'stdio_runtime':'yes'},{'stdio_runtime':True}):
                out=Path(name)/'out'
                with self.assertRaises(ValueError):build([],out,**kwargs)
                self.assertFalse(out.exists())

    def test_math_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','math-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                path.write_text(json.dumps({**base,'c_runtime':True,'math_runtime':enabled}))
                self.assertEqual(inputs(path)[0]['math_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':True,'math_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            for extra in ({'math_runtime':True},{'math_runtime':True,'c_runtime':True,'kind':'nsc'}):
                path.write_text(json.dumps({**base,**extra}))
                with self.assertRaises(ValueError):inputs(path)
    def test_math_runtime_build_validation(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            for kwargs in ({'math_runtime':'yes'},{'math_runtime':True}):
                out=Path(name)/'out'
                with self.assertRaises(ValueError):build([],out,**kwargs)
                self.assertFalse(out.exists())
    def test_math_notice_provenance(self):
        root=HEADER.parent.parent/'sdk/third_party/newlib'
        meta=json.loads((root/'provenance.json').read_text())
        self.assertEqual(len(meta['notice_commit']),40)
        for relative,digest in meta['sha256'].items():
            self.assertEqual(hashlib.sha256((root/relative).read_bytes()).hexdigest(),digest)
        self.assertIn('Permission',(root/'LICENSE.txt').read_text())
        self.assertFalse(list(root.glob('*.a')))
    def test_cxx_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','cxx-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                path.write_text(json.dumps({**base,'c_runtime':True,'cxx_runtime':enabled}));self.assertEqual(inputs(path)[0]['cxx_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':True,'cxx_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            for extra in ({'cxx_runtime':True},{'cxx_runtime':True,'c_runtime':True,'kind':'nsc'}):
                path.write_text(json.dumps({**base,**extra}))
                with self.assertRaises(ValueError):inputs(path)
    def test_cxx_runtime_build_validation(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            for kwargs in ({'cxx_runtime':'yes'},{'cxx_runtime':True}):
                out=Path(name)/'out'
                with self.assertRaises(ValueError):build([],out,**kwargs)
                self.assertFalse(out.exists())
    def test_numeric_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','numeric-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                path.write_text(json.dumps({**base,'c_runtime':True,'numeric_runtime':enabled}));self.assertEqual(inputs(path)[0]['numeric_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':True,'numeric_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            path.write_text(json.dumps({**base,'numeric_runtime':True}))
            with self.assertRaises(ValueError):inputs(path)
            path.write_text(json.dumps({**base,'kind':'nsc','c_runtime':True,'numeric_runtime':True}))
            with self.assertRaises(ValueError):inputs(path)
    def test_numeric_runtime_build_validation(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            for kwargs in ({'numeric_runtime':'yes'},{'numeric_runtime':True}):
                out=Path(name)/'out'
                with self.assertRaises(ValueError):build([],out,**kwargs)
                self.assertFalse(out.exists())
    def test_numeric_dependency_provenance(self):
        for name,commit in (('fast_float','487ef00acfc33cf8b3167938457958299d1276c0'),('ryu','4c0618b0e44f7ef027ebae05d2cc7812048f7c8f')):
            root=HEADER.parent.parent/'sdk/third_party'/name;meta=json.loads((root/'provenance.json').read_text())
            self.assertEqual(meta['commit'],commit)
            for relative,digest in meta['sha256'].items():self.assertEqual(hashlib.sha256((root/relative).read_bytes()).hexdigest(),digest)
            self.assertTrue(any(p.name.startswith('LICENSE') for p in root.iterdir()))
    def test_c_runtime_project_option(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)/'mod';create('hello','crt-example',folder);path=folder/'project.json';base=json.loads(path.read_text())
            for enabled in (True,False):
                data={**base,'c_runtime':enabled};path.write_text(json.dumps(data));self.assertEqual(inputs(path)[0]['c_runtime'],enabled)
            for value in (1,'true',{},None):
                path.write_text(json.dumps({**base,'c_runtime':value}))
                with self.assertRaises(ValueError):inputs(path)
            path.write_text(json.dumps({**base,'kind':'nsc','c_runtime':True}))
            with self.assertRaises(ValueError):inputs(path)
    def test_c_runtime_build_argument_is_boolean(self):
        from build_plugin import build
        with tempfile.TemporaryDirectory() as name:
            out=Path(name)/'out'
            with self.assertRaises(ValueError):build([],out,c_runtime='yes')
            self.assertFalse(out.exists())
    def test_pugixml_provenance_and_license(self):
        root=HEADER.parent.parent/'sdk/third_party/pugixml';meta=json.loads((root/'provenance.json').read_text())
        self.assertEqual(meta['commit'],'c8033ce9d039e7f9d134877c363397b3cfe20816')
        for name,digest in meta['sha256'].items():self.assertEqual(hashlib.sha256((root/name).read_bytes()).hexdigest(),digest)
        self.assertIn('MIT License',(root/'LICENSE.md').read_text())
    def test_runtime_default_definitions(self):
        values=definitions()
        # Intentional edits to build defaults must not break the portable suite.
        from runtime_limits import KEYS
        validate({key:values[macros[0]] for key,macros in KEYS.items()},values)
    def test_runtime_partial_config_generation(self):
        text=render({'script_slots':24})
        self.assertIn('script_slots=24\n',text)
        self.assertNotIn('resident_limit=',text)
        self.assertNotIn('plugin_memory_mib=',text)
    def test_runtime_invalid_config_values(self):
        values=definitions()
        for settings in ({'resident_limit':values['SHVNX_MAX_RESIDENT_PLUGINS']+1},
                         {'script_slots':values['SHVNX_MAX_SCRIPT_SLOTS']+1},
                         {'plugin_memory_mib':values['SHVNX_MAX_PLUGIN_MEMORY_MIB']+1},
                         {'module_image_mib':-1},{'module_bss_mib':-1},{'module_bss_mib':True},
                         {'script_slots':-1},{'resident_limit':True},{'script_slots':'24'},
                         {'plugin_memory_mib':1.5},{'typo':8},[]):
            with self.subTest(settings=settings), self.assertRaises(ValueError): validate(settings)
    def test_runtime_automatic_and_large_configuration(self):
        from runtime_limits import KEYS
        automatic={key:0 for key in KEYS}
        self.assertEqual(validate(automatic),automatic)
        self.assertIn('script_slots=0',render(automatic))
        validate(dict(resident_limit=1024,script_slots=9000,plugin_memory_mib=4096,module_image_mib=128,module_bss_mib=256))
        self.assertEqual(module_requirements(64*1024*1024,128*1024*1024)['minimum_runtime_limits']['plugin_memory_mib'],385)
    def test_runtime_automatic_build_defaults(self):
        from runtime_limits import KEYS
        with tempfile.TemporaryDirectory() as name:
            header=Path(name)/'runtime_defaults.h';shutil.copy2(HEADER,header)
            values=build_defaults(header,{key:0 for key in KEYS})
            self.assertFalse(module_requirements(64*1024*1024,128*1024*1024,values)['suggested_runtime_limits'])
    def test_runtime_build_overrides_snapshot_only(self):
        before=HEADER.read_bytes()
        with tempfile.TemporaryDirectory() as name:
            header=Path(name)/'runtime_defaults.h';shutil.copy2(HEADER,header)
            values=build_defaults(header,{'resident_limit':12,'script_slots':24,'plugin_memory_mib':16,'module_image_mib':6,'module_bss_mib':8})
            self.assertEqual(values['SHVNX_DEFAULT_SCRIPT_SLOTS'],24)
            self.assertEqual(values['SHVNX_MAX_SCRIPT_SLOTS'],2**32-1)
            self.assertEqual(values['SHVNX_DEFAULT_MODULE_IMAGE_MIB'],6)
            self.assertEqual(values['SHVNX_DEFAULT_MODULE_BSS_MIB'],8)
            self.assertEqual(HEADER.read_bytes(),before)
    def test_large_module_requirements(self):
        result=module_requirements(3*1024*1024,4*1024*1024)
        self.assertEqual(result['accounted_bytes'],14*1024*1024+4096)
        self.assertEqual(result['suggested_runtime_limits'],dict(module_image_mib=3,module_bss_mib=4,plugin_memory_mib=15))
        self.assertEqual(module_requirements(4096,0)['accounted_bytes'],5*4096)
        for image,bss in ((1,0),(0,0),(-4096,0),(4096,2**32),(2**32,0)):
            with self.subTest(image=image,bss=bss),self.assertRaises(ValueError):module_requirements(image,bss)
    def test_runtime_project_config_validation(self):
        with tempfile.TemporaryDirectory() as name:
            project=Path(name)/'mod';create('hello','test-mod',project)
            path=project/'project.json';data=json.loads(path.read_text())
            data['runtime_limits']={'resident_limit':12,'script_slots':24}
            path.write_text(json.dumps(data));self.assertEqual(inputs(path)[0]['runtime_limits'],data['runtime_limits'])
            data['runtime_limits']={'script_slots':9000};path.write_text(json.dumps(data))
            self.assertEqual(inputs(path)[0]['runtime_limits'],data['runtime_limits'])
            data['runtime_limits']={'script_slots':-1};path.write_text(json.dumps(data))
            with self.assertRaises(ValueError):inputs(path)
    def test_runtime_config_cli_preserves_existing_file(self):
        import subprocess,sys
        with tempfile.TemporaryDirectory() as name:
            output=Path(name)/'runtime.ini'
            command=[sys.executable,str(HEADER.parent.parent/'tools/configure_runtime.py'),'--script-slots','24','--output',str(output)]
            self.assertEqual(subprocess.run(command,capture_output=True).returncode,0)
            before=output.read_bytes()
            self.assertNotEqual(subprocess.run(command,capture_output=True).returncode,0)
            self.assertEqual(output.read_bytes(),before)
    def test_resident_capacity_diagnostic_uses_reported_limit(self):
        for limit in (4,8):
            with self.subTest(limit=limit), tempfile.TemporaryDirectory() as name:
                report=Path(name)/'loader-report.txt'
                report.write_text('ScriptHookV-NX capacity test\nresident_limit='+hex(limit)+'\nplugin=extra.nro\nerror=0x10015\n')
                self.assertIn(str(limit)+' resident modules',summarize(report)['notes'][0])
    def test_resident_capacity_diagnostic_tolerates_older_or_invalid_report(self):
        for field in ('','resident_limit=invalid\n'):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as name:
                report=Path(name)/'loader-report.txt'
                report.write_text('ScriptHookV-NX old report\n'+field+'plugin=extra.nro\nerror=0x10015\n')
                self.assertIn('resident module limit already reached',summarize(report)['notes'][0])
    def test_cleanup_summary_distinguishes_pending_and_resident_state(self):
        with tempfile.TemporaryDirectory() as name:
            path = Path(name) / 'loader-report.txt'
            path.write_text(
                'ScriptHookV-NX\ncleanup_failures=0x2\n'
                'plugin=active.nro\nresident=1\nrunning=1\nlocal_objects=2\n'
                'plugin=retained.nro\nresident=1\nrunning=0\ncallback_bindings=6\ntextures_cached=1\n'
                'plugin=pending.nro\nresident=1\nrunning=0\nlocal_objects=0xa\nmodel_leases=1\n'
                'plugin=failed.nro\nerror=0x10026\ncallback_failures=1\n'
                'plugin=blocked.nro\nerror=0x10025\nresource_failures=2\n'
                'plugin=unknown.nro\nrunning=invalid\nresident=1\nlocal_objects=1\nreport_clipped=1\n')
            result = summarize(path)
            self.assertEqual(result['global_values']['report_clipped'], '1')
            self.assertNotIn('report_clipped', result['plugins'][-1])
            notes = '\n'.join(result['notes'])
            self.assertIn('report is clipped', notes)
            self.assertIn('Cleanup failures recorded during this session: 2', notes)
            self.assertIn('pending.nro: inactive with local_objects=10, model_leases=1', notes)
            self.assertIn('failed.nro: restart blocked by unresolved local objects', notes)
            self.assertIn('blocked.nro: restart blocked by unresolved model leases', notes)
            self.assertIn('failed.nro: callback_failures=1', notes)
            self.assertIn('blocked.nro: resource_failures=2', notes)
            for filename in ('active.nro', 'retained.nro', 'unknown.nro'):
                self.assertNotIn(filename, notes)

    def test_clipped_report_discards_partial_trailing_field(self):
        with tempfile.TemporaryDirectory() as name:
            path = Path(name) / 'loader-report.txt'
            path.write_text('ScriptHookV-NX\nplugin=partreport_clipped=1\n')
            clipped = summarize(path)
            self.assertEqual(clipped['plugins'], [])
            self.assertEqual(clipped['global_values']['report_clipped'], '1')

    def test_timing_summary_preserves_plugin_attribution_and_units(self):
        with tempfile.TemporaryDirectory() as name:
            report=Path(name)/'timing.txt';report.write_text('ScriptHookV-NX plugin timing snapshot\nunits=microseconds\nplugin=slow.nro\nscript_calls=2\nscript_total_us=6000\nscript_worst_us=4000\nplugin=quick.nro\nscript_calls=100\nscript_total_us=10000\nscript_worst_us=150\n')
            result=summarize(report)
            self.assertIn('slow.nro, 4000 us elapsed',result['notes'][0]);self.assertIn('average 3000 us',result['notes'][0])
            self.assertIn('not FPS or isolated CPU time',result['notes'][0])
    def test_lz4_literals(self):
        self.assertEqual(lz4_block(b'\x30abc', 3), b'abc')
    def test_lz4_overlapping_reference(self):
        self.assertEqual(lz4_block(b'\x11a\x01\0', 6), b'aaaaaa')
    def test_lz4_extended_literal(self):
        self.assertEqual(lz4_block(b'\xf0\x05'+b'x'*20, 20), b'x'*20)
    def test_lz4_invalid_sequences(self):
        for data, size in ((b'\x30ab', 3), (b'\x10a\0\0', 5), (b'\x10a\x02\0', 5),
                           (b'\xf0\xff', 20), (b'\x11a\x01\0', 5), (b'\x10a', 2)):
            with self.subTest(data=data):
                with self.assertRaises(ValueError): lz4_block(data, size)
    def test_nso_segment_hashes_and_corruption(self):
        header = bytearray(0x100); header[:4] = b'NSO0'; struct.pack_into('<I', header, 0xc, 0x38)
        data = bytearray(header)
        for i in range(3):
            block = bytes([i+1])*16
            struct.pack_into('<III', data, 0x10+16*i, len(data), i*0x1000, len(block))
            data[0xa0+32*i:0xc0+32*i] = hashlib.sha256(block).digest(); data.extend(block)
        self.assertEqual(decode_nso(bytes(data)), bytes(data))
        self.assertEqual(len(segments(data)), 3)
        data[-1] ^= 1
        with self.assertRaisesRegex(ValueError, 'hash mismatch'): decode_nso(bytes(data))
    def test_compressed_nso_segment(self):
        header = bytearray(0x100); header[:4] = b'NSO0'; struct.pack_into('<I', header, 0xc, 0x3f)
        data = bytearray(header)
        for i in range(3):
            raw = b'a'*6; packed = b'\x11a\x01\0'
            struct.pack_into('<III', data, 0x10+16*i, len(data), i*0x1000, len(raw))
            struct.pack_into('<I', data, 0x60+4*i, len(packed))
            data[0xa0+32*i:0xc0+32*i] = hashlib.sha256(raw).digest(); data.extend(packed)
        decoded = decode_nso(bytes(data))
        self.assertTrue(all(not s['compressed'] for s in segments(decoded)))
        for segment in segments(decoded): self.assertEqual(decoded[segment['file_offset']:segment['file_offset']+6], b'a'*6)
    def test_pinned_profile(self):
        with tempfile.TemporaryDirectory(prefix='shvnx profile ') as name:
            output = Path(name)/'generated'
            result = profile_bindings(output)
            self.assertIsNone(result['menu_sha256'])
            self.assertEqual((output/'bindings.hpp').read_bytes(), (DEFAULT_PROFILE/'bindings.hpp').read_bytes())
    def test_tampered_profile_rejected_before_output(self):
        with tempfile.TemporaryDirectory() as name:
            profile, output = Path(name)/'profile', Path(name)/'out'
            shutil.copytree(DEFAULT_PROFILE, profile)
            (profile/'bindings.hpp').write_text('corrupt')
            with self.assertRaisesRegex(ValueError, 'hash mismatch'): profile_bindings(output, profile)
            self.assertFalse(output.exists())
    def test_tool_names_without_exe(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name); path = root/'tools/bin/elf2nso'; path.parent.mkdir(parents=True); path.touch()
            self.assertEqual(tool(root, 'tools/bin/elf2nso'), path)
    def test_tool_names_with_exe(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name); path = root/'tools/bin/elf2nso.exe'; path.parent.mkdir(parents=True); path.touch()
            self.assertEqual(tool(root, 'tools/bin/elf2nso'), path)
    def test_missing_explicit_toolchain(self):
        with tempfile.TemporaryDirectory() as name:
            with self.assertRaises(FileNotFoundError): toolchain(Path(name), Path(name))
    def test_project_generation_and_preservation(self):
        with tempfile.TemporaryDirectory(prefix='shvnx project ') as name:
            project = Path(name)/'mod'
            create('saved-counter', 'my-example', project)
            data, sources, _ = inputs(project/'project.json')
            self.assertEqual(data['kind'], 'nro'); self.assertEqual(len(sources), 1)
            with self.assertRaises(FileExistsError): create('hello', 'my-example', project)
    def test_path_traversal_rejected(self):
        with tempfile.TemporaryDirectory() as name:
            project = Path(name)/'project'; create('hello', 'my-example', project)
            config = json.loads((project/'project.json').read_text()); config['sources'] = ['../escape.cpp']
            (project/'project.json').write_text(json.dumps(config))
            with self.assertRaises(ValueError): inputs(project/'project.json')
    def test_native_index_matches_header(self):
        rows = search('GET_ENTITY_COORDS', registered=True)
        self.assertTrue(any(row['hash']=='0x6b62510f212526dc' for row in rows))
    def test_non_object_project_rejected(self):
        with tempfile.TemporaryDirectory() as name:
            project = Path(name)/'project.json'; project.write_text('[]')
            with self.assertRaisesRegex(ValueError, 'format 1'): inputs(project)
    def test_binding_crc_rejected(self):
        body = bytes(48)
        with self.assertRaisesRegex(ValueError, 'CRC'): inspect_bindings(struct.pack('<4I', 0x424e4853, 1, 1, 0)+body)

if __name__ == '__main__':
    unittest.main(verbosity=2)
