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

static void test_active_perf(void)
{
    static unsigned tables[(0xCAAB8-0xC9760)/4+9];
    unsigned before_world=walk_world, before_logic=mock_logic;
    unsigned callbacks[4], fields[6]={0,0,2,0,4,5}, *ray[7]={0};
    unsigned obj[103]={0}, part[4]={0};
    unsigned i,k,positive=0;
    walk_world=(unsigned)tables-0xC9760;
    mock_logic=(unsigned)callbacks-0x31D9D8;
    obj[9]=(unsigned)part;
    part[0]=walk_world+0xCAAB8;
    tables[(0xCAAB8-0xC9760)/4+8]=walk_world+0x1D620;
    for (i=0;i<2048;++i) {
        unsigned *vt=tables+((i&1) ? (0xC9CC0-0xC9760)/4 : 0);
        k=(i&2) ? 3 : 0;
        callbacks[k]=mock_logic+(k ? 0xE1B60 : 0xE1A60)+(i&4);
        fields[0]=(unsigned)&callbacks[k];
        ray[6]=(i&8) ? NULL : fields;
        vt[37]=walk_world+0x15320+(i&16);
        vt[41]=walk_world+0x17130+(i&32);
        obj[0]=(unsigned)vt+(i&64);
        obj[90]=(i&128) ? 32 : 0;
        obj[102]=(i>>8);
        assert(walk_excluded(obj,ray)==active_filter_reference(obj,ray));
        positive+=walk_excluded(obj,ray);
    }
    assert(positive==10);
    walk_world=before_world;
    mock_logic=before_logic;
}
