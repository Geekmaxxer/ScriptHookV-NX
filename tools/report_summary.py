"""Summarize a loader report without reading settings or changing the SD card."""
import argparse
import json
from pathlib import Path


def counter(values, key):
    """Return a nonnegative counter or None for unknown or malformed fields."""
    try:
        value = int(values[key], 0)
    except (KeyError, ValueError):
        return None
    return value if value >= 0 else None


def lifecycle_notes(plugin, error):
    name = plugin['filename']
    if error in (0x10025, 0x10026):
        resource = 'model leases' if error == 0x10025 else 'local objects'
        yield (f'{name}: restart blocked by unresolved {resource}. Retry Load Now in '
               'stable Story Mode. If cleanup still fails, close GTA before replacing the plugin.')
    elif (counter(plugin, 'running') == 0 and counter(plugin, 'resident') == 1
          and not counter(plugin, 'queued') and not counter(plugin, 'kill_queued')):
        # Disabled callbacks and cached textures intentionally survive restart.
        outstanding = []
        for key in ('local_objects', 'model_leases', 'resource_count'):
            value = counter(plugin, key)
            if value:
                outstanding.append(f'{key}={value}')
        if outstanding:
            yield (f'{name}: inactive with {", ".join(outstanding)}. '
                   'Rescan after cleanup and check whether these records remain.')
    for field in ('callback_failures', 'resource_failures'):
        count = counter(plugin, field)
        if count:
            yield f'{name}: {field}={count}. Check the corresponding plugin handlers.'


def summarize(path):
    if path.stat().st_size > 1024*1024: raise ValueError('Report exceeds 1 MiB')
    lines = path.read_text(encoding='utf-8-sig').splitlines()
    if not lines or not lines[0].startswith('ScriptHookV-NX'): raise ValueError('Expected a ScriptHookV-NX loader report')
    report = dict(header=lines[0], global_values={}, plugins=[], notes=[])
    current = report['global_values']
    # A full loader buffer can end with the trailer attached to a partial field.
    marker = 'report_clipped=1'
    if len(lines) > 1 and lines[-1].endswith(marker) and lines[-1] != marker:
        lines[-1] = marker
    for line in lines[1:]:
        if '=' not in line: continue
        key, value = line.split('=', 1)
        if key == 'plugin':
            current = dict(filename=value); report['plugins'].append(current)
        elif key == 'report_clipped':
            report['global_values'][key] = value
        else: current[key] = value
    globals_ = report['global_values']
    if counter(globals_, 'report_clipped'):
        report['notes'].append('The loader report is clipped. Plugin details may be incomplete.')
    failures = counter(globals_, 'cleanup_failures')
    if failures:
        report['notes'].append(f'Cleanup failures recorded during this session: {failures}.')
    for plugin in report['plugins']:
        try: error = int(plugin.get('error', '0'), 0)
        except ValueError: error = -1
        if error == 0x10015:
            try: limit = int(report['global_values'].get('resident_limit', '0'), 0)
            except ValueError: limit = 0
            report['notes'].append(plugin['filename']+': '+(str(limit)+' resident modules' if limit else 'resident module limit')+' already reached; disable one and restart GTA')
        elif error == 0x10017:
            report['notes'].append(plugin['filename']+': keep exactly one Auto/Manual/Disabled filename for this plugin')
        elif error in (0x10023,0x10024,0x10016):
            key={0x10023:'module_image_mib',0x10024:'module_bss_mib',0x10016:'plugin_memory_mib'}[error]
            report['notes'].append(plugin['filename']+': '+key+' limit reached; review the measured plugin-build.json requirements and shared runtime.ini, then restart GTA. Larger limits need matched runtime and gameplay testing.')
        elif error and error not in (0x10025, 0x10026):
            report['notes'].append(plugin['filename']+': '+plugin.get('error_name', plugin.get('error', 'unknown error')))
        report['notes'].extend(lifecycle_notes(plugin, error))
    if report['global_values'].get('units')=='microseconds':
        for kind in ('script','callback','cleanup','initialize'):
            samples=[]
            for plugin in report['plugins']:
                try:
                    calls=int(plugin.get(kind+'_calls','0'));total=int(plugin.get(kind+'_total_us','0'));worst=int(plugin.get(kind+'_worst_us','0'))
                except ValueError:continue
                if calls>0 and total>=worst>=0:samples.append((worst,plugin['filename'],total//calls))
            if samples:
                worst,name,average=max(samples)
                report['notes'].append(f'Largest {kind} invocation: {name}, {worst} us elapsed (lifetime average {average} us). Includes native work, I/O and OS preemption; not FPS or isolated CPU time.')
    report['notes'].append('A report is a snapshot. Acceptance also needs the installed file hashes and an actual gameplay test.')
    return report

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('report', type=Path); a = p.parse_args()
    try: print(json.dumps(summarize(a.report), indent=2))
    except (OSError, ValueError) as error: p.exit(1, str(error)+'\n')
