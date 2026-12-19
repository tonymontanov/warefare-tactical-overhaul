#ifndef WTO_DYN_NAMES_H
#define WTO_DYN_NAMES_H
enum { DYN_NAME_FULL, DYN_NAME_BASE, DYN_NAME_LOCALE };
#ifdef __cplusplus
extern "C" {
#endif
/* The output is used only on success. Never retain a pointer into STLport. */
int dyn_tagged_name(const char *s,char *out,unsigned cap,unsigned mode,
                    int (*readable)(const void *,unsigned));
#ifdef __cplusplus
}
#endif
#endif
