import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from battle_report import hardware, latest, report, camera_views, view_summary, pass_summary, shadow_summary
from datetime import timedelta
from battle_report import shadow_samples, active_samples

stamp = '2026-12-14 00:01:10 [wto.dll] '
from battle_report import pacing, pacing_summary, phase_summary

assert pacing_summary([100000, 200000, 300000]) == [3, 5, 3.33, 3.33, 2, 1, 300]
route = [stamp + 'version 0.73']
for v in (1, 2, 3):
    route.extend([stamp + f'bench: view {v} at 2', stamp + 'pacing: n=1 truncated=0 us 999999',
                  stamp + 'pacing: n=500 truncated=0 us' + ' 50000'*499 + f' {v*100000}'])
assert not list(pacing(route))
route.append(stamp + 'bench: complete')
assert list(pacing(route))[-1] == ['All', 1500, 19.88, 12.5, 4, 2, 1, 300, '-', '-', '-', '-']
partial = [route[0], stamp + 'bench: load 12_01', *route[1:4], route[-1]]
assert not list(pacing(partial))
partial[1] = stamp + 'bench: load 4_10'
partial.insert(-2, stamp + 'slow: matched=1 total_ms=130 sim_ms=60 scene_ms=40')
assert list(pacing(partial))[-1][-4:] == [1, 130, 60, 40]
assert not list(pacing(route + [stamp + 'version 0.74']))
for bad in ('n=2 truncated=0 us 1', 'n=1 truncated=1 us 1', 'n=1 truncated=0 us 0'):
    assert not list(pacing(route[:-1] + [stamp + 'pacing: ' + bad, route[-1]]))

parts = [stamp + 'version 0.85', stamp + 'bench: view 1 at 2',
         stamp + 'sim_peak: game_s=19.5 total_ms=201 before_ms=2 ai_ms=3 active_ms=190 visibility_ms=5 after_ms=1',
         stamp + 'main_parts: total_ms=11 objects_ms=5 batches_ms=3 aux_ms=1 other_ms=2',
         stamp + 'main_parts: total_ms=13 objects_ms=7 batches_ms=3 aux_ms=1 other_ms=2']
assert list(phase_summary(parts))[1::2] == [[201, 1, 19.5, 2, 3, 190, 5, 1], [1, 2, 12, 6, 3, 1, 2]]
assert not list(phase_summary(parts + [stamp + 'version 0.85']))
try:
    list(phase_summary(parts + [stamp + 'main_parts: total_ms=12']))
    assert False
except ValueError:
    pass

active = []
for view in range(1,4):
    active.extend([stamp + f'bench: view {view} at 1',
                   stamp + 'active_sample: calls=10 groups=1 timer_ms=1 loop_ms=12 flush_ms=2',
                   stamp + 'active_group: vt=003100AA fn=001000BB calls=10 ms=11.500',
                   stamp + 'active_sample: calls=10 groups=1 timer_ms=1 loop_ms=99 flush_ms=2'])
assert not list(active_samples(active))
active.append(stamp + 'bench: complete')
groups = list(active_samples(active))
assert len(groups) == 6 and groups[0] == [1, 'ALL','-',1,10,1,12,2]
assert groups[-1] == [3,'003100AA','001000BB',1,10,'-',11.5,'-']
assert not list(active_samples(active + [stamp + 'version 0.61 loaded']))
active.insert(2, stamp + 'active_parts: p18_n=10 p18_ms=4.123 p20_ms=10 heal_checks=2')
assert list(active_samples(active))[2] == [1,'Human','Driver',1,10,'-',4.123,'-']
assert list(active_samples(active))[3] == [1,'Human','Medkit',1,2,'-','-','-']
active.insert(3, stamp + 'active_parts: p28_n=10 p28_ms=6.000')
active.insert(4, stamp + 'active_state: machine=00324D08 state=003100AA calls=9 ms=5.250')
assert [1,'AI/00324D08','003100AA',1,9,'-',5.25,'-'] in list(active_samples(active))
active.insert(5, stamp + 'active_state: machine=003100BB state=00000002 calls=10 ms=0.750')
assert [1,'AI/003100BB','00000002',1,10,'-',0.75,'-'] in list(active_samples(active))
split = active[:5] + [stamp + 'active_state: machine=00327900 state=80000104 calls=6 ms=0.500',
                      stamp + 'active_state: machine=00327900 state=80000000 calls=4 ms=0.250'] + active[6:]
