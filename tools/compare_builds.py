"""Сравнение двух вариантов wto.dll по четырём изолированным журналам 12_01."""
import argparse
import hashlib
import json
from pathlib import Path
from statistics import mean

from battle_report import fields, pacing

ORDER = ['CPP', 'C', 'C', 'CPP']
LABEL = {'CPP': 'C++17', 'C': 'C'}
METRICS = ['frames', 'fps', 'low1', 'low01', 'over100', 'over200', 'max_ms']


def one(lines, marker):
    values = [line.split(marker, 1)[1].strip() for line in lines if marker in line]
    if len(values) != 1:
        raise ValueError(f'Ожидалась одна запись {marker}, найдено {len(values)}')
    return values[0]


def session(lines, key):
    version = one(lines, '[wto.dll] version ')
    if 'engine access: ok' not in version or one(lines, '[wto.dll] geometry: ') != LABEL[key]:
        raise ValueError('Не совпадает реализация геометрии или версия движка')
    if one(lines, '[wto.dll] pacing: benchmark ') != 'light' or one(lines, '[wto.dll] bench: load ') != '12_01':
        raise ValueError('Для сравнения нужен 12_01 в режиме BenchLight')
    if any('mismatch,' in line or 'cache disabled' in line for line in lines):
        raise ValueError('Движок отключил оптимизацию')
    cpu = {tuple(fields(line)[k] for k in ('pid', 'affinity', 'thread_mask'))
           for line in lines if '[wto.dll] cpu: map=' in line}
    if len(cpu) != 1:
        raise ValueError('Нет данных CPU или маска изменилась во время игры')
    pid, mask, thread = map(int, cpu.pop())
    if not mask or not thread:
        raise ValueError('Не удалось проверить маску CPU')
    scores = list(pacing(lines))
    if len(scores) != 4:
        raise ValueError('Нет полного маршрута из трёх ракурсов')
    # Match the transition exclusion in battle_report.pacing.
    groups = []
    for line in lines:
        if '[wto.dll] bench: view ' in line:
            groups.append([])
        elif '[wto.dll] bench: complete' in line:
            break
        elif groups and '[wto.dll] perf: map=' in line:
            groups[-1].append(fields(line))
        elif groups and groups[-1] and '[wto.dll] gaps: map=' in line:
            groups[-1][-1].update(fields(line))
        elif groups and groups[-1] and '[wto.dll] cpu: map=' in line:
            groups[-1][-1]['cpu_checked'] = True
    views = {}
    for score in scores:
        view, frames = score[:2]
        rows = [r for i, g in enumerate(groups, 1) if view in (i, 'All') for r in g[1:]]
        if any(not r.get('cpu_checked') or r['units'] < 0 or r['truncated'] for r in rows):
            raise ValueError('Неполные данные об объектах, кадрах или CPU')
        if sum(r['frames'] for r in rows) != frames:
            raise ValueError('Число кадров не совпало с журналом')
        data = dict(zip(METRICS, score[1:]))
        data['windows'] = len(rows)
        data['units'] = [int(r['units']) for r in rows]
        for field in ('sim_total_ms', 'active_total_ms', 'main_draw_ms', 'shadow_prepare_ms', 'shadow_draw_ms'):
            data[field] = round(sum(r[field] for r in rows) / frames, 3)
        views[str(view)] = data
    return dict(build=key, version=version.split()[0], pid=pid, affinity=mask,
                thread_mask=thread, views=views)


def compare(root):
    def read(name):
        return json.loads((root / name).read_text(encoding='utf-8-sig'))

    manifest, params = read('manifest.json'), read('session.json')
    if params['order'] != ORDER or params['motion'] or not params['benchLight']:
        raise ValueError('Ожидалась серия CPP, C, C, CPP с неподвижной камерой')
    for key in LABEL:
        actual = hashlib.sha256((root / f'{key}.dll').read_bytes()).hexdigest()
        if actual != manifest['variants'][key]['sha256'].lower():
            raise ValueError(f'Изменился файл {key}.dll')
    runs = []
    for i, key in enumerate(ORDER, 1):
        content = (root / f'{i}-{key}.log').read_bytes()
        run = session(content.decode('ascii', errors='ignore').splitlines(), key)
        run['logSha256'] = hashlib.sha256(content).hexdigest()
        runs.append(run)
    if len({(r['version'], r['affinity'], r['thread_mask']) for r in runs}) != 1:
        raise ValueError('Версия или маска CPU различаются между прогонами')
    summary = {}
    for key in LABEL:
        rows = [r['views']['All'] for r in runs if r['build'] == key]
        summary[key] = {k: round(mean(row[k] for row in rows), 3) for k in rows[0]
                        if k not in ('units', 'frames', 'windows')}
    return dict(manifest=manifest, parameters=params, runs=runs, means=summary)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    root = parser.parse_args().directory
    result = compare(root)
    (root / 'results.json').write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    print('Build PID View1 View2 View3 FPS Low1% Low0.1% >100ms >200ms')
    for r in result['runs']:
        views = r['views']
        print(r['build'], r['pid'], *(views[str(i)]['fps'] for i in range(1, 4)),
              *(views['All'][k] for k in METRICS[1:6]))
