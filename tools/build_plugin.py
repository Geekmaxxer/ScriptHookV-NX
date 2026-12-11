"""Build a freestanding ScriptHookV-NX NRO plugin from compatible C++ sources."""
import argparse,hashlib,json,shutil,subprocess,struct,os
from pathlib import Path
from sd_permissions import bundle, copy_distribution, stage as stage_sd_access
from runtime_limits import module_requirements

HEADER_SUFFIXES={'.h','.hh','.hpp','.hxx','.inl','.inc','.ipp','.tpp'}

def include_snapshot(roots):
    """Collect bounded, explicitly selected headers before creating an output."""
    if len(roots)>16:raise ValueError('Select at most 16 --include directories')
    result=[];total=0;entries=0
    for index,value in enumerate(roots):
        root=Path(value).resolve()
        if not root.is_dir():raise FileNotFoundError(f'Include directory does not exist: {root}')
        selected=[]
        def walk_error(error):raise error
        for directory,subdirs,names in os.walk(root,onerror=walk_error,followlinks=False):
            subdirs.sort();names.sort();entries+=len(subdirs)+len(names)
            if entries>16384:raise ValueError('Include directories contain too many entries; select smaller header directories')
            for name in subdirs:
                if (Path(directory)/name).is_symlink():raise ValueError(f'Include directory contains a symbolic link: {Path(directory)/name}')
            for name in names:
                path=Path(directory)/name
                if path.suffix.lower() not in HEADER_SUFFIXES:continue
                if path.is_symlink():raise ValueError(f'Include header is a symbolic link: {path}')
                if path.stat().st_size>2*1024*1024:raise ValueError(f'Include header exceeds 2 MiB: {path}')
                data=path.read_bytes();total+=len(data)
                if len(result)+len(selected)>=1024 or total>16*1024*1024:
                    raise ValueError('Selected include headers exceed 1,024 files or 16 MiB; select smaller header directories')
                selected.append((Path('headers')/f'include-{index}'/path.relative_to(root),data))
        if not selected:raise ValueError(f'Include directory contains no supported C/C++ headers: {root}')
        result.extend(selected)
    return result

def tool(devkit, relative):
    """devkitPro uses extensionless tools on POSIX and .exe tools on Windows."""
    path=devkit/relative
    for candidate in (path.with_name(path.name+'.exe'),path) if os.name=='nt' else (path,path.with_name(path.name+'.exe')):
        if candidate.is_file():return candidate
    raise FileNotFoundError(f'Missing {relative} in {devkit}; install devkitA64 and switch-tools or pass --devkitpro')

def toolchain(project, explicit=None):
    if explicit is not None:
        devkit=Path(explicit).resolve()
        return tool(devkit,'devkitA64/bin/aarch64-none-elf-g++'),tool(devkit,'tools/bin/elf2nro')
    candidates=[]
    if os.environ.get('DEVKITPRO'):candidates.append(Path(os.environ['DEVKITPRO']))
    candidates += [project.parent/'devkitPro',Path('C:/devkitPro'),Path('/opt/devkitpro')]
    for candidate in candidates:
        try:return tool(candidate,'devkitA64/bin/aarch64-none-elf-g++'),tool(candidate,'tools/bin/elf2nro')
        except FileNotFoundError:pass
    raise FileNotFoundError('Install devkitA64 and switch-tools, then set DEVKITPRO or pass --devkitpro')

