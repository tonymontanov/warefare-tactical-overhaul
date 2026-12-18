"""Offline acceptance checks for comparison archives."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from compare_builds import compare, ORDER, LABEL


def log(key):
    events = [f'geometry: {LABEL[key]}', 'pacing: benchmark light',
              'version 0.79 loaded; engine access: ok', 'bench: load 12_01']
    for i in range(1, 4):
        events.append(f'bench: view {i} at {i*42}')
        for us in (500000, 50000):
            events.extend(['perf: map=1 frames=1 units=365 truncated=0 sim_total_ms=21 active_total_ms=13',
                           f'pacing: n=1 truncated=0 us {us}',
                           'cpu: map=1 pid=1 affinity=15 thread_mask=15',
                           'gaps: map=1 main_draw_ms=10 shadow_prepare_ms=3 shadow_draw_ms=6'])
    events.append('bench: complete')
    return ''.join(f'[wto.dll] {line}\n' for line in events)


def reject(root):
    try:
        compare(root)
    except ValueError:
        return
    raise AssertionError('Accepted incompatible data')


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    variants = {}
    for key in LABEL:
        data = key.encode()
        (root / f'{key}.dll').write_bytes(data)
        variants[key] = dict(sha256=hashlib.sha256(data).hexdigest())
    (root / 'manifest.json').write_text(json.dumps(dict(variants=variants)), encoding='utf-8-sig')
    (root / 'session.json').write_text(json.dumps(dict(order=ORDER, motion=False, benchLight=True)))
    for i, key in enumerate(ORDER, 1):
        (root / f'{i}-{key}.log').write_text(log(key))
    result = compare(root)
    assert result['means']['C']['fps'] == 20
    assert result['means']['CPP']['main_draw_ms'] == 10
    assert result['runs'][0]['views']['All']['frames'] == 3
    target = root / '2-C.log'
    for old, new in [('affinity=15', 'affinity=1'), ('geometry: C', 'geometry: C++17'),
                     ('bench: complete', ''), ('frames=1', 'frames=2'), ('units=365', 'units=-1'),
                     ('truncated=0', 'truncated=1'), ('version 0.79', 'version 0.78'),
                     ('benchmark light', 'benchmark detailed')]:
        target.write_text(log('C').replace(old, new))
        reject(root)
    target.write_text(log('C'))
    (root / 'CPP.dll').write_bytes(b'changed')
    reject(root)
print('Build comparison OK')