assert [1,'AI/00327900','00000002',1,10,'-',0.75,'-'] in list(active_samples(split))
split.insert(5, stamp + 'active_nested: fn=00214AB0 calls=3 ms=0.600')
assert [1,'AI/00215210','00214AB0',1,3,'-',0.6,'-'] in list(active_samples(split))
split.insert(5, stamp + 'active_nested: parent=00214AB0 fn=00213E10 calls=8 ms=0.520')
assert [1,'AI/00214AB0','00213E10',1,8,'-',0.52,'-'] in list(active_samples(split))
segments = [stamp + f'active_segment: mode={m} site={i} calls={4-i} ms=0.1 repeats=1 changed=0 overflow=0 rejected=1'
            for m in (0, 4) for i in range(3)]
test_route = split[:5] + segments + split[5:]
inv = stamp + 'inverse: calls=10 hits=4 mismatch=1 disabled=1 replay=5 original_us=1.25 cache_us=0.5'
assert list(active_samples(split[:5]+[inv]+split[5:], inverse=True)) == [[1,1,1,10,4,40,1,1,5,250,100]]
assert not list(active_samples(split[:5]+[inv.replace('hits=4','hits=11')]+split[5:], inverse=True))
assert not list(active_samples(split[:5]+[inv]+split[5:-1], inverse=True))
walk = stamp + 'active_walk: scope=2 walks=2 lists=90 spheres=35 hits=10 details=7 missing=1 total_ms=5 objects_ms=4 exact_ms=3'
assert list(active_samples(split[:5]+[walk]+split[5:], walk=True)) == [[1,'Mode4',1,0,2,90,35,10,7,1,1,1,3]]
assert not list(active_samples(split[:5]+[walk.replace('hits=10','hits=3')]+split[5:], walk=True))
shape = stamp + 'walk_group: scope=2 filter=0031D9E4 getter=00015320 shape=0001D620 calls=6 matched=4 positive=2 unstable=0 ms=0.5 matched_ms=0.3'
assert list(active_samples(split[:5]+[shape]+split[5:], by_shape=True)) == [
    [1,'2','0031D9E4','00015320','0001D620',2,6,4,2,0,0.25,0.15]]
assert not list(active_samples(split[:5]+[shape.replace('positive=2','positive=5')]+split[5:], by_shape=True))
bound = stamp + 'active_bounds: calls=10 out=5 in=2 disagree=1 replay=5 original_us=0.1 fast_us=0.14'
assert list(active_samples(split[:5]+[bound]+split[5:], bounds=True)) == [[1,1,0,10,5,2,1,5,20,28]]
assert not list(active_samples(split[:5]+[bound]+split[5:-1], bounds=True))
assert list(active_samples(test_route, segments=True))[0] == [1,4,0,1,0.1,4,1,1,0,0]
assert not list(active_samples(split[:5]+segments[:-1]+split[5:], segments=True))
test_route[10] = test_route[10].replace('calls=2', 'calls=3')
assert not list(active_samples(test_route, segments=True))
split.insert(5, stamp + 'active_nested: parent=00214AB0 fn=00213A50 calls=4 ms=0.320')
assert not any(row[1]=='AI/00214AB0' for row in active_samples(split))
split.insert(5, stamp + 'active_nested: fn=002147D0 calls=1 ms=0.800')
assert not any(row[1]=='AI/00215210' for row in active_samples(split))
active.insert(5, stamp + 'active_state: machine=00324D08 state=00000001 calls=2 ms=1.000')
assert not any(row[1].startswith('AI/') for row in active_samples(active))
detail = stamp + 'shadow_sample: total_ms=8 skin_n=2 skin_ms=3 material_n=4 material_ms=1 same=1 static_n=4 static_ms=2'
route = []
for view in range(1, 4):
    route.extend([stamp + f'bench: view {view} at 1', detail, detail.replace('same=1','same=5')])
