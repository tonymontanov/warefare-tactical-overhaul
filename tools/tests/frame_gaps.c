#include <windows.h>
#include <stdio.h>
#include <assert.h>
#define wto_logf(...) ((void)0)
#include "frame_gaps.inc"
int main(void)
{
    FrameGaps g = {0};
    SceneTimeline s = {128,130,140,146,3};
    frame_gap_reset();
    frame_gap_record(&g,100,110,1,1000,0);
    frame_gap_record(&g,112,120,1,1000,0);
    frame_gap_record(&g,150,151,0,1000,&s);
    s.start = 160;
    frame_gap_record(&g,171,172,0,1000,&s);
    assert(g.scene_parts_n == 1 && g.scene_start_ms == 2 && g.scene_main_ms == 10);
    assert(g.scene_layers_ms == 6 && g.scene_end_ms == 4);
    frame_gap_record(&g,180,185,1,1000,0);
    assert(g.scene_n == 1 && g.pre_scene_ms == 8 && g.scene_to_present_ms == 22);
    assert(g.before_step == 1 && g.to_step_ms == 8);
    assert(g.before_present == 1 && g.to_present_ms == 30);
    assert(g.between_steps == 1 && g.steps_ms == 2);
    assert(g.between_presents == 1 && g.presents_ms == 20);
    frame_previous.tid++;
    s.start = 187;
    frame_gap_record(&g,190,195,0,1000,&s);
    frame_gap_record(&g,191,210,1,1000,0);
    s.start = 2500;
    frame_gap_record(&g,2800,2830,0,1000,&s);
    assert(g.skipped == 3 && g.before_present == 1 && g.before_step == 1);
    frame_gap_reset();
    frame_gap_record(&g,2835,2840,1,1000,0);
    assert(g.before_step == 1);
    s.start = 2839;
    frame_gap_record(&g,2860,2861,0,1000,&s);
    frame_gap_record(&g,2870,2880,1,1000,0);
    s.start = 2892;
    frame_gap_record(&g,2890,2891,0,1000,&s);
    frame_gap_record(&g,2900,2910,1,1000,0);
    frame_gap_record(&g,2920,2921,0,1000,0);
    assert(g.before_present == 4 && g.scene_n == 1 && g.to_present_ms == 70);
    frame_gap_record(&g,2930,2940,1,1000,0);
    s.start = 2941;
    s.main_pass = 2945;
    s.layers = 2943;
    s.finish = 2947;
    frame_gap_record(&g,2950,2951,0,1000,&s);
    assert(g.scene_n == 2 && g.scene_parts_n == 1);
    frame_gap_record(&g,2960,2970,1,1000,0);
    s.start = 2971;
    s.main_pass = 2972;
    s.layers = 2973;
    s.finish = 2974;
    s.marks = 2;
    frame_gap_record(&g,2980,2981,0,1000,&s);
    assert(g.scene_n == 3 && g.scene_parts_n == 1 && g.scene_main_ms == 10);
    frame_gap_log(&g,1,10);
    puts("Frame gaps OK");
    return 0;
}
