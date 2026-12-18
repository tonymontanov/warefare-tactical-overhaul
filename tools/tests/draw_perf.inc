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

static void test_clip_store(void)
{
    ClipSet set, before;
    unsigned box[16], view[54], n, i;
    ClipPoints points;
    memset(&set,0x55,sizeof set);
    set.next=0;
    for (i=0;i<16;++i) box[i]=0x80000000u+i;
    for (i=0;i<54;++i) view[i]=0x7FC00000u+i;
    for (n=0;n<=CLIP_LIMIT+1;++n) {
        ClipEntry *entry=&set.entries[set.next];
        points.count=n;
        memset(points.xyz, n, sizeof points.xyz);
        before=set;
        if (n>CLIP_LIMIT) {
            assert(!clip_store(&set,63,box,(char *)view,&points));
            assert(!memcmp(&before,&set,sizeof set));
            continue;
        }
        assert(clip_store(&set,63,box,(char *)view,&points));
        assert(set.next==(before.next^1) && entry->control==63);
        assert(!memcmp(&set.entries[set.next],&before.entries[set.next],sizeof *entry));
        assert(!memcmp(entry->box,box,64) && !memcmp(entry->planes,view,96));
        assert(!memcmp(entry->corners,view+30,96));
        assert(entry->points.count==n && !memcmp(entry->points.xyz,points.xyz,n*12));
        assert(!memcmp(entry->points.xyz+n,before.entries[before.next].points.xyz+n,
                       (CLIP_LIMIT-n)*12));
    }
}

/* Every unroll boundary and remainder through the largest checked mesh.
 * Exercise unaligned input/output and 32-bit wrap in the unmasked OR. */
static void test_mesh_indices(void)
{
    static unsigned src[4100], dest[2054];
    unsigned i,n;
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) return;
    for (i=0;i<4100;i++) src[i]=i*0x9E3779B9u;
    for (n=0;n<=2048;n++) {
        const unsigned *in=src+(n&3);
        unsigned *start=dest+1+((n>>2)&3), *end=start;
        unsigned base=0xFFFF0001u+n;
        start[-1]=start[n]=0x12345678;
        assert(pack_indices(in,&end,n,base)==in+n*2);
        assert(end==start+n && start[-1]==0x12345678 && start[n]==0x12345678);
        for (i=0;i<n;++i)
            assert(start[i]==((in[2*i]+base)|((in[2*i+1]+base)<<16)));
    }
}

static void test_draw_perf(void)
{
    static const unsigned first[]={0,1,2,4,3,7,5,6};
    unsigned xyz[24], actual[74], i,j,seed=11;
#ifdef WTO_CPP
    unsigned repeated[74];
#endif
    CornerFn saved=shadow_corner;
    assert(!box_check && !box_failed);
    shadow_corner=draw_corner;
    for (j=0;j<512;++j) {
        for (i=0;i<24;++i) xyz[i]=seed=seed*1664525u+1013904223u;
        xyz[j%24]=j&1 ? 0x80000000u : 0x7FC0BEEFu;
        actual[0]=actual[73]=seed;
#ifdef WTO_CPP
        /* Poison the duplicate slots. Only the eight computed points may
         * be read, even when the destination is not aligned to 16 bytes. */
        for (i=0;i<24;i++) {
            unsigned k=edge_order[i], n=3*i+1;
            if (i==0 || i==1 || i==3 || i==5 || i==6 || i==11 || i==12 || i==18)
                memcpy(repeated+n,xyz+3*k,12);
            else memset(repeated+n,0x55,12);
        }
        repeated[0]=repeated[73]=seed;
        shadow_repeat_points(repeated+1);
#endif
        draw_n=0;
        shadow_edges(xyz,actual+1);
        assert(draw_n==8 && !memcmp(draw_order,first,sizeof first));
        assert(actual[0]==seed && actual[73]==seed);
#ifdef WTO_CPP
        assert(!memcmp(repeated,actual,sizeof repeated));
#endif
        for (i=0;i<24;++i) assert(!memcmp(actual+1+3*i,xyz+3*edge_order[i],12));
    }
    shadow_corner=saved;
    test_mesh_indices();
    test_clip_store();
    test_main_stream();
}
