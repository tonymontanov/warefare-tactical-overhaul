import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from battle_report import hardware, latest, report

stamp = '2026-12-14 00:01:10 [wto.dll] '
sample = stamp + 'perf: map=2 game_s=30.1 units=350 frames=200 avg_ms=50 truncated=0 sim_ticks=200 sim_total_ms=4000'
cpu = stamp + 'cpu: map=2 game_s=30.1 pid=7 simulation_thread_pct=95 process_pct=135'
gap = stamp + 'gaps: map=2 game_s=30.1 to_present_n=200 to_present_ms=5000 skipped=0'
rows = latest([sample, stamp + 'version 0.52 loaded', sample, cpu, gap, sample.replace('truncated=0','truncated=1')])
gpu = hardware(['2026-12-14 00:01:00 pid=7 gpu3d_peak_pct=100',
                '2026-12-14 00:01:05 pid=8 gpu3d_peak_pct=90',
                '2026-12-14 00:01:06 pid=7 gpu3d_peak_pct=-1',
                '2026-12-14 00:01:08 pid=7 gpu3d_peak_pct=35',
                '2026-12-14 00:01:10 pid=7 gpu3d_peak_pct=45'])
assert list(report(rows, gpu)) == [['00:01:10',2,30.1,350,'20.00','50.00','20.00','-','-','-','-',
                                   '25.00','-','-','-','95.00','135.00','40.00']]
rows[0].update(scene_n=200, pre_scene_ms=1000, scene_to_present_ms=4000)
assert next(report(rows, gpu))[13:15] == ['5.00','20.00']
rows[0].update(scene_n=199)
assert next(report(rows, gpu))[13:15] == ['-','-']
print('Battle report OK')
