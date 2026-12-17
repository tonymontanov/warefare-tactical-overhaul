/* World2 +552E0 has five callers. Sample +43FB7 or the four calls in MainDraw.
 * Mark the final Lock, first Unlock and DrawIndexedPrimitive boundaries.
 * No global D3D vtable changes. */
typedef HRESULT (WINAPI *StreamLock)(void *,unsigned,unsigned,void **,unsigned);
typedef HRESULT (WINAPI *StreamUnlock)(void *);
typedef HRESULT (WINAPI *StreamDraw)(void *,unsigned,int,unsigned,unsigned,unsigned,unsigned);
typedef void *(*StreamCopy)(void *,const void *,unsigned);
typedef void *(__attribute__((fastcall)) *StreamMatrix)(void *,int);
typedef unsigned (__attribute__((fastcall)) *StreamSetup)(void *,int,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
static StreamCopy stream_copy_fn;
static StreamMatrix stream_matrix_fn;
static StreamSetup stream_setup_fn;
static volatile LONG stream_owner;
static struct {
    int phase, invalid;
    unsigned batches, meshes, bytes, triangles, vertices, matrices, checked;
    LONGLONG start, last, fill, copy, pack, submit, draw, setup;
} stream;

static int stream_active(void)
{
    return stream_owner && stream_owner==(LONG)GetCurrentThreadId();
}

static LONGLONG stream_time(void)
{
    LARGE_INTEGER t;
    if (!QueryPerformanceCounter(&t) || t.QuadPart<stream.last) {
        stream.invalid=1;
        return stream.last;
    }
    return stream.last=t.QuadPart;
}

static unsigned __attribute__((fastcall)) stream_setup(void *self,int unused,unsigned a,unsigned b,
    unsigned c,unsigned d,unsigned e,unsigned f,unsigned g)
{
    int measure=stream_active();
    LONGLONG start=measure ? stream_time() : 0;
    unsigned result=stream_setup_fn(self,0,a,b,c,d,e,f,g);
    if (measure) stream.setup+=stream_time()-start;
    return result;
}

static HRESULT WINAPI stream_lock(void *buffer,unsigned offset,unsigned size,void **data,unsigned flags)
{
    HRESULT hr=((StreamLock)(*(void ***)buffer)[11])(buffer,offset,size,data,flags);
    if (stream_active()) {
        if (stream.phase || FAILED(hr)) stream.invalid=1;
        stream.start=stream_time();
        stream.phase=1;
    }
    return hr;
}

static void *stream_copy(void *dst,const void *src,unsigned n)
{
    int measure=stream_active();
    LONGLONG start=measure ? stream_time() : 0;
    void *result=stream_copy_fn(dst,src,n);
    if (measure) {
        if (stream.phase!=1) stream.invalid=1;
        stream.copy+=stream_time()-start;
        stream.bytes+=n;
        ++stream.meshes;
    }
    return result;
}

static void *__attribute__((fastcall)) stream_matrix(void *obj,int unused)
{
    if (stream_active()) {
        LONGLONG begin=stream.last;
        if (stream.phase!=1) stream.invalid=1;
        stream.pack+=stream_time()-begin;
        ++stream.matrices;
    }
    return stream_matrix_fn(obj,0);
}

static HRESULT WINAPI stream_unlock(void *buffer)
{
    if (stream_active()) {
        if (stream.phase!=1) stream.invalid=1;
        stream.fill+=stream_time()-stream.start;
        stream.phase=2;
    }
    return ((StreamUnlock)(*(void ***)buffer)[12])(buffer);
}

static HRESULT WINAPI stream_draw(void *dev,unsigned mode,int base,unsigned first,unsigned count,
                                  unsigned index,unsigned primitives)
{
    int measure=stream_active();
    LONGLONG start=0;
    HRESULT hr;
    if (measure) {
        LONGLONG begin=stream.last;
        if (stream.phase!=2) stream.invalid=1;
        start=stream_time();
        stream.submit+=start-begin;
    }
    hr=((StreamDraw)(*(void ***)dev)[82])(dev,mode,base,first,count,index,primitives);
    if (measure) {
        stream.draw+=stream_time()-start;
        if (FAILED(hr)) stream.invalid=1;
        ++stream.batches;
        stream.vertices+=count;
        stream.triangles+=primitives;
        stream.phase=0;
    }
    return hr;
}

static void stream_report(const char *scope,double ms,LONGLONG total)
{
    if (!stream_copy_fn || !total) return;
    if (stream.invalid || stream.phase || stream.meshes!=stream.matrices ||
        stream.fill<stream.copy+stream.pack || total<stream.setup+stream.fill+stream.submit+stream.draw) {
        wto_logf("%s_stream: invalid=1",scope);
        return;
    }
    wto_logf("%s_stream: batches=%u meshes=%u bytes=%u vertices=%u triangles=%u total_ms=%.4f setup_ms=%.4f fill_ms=%.4f copy_ms=%.4f pack_ms=%.4f submit_ms=%.4f draw_ms=%.4f checked=%u",
        scope,stream.batches,stream.meshes,stream.bytes,stream.vertices,stream.triangles,total*ms,
        stream.setup*ms,stream.fill*ms,stream.copy*ms,stream.pack*ms,stream.submit*ms,stream.draw*ms,stream.checked);
}

static int stream_attach(char *base)
{
    static const struct { unsigned site,len; unsigned char bytes[8]; void *hook; } points[]={
        {0x5538D,5,{0xe8,0x4e,0xe9,0xff,0xff},stream_setup},
        {0x555FF,5,{0x8b,0x41,0x2c,0xff,0xd0},stream_lock},
        {0x5562E,5,{0x8b,0x42,0x30,0xff,0xd0},stream_unlock},
        {0x55690,8,{0x8b,0x81,0x48,1,0,0,0xff,0xd0},stream_draw},
        {0x55803,5,{0x8b,0x41,0x2c,0xff,0xd0},stream_lock},
        {0x55834,5,{0xe8,0x3f,0xaa,2,0},stream_copy},
        {0x55917,5,{0xe8,0xf4,0x17,0xfc,0xff},stream_matrix}
    };
    unsigned i,n=sizeof points/sizeof points[0],size=0x5591C-0x5538D;
    char *start=base+0x5538D;
    DWORD old;
    if (stream_copy_fn || !readable(start,size)) return 0;
    for (i=0;i<n;++i)
        if (memcmp(base+points[i].site,points[i].bytes,points[i].len)) return 0;
    if (!VirtualProtect(start,size,PAGE_EXECUTE_READWRITE,&old)) return 0;
    stream_setup_fn=(StreamSetup)(base+0x53CE0);
    stream_copy_fn=(StreamCopy)(base+0x80278);
    stream_matrix_fn=(StreamMatrix)(base+0x17110);
    for (i=0;i<n;++i) {
        char *p=base+points[i].site;
        unsigned delta=(unsigned)points[i].hook-(unsigned)(p+5);
        p[0]=(char)0xe8;
        memcpy(p+1,&delta,4);
        if (points[i].len>5) memset(p+5,0x90,points[i].len-5);
    }
    VirtualProtect(start,size,old,&old);
    FlushInstructionCache(GetCurrentProcess(),start,size);
    return 1;
}
