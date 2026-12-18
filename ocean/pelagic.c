// Linux x86-64. Stream the image in columns to avoid storing a full frame.
#define N 256
#define W 1200
#define PERIOD 600
#define F 1680.f
#define SUN_X .228f
#define SUN_Y .164f
#define LENS 9
typedef struct {
    float x, y;
} Pair;
typedef float Vec __attribute__((vector_size(16)));
typedef struct {
    unsigned char r, g, b;
} Pixel;
static Pair phase[4096], field[N * N], offset[N * N];
// Each sea sample holds height, the two surface slopes and horizontal compression.
static Vec sea[3][N * N], film[LENS][W];
static Pixel output[W];
static int reverse[N];
static float eye, drift, horizon, roll;
static const float span[] = {23.f, 3.37f, .483f};
static float sq(float x) {
    return x * x;
}
static float max(float a, float b) {
    return a > b ? a : b;
}
static float sat(float x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
static float smooth(float x) {
    x = sat(x);
    return x * x * (3 - 2 * x);
}
static int index2(int x, int z) {
    return (z & 255) * N + (x & 255);
}
static float hash(unsigned n) {
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return (n >> 8) * (1.f / 16777216) - .5f;
}
static Pair mul(Pair a, Pair b) {
    return (Pair){a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x};
}
static void fft(Pair *a, int stride) {
    for (int i = 0; i < N; i++)
        if (reverse[i] > i) {
            Pair tmp = a[i * stride];
            a[i * stride] = a[reverse[i] * stride];
            a[reverse[i] * stride] = tmp;
        }
    for (int m = 1; m < N; m *= 2)
        for (int i = 0; i < N; i += 2 * m)
            for (int j = 0; j < m; j++) {
                Pair *p = a + (i + j) * stride, *q = p + m * stride;
                Pair t = mul(*q, phase[j * (2048 / m)]);
                *q = (Pair){p->x - t.x, p->y - t.y};
                p->x += t.x;
                p->y += t.y;
            }
}
static void transform(Pair *p) {
    for (int i = 0; i < N; i++)
        fft(p + i * N, 1);
    for (int i = 0; i < N; i++)
        fft(p + i, N);
}
static Pair lookup(Pair *map, float x, float z) {
    int i = __builtin_floorf(x), j = __builtin_floorf(z);
    Pair a = map[index2(i, j)], b = map[index2(i + 1, j)];
    Pair c = map[index2(i, j + 1)], d = map[index2(i + 1, j + 1)];
    x -= i;
    z -= j;
    return (Pair){mix(mix(a.x, b.x, x), mix(c.x, d.x, x), z),
                  mix(mix(a.y, b.y, x), mix(c.y, d.y, x), z)};
}
static Vec sample(int l, float x, float z) {
    int i = __builtin_floorf(x), j = __builtin_floorf(z);
    Vec *m = sea[l];
    x -= i;
    z -= j;
    Vec a = m[index2(i, j)] * (1 - x) + m[index2(i + 1, j)] * x;
    Vec b = m[index2(i, j + 1)] * (1 - x) + m[index2(i + 1, j + 1)] * x;
    return a + (b - a) * z;
}
static void waves(int layer, int frame) {
    const float amplitude[] = {.335f, .031f, .0038f};
    const float direction[] = {.31f, -.72f, .21f};
    float length = span[layer], cells = N / length;
    for (int i = 0; i < N * N; i++)
        offset[i] = (Pair){0, 0};
    for (int j = -128; j < 128; j++)
        for (int i = -128; i < 128; i++) {
            int q = index2(i, j);
            float k2 = i * i + j * j, k = __builtin_sqrtf(k2);
            float wind = (j + direction[layer] * i) / (k + .001f);
            if (wind <= 0 || k >= 63) {
                field[q] = (Pair){0, 0};
                continue;
            }
            unsigned key = q + layer * N * N;
            float a =
                amplitude[layer] * (.33f + .67f * wind * wind) * (.99f + .78f * hash(key + 910137));
            a *= smooth((k - 1) / (layer ? 4.5f : 2.4f)) * smooth((63 - k) / 32) / k2;
            // Quantize deep-water dispersion to complete cycles over ten seconds.
            int cycles = (int)(.5f + __builtin_sqrtf(156.13f * k / (length * 2.15f)));
            int angle = (int)(hash(key) * 4096) + cycles * frame * 4096 / PERIOD;
            Pair p = phase[angle & 4095];
            field[q] = (Pair){a * p.x, a * p.y};
            // Pack the two horizontal displacements in one complex inverse FFT.
            Pair axis = {i * .5f * a / k, j * .5f * a / k};
            offset[q] = mul(axis, (Pair){-p.y, p.x});
            offset[index2(-i, -j)] = mul(axis, (Pair){-p.y, -p.x});
        }
    transform(field);
    transform(offset);
    // Invert the horizontal motion on the grid, then differentiate the displaced surface.
    float chop = cells * (layer == 0 ? 1.36f : 1.05f);
    Vec *m = sea[layer];
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            Pair d = offset[j * N + i];
            for (int n = 0; n < 3; n++)
                d = lookup(offset, i - chop * d.x, j - chop * d.y);
            float x = i - chop * d.x, z = j - chop * d.y;
            Pair h = lookup(field, x, z);
            float compress = lookup(offset, x - 1, z).x - lookup(offset, x + 1, z).x +
                             lookup(offset, x, z - 1).y - lookup(offset, x, z + 1).y;
            m[j * N + i] = (Vec){h.x, 0, 0, .5f * chop * compress};
        }
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            int n = j * N + i;
            m[n][1] = (m[index2(i + 1, j)][0] - m[index2(i - 1, j)][0]) * (.5f * cells);
            m[n][2] = (m[index2(i, j + 1)][0] - m[index2(i, j - 1)][0]) * (.5f * cells);
            if (layer == 0) {
                // Keep the elevation of the highest obstruction on the path to the sun.
                float slope = 0;
                for (int r = 2; r <= 54; r += 1 + r / 5) {
                    float height = m[index2(i + (int)(r * SUN_X + .5f), j + r)][0];
                    slope = max(slope, (height - m[n][0]) * cells / r);
                }
                field[n].x = slope;
            }
        }
}
static float noise(float x, float y) {
    int i = __builtin_floorf(x), j = __builtin_floorf(y);
    unsigned n = i + j * 127;
    x -= i;
    y -= j;
    x = x * x * (3 - 2 * x);
    y = y * y * (3 - 2 * y);
    return mix(mix(hash(n), hash(n + 1), x), mix(hash(n + 127), hash(n + 128), x), y);
}
static const Vec sunlight = {1, .774f, .535f, 0};
static Vec atmosphere(float y, float d) {
    float mist = 1 / (1 + 14 * max(y, 0));
    float halo = .94f / (1 + 26 * d) + 2.19f / (1 + 232 * d);
    return (Vec){.016f, .159f, .412f, 0} + (Vec){.54f, .58f, .52f, 0} * mist + sunlight * halo;
}
static float clouds(float u, float y, int octaves) {
    float x = 1.32f * u / (y + .044f), z = .77f / (y + .044f);
    z += .44f * noise(x * 1.73f, z * 1.88f);
    float cloud = 0, weight = 1;
    for (int i = 0; i < octaves; i++) {
        cloud += noise(x, z) * weight;
        float q = 1.76f * x + 1.08f * z;
        z = 1.76f * z - 1.08f * x;
        x = q;
        weight *= .61f;
    }
    return smooth((cloud - .019f) * 2.25f) * sat(22 * y);
}
static Vec sky(float u, float y) {
    float d = sq(u - SUN_X) + sq(y - SUN_Y);
    float veil = clouds(u, y, 7);
    Vec sky = atmosphere(y, d);
    sky += ((Vec){1.285f, 1.13f, 1.07f, 0} - sky) * (.36f * veil);
    return sky + sunlight * ((1 - .42f * veil) * (1.57f / (1 + 980 * d) + 34 / (1 + 51000 * d)));
}
static Vec shade(float u, float v, Vec a, Vec b, Vec c, float slope, float detail, Vec air, float x,
                 float z) {
    float h = a[0] + b[0];
    float crest = a[3] + .78f * b[3] + .86f * c[3];
    float gust = .19f + 1.09f * sat(.5f + 1.4f * a[3] + 1.5f * h + 17 * b[0]);
    float dx = a[1] + b[1] + c[1] * gust, dz = a[2] + b[2] + c[2] * gust;
    float n2 = 1 + dx * dx + dz * dz, v2 = 1 + u * u + v * v;
    float ndv = max(.001f, v + dx * u + dz);
    float mu = ndv / __builtin_sqrtf(n2 * v2);
    float fresnel = .0204f + .9796f * sq(sq(1 - mu)) * (1 - mu);
    float t = 2 * ndv / n2;
    float rx = u - t * dx, ry = t - v, rz = 1 - t * dz;
    float sx = rx - SUN_X * rz, sy = ry - SUN_Y * rz;
    float d = sq(sx) + sq(sy);
    float visibility = smooth(.5f + 9 * (SUN_Y - slope));
    float escape = smooth(.65f + 5.2f * (ry - .67f * slope));
    // Unresolved wavelets broaden the reflected solar disc towards the horizon.
    float width = .000235f + .00094f * sq(1 - detail) + .00043f * gust;
    float glint = .091f * width / sq(width + sq(sx) * 1.89f + sq(sy) * .66f);
    Vec sky = atmosphere(ry, d);
    if (ry > 0) {
        float cover = clouds(rx, ry, 3);
        sky += ((Vec){1.14f, 1.03f, .92f, 0} - sky) * (.38f * cover);
    }
    sky += sunlight * (visibility * glint);
    Vec spec = sky;
    if (escape < 1) {
        // Rays below the local horizon pick up light from the next wave face.
        float distance = .052f / max(.06f, slope - ry);
        Vec face =
            sample(0, (x + rx * distance) * (N / span[0]), (z + rz * distance) * (N / span[0]));
        float reflected = max(0, 2 * face[2] - ry);
        float spread = sq(sx) + sq(reflected - SUN_Y);
        Vec bounce = atmosphere(reflected, spread) * (.44f / (1 + 8 * reflected));
        spec = bounce + (sky - bounce) * escape;
    }
    float thin = smooth(-.175f + 2.8f * h + .96f * a[3] + .77f * b[3]);
    float scatter = thin * (.21f + .79f * visibility) * sat(.54f + dz * 1.7f);
    Vec volume = (Vec){.002f, .019f, .056f, 0} + scatter * (Vec){.015f, .158f, .153f, 0};
    Vec water = volume + (spec - volume) * fresnel;
    if (crest > .35f) {
        float lace = noise(31 * x + 11 * b[0], 67 * z) + .75f * noise(116 * x, 148 * z) +
                     .47f * noise(269 * x, 360 * z);
        float bubbles =
            smooth((crest - .35f) * 2.85f) * smooth((crest + .19f * h + .52f * lace - .6f) * 5);
        Vec foam = (Vec){.33f, .44f, .58f, 0} + sunlight * (.52f * visibility);
        water += (foam - water) * (.7f * bubbles * smooth(v * 7));
    }
    float fog = .018f / (.45f + v * 7) + .56f / (1 + sq(v * 43));
    return water + (air - water) * fog +
           sunlight * (.035f / (1 + sq((u - SUN_X) * 5) + sq(v * 1.7f)));
}
static unsigned char expose(float light, float grain) {
    float hot = max(0, light - .55f);
    float tone = light - hot + hot / (1 + hot * 1.94f);
    return 255 * sat(__builtin_sqrtf(tone) + grain);
}
static Vec filter(Vec a, Vec b, Vec c, Vec d, Vec e) {
    return a * .68f + b * .137f + c * .017f + d * .004f + e * .002f;
}
static void render(int col) {
    Vec scan[W + 8], *column = scan + 4;
    float u = (col - W / 2) / F, line = horizon + roll * u;
    Vec air = atmosphere(0, sq(u - SUN_X) + sq(SUN_Y));
    int bottom = W - 1;
    float limit = W;
    Vec sum = {0};
    // Integrate front to back in projected depth, keeping the first surface at each pixel.
    for (float p = 1320; p > 4; p -= p < 170 ? .19f : .53f) {
        float z = F * eye / p, x = u * z + drift;
        float i = x * (N / span[0]), j = z * (N / span[0]);
        Vec a = sample(0, i, j);
        Pair wave = lookup(field, i, j);
        x += wave.y * .26f;
        z += wave.y * .7f;
        Vec b = sample(1, x * (N / span[1]), z * (N / span[1])) * sat(p / 170);
        b *= .63f + .68f * sat(.57f + 2 * a[3] + 1.1f * a[0]);
        float row = line + p * (1 - (a[0] + b[0]) / eye);
        if (row >= limit)
            continue;
        float detail = smooth((p - 85) / 407);
        Vec c = sample(2, (x - .31f * b[0]) * (N / span[2]), (z + .58f * b[0]) * (N / span[2])) *
                detail;
        Vec color = shade(u, (row - line) / F, a, b, c, wave.x, detail, air, x, z);
        while (bottom >= row) {
            column[bottom] = sum + color * (limit - bottom);
            limit = bottom--;
            sum = (Vec){0};
        }
        sum += color * (limit - row);
        limit = row;
    }
    column[bottom] = sum + sky(u, (line - bottom) / F) * (limit - bottom);
    bottom--;
    for (; bottom >= 0; bottom--)
        column[bottom] = sky(u, (line - bottom) / F);

    // Scatter light in linear space before the camera response clips hot glints.
    for (int i = 1; i <= 4; i++)
        column[-i] = column[0], column[W - 1 + i] = column[W - 1];
    Vec *vertical = film[(col + 4) % LENS];
    for (int i = 0; i < W; i++) {
        Vec *p = column + i;
        vertical[i] = filter(p[0], p[1] + p[-1], p[2] + p[-2], p[3] + p[-3], p[4] + p[-4]);
    }
    if (col < 4)
        return;
    for (int i = 0; i < W; i++) {
#define TAP(k) film[(col + LENS + (k)) % LENS][i]
        Vec rgb =
            filter(TAP(0), TAP(1) + TAP(-1), TAP(2) + TAP(-2), TAP(3) + TAP(-3), TAP(4) + TAP(-4));
#undef TAP
        float grain = hash(col * W + i) * .006f;
        output[i] = (Pixel){expose(rgb[0], grain), expose(rgb[1], grain), expose(rgb[2], grain)};
    }
    long left = sizeof output;
    char *data = (char *)output;
    while (left) {
        long n;
        __asm__ volatile("syscall"
                         : "=a"(n)
                         : "a"(1), "D"(1), "S"(data), "d"(left)
                         : "rcx", "r11", "memory");
        if (n <= 0)
            __asm__ volatile("syscall" ::"a"(60), "D"(1));
        data += n;
        left -= n;
    }
}
__attribute__((force_align_arg_pointer)) void _start(void) {
    for (int i = 0; i < 4096; i++) {
        double t = i * 6.283185307179586 / 4096;
        __asm__("fsincos" : "=t"(phase[i].x), "=u"(phase[i].y) : "0"(t));
    }
    for (int i = 1; i < N; i++)
        reverse[i] = reverse[i / 2] / 2 + (i & 1) * 128;
    for (int f = 100; f < 100 + PERIOD; f++) {
        int angle = f * 4096 / PERIOD;
        Pair a = phase[angle & 4095], b = phase[(2 * angle + 702) & 4095];
        eye = 1.46f + .052f * b.y + .023f * a.x;
        drift = .105f * a.y + .039f * b.x;
        horizon = 355 + 5 * a.x + 3 * b.y;
        roll = 5 * b.x;
        // Finish with the swell: rendering uses its shadow and drift in field.
        waves(2, f);
        waves(1, f);
        waves(0, f);
        for (int i = -4; i < W + 4; i++)
            render(i);
    }
    __asm__ volatile("syscall" ::"a"(60), "D"(0));
}
