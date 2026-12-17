/* Exercise exact copies of arbitrary float bit patterns, including signed
 * zeros and NaN payloads. Validate x87 call order and untouched guards. */
static unsigned draw_n, draw_order[24];

static unsigned __attribute__((fastcall)) draw_corner(void *self,int unused,unsigned *out,unsigned k)
{
    assert(draw_n<24 && k<8);
    draw_order[draw_n++]=k;
    memcpy(out,(unsigned *)self+3*k,12);
    return (unsigned)out;
}

static int main_stream_calls;
static void __attribute__((fastcall)) draw_probe(void *self,int unused,void *first,void *second)
{
    assert(self==gap_line && !first && second==&frame_arg);
    ++main_stream_calls;
    if (stream_active()) stream_setup(self,0,1,2,3,4,5,6,7);
    ++now;
}

static void test_main_stream(void)
{
    int i;
    LONGLONG before=now;
    perf_scene_owner=GetCurrentThreadId();
    perf_frequency=1000;
    perf_timeline.start=1;
    perf_timeline.marks=1;
    now=2;
    scene_draw_original=draw_probe;
    stream_setup_fn=test_setup;
    for (i=0;i<20;++i) {
        perf_timeline.main_marks=1;
        last[0]=0;
        if (i==1) stream_copy_fn=test_copy;
        if (i==19) stream_owner=perf_scene_owner;
        scene_draw(gap_line,0,NULL,&frame_arg);
        if (i==1 || i==18) {
            assert(strstr(last,"main_stream: batches=0") && strstr(last,"setup_ms=2.0000"));
        } else assert(!last[0]);
        if (i==19) assert(stream.invalid && stream_active());
        else assert(!stream_owner);
    }
    assert(main_stream_calls==20);
    stream_owner=perf_scene_owner=perf_frequency=0;
    scene_draw_original=NULL;
    stream_setup_fn=NULL;
    stream_copy_fn=NULL;
    memset(&stream,0,sizeof stream);
    memset(&perf_timeline,0,sizeof perf_timeline);
    now=before;
}

static void test_draw_perf(void)
{
    static const unsigned first[]={0,1,2,4,3,7,5,6};
    unsigned xyz[24], actual[74], i,j,seed=11;
    CornerFn saved=shadow_corner;
    assert(!box_check && !box_failed);
    shadow_corner=draw_corner;
    for (j=0;j<512;++j) {
        for (i=0;i<24;++i) xyz[i]=seed=seed*1664525u+1013904223u;
        xyz[j%24]=j&1 ? 0x80000000u : 0x7FC0BEEFu;
        actual[0]=actual[73]=seed;
        draw_n=0;
        shadow_edges(xyz,actual+1);
        assert(draw_n==8 && !memcmp(draw_order,first,sizeof first));
        assert(actual[0]==seed && actual[73]==seed);
        for (i=0;i<24;++i) assert(!memcmp(actual+1+3*i,xyz+3*edge_order[i],12));
    }
    shadow_corner=saved;
    test_main_stream();
}
