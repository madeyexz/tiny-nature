// Thick boughs form one surface. Narrow the list of candidate limbs once per
// image tile, then follow rays through the union of tapered capsules.
struct Segment {
    V a, d, axis;
    float r, dr;
};
struct Grove {
    Segment list[256];
    int count;
    float distance(V p) const {
        float d = 30;
        for (int i = 0; i < count; i++) {
            const Segment &b = list[i];
            V q = p - b.a;
            float t = sat(dot(q, b.axis));
            float r = b.r + b.dr * t;
            float f = length(q - b.d * t) - r;
            float k = .087f + .091f * r;
            float h = maxf(0, k - absf(f - d));
            d = minf(f, d) - .25f * h * h / k;
        }
        return d;
    }
};
// Rest-space coordinates let the deep furrows move with the limbs. Grain
// turns outward at each fork and expands around an old pruning scar.
static V grainSpace(V p) {
    p = p * 2 - bend(p);
    float arm = ramp(.32f, .92f, absf(p.x)) * ramp(1.7f, 2.6f, p.y);
    float side = p.x > 0 ? 1 : -1;
    float base = p.x > 0 ? 3.52f : 2.58f;
    float slope = p.x > 0 ? .35f : .57f;
    float a = mix(p.x, side * (.49f + absf(p.x) * slope - (p.y - base)), arm);
    float b = mix(p.y, base + .85f * absf(p.x) + .33f * (p.y - base), arm);
    float scar = sq((p.x - .074f) * 11) + sq((p.y - 1.94f) * 6.4f);
    a += (.074f - p.x) * .78f / (1 + scar);
    a += .026f * sin1(b * .53f + p.z * .33f) + .07f * noise(a * 4.2f + p.z, 2.3f * b);
    return {a, b, p.z};
}
static float relief(V p) {
    V q = grainSpace(p);
    float x = q.x + .33f * q.z;
    float broad = noise(x * 14, q.y * 2.2f + q.z);
    float channel = noise(x * 43 + 1.13f * broad, q.y * 6.1f - .46f * broad);
    return .028f * (broad - .5f) + .009f * (channel - .5f);
}
static V weather(V p, V normal) {
    V q = grainSpace(p);
    float x = q.x + .33f * q.z;
    float broad = noise(x * 14, q.y * 2.2f + q.z);
    float groove = noise(x * 43 + 1.13f * broad, q.y * 6.1f - .46f * broad);
    float fine = noise(x * 211, q.y * 108);
    float plates = noise(x * 88 + fine * .61f, q.y * 21 + groove * 1.2f);
    float fleck = noise(x * 372 + groove, q.y * 256);
    float furrow = ramp(.28f, .58f, groove + .31f * (plates - .5f));
    float lightness =
        (.25f + .61f * broad + .71f * furrow) * (.16f + .78f * plates + .67f * fine + .24f * fleck);
    float lichen =
        ramp(.716f, .88f, noise(x * 11, q.y * 9) + .28f * (fine - .5f) + .43f * (fleck - .5f));
    float moss = ramp(.62f, .05f, p.y) * sat(.6f + noise(q.x * 16, q.z * 7) - .79f * groove);
    V wood = mix(V{.153f, .104f, .071f}, V{.282f, .289f, .213f}, lichen);
    wood = mix(wood, V{.112f, .119f, .024f}, moss * .83f);
    float open = skyLight(p);
    float reach = dapple(light(p), .035f);
    float ndl = sat(dot(normal, sun) + .49f * (plates - .5f) + .31f * (fleck - .5f));
    float form = .28f + 1.14f * sat(.41f - .54f * normal.x + .33f * normal.y);
    V bounce = (V{.48f, .57f, .67f} * (.26f + .65f * open) + V{.158f, .114f, .044f}) * form;
    float contact = mix(.39f, 1, ramp(.1f, .59f, p.y));
    return wood * (bounce + V{3.23f, 2.67f, 1.72f} * (reach * ndl)) * (lightness * contact) +
           V{.004f, .006f, .009f};
}
static void trunk() {
    struct Bound {
        float l, r, t, b, z0, z1;
    };
    Bound limits[256];
    if (scaffold > 256)
        quit(4);
    for (int i = 0; i < scaffold; i++) {
        const Wood &b = wood[i];
        V p = project(b.a), q = project(b.b);
        float width = maxf(b.r, b.s) + .12f;
        float front = minf(p.z, q.z) - width;
        float rad = width * W * focal / front * 1.16f;
        limits[i] = {minf(p.x, q.x) - rad,
                     maxf(p.x, q.x) + rad,
                     minf(p.y, q.y) - rad,
                     maxf(p.y, q.y) + rad,
                     front,
                     maxf(p.z, q.z) + width};
    }
    constexpr int tile = 32;
    for (int j = 0; j < W; j += tile)
        for (int i = 0; i < W; i += tile) {
            Grove scene;
            scene.count = 0;
            float start = 100, end = 0;
            for (int k = 0; k < scaffold; k++) {
                Bound box = limits[k];
                if (box.l > i + tile || box.r < i || box.t > j + tile || box.b < j)
                    continue;
                start = minf(start, box.z0);
                end = maxf(end, box.z1);
                const Wood &s = wood[k];
                V d = s.b - s.a;
                float inv = 1 / dot(d, d);
                scene.list[scene.count++] = {s.a, d, d * inv, s.r, s.s - s.r};
            }
            if (!scene.count)
                continue;
            for (int y = j; y < j + tile && y < W; y++)
                for (int x = i; x < i + tile && x < W; x++) {
                    V ray = {((x + .5f - dx) / W - center) / focal,
                             (horizon - (y + .5f - dy) / W) / focal, 1};
                    Pixel &pixel = image[y * W + x];
                    float z = start, stop = minf(end, pixel.depth);
                    for (int step = 0; step < 44 && z < stop; step++) {
                        V p = V{0, eye, -camera} + ray * z;
                        float dist = scene.distance(p);
                        if (dist < .028f) {
                            dist -= relief(p);
                            if (dist < .00067f) {
                                V normal = {};
                                constexpr V stencil[] = {
                                    {1, 1, 1}, {-1, -1, 1}, {-1, 1, -1}, {1, -1, -1}};
                                for (V d : stencil) {
                                    V s = p + d * .0035f;
                                    normal = normal + d * (scene.distance(s) - relief(s) * .63f);
                                }
                                pixel = {weather(p, unit(normal)), z};
                                break;
                            }
                        }
                        z += dist * .82f;
                    }
                }
        }
}
