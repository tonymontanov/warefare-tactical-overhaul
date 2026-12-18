"""Сводка последнего запуска Warfare. Время этапов в мс на кадр."""
import argparse
from collections import defaultdict
from datetime import datetime, timedelta
from pathlib import Path
import re
from statistics import mean, median

SAMPLE_KEYS = 'total_ms skin_n skin_ms material_n material_ms same static_n static_ms'.split()
TAIL_KEYS = ['tail552e0_ms', 'tail538b0_ms']


STREAM_KEYS = ('batches meshes bytes vertices triangles total_ms setup_ms fill_ms copy_ms '
               'pack_ms submit_ms draw_ms').split()


PREP_KEYS = ('total_ms boxes large box_ms state_ms collect_ms four four_ms one one_ms '
             'keys lookup_ms adds append_ms').split()


def pacing_summary(samples):
    """1% и 0,1% low по средней длительности самых медленных кадров."""
    times = sorted(samples, reverse=True)

    def fps(values):
        return round(1_000_000 / mean(values), 2)

    return [len(times), fps(times), fps(times[:(len(times)+99)//100]),
            fps(times[:(len(times)+999)//1000]), sum(t > 100000 for t in times),
            sum(t > 200000 for t in times), times[0] / 1000]


def slow_summary(rows):
    if any(row is None for row in rows):
        return ['-'] * 4
    n = int(sum(row['matched'] for row in rows))
    return [n, *(round(sum(row[k] for row in rows)/n, 2) if n else '-'
                 for k in ('total_ms', 'sim_ms', 'scene_ms'))]


def pacing(lines):
    """Исключаем первое окно после смены вида, которое может захватить переход."""
    groups = []
    slow = expected = None
    done = invalid = False
    for line in lines:
        if '[wto.dll] version ' in line:
            groups = []
            slow = expected = None
            done = invalid = False
        elif '[wto.dll] bench: load ' in line:
            expected = 3 if 'load 12_01' in line else 1
        elif groups and not done and '[wto.dll] slow: ' in line:
            slow = fields(line)
            if not all(slow.get(k, -1) >= 0 for k in ('matched','total_ms','sim_ms','scene_ms')):
                invalid = True
        elif '[wto.dll] bench: view ' in line:
            if done or f'view {len(groups)+1} at ' not in line:
                invalid = True
            groups.append([])
        elif '[wto.dll] bench: complete' in line:
            done = True
        elif groups and not done and '[wto.dll] pacing: ' in line:
            match = re.fullmatch(r'pacing: n=(\d+) truncated=0 us((?: \d+)+)',
                                 line.split('[wto.dll] ')[-1].strip())
            if not match:
                invalid = True
                continue
            times = list(map(int, match[2].split()))
            if len(times) != int(match[1]) or min(times) <= 0:
                invalid = True
            groups[-1].append((times, slow))
            slow = None
    if invalid or not done or not groups or any(len(g) < 2 for g in groups):
        return
    if expected and len(groups) != expected:
        return
    total, details = [], []
    for view, windows in enumerate(groups, 1):
        times = [t for window, _ in windows[1:] for t in window]
        rows = [row for _, row in windows[1:]]
        total.extend(times)
        details.extend(rows)
        yield [view, *pacing_summary(times), *slow_summary(rows)]
    yield ['All', *pacing_summary(total), *slow_summary(details)]


def clip_totals(rows):
    if not all(all(r.get(k, -1) >= 0 for k in ('matched','emitted','overflow','clip_failed'))
               and 0 <= r.get('bypassed', 0) <= r['large'] - r['matched'] - r['overflow']
               and r['clip_failed'] <= 1
               for r in rows):
        return ['-'] * 6
    large, matched, emitted, overflow = (int(sum(r[k] for r in rows))
                                         for k in ('large','matched','emitted','overflow'))
    return [large, matched, round(100*matched/large, 2) if large else 0,
            emitted, overflow, int(max(r['clip_failed'] for r in rows))]


def shadow_samples(lines, stream=False, prepare=False, main=False):
    """Медианы по ракурсам последнего завершённого автотеста."""
    stream_label = '[wto.dll] main_stream: ' if main else '[wto.dll] shadow_stream: '
    groups = []
    complete = False
    for line in lines:
        if '[wto.dll] version ' in line:
            groups, complete = [], False
        elif '[wto.dll] bench: view ' in line:
            if f'bench: view {len(groups)+1} at ' not in line:
                groups = []
                continue
            groups.append([])
        elif '[wto.dll] bench: complete' in line:
            complete = True
        elif groups and not complete and prepare and '[wto.dll] shadow_prep: ' in line:
            row = fields(line)
            if (all(row.get(k, -1) >= 0 for k in PREP_KEYS) and row['large'] <= row['boxes']
                    and row['keys'] == row['adds']
                    and row['lookup_ms'] + row['append_ms'] <= row['one_ms'] + .00016
                    and sum(row[k] for k in ('box_ms','state_ms','collect_ms','four_ms','one_ms'))
                    <= row['total_ms'] + .00031):
                groups[-1].append(row)
            else:
                groups[-1].append(None)
        elif groups and not complete and stream and stream_label in line:
            row = fields(line)
            if (not row.get('invalid') and all(row.get(k, -1) >= 0 for k in STREAM_KEYS)
                    and row['copy_ms'] + row['pack_ms'] <= row['fill_ms'] + .00016
                    and sum(row[k] for k in ('setup_ms','fill_ms','submit_ms','draw_ms'))
                    <= row['total_ms'] + .00026):
                row['other_ms'] = max(0, row['total_ms'] - sum(row[k] for k in
                                      ('setup_ms','fill_ms','submit_ms','draw_ms')))
                groups[-1].append(row)
            else:
                groups[-1].append(None)
        elif groups and not complete and not stream and not prepare and '[wto.dll] shadow_sample: ' in line:
            row = fields(line)
            keys = SAMPLE_KEYS + TAIL_KEYS if any(k in row for k in TAIL_KEYS) else SAMPLE_KEYS
            if (all(row.get(k, -1) >= 0 for k in keys)
                    and row['same'] <= row['material_n'] == row['static_n']
                    and sum(row[k] for k in keys[1:] if k.endswith('_ms')) <= row['total_ms'] + .00301):
                groups[-1].append(row)
    if complete and len(groups) == 3 and all(groups):
        for i, group in enumerate(groups, 1):
            if stream or prepare:
                valid = [r for r in group if r is not None]
                if valid and prepare:
                    yield [i, len(valid), len(group)-len(valid),
                           *(round(median(r[k] for r in valid), 4) for k in PREP_KEYS),
                           *(int(sum(r[k] for r in valid)) if all(k in r for r in valid) else '-'
                             for k in ('corners','repeats')),
                           int(max(r['failed'] for r in group if r and 'failed' in r))
                           if all(r and 'failed' in r for r in group) else '-',
                           int(sum(r['bypassed'] for r in valid)) if all('bypassed' in r for r in valid) else '-',
                           *clip_totals(valid)]
                elif valid:
                    yield [i, len(valid), len(group)-len(valid),
                           *(round(median(r[k] for r in valid), 4) for k in STREAM_KEYS + ['other_ms']),
                           int(sum(r['checked'] for r in valid)) if all('checked' in r for r in valid) else '-']
                continue
            yield [i, len(group), *(round(median(r[k] for r in group), 4)
                                    if all(k in r for r in group) else '-' for k in SAMPLE_KEYS + TAIL_KEYS)]


def fields(line):
    return {k: float(v) for k, v in re.findall(r'\b(\w+)=(-?\d+(?:\.\d+)?)\b', line)}


def phase_summary(lines):
    """Пики включают переходы, чтобы сохранить паузу в начале 8_09."""
    peaks, draws = [], []
    view = 0
    for line in lines:
        if '[wto.dll] version ' in line:
            peaks, draws, view = [], [], 0
        elif '[wto.dll] bench: view ' in line:
            view += 1
        elif '[wto.dll] bench: complete' in line:
            view = 0
        elif view and ('[wto.dll] sim_peak: ' in line or '[wto.dll] main_parts: ' in line):
            row = fields(line)
            sim = '[wto.dll] sim_peak: ' in line
            keys = ('before ai active visibility after' if sim else 'objects batches aux other').split()
            values = [row.get(k + '_ms', -1) for k in keys]
            if min(values) < 0 or abs(sum(values) - row.get('total_ms', -1)) > 0.0031:
                raise ValueError('Неполная разбивка времени в журнале')
            if sim:
                peaks.append((row['total_ms'], view, row['game_s'], *values))
            else:
                draws.append((view, row['total_ms'], *values))
    if peaks:
        yield ['Peak_ms', 'View', 'WindowEnd_s', 'Before', 'AI', 'Active', 'Visibility', 'After']
        yield list(max(peaks))
    if draws:
        yield ['View', 'Samples', 'Mean_ms', 'Objects', 'Batches', 'Aux', 'Other']
        for view in sorted({d[0] for d in draws}):
            samples = [d[1:] for d in draws if d[0] == view]
            yield [view, len(samples), *(round(mean(c), 4) for c in zip(*samples))]


def segment_totals(view, complete):
    """Суммы за полные пробы. Для времени также даём среднее на шаг."""
    groups = defaultdict(list)
    for row, _ in complete:
        segments = row.get('segments', {})
        if len(segments) != 6:
            continue
        for mode, parent in [(0, '002147D0'), (4, '00214AB0')]:
            limit = row.get('nested', {}).get(parent, {}).get('00213E10')
            parts = [segments.get((mode, i)) for i in range(3)]
            if not limit or not all(parts) or sum(p['ms'] for p in parts) > limit[1] + .00201:
                continue
            if any(p['changed'] > p['repeats'] or p['repeats'] + p['overflow'] > p['calls']
                   or p['rejected'] > p['calls'] for p in parts):
                continue
            if any(a['calls'] - a['rejected'] != b['calls'] for a, b in zip(parts, parts[1:])):
                continue
            for site, part in enumerate(parts):
                groups[mode, site].append(part)
    for (mode, site), rows in sorted(groups.items()):
        yield [view, mode, site, len(rows), round(mean(p['ms'] for p in rows), 4),
               *(int(sum(p[k] for p in rows)) for k in ('calls','rejected','repeats','changed','overflow'))]


def bounds_totals(view, samples):
    probes = [r['bounds'] for r, _ in samples if 'bounds' in r]
    if not probes:
        return
    valid = [p for p in probes if all(p.get(k, -1) >= 0 for k in ('calls','out','in','disagree'))
             and p['out'] + p['in'] <= p['calls']]
    timed = [p for p in valid if 0 < p.get('replay', 0) <= p['calls']
             and min(p.get('original_us', 0), p.get('fast_us', 0)) > 0]
    yield [view, len(valid), len(probes)-len(valid),
           *(int(sum(p[k] for p in valid)) for k in ('calls','out','in','disagree')),
           int(sum(p['replay'] for p in timed)),
           *(round(median(p[k]*1000/p['replay'] for p in timed), 2) if timed else '-'
             for k in ('original_us','fast_us'))]


def walk_totals(view, samples):
    """Среднее на шаг для каждого источника запросов World2."""
    for scope, name in enumerate(('Other', 'Mode0', 'Mode4')):
        rows = [r['walk'][scope] for r, _ in samples if scope in r.get('walk', {})]
        valid = [p for p in rows if p['missing'] <= p['details'] <= p['hits'] <= p['spheres']
                 and p['exact_ms'] <= p['objects_ms'] <= p['total_ms']]
        if not valid:
            continue
        yield [view, name, len(valid), len(rows)-len(valid),
               *(round(mean(p[k] for p in valid), 1)
                 for k in ('walks','lists','spheres','hits','details','missing')),
               round(mean(p['total_ms']-p['objects_ms'] for p in valid), 4),
               round(mean(p['objects_ms']-p['exact_ms'] for p in valid), 4),
               round(mean(p['exact_ms'] for p in valid), 4)]


def walk_groups(view, samples):
    """Суммы за ракурс по фильтру, методу чтения ID и первой форме."""
    groups = defaultdict(list)
    for row, _ in samples:
        for key, p in row.get('walk_groups', {}).items():
            groups[key].append(p)
    for key, rows in sorted(groups.items(), key=lambda item: -sum(p['ms'] for p in item[1])):
        yield [view, *key, len(samples),
               *(int(sum(p[k] for p in rows)) for k in ('calls','matched','positive','unstable')),
               *(round(sum(p[k] for p in rows)/len(samples), 4) for k in ('ms','matched_ms'))]


def active_samples(lines, segments=False, bounds=False, walk=False, by_shape=False, inverse=False):
    """Медианы этапов и пяти самых затратных групп каждого выбранного шага."""
    views = []
    current = None
    done = False
    for line in lines:
        if '[wto.dll] version ' in line:
            views, current, done = [], None, False
        elif '[wto.dll] bench: view ' in line:
            if f'view {len(views)+1} at ' not in line:
                views = []
                continue
            views.append([])
            current = None
        elif '[wto.dll] bench: complete' in line:
            done = True
        elif views and not done and '[wto.dll] active_sample: ' in line:
            row = fields(line)
            current = None
            if all(row.get(k, -1) >= 0 for k in ('calls','groups','timer_ms','loop_ms','flush_ms')):
                current = {}
                views[-1].append((row, current))
        elif current is not None and not done and '[wto.dll] active_parts: ' in line:
            row.update(fields(line))
        elif inverse and current is not None and not done and '[wto.dll] inverse: ' in line:
            row['inverse'] = fields(line)
        elif by_shape and current is not None and not done and '[wto.dll] walk_group: ' in line:
            m = re.search(r'walk_group: scope=([012]) filter=([0-9A-F]{8}) getter=([0-9A-F]{8}) shape=([0-9A-F]{8}) ', line)
            p = fields(line)
            if (m and all(p.get(k, -1) >= 0 for k in ('calls','matched','positive','unstable','ms','matched_ms'))
                    and max(p['positive'], p['unstable']) <= p['matched'] <= p['calls']
                    and p['matched_ms'] <= p['ms']):
                row.setdefault('walk_groups', {})[m.groups()] = p
        elif walk and current is not None and not done and '[wto.dll] active_walk: ' in line:
            p = fields(line)
            if all(p.get(k, -1) >= 0 for k in ('scope','walks','lists','spheres','hits','details','missing',
                                               'total_ms','objects_ms','exact_ms')):
                row.setdefault('walk', {})[p['scope']] = p
        elif bounds and current is not None and not done and '[wto.dll] active_bounds: ' in line:
            row['bounds'] = fields(line)
        elif segments and current is not None and not done and '[wto.dll] active_segment: ' in line:
            p = fields(line)
            if all(p.get(k, -1) >= 0 for k in ('mode','site','calls','ms','repeats','changed','overflow','rejected')):
                row.setdefault('segments', {})[p['mode'], p['site']] = p
        elif current is not None and not done and '[wto.dll] active_nested: ' in line:
            match = re.search(r'active_nested: (?:parent=([0-9A-F]{8}) )?fn=([0-9A-F]{8}) calls=(\d+) ms=(\d+\.\d+)', line)
            if match:
                parent = match[1] or '00215210'
                row.setdefault('nested', {}).setdefault(parent, {})[match[2]] = (int(match[3]), float(match[4]))
        elif current is not None and not done and '[wto.dll] active_state: ' in line:
            match = re.search(r'machine=([0-9A-F]{8}) state=([0-9A-F]{8}) calls=(\d+) ms=(\d+\.\d+)', line)
            if match:
                row.setdefault('states', {})[match[1], match[2]] = (int(match[3]), float(match[4]))
        elif current is not None and not done and '[wto.dll] active_group: ' in line:
            match = re.search(r'vt=([0-9A-F]{8}) fn=([0-9A-F]{8}) calls=(\d+) ms=(\d+\.\d+)', line)
            if match:
                current[match[1], match[2]] = (int(match[3]), float(match[4]))
    if not done or len(views) != 3:
        return
    for i, samples in enumerate(views, 1):
        if inverse:
            rows = [r['inverse'] for r, _ in samples if 'inverse' in r]
            valid = [p for p in rows if all(p.get(k, -1) >= 0 for k in
                     ('calls','hits','mismatch','disabled','replay','original_us','cache_us'))
                     and p['hits'] <= p['calls'] and p['replay'] <= p['calls'] and p['disabled'] <= 1]
            if valid:
                calls, hits, mismatch = (int(sum(p[k] for p in valid)) for k in ('calls','hits','mismatch'))
                replay = int(sum(p['replay'] for p in valid))
                yield [i, len(valid), len(samples)-len(valid), calls, hits,
                       round(100*hits/calls, 2) if calls else 0, mismatch,
                       int(max(p['disabled'] for p in valid)), replay,
                       *(round(1000*sum(p[k] for p in valid if p['replay'])/replay, 2) if replay else '-'
                         for k in ('original_us','cache_us'))]
            continue
        if by_shape:
            yield from walk_groups(i, samples)
            continue
        if walk:
            yield from walk_totals(i, samples)
            continue
        if bounds:
            yield from bounds_totals(i, samples)
            continue
        complete = [(r,g) for r,g in samples if len(g) == min(5,r['groups'])
                    and sum(n for n,ms in g.values()) <= r['calls']
                    and sum(ms for n,ms in g.values()) <= r['loop_ms'] + .00301]
        if not complete:
            continue
        if segments:
            yield from segment_totals(i, complete)
            continue
        yield [i, 'ALL', '-', len(complete),
               *(round(median(r[k] for r,g in complete),4)
                 for k in ('calls','timer_ms','loop_ms','flush_ms'))]
        groups = defaultdict(list)
        for r,g in complete:
            for key, times in g.items():
                groups[key].append(times)
        for key in sorted(groups, key=lambda k: -sum(t for n,t in groups[k])):
            counts, times = zip(*groups[key])
            yield [i,*key,len(times),median(counts),'-',round(median(times),4),'-']
        for offset, name in [('18','Driver'),('1c','Chassis'),('20','Animation'),
                             ('24','Transient'),('28','AI')]:
            count, time = f'p{offset}_n', f'p{offset}_ms'
            part = [r for r,g in complete if r.get(count,-1) >= 0 and 0 <= r.get(time,-1) <= r['loop_ms']]
            if part:
                yield [i,'Human',name,len(part),median(r[count] for r in part),'-',
                       round(median(r[time] for r in part),4),'-']
        checks = [r['heal_checks'] for r,g in complete if r.get('heal_checks',-1) >= 0]
        if checks:
            yield [i,'Human','Medkit',len(checks),median(checks),'-','-','-']
        states = defaultdict(list)
        for r, _ in complete:
            entries = r.get('states', {})
            # Each update can visit both +B705A and +B712A once.
            counts = defaultdict(int)
            aux_calls, aux_ms = 0, 0
            for (machine, state), (calls, elapsed) in entries.items():
                detail = machine == '00327900' and re.fullmatch('80000[0-7]0[0-5]', state) is not None
                counts[state == '00000002' or detail] += calls
                if detail:
                    aux_calls += calls
                    aux_ms += elapsed
            if max(counts.values(), default=0) > r.get('p28_n', 0):
                continue
            if sum(ms for n, ms in entries.values()) > r.get('p28_ms', 0) + .00051*(1+len(entries)):
                continue
            for key, times in entries.items():
                states[key].append(times)
            if aux_calls:
                states['00327900', '00000002'].append((aux_calls, aux_ms))
                nested = r.get('nested', {})
                # Check each level separately, allowing for rounding to 1 us.
                parents = {'00215210': (aux_ms, len(entries))}
                for parent in ('00215210', '002147D0', '00214AB0'):
                    if parent not in parents:
                        continue
                    elapsed, terms = parents[parent]
                    children = nested.get(parent, {})
                    if sum(t for n, t in children.values()) > elapsed + .00051 * (terms + len(children)):
                        continue
                    for method, times in children.items():
                        states[parent, method].append(times)
                        parents[method] = (times[1], 1)
        for machine, state in sorted(states, key=lambda k: -sum(t for n,t in states[k])):
            counts, times = zip(*states[machine, state])
            yield [i,'AI/'+machine,state,len(times),median(counts),'-',round(median(times),4),'-']


def latest(lines):
    rows = []
    for line in lines:
        if '[wto.dll] version ' in line:
            rows.clear()
        if '[wto.dll]' not in line or ' game_s=' not in line:
            continue
        data = fields(line)
        if 'perf: map=' in line:
            rows.append(dict(data, time=datetime.fromisoformat(line[:19])))
        elif rows and (rows[-1].get('map'), rows[-1].get('game_s')) == (data.get('map'), data.get('game_s')):
            rows[-1].update(data)
    return rows


def hardware(lines):
    by_pid = defaultdict(list)
    for line in lines:
        data = fields(line)
        if 'pid' in data and data.get('gpu3d_peak_pct', -1) >= 0:
            by_pid[data['pid']].append((datetime.fromisoformat(line[:19]), data['gpu3d_peak_pct']))
    return by_pid


PARTS = ('scene_start_ms', 'scene_main_ms', 'scene_layers_ms', 'scene_end_ms')
MAIN = ('main_prepare_ms', 'main_before_draw_ms', 'main_draw_ms', 'main_after_draw_ms')
ACTIVE = ('active_manager_ms', 'active_lists_ms')
DETAIL_HEADER = 'Prepare BeforeDraw Draw AfterDraw Manager Lists'


def details(group, frames):
    """Не делить частичную сумму на все кадры группы."""
    for keys, complete in (
        (MAIN, all(complete_scene(r) and r.get('main_parts_n') == r['scene_parts_n'] for r in group)),
        (ACTIVE, all(r.get('active_parts_n', 0) > 0 and
                     r['active_parts_n'] == r.get('active_calls') == r.get('sim_ticks') for r in group)),
    ):
        if complete and all(r.get(k, -1) >= 0 for r in group for k in keys):
            yield from (f'{sum(r[k] for r in group) / frames:.2f}' for k in keys)
        else:
            yield from ['-'] * len(keys)


def complete_scene(row):
    return (not row.get('skipped') and row.get('scene_parts_n', 0) > 0
            and row['scene_parts_n'] == row.get('scene_n') == row.get('to_present_n')
            and all(row.get(k, -1) >= 0 for k in PARTS))


def affinity(row):
    return int(row['affinity']) if row.get('affinity', 0) > 0 else '-'


def camera_views(rows):
    """Группы с одинаковыми координатами на концах соседних интервалов."""
    previous = None
    group = []
    for row in rows:
        key = (row.get('pid'), row['map'], row.get('camera_x'), row.get('camera_y'), affinity(row))
        if (previous is not None and key == previous and None not in key and
                0 < (row['time'] - last_time).total_seconds() <= 12 and
                row['game_s'] > last_game and row.get('frames', 0) > 0 and
                row.get('avg_ms', 0) > 0 and not row.get('truncated', 1) and complete_scene(row)):
            group.append(row)
        else:
            if group:
                yield group
            group = []
        previous, last_time, last_game = key, row['time'], row['game_s']
    if group:
        yield group


def view_summary(group):
    frames = sum(r['frames'] for r in group)
    ms = sum(r['frames'] * r['avg_ms'] for r in group) / frames
    first = group[0]
    return [first['time'].strftime('%H:%M:%S'), int(first['map']), first['game_s'],
            first['camera_x'], first['camera_y'], len(group), affinity(first), f'{1000 / ms:.2f}', f'{ms:.2f}',
            *(f'{sum(r[k] for r in group) / frames:.2f}' for k in PARTS), *details(group, frames)]


def report(rows, gpu):
    for row in rows:
        frames = row.get('frames', 0)
        if frames <= 0 or row.get('avg_ms', 0) <= 0 or row.get('truncated', 1):
            continue
        end = row['time']
        start = end - timedelta(milliseconds=frames * row['avg_ms'])
        samples = [v for t, v in gpu.get(row.get('pid'), []) if start < t <= end]
        def show(value):
            return f'{value:.2f}' if value is not None and value >= 0 else '-'
        def duration(key, count):
            if row.get(count, 0) > 0 and row.get(key, -1) >= 0:
                return row[key] / frames
        yield [end.strftime('%H:%M:%S'), int(row['map']), row['game_s'], int(row['units']),
               show(1000 / row['avg_ms']), show(row['avg_ms']),
               *(show(duration(k + '_total_ms', n)) for k, n in (
                   ('sim', 'sim_ticks'), ('ai', 'ai_calls'), ('active', 'active_calls'),
                   ('visibility', 'visibility_calls'), ('present', 'present_calls'))),
               *(show(duration(k + '_ms', k + '_n')) if not row.get('skipped') else '-'
                 for k in ('to_present', 'to_step')),
               *(show(duration(k, 'scene_n')) if not row.get('skipped') and
                 row.get('scene_n') == row.get('to_present_n') else '-'
                 for k in ('pre_scene_ms', 'scene_to_present_ms')),
               show(row.get('simulation_thread_pct')), show(row.get('process_pct')),
               show(mean(samples) if samples else None),
               affinity(row), row.get('camera_x', '-'), row.get('camera_y', '-'),
               *(show(row[k] / frames) if complete_scene(row) else '-' for k in PARTS),
               *details([row], frames)]


PASSES = ('pass43840', 'pass48400', 'pass44fc0')


def complete_passes(group):
    for r in group:
        if (not complete_scene(r) or r.get('main_parts_n') != r['scene_parts_n'] or
                r.get('before_parts_n') != r['main_parts_n'] or r.get('frames', 0) <= 0 or
                r.get('truncated', 1) or r.get('avg_ms', 0) <= 0):
            return False
        for key in PASSES:
            n, ms = r.get(key + '_n', -1), r.get(key + '_ms', -1)
            if not 0 <= n <= r['before_parts_n'] or ms < 0 or (not n and ms):
                return False
        # Четыре числа округлены в журнале до тысячной миллисекунды.
        if sum(r[k + '_ms'] for k in PASSES) > r.get('main_before_draw_ms', -1) + 0.00201:
            return False
    return bool(group)


def pass_summary(group):
    """Время на кадр и число вызовов каждого условного прохода за интервал."""
    if not complete_passes(group):
        return None
    frames = sum(r['frames'] for r in group)
    first = group[0]
    before = sum(r['main_before_draw_ms'] for r in group)
    durations = [sum(r[k + '_ms'] for r in group) for k in PASSES]
    other = max(0, before - sum(durations))
    fps = 1000 * frames / sum(r['frames'] * r['avg_ms'] for r in group)
    return [first['time'].strftime('%H:%M:%S'), int(first['map']), first['game_s'],
            first.get('camera_x', '-'), first.get('camera_y', '-'), affinity(first),
            len(group), int(frames), f'{fps:.2f}',
            *(f'{ms / frames:.2f}' for ms in (before, *durations, other)),
            *(int(sum(r[k + '_n'] for r in group)) for k in PASSES)]


SHADOW_PARTS = ('shadow_prepare_ms', 'shadow_draw_ms', 'shadow_finish_ms')


def shadow_summary(group):
    """Время на кадр и средняя длина двух списков за вызов прохода теней."""
    if not complete_passes(group):
        return None
    for r in group:
        if (r['pass48400_n'] == 0 or r.get('shadow_parts_n') != r['pass48400_n'] or
                any(r.get(k, -1) < 0 for k in SHADOW_PARTS)):
            return None
        # Допуск учитывает округление четырёх времён в журнале.
        if abs(sum(r[k] for k in SHADOW_PARTS) - r['pass48400_ms']) > 0.00201:
            return None
    frames = sum(r['frames'] for r in group)
    calls = sum(r['shadow_parts_n'] for r in group)
    fps = 1000 * frames / sum(r['frames'] * r['avg_ms'] for r in group)
    lengths = ['-', '-']
    if all(r.get('shadow_lists_n') == r['shadow_parts_n'] and
           min(r.get('shadow_input', -1), r.get('shadow_output', -1)) >= 0 for r in group):
        lengths = [f'{sum(r[key] for r in group) / calls:.1f}'
                   for key in ('shadow_input', 'shadow_output')]
    first = group[0]
    return [first['time'].strftime('%H:%M:%S'), int(first['map']), first['game_s'],
            first.get('camera_x', '-'), first.get('camera_y', '-'), affinity(first),
            len(group), int(frames), int(calls), f'{fps:.2f}',
            *(f'{sum(r[k] for r in group) / frames:.2f}' for k in ('pass48400_ms', *SHADOW_PARTS)),
            *lengths]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', nargs='?', type=Path, default=Path(r'D:\Games\Warfare'))
    parser.add_argument('--views', action='store_true', help='Сравнить участки с неизменными координатами камеры')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--phases', action='store_true', help='Пик симуляции и части MainDraw последнего автотеста')
    mode.add_argument('--pacing', action='store_true', help='Плавность последнего автотеста по полным окнам')
    mode.add_argument('--passes', action='store_true', help='Показать полные замеры проходов внутри BeforeDraw')
    mode.add_argument('--shadows', action='store_true', help='Показать этапы прохода теней и длины списков')
    mode.add_argument('--shadow-prep', action='store_true', help='Подготовка теней World2 +48400')
    mode.add_argument('--main-stream', action='store_true', help='Буферы основной отрисовки World2')
    mode.add_argument('--shadow-stream', action='store_true', help='Буферы теней World2 +552E0')
    mode.add_argument('--shadow-samples', action='store_true', help='Медианы выборочных замеров +43D00 по ракурсам автотеста')
    mode.add_argument('--active-samples', action='store_true', help='Обновление активных объектов по ракурсам и типам')
    mode.add_argument('--segments', action='store_true', help='Повторы проверок участков пути внутри ИИ')
    mode.add_argument('--bounds', action='store_true', help='Сверка границ World2 и время на копиях данных')
    mode.add_argument('--walk', action='store_true', help='Обход дерева и проверки объектов World2')
    mode.add_argument('--inverse', action='store_true', help='Повторные инверсии матриц World2')
    mode.add_argument('--walk-groups', action='store_true', help='Стоимость точных проверок по группам World2')
    args = parser.parse_args()
    root = args.game
    with (root / 'wto_log.txt').open(encoding='ascii', errors='ignore') as log:
        if args.phases:
            results = list(phase_summary(log))
            if not results:
                raise SystemExit('Нет замеров этапов последнего автотеста')
            for values in results:
                print(*values)
            raise SystemExit(0)
        if args.pacing:
            results = list(pacing(log))
            if not results:
                raise SystemExit('Нет полных данных по кадрам последнего автотеста')
            print('View Frames FPS Low1% Low0.1% >100ms >200ms Max_ms Matched SlowAvg_ms SlowSim_ms SlowScene_ms')
            for values in results:
                print(*values)
            raise SystemExit(0)
        if args.inverse:
            print('View Samples Invalid Calls Hits Hit_pct Mismatch Disabled Replayed Original_ns Cache_ns')
            for values in active_samples(log, inverse=True):
                print(*values)
            raise SystemExit(0)
        if args.walk_groups:
            print('View Scope Filter Getter Shape Samples Calls Matched Positive Unstable Mean_ms Matched_ms')
            for values in active_samples(log, by_shape=True):
                print(*values)
            raise SystemExit(0)
        if args.walk:
            print('View Scope Samples Invalid Walks Lists Spheres Hits Details Missing Tree_ms Lists_ms Detail_ms')
            for values in active_samples(log, walk=True):
                print(*values)
            raise SystemExit(0)
        if args.bounds:
            print('View Samples Invalid Calls Outside Inside Disagree Replayed Original_ns Candidate_ns')
            for values in active_samples(log, bounds=True):
                print(*values)
            raise SystemExit(0)
        if args.segments:
            print('View Mode Site Samples Mean_ms Calls Rejected Repeats Changed Overflow')
            for values in active_samples(log, segments=True):
                print(*values)
            raise SystemExit(0)
        if args.active_samples:
            print('View VTable Method Samples Calls Timer_ms Loop_ms Flush_ms')
            for values in active_samples(log):
                print(*values)
            raise SystemExit(0)
        if args.shadow_prep:
            print('View Samples Invalid', *PREP_KEYS, 'CheckedCorners RepeatedPoints Failed',
                  'Bypassed ClipBoxes Matched Hit_pct Points Overflow ClipFailed')
            for values in shadow_samples(log, prepare=True):
                print(*values)
            raise SystemExit(0)
        if args.shadow_stream or args.main_stream:
            print('View Samples Invalid', *STREAM_KEYS, 'other_ms', 'CheckedPairs')
            for values in shadow_samples(log, stream=True, main=args.main_stream):
                print(*values)
            raise SystemExit(0)
        if args.shadow_samples:
            print('View Samples', *SAMPLE_KEYS, *TAIL_KEYS)
            for values in shadow_samples(log):
                print(*values)
            raise SystemExit(0)
        rows = latest(log)
    if args.passes or args.shadows:
        if args.shadows:
            print('FirstEnd Map Game_s X Y Affinity Windows Frames Calls FPS Shadow Prepare Draw Finish Input Output')
            summarize = shadow_summary
        else:
            print('FirstEnd Map Game_s X Y Affinity Windows Frames FPS BeforeDraw P43840 P48400 P44FC0 Other N43840 N48400 N44FC0')
            summarize = pass_summary
        groups = camera_views(rows) if args.views else ([row] for row in rows)
        for group in groups:
            values = summarize(group)
            if values:
                print(*values)
        raise SystemExit(0)
    if args.views:
        print('FirstEnd Map Game_s X Y Windows Affinity FPS Frame Start Main Layers End', DETAIL_HEADER)
        for group in camera_views(rows):
            print(*view_summary(group))
        raise SystemExit(0)
    counters = root / 'wto_hardware.log'
    gpu = hardware(counters.read_text(encoding='ascii', errors='ignore').splitlines()) if counters.exists() else {}
    print('Time Map Game_s Units FPS Frame Sim AI Active Visibility Present ToPresent ToStep PreScene SceneToPresent Thread% Process% GPU3D% Affinity X Y Start Main Layers End', DETAIL_HEADER)
    for values in report(rows, gpu):
        print(*values)
