/* Warfare indexes two-element tables by difficulty. Keep the serialized
   index and change only the row looked up for player damage factors. */
typedef HRESULT (WINAPI *documents_fn)(HWND,int,HANDLE,DWORD,LPWSTR);
typedef void (__attribute__((fastcall)) *diff_add_fn)(void *, int, void *);
typedef void (__attribute__((fastcall)) *diff_bind_fn)(void *, int);
typedef char *(__cdecl *diff_join_fn)(char *, const char *, char *);
static int diff_ready;

#ifndef WTO_DIFFICULTY_TEST
static int diff_path(WCHAR *path)
{
    HMODULE shell = LoadLibraryA("shell32.dll");
    documents_fn folder;
    HRESULT hr;
    if (!shell) return 0;
    folder = (documents_fn)GetProcAddress(shell, "SHGetFolderPathW");
    hr = folder ? folder(NULL, 5, NULL, 0, path) : E_FAIL;
    FreeLibrary(shell);
    if (hr != S_OK || lstrlenW(path) > MAX_PATH-80) return 0;
    lstrcatW(path, L"\\Warfare\\profiles\\");
    return 1;
}
#endif

/* A byte beside the profile settings, never modify the save or gameoptions.
   Read the current profile again after returning to the main menu. */
static char diff_profile(char choice)
{
    WCHAR path[MAX_PATH];
    char id[33], value = 0;
    DWORD n = 0;
    HANDLE f;
    int i, base;
    static char fallback, pending[33];
    if (!diff_path(path)) goto unavailable;
    base = lstrlenW(path);
    f = CreateFileW(lstrcatW(path,L"current"), GENERIC_READ, FILE_SHARE_READ|FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) goto unavailable;
    if (!ReadFile(f,id,sizeof id,&n,NULL)) n = 0;
    CloseHandle(f);
    if (n != 32) goto unavailable;
    for (i=0;i<32;i++) {
        char c = id[i];
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f') &&
            !(c >= 'A' && c <= 'F')) goto unavailable;
        path[base+i] = c;
    }
    id[32] = 0;
    path[base+32] = 0;
    lstrcatW(path,L"\\wto_difficulty.txt");
    if (choice) {
        strcpy(pending,id);
        fallback = choice;
        f = CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);
        if (f != INVALID_HANDLE_VALUE) {
            int ok = WriteFile(f,&choice,1,&n,NULL) && n == 1;
            CloseHandle(f);
            if (ok) { fallback = 0; return choice; }
        }
        goto unavailable;
    }
    if (fallback && !strcmp(id,pending)) return fallback;
    f = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSize(f,NULL) != 1 || !ReadFile(f,&value,1,&n,NULL) || n != 1) value = 0;
    CloseHandle(f);
    return value == 'L' || value == 'N' ? value : 0;
unavailable:
    if (choice) {
        fallback = choice;
        wto_logf("difficulty: cannot save profile choice, using session setting");
    }
    return fallback;
}

static char *__cdecl diff_join(char *out, const char *prefix, char *name)
{
    char row[24];
    if (diff_ready && name == logic_addr(0x10388610u)) {
        char choice = diff_profile(0);
        if (choice && make_string(row,choice == 'L' ? "wto_light" : "wto_standard"))
            name = row;
        wto_logf("difficulty: slot 0, profile %c",choice ? choice : '-');
    }
    return ((diff_join_fn)logic_addr(0x1000D9B0u))(out,prefix,name);
}

static void *diff_light(char *menu)
{
    char key[24];
    void *dialog = *(void **)(menu+0x18), *widget;
    if (!dialog || !make_string(key,"WtoLight")) return NULL;
    widget = ((find_widget_fn)game_addr(GAME_FN_FIND_WIDGET))(dialog,0,key);
    return widget ? ((cast_fn)game_addr(GAME_FN_AS_BUTTON))(widget) : NULL;
}

static void __attribute__((fastcall)) diff_bind(char *menu, int unused)
{
    void *button = diff_ready ? diff_light(menu) : NULL;
    if (button) {
        ((diff_add_fn)game_addr(0x10070C40u))(menu,0,button);
        ((set_flag_fn)game_addr(GAME_FN_BTN_DISABLE))(button,0,0);
    }
    ((diff_bind_fn)game_addr(0x10070B10u))(menu,0);
}

static int __attribute__((fastcall)) diff_click(void *self,int unused,void *widget,int a,int b)
{
    void *standard = *(void **)((char *)self+0x24);
    if (diff_ready && widget && standard) {
        if (widget == standard) diff_profile('N');
        else if (widget == diff_light(self)) {
            diff_profile('L');
            widget = standard;
        }
    }
    return ((click_fn)game_addr(0x10067960u))(self,0,widget,a,b);
}

static void install_difficulty_hooks(void)
{
    static int tried;
    void **slot;
    DWORD old;
    if (tried || !g_engine_ok) return;
    tried = 1;
    slot = game_addr(0x100F2680u + 19*4);
    if (*slot == game_addr(0x10067960u) &&
        fix_call(0x1019F3FCu,0x1000D9B0u,(void *)diff_join) &&
        brem_fix_call(0x10067CCFu,0x10070B10u,(void *)diff_bind) &&
        VirtualProtect(slot,4,PAGE_READWRITE,&old)) {
        *slot = (void *)diff_click;
        VirtualProtect(slot,4,old,&old);
        diff_ready = 1;
    }
    wto_logf("difficulty: menu %s",diff_ready ? "hooked" : "NOT hooked");
}
