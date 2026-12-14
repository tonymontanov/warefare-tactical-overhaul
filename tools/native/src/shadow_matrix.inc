/* Experimental --wtobench only. World2 +3AE30, one bone per iteration.
 * The old loop stages 16 floats through x87 and then rep movsd. Copy
 * the whole matrix before storing anything (unaligned and overlap safe).
 * No cross-frame data. Valid finite transforms retain their bit pattern. */
#define SHADOW_COPY 0x3AEB4
static int shadow_matrix_attach(char *base)
{
    static const unsigned char expected[] =
        "\xd9\x00\xd9\x5c\x24\x20\x8b\x7c\x24\x78\xd9\x40\x04\x83\x44\x24"
        "\x78\x40\xd9\x5c\x24\x24\xb9\x10\x00\x00\x00\xd9\x40\x08\x8d\x74"
        "\x24\x20\xd9\x5c\x24\x28\xd9\x40\x0c\xd9\x5c\x24\x2c\xd9\x40\x10"
        "\xd9\x5c\x24\x30\xd9\x40\x14\xd9\x5c\x24\x34\xd9\x40\x18\xd9\x5c"
        "\x24\x38\xd9\x40\x1c\xd9\x5c\x24\x3c\xd9\x40\x20\xd9\x5c\x24\x40"
        "\xd9\x40\x24\xd9\x5c\x24\x44\xd9\x40\x28\xd9\x5c\x24\x48\xd9\x40"
        "\x2c\xd9\x5c\x24\x4c\xd9\x40\x30\xd9\x5c\x24\x50\xd9\x40\x34\xd9"
        "\x5c\x24\x54\xd9\x40\x38\xd9\x5c\x24\x58\xd9\x40\x3c\x8b\x44\x24"
        "\x70\x83\xc0\x01\xd9\x5c\x24\x5c\x3b\xc5\xf3\xa5";
    static const unsigned char direct[] = {
        0x8B,0x7C,0x24,0x78,            /* edi = output */
        0x83,0x44,0x24,0x78,0x40,       /* advance output by 64 */
        0x0F,0x10,0x00,                 /* movups xmm0..3, [eax + 16*i] */
        0x0F,0x10,0x48,0x10,
        0x0F,0x10,0x50,0x20,
        0x0F,0x10,0x58,0x30,
        0x0F,0x11,0x07,                 /* movups [edi + 16*i], xmm0..3 */
        0x0F,0x11,0x4F,0x10,
        0x0F,0x11,0x57,0x20,
        0x0F,0x11,0x5F,0x30,
        0x8B,0x44,0x24,0x70,            /* eax = bone index */
        0x83,0xC0,1,0x3B,0xC5,          /* ++eax, cmp eax,ebp */
        0xEB,0x5A                       /* resume at +3AF40 with flags */
    };
    char *site = base + SHADOW_COPY;
    DWORD old;
    if (!IsProcessorFeaturePresent(PF_XMMI_INSTRUCTIONS_AVAILABLE) ||
        sizeof direct + direct[sizeof direct-1] != sizeof expected-1 ||
        !readable(site,sizeof expected-1) || memcmp(site,expected,sizeof expected-1) ||
        !VirtualProtect(site,sizeof direct,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(site,direct,sizeof direct);
    VirtualProtect(site,sizeof direct,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof direct);
    return 1;
}
