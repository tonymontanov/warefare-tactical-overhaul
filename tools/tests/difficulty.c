#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define WTO_DIFFICULTY_TEST
#define FAST __attribute__((fastcall))
#define GAME_FN_FIND_WIDGET 1
#define GAME_FN_AS_BUTTON 2
#define GAME_FN_BTN_DISABLE 3
typedef void *(FAST *find_widget_fn)(void *,int,char *);
typedef void *(__cdecl *cast_fn)(void *);
typedef void (FAST *set_flag_fn)(void *,int,int);
typedef int (FAST *click_fn)(void *,int,void *,int,int);
static WCHAR root[MAX_PATH], current[MAX_PATH], profile[MAX_PATH], setting[MAX_PATH];
static int g_engine_ok, added, bound, light, standard, hard, cancel;
static char easy[]="easy", normal[]="normal";
static void *clicked;
static int diff_path(WCHAR *path) { lstrcpyW(path,root); return 1; }
static void wto_logf(const char *fmt,...) {}
static int make_string(char *s,const char *t) { strcpy(s,t); return 1; }
static int read_string(const char *s,char *out,int cap) {
    if (strlen(s)>=(size_t)cap) return 0;
    strcpy(out,s); return 1;
}
static int fix_call(unsigned a,unsigned b,void *c) { return 0; }
#define brem_fix_call fix_call
static char *join(char *out,const char *prefix,char *name) { return strcpy(out,name); }
static void *logic_addr(unsigned addr) { return addr == 0x10388610u ? (void *)easy : (void *)join; }
static void *FAST find(void *w,int d,char *s) { assert(!strcmp(s,"WtoLight")); return &light; }
static void *cast(void *w) { return w; }
static void FAST add(void *m,int d,void *w) { assert(w==&light); added++; }
static void FAST flag(void *w,int d,int f) { assert(!f); }
static void FAST bind_all(void *m,int d) { assert(added==1); bound++; }
static int FAST click(void *m,int d,void *w,int a,int b) { clicked=w; return a+b; }
/* MainOptions ABI used by the profile test. */
static int selected;
static int FAST count_rows(void *list) { return *(int *)list; }
static void FAST select_row(void *combo,int d,int row) { selected=row; }
static int FAST read_id(void *combo,int d,int row) { return row==2; }
static void *game_addr(unsigned addr) {
    switch(addr) {
    case 1:return find;
    case 2:return cast;
    case 3:return flag;
    case 0x10070C40u:return add;
    case 0x10070B10u:return bind_all;
    case 0x10067960u:return click;
    case 0x10060240u:return count_rows;
    case 0x10090CE0u:return select_row;
    case 0x10090D90u:return read_id;
    }
    assert(0); return NULL;
}
#include "difficulty.inc"
#ifdef WTO_CPP
extern int check_options(void);
static int test_rows;
static void *test_combo[0xe0/4+1];
int options_show(int slot,int rows) {
    test_rows=rows;
    test_combo[0xe0/4]=&test_rows;
    diff_options_select((char *)test_combo,0,slot);
    return selected;
}
int options_apply(int row) { return diff_options_read((char *)test_combo,0,row); }
int options_factor(char choice) {
    char result[24];
    return diff_profile(0)==choice &&
        !strcmp(diff_join(result,"",easy),choice=='L' ? "wto_light" : "wto_standard");
}
#endif
static void select_id(const char *id) {
    DWORD n;
    HANDLE f=CreateFileW(current,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
    assert(f!=INVALID_HANDLE_VALUE && WriteFile(f,id,32,&n,NULL) && n==32);
    CloseHandle(f);
}
int main(void) {
    WCHAR temp[MAX_PATH];
    char row[24];
    void *menu[12]={0};
    assert(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"wtd",0,root));
    assert(DeleteFileW(root) && CreateDirectoryW(root,NULL));
    lstrcatW(root,L"\\");
    lstrcatW(lstrcpyW(current,root),L"current");
    lstrcatW(lstrcpyW(profile,root),L"0123456789abcdef0123456789abcdef");
    assert(CreateDirectoryW(profile,NULL));
    lstrcatW(lstrcpyW(setting,profile),L"\\wto_difficulty.txt");
    select_id("0123456789abcdef0123456789abcdef");
    menu[6]=menu; menu[9]=&standard;
    install_difficulty_hooks();
    diff_ready=1;
    diff_bind((char *)menu,0);
    assert(bound==1 && !strcmp(diff_join(row,"",easy),"easy"));
    assert(diff_click(menu,0,&light,2,3)==5 && clicked==&standard);
    assert(!strcmp(diff_join(row,"",easy),"wto_light"));
    diff_click(menu,0,&cancel,0,0);
    assert(clicked==&cancel && diff_profile(0)=='L');
    diff_click(menu,0,&hard,0,0);
    assert(clicked==&hard && !strcmp(diff_join(row,"",normal),"normal"));
    select_id("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    assert(!diff_profile(0));
    select_id("0123456789abcdef0123456789abcdef");
    assert(diff_profile(0)=='L');
    diff_click(menu,0,&standard,0,0);
    assert(clicked==&standard && !strcmp(diff_join(row,"",easy),"wto_standard"));
#ifdef WTO_CPP
    assert(check_options());
#endif
    assert(DeleteFileW(setting) && DeleteFileW(current) && RemoveDirectoryW(profile) && RemoveDirectoryW(root));
    puts("difficulty OK");
    return 0;
}
