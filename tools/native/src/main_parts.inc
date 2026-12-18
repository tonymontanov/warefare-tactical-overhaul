/* +43FE0 loads the transform owner for each object. At this single
 * call site the entire getter is mov eax,[ecx+8] / ret. Inline its
 * original load, preserving ECX, flags and the following x87 sequence. */
static int main_owner_load(char *base)
{
    static const unsigned char code[]={0x8B,0xCE,0xE8,0xE1,0x5A,0xFC,0xFF,0x8B,0x10};
    static const unsigned char load[]={0x8B,0x41,0x08,0xC3};
    char *site=base+0x440AA;
    DWORD old;
    if (!readable(site-2,sizeof code) || memcmp(site-2,code,sizeof code) ||
        !readable(base+0x9B90,sizeof load) || memcmp(base+0x9B90,load,sizeof load) ||
        !VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(site,load,3);
    memset(site+3,0x90,2);
    VirtualProtect(site,5,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    return 1;
}

/* Only the detailed benchmark measures the three World2 MainDraw paths.
 * Their inclusive times contain the existing stream samples. */
typedef void (__attribute__((fastcall)) *MainThree)(void *,int,unsigned,unsigned,unsigned);
typedef void (__attribute__((fastcall)) *MainFour)(void *,int,unsigned,unsigned,unsigned,unsigned);
static MainThree main_objects_fn, main_aux_fn;
static MainFour main_batch_fn;
static LONGLONG main_elapsed[3];
static volatile LONG main_owner;

static LONGLONG main_clock(void)
{
    return main_owner && main_owner==(LONG)GetCurrentThreadId() ? stream_time() : 0;
}

static void __attribute__((fastcall)) main_objects(void *self,int unused,unsigned a,unsigned b,unsigned c)
{
    LONGLONG start=main_clock();
    main_objects_fn(self,0,a,b,c);
    if (start) main_elapsed[0]+=stream_time()-start;
}

static void __attribute__((fastcall)) main_batches(void *self,int unused,unsigned a,unsigned b,unsigned c,unsigned d)
{
    LONGLONG start=main_clock();
    main_batch_fn(self,0,a,b,c,d);
    if (start) main_elapsed[1]+=stream_time()-start;
}

static void __attribute__((fastcall)) main_aux(void *self,int unused,unsigned a,unsigned b,unsigned c)
{
    LONGLONG start=main_clock();
    main_aux_fn(self,0,a,b,c);
    if (start) main_elapsed[2]+=stream_time()-start;
}

static int main_parts_attach(char *base)
{
    static const struct { unsigned site,target; void *hook; } calls[]={
        {0x4ADB5,0x43FE0,main_objects},{0x4AE01,0x43FE0,main_objects},
        {0x4AE5B,0x43FE0,main_objects},{0x4AEBD,0x43FE0,main_objects},
        {0x4AED7,0x43FE0,main_objects},{0x4AE50,0x538B0,main_aux},
        {0x4AE6B,0x538B0,main_aux},{0x4ADF0,0x552E0,main_batches},
        {0x4AE31,0x552E0,main_batches},{0x4AE9A,0x552E0,main_batches},
        {0x4AEAC,0x552E0,main_batches}
    };
    char *start=base+0x4ADB5;
    unsigned i,n=sizeof calls/sizeof calls[0],size=0x4AEDC-0x4ADB5,delta;
    DWORD old;
    if (main_objects_fn || !readable(start,size)) return 0;
    for (i=0;i<n;++i) {
        char *p=base+calls[i].site;
        memcpy(&delta,p+1,4);
        if ((unsigned char)*p!=0xe8 || calls[i].site+5+delta!=calls[i].target) return 0;
    }
    if (!VirtualProtect(start,size,PAGE_EXECUTE_READWRITE,&old)) return 0;
    main_objects_fn=(MainThree)(base+0x43FE0);
    main_batch_fn=(MainFour)(base+0x552E0);
    main_aux_fn=(MainThree)(base+0x538B0);
    for (i=0;i<n;++i) {
        char *p=base+calls[i].site;
        delta=(unsigned)calls[i].hook-(unsigned)(p+5);
        memcpy(p+1,&delta,4);
    }
    VirtualProtect(start,size,old,&old);
    FlushInstructionCache(GetCurrentProcess(),start,size);
    return 1;
}
