#pragma once
// RGBA8. Алгоритмы растеризации адаптированы из Pillow 13.0.0,
// src/libImaging/Draw.c (лицензия и авторы в raster.LICENSE).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <utility>
namespace raster {
using Points = std::vector<std::pair<double,double>>;
struct Image {
    int w,h;
    std::vector<uint32_t> pixels;
    Image(int w,int h,uint32_t color=0): w(w),h(h),pixels(size_t(w)*h,color) {}
    void polygon(const Points&,uint32_t);
    void line(const Points&,uint32_t,int width=1);
    void rectangle(double,double,double,double,uint32_t,int width=0);
    void ellipse(double,double,double,double,uint32_t,int width=0);
    Image resize(int,int) const;
};
namespace detail {
using Imaging = Image*;
#define CEIL(v) (int)ceil(v)
#define FLOOR(v) ((v) >= 0.0 ? (int)(v) : (int)floor(v))

#define ROUND_UP(f) ((int)((f) >= 0.0 ? floor((f) + 0.5F) : -floor(fabs(f) + 0.5F)))
#define ROUND_DOWN(f) ((int)((f) >= 0.0 ? ceil((f) - 0.5F) : -ceil(fabs(f) - 0.5F)))

/* -------------------------------------------------------------------- */
/* Primitives                                                           */
/* -------------------------------------------------------------------- */

typedef struct {
    /* edge descriptor for polygon engine */
    int d;
    int x0, y0;
    int xmin, ymin, xmax, ymax;
    float dx;
} Edge;

typedef void (*point_handler)(Imaging, int, int, int);

/* Type used in "polygon*" functions */
typedef void (*hline_handler)(Imaging, int, int, int, int, Imaging);

static inline void
point32(Imaging im, int x, int y, int ink) {
    if (x >= 0 && x < im->w && y >= 0 && y < im->h) {
        im->pixels[y*im->w+x] = ink;
    }
}

static inline void
hline32(Imaging im, int x0, int y0, int x1, int ink, Imaging mask) {
    uint32_t *p;

    if (y0 >= 0 && y0 < im->h) {
        if (x0 < 0) {
            x0 = 0;
        } else if (x0 >= im->w) {
            return;
        }
        if (x1 < 0) {
            return;
        } else if (x1 >= im->w) {
            x1 = im->w - 1;
        }
        p = im->pixels.data()+y0*im->w;
        while (x0 <= x1) {
            if (!mask) {
                p[x0] = ink;
            }
            x0++;
        }
    }
}

static inline void
line(
    Imaging im,
    int x0,
    int y0,
    int x1,
    int y1,
    int ink,
    point_handler point,
    hline_handler hline
) {
    int i, n, e, dx, dy, xs, ys;

    /* normalize coordinates */
    dy = y1 - y0;
    if (dy < 0) {
        dy = -dy, ys = -1;
    } else if (dy == 0) {
        /* horizontal */
        if (x1 > x0) {
            hline(im, x0, y0, x1 - 1, ink, NULL);
        } else if (x0 > x1) {
            hline(im, x1 + 1, y0, x0, ink, NULL);
        }
        return;
    } else {
        ys = 1;
    }
    dx = x1 - x0;
    if (dx < 0) {
        dx = -dx, xs = -1;
    } else {
        xs = 1;
    }

    n = (dx > dy) ? dx : dy;

    if (dx == 0) {
        /* vertical */
        for (i = 0; i < dy; i++) {
            point(im, x0, y0, ink);
            y0 += ys;
        }

    } else if (dx > dy) {
        /* bresenham, horizontal slope */
        n = dx;
        dy += dy;
        e = dy - dx;
        dx += dx;

        for (i = 0; i < n; i++) {
            point(im, x0, y0, ink);
            if (e >= 0) {
                y0 += ys;
                e -= dx;
            }
            e += dy;
            x0 += xs;
        }

    } else {
        /* bresenham, vertical slope */
        n = dy;
        dx += dx;
        e = dx - dy;
        dy += dy;

        for (i = 0; i < n; i++) {
            point(im, x0, y0, ink);
            if (e >= 0) {
                x0 += xs;
                e -= dy;
            }
            e += dx;
            y0 += ys;
        }
    }
}

static int
x_cmp(const void *x0, const void *x1) {
    float diff = *((float *)x0) - *((float *)x1);
    if (diff < 0) {
        return -1;
    } else if (diff > 0) {
        return 1;
    } else {
        return 0;
    }
}

static void
draw_horizontal_lines(
    Imaging im,
    int n,
    Edge *e,
    int ink,
    int *x_pos,
    int y,
    hline_handler hline,
    Imaging mask
) {
    int i;
    for (i = 0; i < n; i++) {
        if (e[i].ymin == y && e[i].ymin == e[i].ymax) {
            int xmax;
            int xmin = e[i].xmin;
            if (*x_pos != -1 && *x_pos < xmin) {
                // Line would be after the current position
                continue;
            }

            xmax = e[i].xmax;
            if (*x_pos > xmin) {
                // Line would be partway through x_pos, so increase the starting point
                xmin = *x_pos;
                if (xmax < xmin) {
                    // Line would now end before it started
                    continue;
                }
            }

            (*hline)(im, xmin, e[i].ymin, xmax, ink, mask);
            *x_pos = xmax + 1;
        }
    }
}

/*
 * Filled polygon draw function using scan line algorithm.
 */
static inline int
polygon_generic(
    Imaging im, int n, Edge *e, int ink, int eofill, hline_handler hline, Imaging mask
) {
    Edge **edge_table;
    float *xx;
    int edge_count = 0;
    int ymin = im->h - 1;
    int ymax = 0;
    int i, j, k;
    float adjacent_line_x, adjacent_line_x_other_edge;

    if (n <= 0) {
        return 0;
    }

    /* Initialize the edge table and find polygon boundaries */
    /* malloc check ok, using calloc */
    edge_table = (Edge **)calloc(n, sizeof(Edge *));
    if (!edge_table) {
        return -1;
    }

    constexpr bool hasAlpha = false;
    for (i = 0; i < n; i++) {
        if (ymin > e[i].ymin) {
            ymin = e[i].ymin;
        }
        if (ymax < e[i].ymax) {
            ymax = e[i].ymax;
        }
        if (e[i].ymin == e[i].ymax) {
            if (hasAlpha != 1) {
                (*hline)(im, e[i].xmin, e[i].ymin, e[i].xmax, ink, mask);
            }
            continue;
        }
        edge_table[edge_count++] = (e + i);
    }
    if (ymin < 0) {
        ymin = 0;
    }
    if (ymax > im->h) {
        ymax = im->h;
    }

    /* Process the edge table with a scan line searching for intersections */
    /* malloc check ok, using calloc */
    xx = (float *)calloc(edge_count * 2, sizeof(float));
    if (!xx) {
        free(edge_table);
        return -1;
    }
    for (; ymin <= ymax; ymin++) {
        j = 0;
        for (i = 0; i < edge_count; i++) {
            Edge *current = edge_table[i];
            if (ymin >= current->ymin && ymin <= current->ymax) {
                xx[j++] = (ymin - current->y0) * current->dx + current->x0;

                if (ymin == current->ymax && ymin < ymax) {
                    // Needed to draw consistent polygons
                    xx[j] = xx[j - 1];
                    j++;
                } else if (
                    (ymin == current->ymin || ymin == current->ymax) && current->dx != 0
                ) {
                    // Connect discontiguous corners
                    for (k = 0; k < i; k++) {
                        Edge *other_edge = edge_table[k];
                        if ((ymin != other_edge->ymin && ymin != other_edge->ymax) ||
                            other_edge->dx == 0) {
                            continue;
                        }
                        // Check if the two edges join to make a corner
                        if (roundf(xx[j - 1]) ==
                            roundf(
                                (ymin - other_edge->y0) * other_edge->dx +
                                other_edge->x0
                            )) {
                            // Determine points from the edges on the next row
                            // Or if this is the last row, check the previous row
                            int offset = ymin == current->ymax ? -1 : 1;
                            adjacent_line_x =
                                (ymin + offset - current->y0) * current->dx +
                                current->x0;
                            if (ymin + offset >= other_edge->ymin &&
                                ymin + offset <= other_edge->ymax) {
                                adjacent_line_x_other_edge =
                                    (ymin + offset - other_edge->y0) * other_edge->dx +
                                    other_edge->x0;
                                if (xx[j - 1] > adjacent_line_x + 1 &&
                                    xx[j - 1] > adjacent_line_x_other_edge + 1) {
                                    xx[j - 1] =
                                        roundf(fmax(
                                            adjacent_line_x, adjacent_line_x_other_edge
                                        )) +
                                        1;
                                } else if (
                                    xx[j - 1] < adjacent_line_x - 1 &&
                                    xx[j - 1] < adjacent_line_x_other_edge - 1
                                ) {
                                    xx[j - 1] =
                                        roundf(fmin(
                                            adjacent_line_x, adjacent_line_x_other_edge
                                        )) -
                                        1;
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }
        qsort(xx, j, sizeof(float), x_cmp);
        if (hasAlpha == 1) {
            int x_pos = j == 0 ? -1 : 0;
            for (i = 1; i < j; i += 2) {
                int x_end = ROUND_DOWN(xx[i]);
                if (x_end < x_pos) {
                    // Line would be before the current position
                    continue;
                }
                draw_horizontal_lines(im, n, e, ink, &x_pos, ymin, hline, mask);
                if (x_end < x_pos) {
                    // Line would be before the current position
                    continue;
                }

                int x_start = ROUND_UP(xx[i - 1]);
                if (x_pos > x_start) {
                    // Line would be partway through x_pos, so increase the starting
                    // point
                    x_start = x_pos;
                    if (x_end < x_start) {
                        // Line would now end before it started
                        continue;
                    }
                }
                (*hline)(im, x_start, ymin, x_end, ink, mask);
                x_pos = x_end + 1;
            }
            draw_horizontal_lines(im, n, e, ink, &x_pos, ymin, hline, mask);
        } else {
            for (i = 1; i < j; i += 2) {
                (*hline)(im, ROUND_UP(xx[i - 1]), ymin, ROUND_DOWN(xx[i]), ink, mask);
            }
        }
    }

    free(xx);
    free(edge_table);
    return 0;
}

static inline void
add_edge(Edge *e, int x0, int y0, int x1, int y1) {
    if (x0 <= x1) {
        e->xmin = x0, e->xmax = x1;
    } else {
        e->xmin = x1, e->xmax = x0;
    }

    if (y0 <= y1) {
        e->ymin = y0, e->ymax = y1;
    } else {
        e->ymin = y1, e->ymax = y0;
    }

    if (y0 == y1) {
        e->d = 0;
        e->dx = 0.0;
    } else {
        e->dx = ((float)(x1 - x0)) / (y1 - y0);
        if (y0 == e->ymin) {
            e->d = 1;
        } else {
            e->d = -1;
        }
    }

    e->x0 = x0;
    e->y0 = y0;
}

inline int
ImagingDrawWideLine(
    Imaging im,
    int x0,
    int y0,
    int x1,
    int y1,
    const void *ink_,
    int width,
    int op,
    Imaging mask
) {
    uint32_t ink;
    int dx, dy;
    double big_hypotenuse, small_hypotenuse, ratio_max, ratio_min;
    int dxmin, dxmax, dymin, dymax;
    Edge e[4];

    ink = *static_cast<const uint32_t *>(ink_);

    dx = x1 - x0;
    dy = y1 - y0;
    if (dx == 0 && dy == 0) {
        point32(im, x0, y0, ink);
        return 0;
    }

    big_hypotenuse = hypot(dx, dy);
    small_hypotenuse = (width - 1) / 2.0;
    ratio_max = ROUND_UP(small_hypotenuse) / big_hypotenuse;
    ratio_min = ROUND_DOWN(small_hypotenuse) / big_hypotenuse;

    dxmin = ROUND_DOWN(ratio_min * dy);
    dxmax = ROUND_DOWN(ratio_max * dy);
    dymin = ROUND_DOWN(ratio_min * dx);
    dymax = ROUND_DOWN(ratio_max * dx);
    {
        int vertices[4][2] = {
            {x0 - dxmin, y0 + dymax},
            {x1 - dxmin, y1 + dymax},
            {x1 + dxmax, y1 - dymin},
            {x0 + dxmax, y0 - dymin}
        };

        add_edge(e + 0, vertices[0][0], vertices[0][1], vertices[1][0], vertices[1][1]);
        add_edge(e + 1, vertices[1][0], vertices[1][1], vertices[2][0], vertices[2][1]);
        add_edge(e + 2, vertices[2][0], vertices[2][1], vertices[3][0], vertices[3][1]);
        add_edge(e + 3, vertices[3][0], vertices[3][1], vertices[0][0], vertices[0][1]);

        polygon_generic(im, 4, e, ink, 0, hline32, mask);
    }
    return 0;
}

inline int
ImagingDrawRectangle(
    Imaging im,
    int x0,
    int y0,
    int x1,
    int y1,
    const void *ink_,
    int fill,
    int width,
    int op
) {
    int i;
    int y;
    int tmp;
    uint32_t ink;

    ink = *static_cast<const uint32_t *>(ink_);

    if (y0 > y1) {
        tmp = y0, y0 = y1, y1 = tmp;
    }

    if (fill) {
        if (y0 < 0) {
            y0 = 0;
        } else if (y0 >= im->h) {
            return 0;
        }

        if (y1 < 0) {
            return 0;
        } else if (y1 > im->h) {
            y1 = im->h;
        }

        for (y = y0; y <= y1; y++) {
            hline32(im, x0, y, x1, ink, NULL);
        }

    } else {
        /* outline */
        if (width == 0) {
            width = 1;
        }
        for (i = 0; i < width; i++) {
            hline32(im, x0, y0 + i, x1, ink, NULL);
            hline32(im, x0, y1 - i, x1, ink, NULL);
            line(
                im,
                x1 - i,
                y0 + width,
                x1 - i,
                y1 - width + 1,
                ink,
                point32,
                hline32
            );
            line(
                im,
                x0 + i,
                y0 + width,
                x0 + i,
                y1 - width + 1,
                ink,
                point32,
                hline32
            );
        }
    }

    return 0;
}

inline int
ImagingDrawPolygon(
    Imaging im,
    int count,
    int *xy,
    const void *ink_,
    int fill,
    int width,
    int op,
    Imaging mask
) {
    int i, n, x0, y0, x1, y1;
    uint32_t ink;

    if (count <= 0) {
        return 0;
    }

    ink = *static_cast<const uint32_t *>(ink_);

    if (fill) {
        /* Build edge list */
        /* malloc check ok, using calloc */
        Edge *e = (Edge *)calloc(count, sizeof(Edge));
        if (!e) {
            throw std::bad_alloc();
            return -1;
        }
        for (i = n = 0; i < count - 1; i++) {
            x0 = xy[i * 2];
            y0 = xy[i * 2 + 1];
            x1 = xy[i * 2 + 2];
            y1 = xy[i * 2 + 3];
            if (y0 == y1 && i != 0 && y0 == xy[i * 2 - 1]) {
                // This is a horizontal line,
                // that immediately follows another horizontal line
                Edge *last_e = &e[n - 1];
                if (x1 > x0 && x0 > xy[i * 2 - 2]) {
                    // They are both increasing in x
                    last_e->xmax = x1;
                    continue;
                } else if (x1 < x0 && x0 < xy[i * 2 - 2]) {
                    // They are both decreasing in x
                    last_e->xmin = x1;
                    continue;
                }
            }
            add_edge(&e[n++], x0, y0, x1, y1);
        }
        if (xy[i * 2] != xy[0] || xy[i * 2 + 1] != xy[1]) {
            add_edge(&e[n++], xy[i * 2], xy[i * 2 + 1], xy[0], xy[1]);
        }
        polygon_generic(im, n, e, ink, 0, hline32, mask);
        free(e);

    } else {
        /* Outline */
        if (width == 1) {
            for (i = 0; i < count - 1; i++) {
                line(
                    im,
                    xy[i * 2],
                    xy[i * 2 + 1],
                    xy[i * 2 + 2],
                    xy[i * 2 + 3],
                    ink,
                    point32,
                    hline32
                );
            }
            line(
                im,
                xy[i * 2],
                xy[i * 2 + 1],
                xy[0],
                xy[1],
                ink,
                point32,
                hline32
            );
        } else {
            for (i = 0; i < count - 1; i++) {
                ImagingDrawWideLine(
                    im,
                    xy[i * 2],
                    xy[i * 2 + 1],
                    xy[i * 2 + 2],
                    xy[i * 2 + 3],
                    ink_,
                    width,
                    op,
                    mask
                );
            }
            ImagingDrawWideLine(
                im, xy[i * 2], xy[i * 2 + 1], xy[0], xy[1], ink_, width, op, mask
            );
        }
    }

    return 0;
}

// Imagine 2D plane and ellipse with center in (0, 0) and semi-major axes a and b.
// Then quarter_* stuff approximates its top right quarter (x, y >= 0) with integer
// points from set {(2x+x0, 2y+y0) | x,y in Z} where x0, y0 are from {0, 1} and
// are such that point (a, b) is in the set.

typedef struct {
    int32_t a, b, cx, cy, ex, ey;
    int64_t a2, b2, a2b2;
    int8_t finished;
} quarter_state;

inline void
quarter_init(quarter_state *s, int32_t a, int32_t b) {
    if (a < 0 || b < 0) {
        s->finished = 1;
    } else {
        s->a = a;
        s->b = b;
        s->cx = a;
        s->cy = b % 2;
        s->ex = a % 2;
        s->ey = b;
        s->a2 = (int64_t)a * a;
        s->b2 = (int64_t)b * b;
        s->a2b2 = s->a2 * s->b2;
        s->finished = 0;
    }
}

// deviation of the point from ellipse curve, basically a substitution
// of the point into the ellipse equation
inline int64_t
quarter_delta(quarter_state *s, int64_t x, int64_t y) {
    return llabs(s->a2 * y * y + s->b2 * x * x - s->a2b2);
}

inline int8_t
quarter_next(quarter_state *s, int32_t *ret_x, int32_t *ret_y) {
    if (s->finished) {
        return -1;
    }
    *ret_x = s->cx;
    *ret_y = s->cy;
    if (s->cx == s->ex && s->cy == s->ey) {
        s->finished = 1;
    } else {
        // Bresenham's algorithm, possible optimization: only consider 2 of 3
        // next points depending on current slope
        int32_t nx = s->cx;
        int32_t ny = s->cy + 2;
        int64_t ndelta = quarter_delta(s, nx, ny);
        if (nx > 1) {
            int64_t newdelta = quarter_delta(s, s->cx - 2, s->cy + 2);
            if (ndelta > newdelta) {
                nx = s->cx - 2;
                ny = s->cy + 2;
                ndelta = newdelta;
            }
            newdelta = quarter_delta(s, s->cx - 2, s->cy);
            if (ndelta > newdelta) {
                nx = s->cx - 2;
                ny = s->cy;
            }
        }
        s->cx = nx;
        s->cy = ny;
    }
    return 0;
}

// quarter_* stuff can "draw" a quarter of an ellipse with thickness 1, great.
// Now we use ellipse_* stuff to join all four quarters of two different sized
// ellipses and receive horizontal segments of a complete ellipse with
// specified thickness.
//
// Still using integer grid with step 2 at this point (like in quarter_*)
// to ease angle clipping in future.

typedef struct {
    quarter_state st_o, st_i;
    int32_t py, pl, pr;
    int32_t cy[4], cl[4], cr[4];
    int8_t bufcnt;
    int8_t finished;
    int8_t leftmost;
} ellipse_state;

inline void
ellipse_init(ellipse_state *s, int32_t a, int32_t b, int32_t w) {
    s->bufcnt = 0;
    s->leftmost = a % 2;
    quarter_init(&s->st_o, a, b);
    if (w < 1 || quarter_next(&s->st_o, &s->pr, &s->py) == -1) {
        s->finished = 1;
    } else {
        s->finished = 0;
        quarter_init(&s->st_i, a - 2 * (w - 1), b - 2 * (w - 1));
        s->pl = s->leftmost;
    }
}

inline int8_t
ellipse_next(ellipse_state *s, int32_t *ret_x0, int32_t *ret_y, int32_t *ret_x1) {
    if (s->bufcnt == 0) {
        if (s->finished) {
            return -1;
        }
        int32_t y = s->py;
        int32_t l = s->pl;
        int32_t r = s->pr;
        int32_t cx = 0, cy = 0;
        int8_t next_ret;
        while ((next_ret = quarter_next(&s->st_o, &cx, &cy)) != -1 && cy <= y) {
        }
        if (next_ret == -1) {
            s->finished = 1;
        } else {
            s->pr = cx;
            s->py = cy;
        }
        while ((next_ret = quarter_next(&s->st_i, &cx, &cy)) != -1 && cy <= y) {
            l = cx;
        }
        s->pl = next_ret == -1 ? s->leftmost : cx;

        if ((l > 0 || l < r) && y > 0) {
            s->cl[s->bufcnt] = l == 0 ? 2 : l;
            s->cy[s->bufcnt] = y;
            s->cr[s->bufcnt] = r;
            ++s->bufcnt;
        }
        if (y > 0) {
            s->cl[s->bufcnt] = -r;
            s->cy[s->bufcnt] = y;
            s->cr[s->bufcnt] = -l;
            ++s->bufcnt;
        }
        if (l > 0 || l < r) {
            s->cl[s->bufcnt] = l == 0 ? 2 : l;
            s->cy[s->bufcnt] = -y;
            s->cr[s->bufcnt] = r;
            ++s->bufcnt;
        }
        s->cl[s->bufcnt] = -r;
        s->cy[s->bufcnt] = -y;
        s->cr[s->bufcnt] = -l;
        ++s->bufcnt;
    }
    --s->bufcnt;
    *ret_x0 = s->cl[s->bufcnt];
    *ret_y = s->cy[s->bufcnt];
    *ret_x1 = s->cr[s->bufcnt];
    return 0;
}

static int
ellipseNew(
    Imaging im,
    int x0,
    int y0,
    int x1,
    int y1,
    const void *ink_,
    int fill,
    int width,
    int op
) {
    uint32_t ink;
    ink = *static_cast<const uint32_t *>(ink_);

    int a = x1 - x0;
    int b = y1 - y0;
    if (a < 0 || b < 0) {
        return 0;
    }
    if (fill) {
        width = a + b;
    }

    ellipse_state st;
    ellipse_init(&st, a, b, width);
    int32_t X0, Y, X1;
    while (ellipse_next(&st, &X0, &Y, &X1) != -1) {
        hline32(
            im, x0 + (X0 + a) / 2, y0 + (Y + b) / 2, x0 + (X1 + a) / 2, ink, NULL
        );
    }
    return 0;
}

#undef CEIL
#undef FLOOR
#undef ROUND_UP
#undef ROUND_DOWN
}
inline void Image::polygon(const Points& p,uint32_t c) {
    if(p.size()<2) return;
    std::vector<int> xy;
    for(auto [x,y]:p){xy.push_back(int(x));xy.push_back(int(y));}
    detail::ImagingDrawPolygon(this,int(p.size()),xy.data(),&c,1,1,0,nullptr);
}
inline void Image::line(const Points& p,uint32_t c,int width) {
    for(size_t i=1;i<p.size();++i){
        auto [x,y]=p[i-1]; auto [u,v]=p[i];
        if(width>1) detail::ImagingDrawWideLine(this,x,y,u,v,&c,width,0,nullptr);
        else detail::line(this,x,y,u,v,c,detail::point32,detail::hline32);
    }
    if(width<=1 && !p.empty()) detail::point32(this,p.back().first,p.back().second,c);
}
inline void Image::rectangle(double x,double y,double u,double v,uint32_t c,int width){
    detail::ImagingDrawRectangle(this,x,y,u,v,&c,!width,width,0);
}
inline void Image::ellipse(double x,double y,double u,double v,uint32_t c,int width){
    detail::ellipseNew(this,x,y,u,v,&c,!width,width,0);
}
inline Image Image::resize(int width,int height) const {
    // Разделимый фильтр Lanczos с радиусом 3 и весами 2^22.
    auto pass=[](const Image& src,int n,bool row) {
        Image dst(row?n:src.w,row?src.h:n);
        int size=row?src.w:src.h;
        double scale=double(size)/n, radius=std::max(1.,scale);
        auto sinc=[](double x){x*=3.14159265358979323846;return x?std::sin(x)/x:1.;};
        for(int i=0;i<n;++i){
            double center=(i+0.5)*scale;
            int lo=std::max(0,int(center-3*radius+0.5)),hi=std::min(size,int(center+3*radius+0.5));
            std::vector<double> weights;
            double sum=0;
            for(int j=lo;j<hi;++j){
                double x=(j-center+0.5)/radius;
                double f=(x>=-3 && x<3)?sinc(x)*sinc(x/3):0;
                weights.push_back(f);
                sum+=f;
            }
            std::vector<int> coeff;
            for(double f:weights) coeff.push_back(int(std::round(f/sum*4194304)));
            for(int k=0;k<(row?src.h:src.w);++k){
                uint32_t color=0;
                for(int bit=0;bit<32;bit+=8){
                    int v=1<<21;
                    for(int j=lo;j<hi;++j)
                        v+=int((src.pixels[row?k*src.w+j:j*src.w+k]>>bit)&255)*coeff[j-lo];
                    color|=uint32_t(std::clamp(v>>22,0,255))<<bit;
                }
                dst.pixels[row?k*n+i:i*src.w+k]=color;
            }
        }
        return dst;
    };
    return pass(pass(*this,width,true),height,false);
}
}
