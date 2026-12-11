"""Package the runtime and the SDK service probes for gameplay verification."""
import argparse
import contextlib
import hashlib
import json
from pathlib import Path
import shutil
import zipfile
from build_mod import build_project
from build_plugin import build as build_plugin
from inspect_mod import inspect
from sd_permissions import stage as stage_sd_access

ROOT = Path(__file__).resolve().parents[1]
PROJECTS = ('write-streams', 'ini-presets', 'static-initialization')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(output, devkit=None, runtime=None):
    if output.exists():
        raise FileExistsError('Choose a fresh output directory')
    if runtime is None or runtime.name != 'subsdk5':
        raise ValueError('--runtime must point to the subsdk5 produced by tools/build.py')
    runtime_hash = sha(runtime)
    manifest_path = runtime.with_name('build-manifest.json')
    core = json.loads(manifest_path.read_text(encoding='utf-8'))
    if not (core.get('compiled') and core.get('segment_hashes_verified') and
            core.get('module_sha256') == runtime_hash and
            core.get('source_sha256', {}).get('generated/target_identity.hpp') and
            core.get('static_initialization_supported') is True):
        raise ValueError('The runtime must match a verified build with target identity and static initialization support')
    output.mkdir(parents=True)
    stage = output/'KIT'
    plugins = stage/'INSTALL/switch/gtav-scripthook/plugins'
    plugins.mkdir(parents=True)
    artifacts = {}
    for name in (*PROJECTS, 'target-identity'):
        artifact = output/name
        with (output/(name+'.log')).open('w',encoding='utf-8') as log, contextlib.redirect_stdout(log):
            if name == 'target-identity':
                build_plugin([ROOT/'examples/tutorials/target-identity/main.cpp'], artifact, devkit)
            else:
                build_project(ROOT/'examples'/name/'project.json', artifact, devkit)
        result = inspect(artifact/'plugin.nro')
        if not result['structural_checks_passed']:
            raise ValueError('Structural preflight failed: '+name)
        destination = plugins/(name+'.nro.manual')
        shutil.copy2(artifact/'plugin.nro',destination)
        metadata = json.loads((artifact/'plugin-build.json').read_text())
        artifacts[name] = {key:metadata[key] for key in ('nro_sha256','image_bytes','bss_bytes','accounted_bytes')}
        if metadata.get('math_runtime_enabled'):
            artifacts[name]['math_library'] = metadata['math_library']
        if metadata.get('json_runtime_enabled'):
            artifacts[name]['json_library'] = metadata['json_library']
        if metadata.get('static_initialization_enabled'):
            artifacts[name]['static_initialization_enabled'] = True
    guide = (ROOT/'examples/service-acceptance/README.md').read_text(encoding='utf-8')
    guide = guide.replace('../../docs/verification/EDEN-VALIDATION.md',
        'https://github.com/Geekmaxxer/ScriptHookV-NX/blob/main/docs/verification/EDEN-VALIDATION.md')
    (stage/'READ-ME-FIRST.md').write_text(guide,encoding='utf-8')
    sd_access = stage_sd_access(stage/'RUNTIME-CANDIDATE', ROOT)
    runtime_destination = stage/'RUNTIME-CANDIDATE/atmosphere/contents/0100b00b51230000/exefs/subsdk5'
    shutil.copy2(runtime, runtime_destination)
    manifest = dict(format=1,kit='Runtime and SDK verification',runtime_sha256=runtime_hash,
                    artifacts=artifacts,runtime_module_included=True,shared_configuration_included=False,
                    asset_files=0,sd_access=sd_access)
    (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    for name in ('LICENSE','NOTICE','THIRD-PARTY-NOTICES.txt'):
        shutil.copy2(ROOT/name,stage/name)
    # Preserve libm's complete notices without bundling its binary archive.
    notices = stage/'third-party/newlib'
    notices.mkdir(parents=True)
    for name in ('LICENSE.txt','provenance.json'):
        shutil.copy2(ROOT/'sdk/third_party/newlib'/name,notices/name)
    notice_file = stage/'THIRD-PARTY-NOTICES.txt'
    notice_file.write_text(notice_file.read_text(encoding='utf-8').replace(
        'sdk/third_party/newlib/','third-party/newlib/').replace(
        'sdk/third_party/yyjson/','third-party/yyjson/'),encoding='utf-8')
    json_notices = stage/'third-party/yyjson'
    json_notices.mkdir(parents=True)
    for name in ('LICENSE.txt', 'provenance.json'):
        shutil.copy2(ROOT/'sdk/third_party/yyjson'/name, json_notices/name)
    files = {p.relative_to(stage).as_posix():sha(p) for p in stage.rglob('*') if p.is_file()}
    archive = output/'ScriptHookV-NX-Verification.zip'
    with zipfile.ZipFile(archive,'x',compression=zipfile.ZIP_DEFLATED) as package:
        for name in sorted(files):package.write(stage/name,name)
    with zipfile.ZipFile(archive) as package:
        if set(package.namelist()) != set(files) or any(hashlib.sha256(package.read(n)).hexdigest()!=h for n,h in files.items()):
            raise ValueError('Service kit inventory/readback mismatch')
    result = dict(**manifest,files=files,zip_sha256=sha(archive),zip_bytes=archive.stat().st_size,
                  zip_readback_verified=True,game_files_required_for_build=False,installed=False,
                  switch_runtime_verified=False,published=False)
    (output/'package-verification.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',required=True,type=Path)
    parser.add_argument('--devkitpro',type=Path)
    parser.add_argument('--runtime',required=True,type=Path,help='subsdk5 with its matching tools/build.py manifest')
    args=parser.parse_args()
    try:
        result=build(args.output.resolve(),args.devkitpro,args.runtime)
    except (OSError,ValueError) as error:
        parser.exit(1,str(error)+'\n')
    print(json.dumps({key:result[key] for key in ('zip_sha256','zip_bytes','zip_readback_verified')}))
