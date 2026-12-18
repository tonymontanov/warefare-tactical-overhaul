#ifndef WTO_HEAL_PERCENT_H
#define WTO_HEAL_PERCENT_H
#ifdef __cplusplus
extern "C" {
#endif
/* Positive = valid tag, zero = default, negative = retry via original CRT. */
int heal_tag_cpp(const char *text, unsigned length);
#ifdef __cplusplus
}
#endif
#endif