def build(sources,output,devkit=None,includes=None,c_runtime=False,numeric_runtime=False,cxx_runtime=False,math_runtime=False,stdio_runtime=False,json_runtime=False,static_initialization=False):
    if type(c_runtime) is not bool:raise ValueError('c_runtime must be true or false')
    if type(numeric_runtime) is not bool:raise ValueError('numeric_runtime must be true or false')
    if numeric_runtime and not c_runtime:raise ValueError('numeric_runtime requires c_runtime=true')
    if type(cxx_runtime) is not bool:raise ValueError('cxx_runtime must be true or false')
    if cxx_runtime and not c_runtime:raise ValueError('cxx_runtime requires c_runtime=true')
    if type(math_runtime) is not bool:raise ValueError('math_runtime must be true or false')
    if math_runtime and not c_runtime:raise ValueError('math_runtime requires c_runtime=true')
    if type(stdio_runtime) is not bool:raise ValueError('stdio_runtime must be true or false')
    if stdio_runtime and not c_runtime:raise ValueError('stdio_runtime requires c_runtime=true')
    if type(json_runtime) is not bool:raise ValueError('json_runtime must be true or false')
    if json_runtime and not c_runtime:raise ValueError('json_runtime requires c_runtime=true')
    if type(static_initialization) is not bool:raise ValueError('static_initialization must be true or false')
    if static_initialization and not c_runtime:raise ValueError('static_initialization requires c_runtime=true')
    project=Path(__file__).resolve().parents[1]
    output=Path(output).resolve()
    if any(output.resolve().is_relative_to(project/folder) for folder in ('include','sdk')):
        raise ValueError('Output must be outside SDK include/sdk trees being snapshotted')
    sources=[Path(source).resolve() for source in sources]
    if not sources:raise ValueError('Provide at least one C++ source file')
    for source in sources:
        if not source.is_file():raise FileNotFoundError(f'Source file does not exist: {source}')
    includes=[] if includes is None else list(includes)
    headers=include_snapshot(includes)
    bundle(project)
    compiler,elf2nro=toolchain(project,devkit)
    math_archive=None;math_archive_hash=None
    if math_runtime:
        selected=subprocess.check_output([str(compiler),'-print-file-name=libm.a'],text=True).strip()
        math_archive=Path(selected).resolve()
        if selected=='libm.a' or not math_archive.is_file():raise FileNotFoundError('The selected devkitA64 toolchain has no libm.a')
        math_archive_hash=hashlib.sha256(math_archive.read_bytes()).hexdigest()
    output.mkdir(parents=True,exist_ok=False)
    copy_distribution(output,project)
    shutil.copytree(project/'include',output/'include');shutil.copytree(project/'sdk',output/'sdk')
    for relative,data in headers:
        path=output/relative;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    flags=['-march=armv8-a+crc','-mtune=cortex-a57','-mtp=soft','-fPIC','-O2','-g','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fvisibility=hidden','-mno-outline-atomics','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(output/'include')]
    flags += ['-ffile-prefix-map='+str(output)+'=/shvnx-plugin', '-fdebug-prefix-map='+str(output)+'=/shvnx-plugin']
    flags += ['-I'+str(output/'headers'/f'include-{i}') for i in range(len(includes))]
    if c_runtime:flags+=['-DSHVNX_PLUGIN_C_RUNTIME=1','-ffunction-sections','-fdata-sections','-fno-devirtualize-speculatively']
    if numeric_runtime:flags+=['-DSHVNX_PLUGIN_NUMERIC_RUNTIME=1','-fstack-usage']
    if cxx_runtime:flags+=['-DSHVNX_PLUGIN_CXX_RUNTIME=1','-fstack-usage']
    if stdio_runtime:flags+=['-DSHVNX_PLUGIN_STDIO_RUNTIME=1','-fstack-usage']
    if json_runtime:flags+=['-DSHVNX_PLUGIN_JSON_RUNTIME=1','-fstack-usage']
    # GCC 16 gates <cmath>/<math.h> behind hosted header mode. This explicit
    # profile permits those declarations; -nostdlib/-z,defs still constrain
    # linkage, and builtins, exceptions, RTTI and implicit startup stay disabled.
    if math_runtime:flags+=['-DSHVNX_PLUGIN_MATH_RUNTIME=1','-fstack-usage','-fno-freestanding','-fno-builtin']
    units=[output/'sdk/plugin_api.cpp',output/'sdk/plugin_start.s']
    if static_initialization:
        flags+=['-DSHVNX_PLUGIN_STATIC_INIT=1','-fuse-cxa-atexit']
        units.append(output/'sdk/plugin_static_init.cpp')
    if c_runtime:units.extend(output/'sdk'/name for name in ('plugin_crt.cpp','plugin_parse.cpp','plugin_format.cpp'))
    if cxx_runtime:units.append(output/'sdk/plugin_cxx.cpp')
    if stdio_runtime:units.append(output/'sdk/plugin_stdio.cpp')
    if json_runtime:units.append(output/'sdk/third_party/yyjson/yyjson.c')
    if numeric_runtime:
        units.append(output/'sdk/plugin_numeric.cpp')
        units.extend(output/'sdk/third_party/ryu/ryu'/name for name in ('d2s.c','f2s.c','d2fixed.c'))
    for i,source in enumerate(sources):
        dest=output/(str(i)+'-'+source.name);shutil.copy2(source,dest);units.append(dest)
    objects=[]
    for i,source in enumerate(units):
        vendor_flags=['-DNDEBUG','-include',str(output/'include/shv/crt.h'),'-I'+str(output/'sdk/third_party/ryu')] if source.suffix=='.c' and source.parent==output/'sdk/third_party/ryu/ryu' else []
        # GCC gates <system_error>'s errc declarations behind hosted headers.
        # Only this bridge parses them; no hosted library is linked. All live
        # dependencies still pass -nostdlib/-z,defs and lifecycle preflight.
        if source==output/'sdk/plugin_numeric.cpp':vendor_flags=['-fno-freestanding','-fno-builtin','-DNDEBUG']
        if source==output/'sdk/third_party/yyjson/yyjson.c':vendor_flags=['-DNDEBUG','-include',str(output/'include/shv/json_config.h')]
        obj=output/(str(i)+'.o');subprocess.run([str(compiler),*flags,*vendor_flags,'-c',str(source),'-o',str(obj)],check=True,cwd=output);objects.append(str(obj))
    elf=output/'plugin.elf'
    discard_unused=['-Wl,--gc-sections'] if c_runtime else []
    libraries=[str(math_archive)] if math_archive else []
    linker_scripts=['-Wl,-T,'+str(output/'sdk/plugin_link.ld')]
    if static_initialization:
        linker_scripts.insert(0,'-Wl,-T,'+str(output/'sdk/plugin_static_init.ld'))
    subprocess.run([str(compiler),*flags,'-nostdlib','-nostartfiles','-shared',*objects,*libraries,*linker_scripts,'-Wl,-Bsymbolic,-z,defs,--build-id=sha1,--hash-style=both',*discard_unused,'-o',str(elf)],check=True,cwd=output)
    if math_archive and hashlib.sha256(math_archive.read_bytes()).hexdigest()!=math_archive_hash:
        raise ValueError('The selected libm archive changed during compilation; use a stable toolchain')
    nro=output/'plugin.nro';subprocess.run([str(elf2nro),str(elf),str(nro)],check=True)
    data=nro.read_bytes();assert data[0x10:0x14]==b'NRO0'
    size=struct.unpack_from('<I',data,0x18)[0];assert size==len(data) and size%4096==0
    mod=struct.unpack_from('<I',data,4)[0];dynamic=mod+struct.unpack_from('<i',data,mod+4)[0]
    while True:
        if dynamic<0 or dynamic+16>len(data):raise ValueError('NRO dynamic table is missing its terminator')
        tag,value=struct.unpack_from('<QQ',data,dynamic);dynamic+=16
        if not tag:break
        if tag in (12,13,25,26,32) and value:raise ValueError('Use explicit plugin initialization instead of global constructors/destructors')
    bss=struct.unpack_from('<I',data,0x38)[0]
    requirements=module_requirements(size,bss)
    report={'nro_sha256':hashlib.sha256(data).hexdigest(),'bytes':size,'image_bytes':size,'bss_bytes':bss,**requirements,'plugin_abi':1,'caller_abi':1,'runtime_abi':1,'c_runtime_enabled':c_runtime,'requires_plugin_memory':c_runtime,'switch_runtime_verified':False,
            'sd_access':stage_sd_access(output,project)}
    report['numeric_runtime_enabled']=numeric_runtime
    report['cxx_runtime_enabled']=cxx_runtime
    report['math_runtime_enabled']=math_runtime
    report['stdio_runtime_enabled']=stdio_runtime
    report['json_runtime_enabled']=json_runtime
    if static_initialization:report['static_initialization_enabled']=True
    if json_runtime:report['json_library']=json.loads((output/'sdk/third_party/yyjson/provenance.json').read_text())
    if stdio_runtime:report['stdio_contract']='Namespaced read/write/update/append byte streams; output requires optional resize; owned cleanup; no retained OS handles'
    if math_archive:
        report['math_library']=dict(archive=math_archive.name,sha256=math_archive_hash,bytes=math_archive.stat().st_size,
            compiler_version=subprocess.check_output([str(compiler),'--version'],text=True).splitlines()[0],source='Installed devkitA64 Newlib libm; archive is not bundled',
            hosted_math_header_declarations=True,hosted_c_or_cxx_libraries_linked=False,errno_scope='One resident NRO; shared by its cooperative entries')
    if numeric_runtime or cxx_runtime or math_runtime or stdio_runtime or json_runtime:
        frames=[]
        for usage in output.glob('*.su'):
            for line in usage.read_text().splitlines():
                parts=line.rsplit('\t',2)
                if len(parts)==3 and parts[1].isdigit():frames.append(dict(function=parts[0],bytes=int(parts[1]),kind=parts[2]))
        report['stack_usage']=dict(max_frame_bytes=max((f['bytes'] for f in frames),default=0),frames=frames,complete_call_chain_bound=False)
    report['source_sha256']={p.relative_to(output).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in output.rglob('*') if p.is_file() and p.suffix.lower() in HEADER_SUFFIXES|{'.cpp','.cc','.cxx','.c','.s','.ld','.sch'}}
    report['include_snapshots']=[f'headers/include-{i}' for i in range(len(includes))]
    report['dependency_sha256']={p.relative_to(output).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (output/'sdk/third_party').rglob('*') if p.is_file()}
    report['deployment_sha256']={p.relative_to(output).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (output/'packaging').rglob('*') if p.is_file()}
    (output/'plugin-build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--source',type=Path,required=True,nargs='+');p.add_argument('--output',required=True,type=Path);p.add_argument('--devkitpro',type=Path)
    p.add_argument('--include',type=Path,action='append',default=[],metavar='DIR',help='Snapshot headers in DIR (repeat for multiple roots; nested paths are preserved)')
    p.add_argument('--c-runtime',action='store_true',help='Link the optional owner-heap C allocation/string subset')
    p.add_argument('--numeric-runtime',action='store_true',help='Link numeric and XML floating support (requires --c-runtime)')
    p.add_argument('--cxx-runtime',action='store_true',help='Link owner-backed nothrow C++ allocation (requires --c-runtime)')
    p.add_argument('--math-runtime',action='store_true',help='Link toolchain libm and per-plugin errno (requires --c-runtime)')
    p.add_argument('--stdio-runtime',action='store_true',help='Link namespaced C streams (requires --c-runtime; output also requires runtime resize)')
    p.add_argument('--json-runtime',action='store_true',help='Link pinned JSON parsing/writing (requires --c-runtime)')
    p.add_argument('--static-initialization',action='store_true',help='Enable resident C++ static initialization (requires --c-runtime and a matching runtime)')
    a=p.parse_args();build([s.resolve() for s in a.source],a.output.resolve(),a.devkitpro,a.include,a.c_runtime,a.numeric_runtime,a.cxx_runtime,a.math_runtime,a.stdio_runtime,a.json_runtime,a.static_initialization)
