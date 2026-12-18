// Positive frame intervals only. Keep the largest floor(n/20)+1 values
// in a min-heap. Its root is the nearest-rank 95th percentile.
// The caller owns scratch space. Preserve chronological sample order.
extern "C" void frame_limits(const double *ms, unsigned n, double *heap,
                             double *p95, double *maximum)
{
    if (!n) { *p95 = *maximum = -1; return; }
    const unsigned size = n / 20 + 1;
    double peak = ms[0];
    for (unsigned i = 0; i < n; ++i) {
        const double value = ms[i];
        if (peak < value) peak = value;
        if (i < size) {
            unsigned k = i;
            while (k && heap[(k-1)/2] > value) {
                heap[k] = heap[(k-1)/2];
                k = (k-1)/2;
            }
            heap[k] = value;
        } else if (value > heap[0]) {
            unsigned k = 0;
            while (2*k + 1 < size) {
                unsigned child = 2*k + 1;
                if (child+1 < size && heap[child+1] < heap[child]) ++child;
                if (heap[child] >= value) break;
                heap[k] = heap[child];
                k = child;
            }
            heap[k] = value;
        }
    }
    *p95 = heap[0];
    *maximum = peak;
}

// Avoid a printf call per sample in the benchmark. Conversion to integer
// remains in the x87 caller so its rounding is identical to the C fallback.
extern "C" char *frame_digits(char *out, unsigned value)
{
    char digits[10];
    unsigned n = 0;
    do {
        digits[n++] = char('0' + value % 10);
        value /= 10;
    } while (value);
    *out++ = ' ';
    while (n) *out++ = digits[--n];
    return out;
}
