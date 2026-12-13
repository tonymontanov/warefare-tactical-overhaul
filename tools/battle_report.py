"""Сводка последнего запуска Warfare. Время этапов в мс на кадр."""
import argparse
from collections import defaultdict
from datetime import datetime, timedelta
from pathlib import Path
import re
from statistics import mean


def fields(line):
    return {k: float(v) for k, v in re.findall(r'\b(\w+)=(-?\d+(?:\.\d+)?)\b', line)}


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
               show(mean(samples) if samples else None)]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', nargs='?', type=Path, default=Path(r'D:\Games\Warfare'))
    root = parser.parse_args().game
    with (root / 'wto_log.txt').open(encoding='ascii', errors='ignore') as log:
        rows = latest(log)
    counters = root / 'wto_hardware.log'
    gpu = hardware(counters.read_text(encoding='ascii', errors='ignore').splitlines()) if counters.exists() else {}
    print('Time Map Game_s Units FPS Frame Sim AI Active Visibility Present ToPresent ToStep PreScene SceneToPresent Thread% Process% GPU3D%')
    for values in report(rows, gpu):
        print(*values)
