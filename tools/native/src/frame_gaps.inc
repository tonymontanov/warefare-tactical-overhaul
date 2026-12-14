/* Accessed only inside the same gate as the step and Present timers.
 * Never subtract timestamps from overlapping calls or different threads. */
typedef struct {
    int before_present, before_step, between_steps, between_presents, skipped;
    double to_present_ms, to_step_ms, steps_ms, presents_ms;
    int scene_n;
    double pre_scene_ms, scene_to_present_ms;
    int scene_parts_n;
    double scene_start_ms, scene_main_ms, scene_layers_ms, scene_end_ms;
    int main_parts_n;
    double main_prepare_ms, main_before_draw_ms, main_draw_ms, main_after_draw_ms;
    int before_parts_n, pass_n[3];
    double pass_ms[3];
    int shadow_parts_n, shadow_lists_n;
    double shadow_prepare_ms, shadow_draw_ms, shadow_finish_ms;
    double shadow_input, shadow_output;
} FrameGaps;
typedef struct {
    LONGLONG start, main_pass, layers, finish;
    int marks;
    int main_marks;
    LONGLONG prepared, draw_begin, draw_end;
    int pass_mask;
    LONGLONG pass_start[3], pass_end[3];
    void *shadow_owner;
    int shadow_valid, shadow_input, shadow_output;
    LONGLONG shadow_begin, shadow_end;
} SceneTimeline;
static struct { DWORD tid; LONGLONG end; int step; } frame_previous;

static void frame_gap_reset(void)
{
    frame_previous.tid = 0;
}

static void frame_main_record(FrameGaps *g, const SceneTimeline *t, LONGLONG hz)
{
    int i;
    LONGLONG last;
    if (t->main_marks != 3 || t->prepared < t->main_pass || t->draw_begin < t->prepared ||
        t->draw_end < t->draw_begin || t->layers < t->draw_end) return;
    ++g->main_parts_n;
    g->main_prepare_ms += 1000.0 * (t->prepared - t->main_pass) / hz;
    g->main_before_draw_ms += 1000.0 * (t->draw_begin - t->prepared) / hz;
    g->main_draw_ms += 1000.0 * (t->draw_end - t->draw_begin) / hz;
    g->main_after_draw_ms += 1000.0 * (t->layers - t->draw_end) / hz;
    /* Each branch is optional. Reject the entire subset on a bad timestamp. */
    if (t->pass_mask < 0) return;
    last = t->prepared;
    for (i = 0; i < 3; ++i) if (t->pass_mask & (1 << i)) {
        if (t->pass_start[i] < last || t->pass_end[i] < t->pass_start[i] ||
            t->pass_end[i] > t->draw_begin) return;
        last = t->pass_end[i];
    }
    ++g->before_parts_n;
    for (i = 0; i < 3; ++i) if (t->pass_mask & (1 << i)) {
        ++g->pass_n[i];
        g->pass_ms[i] += 1000.0 * (t->pass_end[i] - t->pass_start[i]) / hz;
    }
    if (!(t->pass_mask & 2) || t->shadow_valid != 1 || t->shadow_begin < t->pass_start[1] ||
        t->shadow_begin > t->shadow_end || t->shadow_end > t->pass_end[1]) return;
    ++g->shadow_parts_n;
    g->shadow_prepare_ms += 1000.0 * (t->shadow_begin - t->pass_start[1]) / hz;
    g->shadow_draw_ms += 1000.0 * (t->shadow_end - t->shadow_begin) / hz;
    g->shadow_finish_ms += 1000.0 * (t->pass_end[1] - t->shadow_end) / hz;
    if (t->shadow_input >= 0 && t->shadow_output >= 0) {
        ++g->shadow_lists_n;
        g->shadow_input += t->shadow_input;
        g->shadow_output += t->shadow_output;
    }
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
                        frame_main_record(g, timeline, hz);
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
             " scene_parts_n=%d scene_start_ms=%.3f scene_main_ms=%.3f scene_layers_ms=%.3f scene_end_ms=%.3f"
             " main_parts_n=%d main_prepare_ms=%.3f main_before_draw_ms=%.3f main_draw_ms=%.3f main_after_draw_ms=%.3f"
             " before_parts_n=%d pass43840_n=%d pass43840_ms=%.3f pass48400_n=%d pass48400_ms=%.3f"
             " pass44fc0_n=%d pass44fc0_ms=%.3f"
             " shadow_parts_n=%d shadow_prepare_ms=%.3f shadow_draw_ms=%.3f shadow_finish_ms=%.3f"
             " shadow_lists_n=%d shadow_input=%.0f shadow_output=%.0f",
             map, seconds, g->before_present, g->to_present_ms, g->before_step, g->to_step_ms,
             g->between_steps, g->steps_ms, g->between_presents, g->presents_ms, g->skipped,
             g->scene_n, g->pre_scene_ms, g->scene_to_present_ms,
             g->scene_parts_n, g->scene_start_ms, g->scene_main_ms, g->scene_layers_ms, g->scene_end_ms,
             g->main_parts_n, g->main_prepare_ms, g->main_before_draw_ms, g->main_draw_ms, g->main_after_draw_ms,
             g->before_parts_n, g->pass_n[0], g->pass_ms[0], g->pass_n[1], g->pass_ms[1],
             g->pass_n[2], g->pass_ms[2], g->shadow_parts_n, g->shadow_prepare_ms, g->shadow_draw_ms,
             g->shadow_finish_ms, g->shadow_lists_n, g->shadow_input, g->shadow_output);
}
