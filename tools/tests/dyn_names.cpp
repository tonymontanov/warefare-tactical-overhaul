// Standalone x86 test. Link with the same runtime.o as wto.dll.
#include "../native/src/dyn_names.h"
using Tick = long long;
#define API __attribute__((stdcall))
extern "C" {
    int API IsBadReadPtr(const void *, unsigned);
    int API QueryPerformanceCounter(Tick *);
    int API QueryPerformanceFrequency(Tick *);
    void API ExitProcess(unsigned);
    int printf(const char *, ...);
    unsigned strlen(const char *);
    int strncmp(const char *, const char *, unsigned);
    char *strchr(char *, int);
    char *strstr(char *, const char *);
    void *memcpy(void *, const void *, unsigned);
}

namespace {
static_assert(sizeof(void *) == 4);
struct Name {
    char storage[16];
    const char *finish, *limit;
    const char *raw() const { return reinterpret_cast<const char *>(this); }
    void set(const char *p, unsigned n, bool local = false) {
        if (local) {
            memcpy(storage, p, n);
            p = storage;
        } else {
            memcpy(storage, &p, sizeof p);
        }
        finish = p + n;
        limit = local ? raw() + 16 : finish + 1;
    }
};
static_assert(sizeof(Name) == 24);
unsigned cases;
void check(bool ok, unsigned mode = 0) {
    if (!ok) {
        printf("dyn_names failure case=%u mode=%u\n", cases, mode);
        ExitProcess(1);
    }
}
int readable(const void *p, unsigned n) { return p && !IsBadReadPtr(p, n); }

// Old read_string + the portion of the hook deciding whether to substitute.
int reference(const char *s, char *out, unsigned cap, unsigned mode,
              int (*valid)(const void *, unsigned)) {
    out[0] = 0;
    if (!valid(s, 24)) return 0;
    const auto &obj = *reinterpret_cast<const Name *>(s);
    const char *p = s;
    if (obj.limit != s + 16) __builtin_memcpy(&p, s, sizeof p);
    unsigned n = reinterpret_cast<unsigned>(obj.finish) - reinterpret_cast<unsigned>(p);
    if (n >= cap || (n && !valid(p, n))) return 0;
    if (n) memcpy(out, p, n);
    out[n] = 0;
    char *from = out;
    if (mode == DYN_NAME_LOCALE) {
        if (strncmp(out, "locale/", 7) || !(from = strchr(out, '#'))) return 0;
    }
    char *cut = strstr(from, "__");
    if (!cut) return 0;
    if (mode != DYN_NAME_FULL) *cut = 0;
    return 1;
}
unsigned capacity(unsigned mode) { return mode == DYN_NAME_FULL ? 256 : 320; }
void compare(const char *s) {
    for (unsigned mode = 0; mode <= DYN_NAME_LOCALE; ++mode) {
        ++cases;
        unsigned cap = capacity(mode);
        char expected[320], guarded[322];
        for (char &c : guarded) c = '!';
        for (char &c : expected) c = '!';
        int hit = reference(s, expected, cap, mode, readable);
        check(dyn_tagged_name(s, guarded + 1, cap, mode, readable) == hit, mode);
        check(guarded[0] == '!' && guarded[cap + 1] == '!', mode);
        if (hit) {
            unsigned bytes = mode==DYN_NAME_FULL ? cap : strlen(expected)+1;
            check(!__builtin_memcmp(expected,guarded+1,bytes),mode);
        } else {
            for (char c:guarded) check(c=='!',mode);
        }
    }
}
void verify() {
    Name name{};
    compare(nullptr);
    compare(name.raw());
    const char *samples[] = {"", "_", "__", "___", "a_b__", "locale/a__#b", "locale/a__#b__",
        "Locale/#a__", "locale/#__", "locale/##a___", "locale/#a_#_", "a__b__c", "locale/a#b__c"};
    for (auto s : samples) {
        name.set(s, strlen(s), true);
        compare(name.raw());
        name.set(s, strlen(s));
        compare(name.raw());
    }
    char data[324];
    for (unsigned n = 0; n <= 321; ++n) {
        for (char &c : data) c = 'x';
        memcpy(data, "locale/#", 8);
        if (n >= 2) data[n - 1] = data[n - 2] = '_';
        name.set(data, n);
        compare(name.raw());
        if (n < 16) {
            name.set(data, n, true);
            compare(name.raw());
            name.set(data, n);
        }
        data[n / 2] = 0;
        compare(name.raw());
        if (n > 12) {
            data[9] = data[10] = '_';
            compare(name.raw());
        }
    }
    name.set(data + 1, 3);
    name.finish = data;
    compare(name.raw());
    const char *bad = reinterpret_cast<const char *>(1);
    memcpy(name.storage, &bad, sizeof bad);
    name.finish = reinterpret_cast<const char *>(8);
    compare(name.raw());
    printf("dyn_names cases=%u OK\n", cases);
}

constexpr unsigned count = 10, loops = 10000;
Name batch[count];
Tick run(decltype(&dyn_tagged_name) fn, unsigned mode, unsigned &sum) {
    Tick begin, end;
    char out[320];
    QueryPerformanceCounter(&begin);
    for (unsigned i = 0; i < loops; ++i)
        for (const Name &obj : batch)
            if (fn(obj.raw(), out, capacity(mode), mode, readable))
                sum += 1u + static_cast<unsigned char>(out[0]);
    QueryPerformanceCounter(&end);
    return end - begin;
}
void bench(unsigned mode, Tick frequency) {
    const char *names[count] = {
        "us_infantry_01", "ar_infantry_01_ak", "t55", "inf_m16", "us_infantry_01",
        "ar_infantry_01_ak", "us_infantry_01", "ar_infantry_01_ak",
        "us_infantry_01__h121__v73__a110__s110__x200__rinf_m16", "ar_infantry_01__x200"};
    const char *ids[count] = {
        "locale/squads.txt#us_infantry_01", "locale/humans.txt#ar_infantry_01_ak",
        "species/humans.txt#us_infantry_01__x200", "locale/tanks.txt#t55", "inf_m16",
        "locale/squads.txt#ar_infantry_01", "locale/squads.txt#us_infantry_01",
        "locale/humans.txt#ar_infantry_01_ak", "locale/squads.txt#us_infantry_01__x200",
        "locale/humans.txt#ar_infantry_01__h121__v73__a110__s110__x200__rinf_m16"};
    for (unsigned i = 0; i < count; ++i) {
        auto p = mode == DYN_NAME_LOCALE ? ids[i] : names[i];
        batch[i].set(p, strlen(p), strlen(p) < 16);
        compare(batch[i].raw());
    }
    Tick totals[2]{};
    decltype(&dyn_tagged_name) funcs[] = {reference, dyn_tagged_name};
    constexpr unsigned rounds = 6;
    for (unsigned r = 0; r < rounds; ++r) {
        unsigned sums[2]{};
        for (unsigned j = 0; j < 2; ++j) {
            unsigned k = j ^ (r & 1);
            totals[k] += run(funcs[k], mode, sums[k]);
        }
        check(sums[0] && sums[0] == sums[1], mode);
    }
    double ns = 1e9 / frequency / (rounds * count * loops);
    printf("mode=%u 20%% tagged IsBadReadPtr old=%.2f new=%.2f ns/call\n",
           mode, totals[0] * ns, totals[1] * ns);
}
}
extern "C" int main() {
    Tick frequency;
    check(QueryPerformanceFrequency(&frequency) && frequency > 0);
    verify();
    for (unsigned mode = 0; mode <= DYN_NAME_LOCALE; ++mode) bench(mode, frequency);
    return 0;
}
