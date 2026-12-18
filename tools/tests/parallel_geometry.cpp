// Standalone x86 test only. Compile this and geometry.cpp separately with
// the Zig flags from build.ps1, then link both objects with tcc -m32.
// Compare identical synthetic batches with an already-running helper.
// Include dispatch and wait, exclude thread creation and data validation.
extern "C" const unsigned *pack_indices(const unsigned *, unsigned **, unsigned, unsigned);
#define API __attribute__((stdcall))
using Handle = void *;
using Tick = long long;
extern "C" {
    int API QueryPerformanceCounter(Tick *);
    int API QueryPerformanceFrequency(Tick *);
    int API IsProcessorFeaturePresent(unsigned);
    Handle API CreateEventA(void *, int, int, const char *);
    Handle API CreateThread(void *, unsigned, unsigned (API *)(void *), void *, unsigned, unsigned *);
    int API SetEvent(Handle);
    unsigned API WaitForSingleObject(Handle, unsigned);
    int API CloseHandle(Handle);
    void API ExitProcess(unsigned);
    int printf(const char *, ...);
}

namespace {
constexpr unsigned limit = 8192;
struct Mesh { unsigned offset, pairs, base; };
Mesh mesh[limit];
unsigned input[2 * limit * 128], single[limit * 128], dual[limit * 128];
Handle start, done;
unsigned count;
Tick frequency;

void check(bool ok) {
    if (!ok) {
        printf("Parallel geometry check failed\n");
        ExitProcess(1);
    }
}

void pack(unsigned first, unsigned end, unsigned *out) {
    for (unsigned i = first; i < end; ++i) {
        const Mesh &m = mesh[i];
        unsigned *dest = out + m.offset;
        const unsigned *src = input + 2 * m.offset;
        auto next = pack_indices(src, &dest, m.pairs, m.base);
        check(next == src + 2 * m.pairs && dest == out + m.offset + m.pairs);
    }
}

unsigned API worker(void *) {
    for (;;) {
        check(WaitForSingleObject(start, 0xffffffffu) == 0);
        if (!count) return 0;
        pack(count / 2, count, dual);
        check(SetEvent(done));
    }
}

double measure(bool split, unsigned repetitions) {
    Tick a, b;
    check(QueryPerformanceCounter(&a));
    for (unsigned r = 0; r < repetitions; ++r) {
        if (split) {
            check(SetEvent(start));
            pack(0, count / 2, dual);
            check(WaitForSingleObject(done, 10000) == 0);
        } else pack(0, count, single);
    }
    check(QueryPerformanceCounter(&b));
    return (b - a) * 1e6 / frequency / repetitions;
}

double median(double (&data)[11]) {
    for (unsigned i = 1; i < 11; ++i)
        for (unsigned j = i; j && data[j] < data[j-1]; --j) {
            double temp = data[j];
            data[j] = data[j-1];
            data[j-1] = temp;
        }
    return data[5];
}

void run(unsigned n, unsigned repetitions) {
    count = n;
    unsigned pairs = 0;
    for (unsigned i = 0; i < n; ++i) {
        mesh[i] = {pairs, 80 + (i * 37u % 49), i * 8191u};
        pairs += mesh[i].pairs;
    }
    double one[11], two[11];
    for (unsigned r = 0; r < 12; ++r) {
        for (unsigned i = 0; i < 2 * pairs; ++i)
            input[i] = 2654435761u * i + r;
        double a, b;
        if (r & 1) { a = measure(false, repetitions); b = measure(true, repetitions); }
        else { b = measure(true, repetitions); a = measure(false, repetitions); }
        for (unsigned i = 0; i < n; ++i) {
            const Mesh &m = mesh[i];
            for (unsigned j = m.offset; j < m.offset + m.pairs; ++j) {
                unsigned expected = (input[2*j] + m.base) | ((input[2*j+1] + m.base) << 16);
                check(single[j] == expected && dual[j] == expected);
            }
        }
        if (r) { one[r-1] = a; two[r-1] = b; }
    }
    printf("meshes=%u pairs=%u repetitions=%u samples=11 serial_us=%.3f parallel_us=%.3f exact=1\n",
           n, pairs, repetitions, median(one), median(two));
}
}

extern "C" int main() {
    check(IsProcessorFeaturePresent(10)); // PF_XMMI64_INSTRUCTIONS_AVAILABLE
    check(QueryPerformanceFrequency(&frequency) && frequency > 0);
    start = CreateEventA(nullptr, 0, 0, nullptr);
    done = CreateEventA(nullptr, 0, 0, nullptr);
    check(start && done);
    Handle thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    check(thread != nullptr);
    run(32, 2000);
    run(1207, 250);
    run(4059, 100);
    run(8192, 50);
    count = 0;
    check(SetEvent(start) && WaitForSingleObject(thread, 10000) == 0);
    check(CloseHandle(thread) && CloseHandle(start) && CloseHandle(done));
    return 0;
}
