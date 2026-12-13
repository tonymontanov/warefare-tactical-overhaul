#include <windows.h>
#include <stdio.h>
#include <assert.h>
#define wto_logf(...) ((void)0)
#include "frame_gaps.inc"
int main(void)
{
    FrameGaps g = {0};
    frame_gap_reset();
    frame_gap_record(&g,100,110,1,1000,0);
    frame_gap_record(&g,112,120,1,1000,0);
    frame_gap_record(&g,150,151,0,1000,128);
    frame_gap_record(&g,171,172,0,1000,160);
    frame_gap_record(&g,180,185,1,1000,0);
    assert(g.scene_n == 1 && g.pre_scene_ms == 8 && g.scene_to_present_ms == 22);
    assert(g.before_step == 1 && g.to_step_ms == 8);
    assert(g.before_present == 1 && g.to_present_ms == 30);
    assert(g.between_steps == 1 && g.steps_ms == 2);
    assert(g.between_presents == 1 && g.presents_ms == 20);
    frame_previous.tid++;
    frame_gap_record(&g,190,195,0,1000,187);
    frame_gap_record(&g,191,210,1,1000,0);
    frame_gap_record(&g,2800,2830,0,1000,2500);
    assert(g.skipped == 3 && g.before_present == 1 && g.before_step == 1);
    frame_gap_reset();
    frame_gap_record(&g,2835,2840,1,1000,0);
    assert(g.before_step == 1);
    frame_gap_record(&g,2860,2861,0,1000,2839);
    frame_gap_record(&g,2870,2880,1,1000,0);
    frame_gap_record(&g,2890,2891,0,1000,2892);
    frame_gap_record(&g,2900,2910,1,1000,0);
    frame_gap_record(&g,2920,2921,0,1000,0);
    assert(g.before_present == 4 && g.scene_n == 1 && g.to_present_ms == 70);
    frame_gap_log(&g,1,10);
    puts("Frame gaps OK");
    return 0;
}
