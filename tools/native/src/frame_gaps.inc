/* Accessed only inside the same gate as the step and Present timers.
 * Never subtract timestamps from overlapping calls or different threads. */
typedef struct {
    int before_present, before_step, between_steps, between_presents, skipped;
    double to_present_ms, to_step_ms, steps_ms, presents_ms;
    int scene_n;
    double pre_scene_ms, scene_to_present_ms;
    int scene_parts_n;
    double scene_start_ms, scene_main_ms, scene_layers_ms, scene_end_ms;
} FrameGaps;
typedef struct {
    LONGLONG start, main_pass, layers, finish;
    int marks;
} SceneTimeline;
static struct { DWORD tid; LONGLONG end; int step; } frame_previous;

static void frame_gap_reset(void)
{
    frame_previous.tid = 0;
}

static void frame_gap_record(FrameGaps *g, LONGLONG begin, LONGLONG end, int step,
                             LONGLONG hz, const SceneTimeline *timeline)
{
    DWORD tid = GetCurrentThreadId();
    LONGLONG scene = timeline ? timeline->start : 0;
    if (frame_previous.tid) {
        LONGLONG dt = begin - frame_previous.end;
        if (tid != frame_previous.tid || dt < 0 || hz <= 0 || dt > 2 * hz) {
            ++g->skipped;
        } else {
            double ms = 1000.0 * dt / hz;
            if (step && frame_previous.step) {
                ++g->between_steps;
                g->steps_ms += ms;
            } else if (step) {
                ++g->before_step;
                g->to_step_ms += ms;
            } else if (frame_previous.step) {
                ++g->before_present;
                g->to_present_ms += ms;
                /* Only split a complete step -> World2 -> Present interval.
                 * The scene time includes any waits before the window swap. */
                if (scene && frame_previous.end <= scene && scene <= begin) {
                    ++g->scene_n;
                    g->pre_scene_ms += 1000.0 * (scene - frame_previous.end) / hz;
                    g->scene_to_present_ms += 1000.0 * (begin - scene) / hz;
                    if (timeline->marks == 3 && scene <= timeline->main_pass &&
                        timeline->main_pass <= timeline->layers &&
                        timeline->layers <= timeline->finish && timeline->finish <= begin) {
                        ++g->scene_parts_n;
                        g->scene_start_ms += 1000.0 * (timeline->main_pass - scene) / hz;
                        g->scene_main_ms += 1000.0 * (timeline->layers - timeline->main_pass) / hz;
                        g->scene_layers_ms += 1000.0 * (timeline->finish - timeline->layers) / hz;
                        g->scene_end_ms += 1000.0 * (begin - timeline->finish) / hz;
                    }
                }
            } else {
                ++g->between_presents;
                g->presents_ms += ms;
            }
        }
    }
    frame_previous.tid = tid;
    frame_previous.end = end;
    frame_previous.step = step;
}

static void frame_gap_log(FrameGaps *g, int map, double seconds)
{
    wto_logf("gaps: map=%d game_s=%.1f to_present_n=%d to_present_ms=%.3f to_step_n=%d to_step_ms=%.3f"
             " between_steps_n=%d between_steps_ms=%.3f between_presents_n=%d between_presents_ms=%.3f skipped=%d"
             " scene_n=%d pre_scene_ms=%.3f scene_to_present_ms=%.3f"
             " scene_parts_n=%d scene_start_ms=%.3f scene_main_ms=%.3f scene_layers_ms=%.3f scene_end_ms=%.3f",
             map, seconds, g->before_present, g->to_present_ms, g->before_step, g->to_step_ms,
             g->between_steps, g->steps_ms, g->between_presents, g->presents_ms, g->skipped,
             g->scene_n, g->pre_scene_ms, g->scene_to_present_ms,
             g->scene_parts_n, g->scene_start_ms, g->scene_main_ms, g->scene_layers_ms, g->scene_end_ms);
}
