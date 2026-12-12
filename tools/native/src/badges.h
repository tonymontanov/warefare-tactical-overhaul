#ifndef WTO_HOVER_BADGES_H
#define WTO_HOVER_BADGES_H

#define CARD_ROOT "basis\\textures\\ui\\pictures\\tech_pic\\"
#define CARD_VERSION "wb1"
#define CARD_BASE 64

enum {
    BADGE_ARMOR = 1, BADGE_PACK = 2, BADGE_VIEW = 4, BADGE_SIGHT = 8,
    BADGE_MEDIC = 16, BADGE_RADIO = 32, BADGE_KIT = 64,
    BADGE_TEAM = 128, BADGE_LOADOUT = 256
};

/* Inspect the saved prototype, never the temporary options in the panel. */
static unsigned card_classify(const char *name, char base[CARD_BASE])
{
    char copy[DYN_NAME_MAX], *tag, *next, *from = NULL;
    int h=100, s=100, d=100, p=100, f=100, special=-1, medic=0;
    unsigned mask = 0;
    if (!name || !*name || strlen(name) >= sizeof copy) return 0;
    strcpy(copy, name);
    tag = strstr(copy, "__");
    if (tag) { *tag = 0; tag += 2; }
    if (!*copy || strlen(copy) >= CARD_BASE ||
        strspn(copy, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != strlen(copy)) return 0;
    strcpy(base, copy);
    for (; tag && *tag; tag = next) {
        int n;
        next = strstr(tag, "__");
        if (next) { *next = 0; next += 2; }
        n = atoi(tag+1);
        switch (*tag) {
        case 'h': h=n; break;
        case 's': s=n; break;
        case 'd': d=n; break;
        case 'p': p=n; break;
        case 'f': f=n; break;
        case 'a': if (n != 100) mask |= BADGE_PACK; break;
        case 'b': special=n; break;
        case 'x': medic=n; break;
        case 'e': case 'g': mask |= BADGE_KIT; break;
        case 'm': mask |= BADGE_TEAM; break;
        case 'r': from=tag+1; break;
        case 't':
            if (from) {
                char *to = tag+1;
                size_t len = strlen(to);
                if (len > 8 && !strncmp(to,"wto_",4) && !strcmp(to+len-4,"_opt")) {
                    mask |= BADGE_SIGHT;
                    to[len-4] = 0;
                    to += 4;
                }
                if (strcmp(from,to)) mask |= BADGE_LOADOUT;
                from = NULL;
            }
            break;
        }
    }
    if (medic) mask |= BADGE_MEDIC;
    else if (special == 2) mask |= BADGE_RADIO;
    else if (special > 0) mask |= BADGE_KIT;
    /* A medkit alone gives h110. */
    if (h != (medic ? 110 : 100)) mask |= BADGE_ARMOR;
    if (s != 100 || d != 100) mask |= BADGE_VIEW;
    if (p != 100) mask |= BADGE_SIGHT;
    if (f != 100) mask |= BADGE_LOADOUT;
    return mask;
}

/* Eight-pixel glyphs for the sides of the battlefield emblem. */
static const struct { unsigned rgb; unsigned char rows[8]; } card_symbols[] = {
    {0x70c7ff, {0x18,0x7e,0x7e,0x7e,0x7e,0x3c,0x3c,0x18}}, /* armour */
    {0xffce56, {0x3c,0x66,0xff,0xff,0x00,0xdb,0xdb,0xff}}, /* pack */
    {0x60edcf, {0x00,0x3c,0x66,0xdb,0xdb,0x66,0x3c,0x00}}, /* eye */
    {0xff9f65, {0x18,0x7e,0x42,0xdb,0xdb,0x42,0x7e,0x18}}, /* reticle */
    {0xff6969, {0x18,0x18,0x18,0xff,0xff,0x18,0x18,0x18}}, /* medic */
    {0xb7f674, {0x41,0x49,0x48,0x7e,0x42,0x7e,0x7e,0x7e}}, /* radio */
    {0xf6c0ff, {0x3c,0x66,0xff,0x7e,0x5a,0x7e,0x66,0x3c}}, /* special */
    {0xb7f674, {0x00,0x66,0x66,0x66,0x00,0x66,0xff,0xff}}, /* members */
    {0xffed96, {0x18,0x3c,0x66,0xc3,0x18,0x3c,0x66,0xc3}}, /* loadout */
};

/* Decode only the two actual stock formats: uncompressed and RLE BGRA. */
static int badge_read(FILE *fp, unsigned char *buf, int width, int height)
{
    int at=0, pixels=width*height;
    if (fread(buf,1,18,fp)!=18 || buf[0] || buf[1] || (buf[2]!=2 && buf[2]!=10) ||
        buf[12]!=width || buf[13] || buf[14]!=height || buf[15] ||
        buf[16]!=32 || buf[17]!=8) return 0;
    if (buf[2]==2) return fread(buf+18,4,pixels,fp)==(size_t)pixels;
    buf[2]=2;
    while (at<pixels) {
        int code=fgetc(fp), n=(code & 127)+1, i;
        unsigned char *dst=buf+18+4*at;
        if (code==EOF || n>pixels-at) return 0;
        if (code & 128) {
            if (fread(dst,1,4,fp)!=4) return 0;
            for (i=1;i<n;i++) memcpy(dst+4*i,dst,4);
        } else if (fread(dst,4,n,fp)!=(size_t)n) return 0;
        at += n;
    }
    return 1;
}

/* Cache identity is derived from the exact decorated bytes. The engine is
 * given just "wb1\h<10 hex digits>" (fits the 15-byte inline STLport string).
 * No user-supplied path can become an output file. Never overwrite a file. */
static void badge_key(const unsigned char *buf, int bytes, char out[16])
{
    unsigned char hash[16];
    static const char digits[]="0123456789abcdef";
    md5_ctx md;
    int i;
    md5_init(&md);
    md5_update(&md,buf,bytes);
    md5_final(&md,hash);
    strcpy(out,CARD_VERSION "\\h");
    for (i=0;i<10;i++) out[5+i]=digits[(hash[i/2] >> ((i%2)?0:4)) & 15];
    out[15]=0;
}

static int badge_store(const unsigned char *buf, int bytes, const char *out, const char *suffix)
{
    HANDLE h;
    DWORD done=0, attrs;
    char path[128];
    int i, ok;
    attrs=GetFileAttributesA(CARD_ROOT CARD_VERSION);
    if (attrs==INVALID_FILE_ATTRIBUTES) {
        if (!CreateDirectoryA(CARD_ROOT CARD_VERSION,NULL)) return 0;
    } else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    sprintf(path,CARD_ROOT "%s%s.tga",out,suffix);
    h=CreateFileA(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h!=INVALID_HANDLE_VALUE) {
        ok=WriteFile(h,buf,bytes,&done,NULL) && done==(DWORD)bytes;
        CloseHandle(h);
        return ok;
    }
    if (GetLastError()!=ERROR_FILE_EXISTS) return 0;
    /* A previous run may already have populated the cache. Reject conflicting
     * content or truncated files, including a prior interrupted write. */
    attrs=GetFileAttributesA(path);
    if (attrs==INVALID_FILE_ATTRIBUTES || (attrs & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return 0;
    {
        unsigned char block[1024];
        FILE *fp=fopen(path,"rb");
        if (!fp) return 0;
        for (i=0;i<bytes;i+=sizeof block) {
            size_t n=bytes-i;
            if (n>sizeof block) n=sizeof block;
            if (fread(block,1,n,fp)!=n || memcmp(block,buf+i,n)!=0) { fclose(fp); return 0; }
        }
        ok=fgetc(fp)==EOF && !ferror(fp);
        fclose(fp);
    }
    return ok;
}

#define HOVER_PREFIX "UnitTypeIcon\\"
#define HOVER_SIDE 60
#define HOVER_BYTES (18 + 4*HOVER_SIDE*HOVER_SIDE)
static const char *const hover_suffix[]={"","_preselected","_selected"};

/* Use one crop and scale for the three states. A 34x52 box leaves a
 * transparent 3px gutter at both sides and 8px for the health bar.
 * The TGA rows start at the bottom. Average in premultiplied alpha. */
static int hover_fit(unsigned char *buf)
{
    unsigned char src[60*60*4];
    int i, x, y, l=60, r=0, b=60, t=0, w, h, dw, dh;
    for (i=0;i<3;i++) {
        unsigned char *p=buf+i*HOVER_BYTES+18;
        int visible=0;
        for (y=0;y<60;y++) for (x=0;x<60;x++) if (p[4*(60*y+x)+3]) {
            visible=1;
            if (x<l) l=x;
            if (x>=r) r=x+1;
            if (y<b) b=y;
            if (y>=t) t=y+1;
        }
        if (!visible) return 0;
    }
    dw=w=r-l;
    dh=h=t-b;
    if (w>34 || h>52) {
        if (w*52>=h*34) { dw=34; dh=(h*34+w/2)/w; }
        else { dh=52; dw=(w*52+h/2)/h; }
    }
    if (!dw || !dh) return 0;
    for (i=0;i<3;i++) {
        unsigned char *p=buf+i*HOVER_BYTES+18;
        memcpy(src,p,sizeof src);
        memset(p,0,sizeof src);
        for (y=0;y<dh;y++) for (x=0;x<dw;x++) {
            unsigned char *dst=p+4*((8+(52-dh)/2+y)*60+(60-dw)/2+x);
            int sx, sy, k, a=0, sum[3]={0};
            for (sy=y*h/dh;sy*dh<(y+1)*h;sy++)
                for (sx=x*w/dw;sx*dw<(x+1)*w;sx++) {
                    unsigned char *s=src+4*((sy+b)*60+sx+l);
                    int dx=min((sx+1)*dw,(x+1)*w)-max(sx*dw,x*w);
                    int dy=min((sy+1)*dh,(y+1)*h)-max(sy*dh,y*h);
                    int weight=dx*dy*s[3];
                    a+=weight;
                    for (k=0;k<3;k++) sum[k]+=weight*s[k];
                }
            if (a) {
                for (k=0;k<3;k++) dst[k]=(sum[k]+a/2)/a;
                dst[3]=(a+w*h/2)/(w*h);
            }
        }
    }
    return 1;
}

static void hover_draw(unsigned char *tga, unsigned mask)
{
    int i, index=0, x, y, count=0;
    int symbols=sizeof card_symbols/sizeof card_symbols[0];
    for (i=0;i<symbols && count<8;i++) if (mask & (1u<<i)) count++;
    for (i=0;i<symbols && index<8;i++) if (mask & (1u<<i)) {
        int left=(index%2) ? HOVER_SIDE-10 : 0;
        int top=21 - 6*((count-1)/2) + 12*(index/2);
        index++;
        for (y=0;y<10;y++) for (x=0;x<10;x++) {
            unsigned char *dst=tga+18+4*((HOVER_SIDE-1-top-y)*HOVER_SIDE+left+x);
            unsigned rgb=0x0c1820;
            if (x && y && x<9 && y<9 &&
                (card_symbols[i].rows[y-1] & (0x80 >> (x-1))))
                rgb=card_symbols[i].rgb;
            dst[0]=(unsigned char)rgb; dst[1]=(unsigned char)(rgb>>8);
            dst[2]=(unsigned char)(rgb>>16); dst[3]=255;
        }
    }
}

static int hover_generate(const char *original, unsigned mask, unsigned char *buf, char out[16])
{
    int i;
    for (i=0;i<3;i++) {
        char path[160];
        unsigned char *state=buf+i*HOVER_BYTES;
        FILE *fp;
        int ok;
        sprintf(path,CARD_ROOT "%s%s.tga",original,hover_suffix[i]);
        fp=fopen(path,"rb");
        if (!fp) return 0;
        ok=badge_read(fp,state,HOVER_SIDE,HOVER_SIDE);
        fclose(fp);
        if (!ok) return 0;
    }
    if (!hover_fit(buf)) return 0;
    for (i=0;i<3;i++) hover_draw(buf+i*HOVER_BYTES,mask);
    /* The game appends its own suffix. Each trio must share one key. */
    badge_key(buf,3*HOVER_BYTES,out);
    for (i=0;i<3;i++)
        if (!badge_store(buf+i*HOVER_BYTES,HOVER_BYTES,out,hover_suffix[i])) return 0;
    return 1;
}

static const char *hover_picture(const char *name, const char *original)
{
    static struct { char id[CARD_BASE], picture[16]; unsigned mask; } cache[256];
    static int used;
    char base[CARD_BASE], picture[16];
    const char *id;
    unsigned mask=card_classify(name,base);
    unsigned char *buf;
    int i, ok;
    if (!mask || !original || strncmp(original,HOVER_PREFIX,sizeof(HOVER_PREFIX)-1)) return NULL;
    id=original+sizeof(HOVER_PREFIX)-1;
    if (!*id || strlen(id)>=CARD_BASE ||
        strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(id)) return NULL;
    for (i=0;i<used;i++)
        if (cache[i].mask==mask && !strcmp(cache[i].id,id))
            return cache[i].picture[0] ? cache[i].picture : NULL;
    if (used>=256) return NULL;
    strcpy(cache[i].id,id);
    cache[i].mask=mask;
    used++;
    buf=malloc(3*HOVER_BYTES);
    ok=buf && hover_generate(original,mask,buf,picture);
    free(buf);
    if (ok) strcpy(cache[i].picture,picture);
    wto_logf("hover badge: %s mask=%u -> %s",id,mask,ok?picture:"stock (cache unavailable)");
    return ok ? cache[i].picture : NULL;
}
#endif
