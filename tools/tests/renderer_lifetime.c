#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
typedef struct { const char *module; unsigned method, slot; } PerfBackend;
static const PerfBackend perf_backends[] = {{"world2.dll", 16, 20}};
static int g_engine_ok, refs;
static char image[0xCDB80];
static void *perf_original;
static void perf_present(void) {}
static int retain(DWORD mode, LPCSTR address, HMODULE *out)
{
    assert(mode == GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS && address == image + 0xCDB64);
    ++refs;
    *out = (HMODULE)image;
    return 1;
}
#define wto_logf(...) ((void)0)
#define readable(p,n) ((char *)(p)>=image && (char *)(p)+(n)<=image+sizeof image)
#define GetModuleHandleA(n) ((HMODULE)image)
#define GetModuleHandleExA retain
#include "renderer_lifetime.inc"
int main(int argc, char **argv)
{
    unsigned *table = (unsigned *)(image + WORLD2_RELEASE_TABLE);
    unsigned char *code = (unsigned char *)image + 0x1310;
    char path[1024];
    FILE *f;
    int i;
    if (argc != 2) { puts("World2 lifetime test skipped (no renderer)"); return 0; }
    assert(strlen(argv[1]) + 13 < sizeof path);
    sprintf(path,"%s/world2.dll",argv[1]);
    f = fopen(path,"rb");
    assert(f && !fseek(f,WORLD2_RELEASE_TABLE,SEEK_SET) && fread(table,4,3,f)==3);
    assert(!fseek(f,0x1310,SEEK_SET) && fread(code,1,13,f)==13);
    fclose(f);
    assert(renderer_release_signature(0x10000000u, table, code));
    for (i=0;i<3;i++) table[i] += (unsigned)image - 0x10000000u;
    perf_original = image + 16;
    *(void **)(image + 20) = (void *)perf_present;
    retain_battle_renderer();
    assert(!refs);
    g_engine_ok = 1;
    table[2]++;
    retain_battle_renderer();
    table[2]--;
    code[0] ^= 1;
    retain_battle_renderer();
    assert(!refs);
    code[0] ^= 1;
    retain_battle_renderer();
    retain_battle_renderer();
    assert(refs == 1);
    puts("World2 lifetime OK");
    return 0;
}
