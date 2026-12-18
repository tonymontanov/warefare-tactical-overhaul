/* Compare the hot rejection path with the original filter-first order.
 * The table offsets share the same synthetic module as the engine uses. */
static int active_filter_reference(unsigned *obj,void *ray)
{
    unsigned *fields=((unsigned **)ray)[6], *vt, *part;
    unsigned filter,logic=(unsigned)logic_addr(0x10000000),type;
    if (!fields) return 0;
    filter=*fields-logic;
    if (filter!=0x31D9D8 && filter!=0x31D9E4) return 0;
    type=*obj-walk_world;
    if (type!=0xC9760 && type!=0xC9CC0) return 0;
    vt=(unsigned *)*obj;
    if (vt[0xA4/4]!=walk_world+0x17130 ||
        !walk_match(filter,vt[0x94/4]-walk_world,fields,obj)) return 0;
    part=(unsigned *)obj[9];
    return part && !part[3] && *part==walk_world+0xCAAB8 &&
           (*(unsigned **)part)[8]==walk_world+0x1D620 &&
           **(unsigned **)fields==logic+(filter==0x31D9D8 ? 0xE1A60 : 0xE1B60);
}

static void test_inverse_store(void)
{
#ifdef WTO_CPP
    static const unsigned cases[]={0,0x80000000u,1,0x7f7fffff,0x7f800000,
                                    0xff800000,0x7fc00123,0xff800001};
    InverseEntry plain, packed;
    unsigned src[18],i,j;
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) return;
    for (i=0;i<32;++i) for (j=0;j<sizeof cases/sizeof cases[0];++j) {
        memset(&plain,0,sizeof plain);
        memset(src,0,sizeof src);
        if (i<16) plain.input[i]=cases[j];
        else src[1+i-16]=cases[j];
        packed=plain;
        inverse_store(&plain,src+1,63);
        inverse_store_sse2(&packed,src+1,63);
        assert(!memcmp(&plain,&packed,sizeof plain));
        assert(packed.control==(j<4 ? 63u : 0u));
    }
#endif
}

static void test_active_perf(void)
{
    static unsigned tables[(0xCAAB8-0xC9760)/4+9];
    unsigned before_world=walk_world, before_logic=mock_logic, before_walk_logic=walk_logic;
    unsigned callbacks[4], fields[6]={0,0,2,0,4,5}, *ray[7]={0};
    unsigned obj[103]={0}, part[4]={0};
    unsigned i,k,positive=0;
    test_inverse_store();
    walk_world=(unsigned)tables-0xC9760;
    walk_logic=mock_logic=(unsigned)callbacks-0x31D9D8;
    for (i=0;i<32768;++i) {
        unsigned *vt=tables+((i&1) ? (0xC9CC0-0xC9760)/4 : 0);
        k=(i&2) ? 3 : 0;
        callbacks[k]=mock_logic+(k ? 0xE1B60 : 0xE1A60)+(i&4);
        fields[0]=(unsigned)&callbacks[k];
        ray[6]=(i&8) ? NULL : fields;
        vt[37]=walk_world+0x15320+(i&16);
        vt[41]=walk_world+0x17130+(i&32);
        obj[0]=(unsigned)vt+(i&64);
        obj[90]=(i&128) ? 32 : 0;
        obj[102]=(i>>8)&7;
        obj[9]=(i&2048) ? 0 : (unsigned)part;
        part[3]=i&4096;
        part[0]=walk_world+0xCAAB8+(i&8192);
        tables[(0xCAAB8-0xC9760)/4+8]=walk_world+0x1D620+(i&16384);
        assert(walk_excluded(obj,ray)==active_filter_reference(obj,ray));
        positive+=walk_excluded(obj,ray);
    }
    assert(positive==10);
    walk_world=before_world;
    mock_logic=before_logic;
    walk_logic=before_walk_logic;
}