assert not list(shadow_samples(route))
batch = stamp + ('shadow_stream: batches=2 meshes=30 bytes=2048 vertices=42 triangles=14 '
                 'total_ms=4 setup_ms=0.1 fill_ms=2 copy_ms=1 pack_ms=0.5 submit_ms=0.3 draw_ms=0.6 checked=12')
prep = stamp + ('shadow_prep: total_ms=5 boxes=100 large=5 box_ms=1 state_ms=0.1 collect_ms=1 '
                'four=15 four_ms=0.3 one=23 one_ms=2 keys=50 lookup_ms=1 adds=50 append_ms=0.2 corners=24 repeats=2 failed=0')
preps = [prep if line == detail else line for line in route]
assert not list(shadow_samples(preps, prepare=True))
preps.append(stamp + 'bench: complete')
assert list(shadow_samples(preps, prepare=True)) == [
    [v,1,0,5,100,5,1,0.1,1,15,0.3,23,2,50,1,50,0.2,24,2,0]+['-']*7 for v in range(1,4)]
assert not list(shadow_samples([x.replace('adds=50','adds=51') for x in preps], prepare=True))
clips = [x + ' matched=4 emitted=19 overflow=1 clip_failed=0' if x == prep else x for x in preps]
assert list(shadow_samples(clips, prepare=True))[0][-7:] == ['-',5,4,80,19,1,0]
moving = [x.replace('matched=4','matched=0 bypassed=4') for x in clips]
assert list(shadow_samples(moving, prepare=True))[0][-7:] == [4,5,0,0,19,1,0]
assert list(shadow_samples([x.replace('matched=4','matched=6') for x in clips], prepare=True))[0][-6:] == ['-']*6
streams = [batch if line == detail else line for line in route]
assert not list(shadow_samples(streams, stream=True))
streams.append(stamp + 'bench: complete')
main_batches = [line.replace('shadow_stream:', 'main_stream:') for line in streams]
assert not list(shadow_samples(streams, stream=True, main=True))
assert not list(shadow_samples(main_batches, stream=True))
assert list(shadow_samples(main_batches, stream=True, main=True)) == list(shadow_samples(streams, stream=True))
assert list(shadow_samples(streams, stream=True)) == [
    [v,1,0,2,30,2048,42,14,4,0.1,2,1,0.5,0.3,0.6,1,12] for v in range(1,4)]
assert not list(shadow_samples([x.replace('copy_ms=1','copy_ms=3') for x in streams], stream=True))
route.append(stamp + 'bench: complete')
assert list(shadow_samples(route)) == [[v, 1, 8, 2, 3, 4, 1, 1, 4, 2, '-', '-'] for v in range(1, 4)]
with_tail = [line + ' tail552e0_ms=0.1 tail538b0_ms=0.5' if line == detail else line for line in route]
assert list(shadow_samples(with_tail))[0][-2:] == [0.1, 0.5]
assert not list(shadow_samples(route + [stamp + 'version 0.60 loaded']))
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
                                   '25.00','-','-','-','95.00','135.00','40.00'] + ['-'] * 13]
rows[0].update(scene_n=200, pre_scene_ms=1000, scene_to_present_ms=4000)
assert next(report(rows, gpu))[13:15] == ['5.00','20.00']
rows[0].update(scene_n=199)
assert next(report(rows, gpu))[13:15] == ['-','-']
camera = stamp + 'camera: map=2 game_s=30.1 camera_x=-32.25 camera_y=80.00'
parts = gap + ' scene_n=200 scene_parts_n=200 pre_scene_ms=1000 scene_to_present_ms=4000 scene_start_ms=200 scene_main_ms=3000 scene_layers_ms=600 scene_end_ms=200'
r = latest([sample,cpu,camera,parts])[0]
assert next(report([r],gpu))[-12:-6] == [-32.25,80,'1.00','15.00','3.00','1.00']
def at(n, **kwargs):
    return dict(r, time=r['time']+timedelta(seconds=n), game_s=30.1+n, **kwargs)
