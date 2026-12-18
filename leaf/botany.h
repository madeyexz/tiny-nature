// Material coordinates are measured in blade lengths. Bake the small-scale
// structure in the rest pose, so even the finest veins stay fixed in a gust.
static float textureNoise(float x, float y) {
    float s = 0, w = .57f;
    for (int i = 0; i < 6; i++) {
        s += w * noise(x, y);
        float a = 1.76f * x - 1.12f * y;
        y = 1.12f * x + 1.76f * y;
        x = a;
        w *= .48f;
    }
    return s;
}
static float cells(float x, float y) {
    int a = floori(x), b = floori(y);
    float d0 = 10, d1 = 10;
    for (int i = a - 1; i <= a + 1; i++)
        for (int j = b - 1; j <= b + 1; j++) {
            U h = hash(i + 9283u * j);
            float d =
                sq(i + .12f + .76f * fraction(h) - x) + sq(j + .12f + .76f * fraction(hash(h + 75)) - y);
            d1 = minf(d1, maxf(d, d0));
            d0 = minf(d0, d);
        }
    return root(d1) - root(d0);
}
struct Tissue {
    float pigment, ribs, bump, spot;
};
constexpr int X = 944, Y = 600, N = 6;
static Tissue tissue[N][X * Y];
static void cuticle(int k) {
    float shift = 5.78f * k;
    for (int y = 0; y < Y; y++)
        for (int x = 0; x < X; x++) {
            float u = (x + .5f) / X, v = 2 * (y + .5f) / Y - 1;
            float a = u + shift, b = .315f * v;
            float f = textureNoise(a * 9, b * 10) - .5f;
            float m = textureNoise(a * 65, b * 65) - .5f;
            float dust = noise(a * 614, b * 642) - .5f;
            float r = absf(v);
            float sway = r * (.009f * m + .022f * f);
            float mid = sat(1.23f - r / (.003f + .013f * (1 - u)));
            float veins = 0, relief = 0, web = 0;
            float row = u - (.139f + .074f * u) * r - .082f * r * r + sway;
            int j = floori(row * 9.6f);
            for (int i = j - 2; i <= j + 2; i++) {
                U id = hash(41 * k + 173u * i + (v > 0 ? 839 : 139));
                float origin = (i + .54f + .41f * fraction(id) + (v > 0 ? .15f : 0)) / 9.6f;
                if (origin < .014f || origin > .961f)
                    continue;
                float delta = row - origin - (.072f * fraction(hash(id)) - .036f) * r -
                              .012f * sin1(r + .07f * i) * r;
                float width = .0042f * (1 - .75f * r) * (.72f + .42f * fraction(hash(id + 81))) *
                              (1.14f - .42f * u);
                float taper = ramp(.011f, .13f, r) * ramp(1.05f, .62f, r);
                float rib = sat(1.19f - absf(delta) / width);
                veins = maxf(veins, rib * (1 - .44f * r));
                relief += .247f * delta / (.002f + absf(delta)) * ramp(.073f, .001f, absf(delta)) -
                          .22f * sat(1 - absf(delta) / (.003f + width));
                float fork =
                    r + .17f * delta - 1.21f * absf(delta) + .026f * noise(a * 38, b * 37) + .054f * f;
                float line = fork * (7.4f + fraction(hash(id + 1)) * 4) + fraction(id) + .064f * m;
                web = maxf(web, taper * sat(1 - absf(line - floori(line + .5f)) * 14) *
                                    ramp(.071f, .021f, absf(delta)));
            }
            float veinlets = cells(a * 46 + 1.08f * f + .47f * m, b * 50 - .33f * f + .68f * m);
            float micro = cells(a * 124 + f + 1.02f * m, b * 132 - .6f * f - .76f * m);
            float minor = sat(1 - 8 * veinlets) * .162f + sat(1 - 6 * micro) * .077f + .27f * web;
            float ribs = mid * 1.18f + veins * .89f + minor;
            float pigment = .41f + f * .56f + .26f * m + .103f * dust + .17f * r - .048f * u + .119f * v;
            float bump = relief + .17f * m + .117f * dust + .08f * (micro - .5f) + .11f * f;
            float lesion =
                ramp(.832f, .936f,
                     noise(63 * a, 67 * b) * .74f + noise(13 * a, 11 * b) * .26f + .086f * dust);
            lesion = maxf(lesion, ramp(.919f, .999f, noise(231 * a, 242 * b) + .12f * m) *
                                      ramp(.56f, .75f, noise(18 * a, 19 * b)));
            tissue[k][x + y * X] = {pigment, ribs, bump, lesion};
        }
}
static Tissue blend(Tissue a, Tissue b, float w) {
    return {mix(a.pigment, b.pigment, w), mix(a.ribs, b.ribs, w), mix(a.bump, b.bump, w),
            mix(a.spot, b.spot, w)};
}
static Tissue sampleLeaf(int type, float u, float v) {
    float x = sat(u) * (X - 2), y = sat(.5f + .5f * v) * (Y - 2);
    int i = int(x), j = int(y);
    x -= i;
    y -= j;
    Tissue *p = tissue[type] + i + j * X;
    return blend(blend(p[0], p[1], x), blend(p[X], p[X + 1], x), y);
}
// The midrib arches under gravity. Lobes on either side fold independently,
// and the finer teeth on the margin follow the side veins.
struct Blade {
    V stem, axis, across, normal;
    float seed, shade, curl, twist;
    int type;
    explicit Blade(int id) {
        const Leaf &l = foliage[id];
        stem = l.base;
        axis = l.axis;
        across = l.halfWidth * -1;
        normal = unit(cross(axis, across));
        type = hash(id + 12) % N;
        seed = fraction(hash(id * 71 + 32));
        shade = l.tint;
        float flutter = pressure(stem) * sin1(seed + time * 13);
        curl = .099f + .096f * seed + .029f * flutter;
        twist = (fraction(hash(id * 191)) - .5f) * .71f + .072f * flutter;
    }
    V point(float u, float s, float &v) const {
        float bulge = maxf(0, 4 * u * (1 - u));
        float profile = root(bulge) * (.55f + .45f * root(bulge)) * (1.16f - .39f * u) *
                        (1 - .84f * ramp(.64f, 1.03f, u));
        float phase = seed + .46f * s;
        float edge = 1 + .048f * sin1(2.15f * u + phase) + .029f * sin1(5.3f * u - phase) +
                     .024f * (noise(32 * u, phase * 33) - .5f);
        float tooth = 33 * u + phase + .41f * sin1(u * 3.7f + phase);
        tooth -= floori(tooth);
        edge += .034f * (tooth - ramp(.88f, 1, tooth));
        edge -= .054f * root(sat(1 - sq((u - .26f - .27f * seed) * 74))) * sat(-s * 1.68f);
        v = s * profile * edge;
        float h = curl * bulge + .145f * absf(v) + twist * v * (u - .47f) +
                  .021f * v * sin1(u * 4 + phase) + .037f * v * v * sin1(5 * u + seed + .26f * s);
        float bow = bulge * (.24f * seed - .162f) + .049f * bulge * sin1(u + seed);
        return stem + axis * (.104f + .896f * u) + across * (v + bow) + normal * (h * length(across));
    }
};
