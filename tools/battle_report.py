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


PARTS = ('scene_start_ms', 'scene_main_ms', 'scene_layers_ms', 'scene_end_ms')


def complete_scene(row):
    return (not row.get('skipped') and row.get('scene_parts_n', 0) > 0
            and row['scene_parts_n'] == row.get('scene_n') == row.get('to_present_n')
            and all(row.get(k, -1) >= 0 for k in PARTS))


def camera_views(rows):
    """Группы с одинаковыми координатами на концах соседних интервалов."""
    previous = None
    group = []
    for row in rows:
        key = (row.get('pid'), row['map'], row.get('camera_x'), row.get('camera_y'))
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
            first['camera_x'], first['camera_y'], len(group), f'{1000 / ms:.2f}', f'{ms:.2f}',
            *(f'{sum(r[k] for r in group) / frames:.2f}' for k in PARTS)]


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
               row.get('camera_x', '-'), row.get('camera_y', '-'),
               *(show(row[k] / frames) if complete_scene(row) else '-' for k in PARTS)]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', nargs='?', type=Path, default=Path(r'D:\Games\Warfare'))
    parser.add_argument('--views', action='store_true', help='Сравнить участки с неизменными координатами камеры')
    args = parser.parse_args()
    root = args.game
    with (root / 'wto_log.txt').open(encoding='ascii', errors='ignore') as log:
        rows = latest(log)
    if args.views:
        print('FirstEnd Map Game_s X Y Windows FPS Frame Start Main Layers End')
        for group in camera_views(rows):
            print(*view_summary(group))
        raise SystemExit(0)
    counters = root / 'wto_hardware.log'
    gpu = hardware(counters.read_text(encoding='ascii', errors='ignore').splitlines()) if counters.exists() else {}
    print('Time Map Game_s Units FPS Frame Sim AI Active Visibility Present ToPresent ToStep PreScene SceneToPresent Thread% Process% GPU3D% X Y Start Main Layers End')
    for values in report(rows, gpu):
        print(*values)