groups = list(camera_views([r,at(10),at(20,frames=100,avg_ms=100),at(30,camera_x=0),
                            at(40),at(50,scene_parts_n=199),at(75),at(85),at(95,map=3)]))
assert [len(g) for g in groups] == [2,1]
assert view_summary(groups[0])[6:] == ['-','15.00','66.67','1.33','20.00','4.00','1.33'] + ['-'] * 6
changed = [at(n, affinity=1 if n < 20 else 15) for n in range(0, 40, 10)]
assert [view_summary(g)[6] for g in camera_views(changed)] == [1, 15]
assert next(report([at(10, affinity=0)], gpu))[18] == '-'
assert next(report(changed, gpu))[18] == 1
assert next(report([at(10,skipped=1)],gpu))[-10:] == ['-'] * 10
full = at(10, main_parts_n=200, main_prepare_ms=600, main_before_draw_ms=200,
          main_draw_ms=1800, main_after_draw_ms=400, active_calls=200,
          active_parts_n=200, active_manager_ms=2200, active_lists_ms=300)
expected = ['3.00','1.00','9.00','2.00','11.00','1.50']
assert next(report([full],gpu))[-6:] == expected
assert view_summary([full, dict(full,frames=100)])[-2:] == ['14.67','2.00']
assert view_summary([full, dict(full,main_parts_n=199)])[-6:] == ['-'] * 4 + expected[-2:]
assert view_summary([full, dict(full,sim_ticks=201)])[-6:] == expected[:4] + ['-'] * 2
passes = dict(full, before_parts_n=200, pass43840_n=0, pass43840_ms=0,
              pass48400_n=200, pass48400_ms=150, pass44fc0_n=50, pass44fc0_ms=30)
assert pass_summary([passes])[-8:] == ['1.00','0.00','0.75','0.15','0.10',0,200,50]
assert pass_summary([passes,dict(passes,frames=100)])[-8:] == ['1.33','0.00','1.00','0.20','0.13',0,400,100]
assert pass_summary([full]) is None
for bad in (dict(before_parts_n=199), dict(pass43840_ms=1), dict(pass44fc0_n=201),
            dict(pass48400_ms=171), dict(skipped=1), dict(truncated=1)):
    assert pass_summary([passes,dict(passes,**bad)]) is None
assert pass_summary([dict(passes,pass48400_ms=170.001)])[-4] == '0.00'
shadow = dict(passes, shadow_parts_n=200, shadow_prepare_ms=30, shadow_draw_ms=118,
              shadow_finish_ms=2, shadow_lists_n=200, shadow_input=1000, shadow_output=1300)
assert shadow_summary([shadow])[-6:] == ['0.75','0.15','0.59','0.01','5.0','6.5']
half = dict(shadow, shadow_parts_n=100, pass48400_n=100, shadow_lists_n=100, frames=100)
assert shadow_summary([shadow,half])[-6:] == ['1.00','0.20','0.79','0.01','6.7','8.7']
assert shadow_summary([dict(shadow, shadow_lists_n=199)])[-3:] == ['0.01','-','-']
assert shadow_summary([passes]) is None
for bad in (dict(shadow_parts_n=199), dict(pass48400_n=0), dict(shadow_draw_ms=117),
            dict(shadow_finish_ms=-1), dict(skipped=1), dict(truncated=1)):
    assert shadow_summary([shadow,dict(shadow,**bad)]) is None
assert shadow_summary([dict(shadow,shadow_draw_ms=118.002)]) is not None
assert shadow_summary([dict(shadow, main_before_draw_ms=120)]) is None
logged = parts + ' ' + ' '.join(f'{k}={v}' for k,v in shadow.items() if k not in r)
assert shadow_summary(latest([sample,cpu,camera,logged]))[-6:] == shadow_summary([shadow])[-6:]
print('Battle report OK')
