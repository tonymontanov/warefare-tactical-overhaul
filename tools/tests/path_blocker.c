/* B-21. Читаем фрагмент игрового файла только как данные, без запуска. */
#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
static int g_engine_ok;
static unsigned char image[128];
static void *logic_addr(unsigned addr) { return image + (addr - 0x10140A71u); }
#define readable(p,n) ((p) >= image && (p)+(n) <= image+sizeof image)
#define wto_logf(...) ((void)0)
static int writes;
static int protect(void *p, DWORD size, DWORD mode, DWORD *old) {
    assert(p == image+10 && size == 1);
    *old = PAGE_READONLY;
    ++writes;
    return 1;
}
#define VirtualProtect protect
#define FlushInstructionCache(p,a,b) ((void)0)
#include "path_blocker.inc"

int main(int argc, char **argv)
{
    FILE *f;
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    IMAGE_SECTION_HEADER sec;
    unsigned i, rva;
    unsigned char before[sizeof image];
    assert(argc == 2);
    f = fopen(argv[1],"rb");
    assert(f && fread(&dos,sizeof dos,1,f)==1 && dos.e_magic==IMAGE_DOS_SIGNATURE);
    assert(!fseek(f,dos.e_lfanew,SEEK_SET));
    assert(fread(&nt,sizeof nt,1,f)==1 && nt.Signature==IMAGE_NT_SIGNATURE);
    rva = PATH_CHECK - nt.OptionalHeader.ImageBase;
    for(i=0; i<nt.FileHeader.NumberOfSections; ++i) {
        assert(fread(&sec,sizeof sec,1,f)==1);
        if(rva>=sec.VirtualAddress && rva-sec.VirtualAddress+sizeof image<=sec.SizeOfRawData) break;
    }
    assert(i<nt.FileHeader.NumberOfSections);
    assert(!fseek(f,sec.PointerToRawData+rva-sec.VirtualAddress,SEEK_SET));
    assert(fread(image,sizeof image,1,f)==1);
    fclose(f);
    memcpy(before,image,sizeof image);
    assert(!path_blocker_fix() && !writes);
    g_engine_ok = 1;
    image[0] ^= 1;
    assert(!path_blocker_fix() && !writes);
    memcpy(image,before,sizeof image);
    image[PATH_SKIP-PATH_CHECK] ^= 1;
    assert(!path_blocker_fix() && !writes);
    memcpy(image,before,sizeof image);
    install_path_blocker_fix();
    install_path_blocker_fix();
    assert(writes==2);
    for(i=0; i<sizeof image; ++i) if(i!=10) assert(image[i]==before[i]);
    /* Empty handle or missing target -> cleanup. Valid target -> original load. */
    assert(2+image[1]==7 && image[7]==0x33 && image[9]==0xeb);
    assert(11+image[10]==PATH_SKIP-PATH_CHECK && 7+image[6]==11);
    assert(image[11]==0x8b && image[12]==0x48 && image[13]==8);
    assert(image[0x10140ae9u-PATH_CHECK]==0x8b);
    puts("Path blocker branches OK");
    return 0;
}
