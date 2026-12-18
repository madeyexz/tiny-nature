// Irradiance from a low-resolution canopy volume. Each cell stores leaf area.
constexpr int G = 80;
static float canopy[G * G * G], irradiance[G * G * G];
static V grid(V p) {
    return p * 4.5f + V{40, 9, 40};
}
static int cell(int x, int y, int z) {
    return x + G * (y + G * z);
}
static float sampleVolume(const float *field, V p) {
    V u = grid(p);
    int x = int(u.x), y = int(u.y), z = int(u.z);
    float f = u.x - x, g = u.y - y, h = u.z - z;
    const float *a = field + cell(x, y, z);
    float front = mix(mix(a[0], a[1], f), mix(a[G], a[G + 1], f), g);
    a += G * G;
    return mix(front, mix(mix(a[0], a[1], f), mix(a[G], a[G + 1], f), g), h);
}
static float skyLight(V p) {
    return sampleVolume(irradiance, p);
}
// Sunlight scattered by a layer of foliage is greener than the incident sky.
// Sweep the light down the crown, sampling along the sun vector at each layer.
static float veiling[G * G * G];
static void ambient() {
    for (float &v : canopy)
        v = 0;
    for (int n = 0; n < leaves; n++) {
        const Leaf &l = foliage[n];
        V p = grid(l.base + l.axis * .5f);
        int x = int(p.x), y = int(p.y), z = int(p.z);
        float f = p.x - x, g = p.y - y, h = p.z - z;
        float area = length(l.halfWidth) * length(l.axis) * 17;
        for (int k = 0; k < 8; k++)
            canopy[cell(x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2))] +=
                area * (k & 1 ? f : 1 - f) * (k & 2 ? g : 1 - g) * (k & 4 ? h : 1 - h);
    }
    for (int y = G - 1; y >= 0; y--)
        for (int z = 0; z < G; z++)
            for (int x = 0; x < G; x++) {
                int index = cell(x, y, z);
                float light = 1;
                if (y < G - 1 && x && x < G - 1 && z && z < G - 1) {
                    float *v = irradiance + index + G;
                    light = .38f * v[0] + .155f * (v[1] + v[-1] + v[G * G] + v[-G * G]);
                }
                irradiance[index] = light / (1 + canopy[index] * .89f);
                float xSun = x + sun.x / sun.y, zSun = z + sun.z / sun.y;
                int a = floori(xSun), b = floori(zSun);
                float direct = 1;
                if (y < G - 1 && a >= 0 && a < G - 1 && b >= 0 && b < G - 1) {
                    float *s = veiling + cell(a, y + 1, b);
                    direct =
                        mix(mix(s[0], s[1], xSun - a), mix(s[G * G], s[G * G + 1], xSun - a), zSun - b);
                }
                veiling[index] = direct / (1 + canopy[index] * 1.56f);
            }
}

static float sunlight(V q, float bias) {
    int x = floori(q.x - .5f), y = floori(q.y - .5f);
    if (U(x) >= L - 1 || U(y) >= L - 1)
        return 1;
    float *a = shadow + x + y * L;
    float z = q.z - bias, u = q.x - x - .5f, v = q.y - y - .5f;
    return mix(mix(a[0] > z, a[1] > z, u), mix(a[L] > z, a[L + 1] > z, u), v);
}
// Average over the apparent disc of the sun. Nearby blockers have a tight
// penumbra; the dappled light cast by a distant bough is much softer.
static float dapple(V q, float bias) {
    int x = clamp(q.x, L), y = clamp(q.y, L);
    float gap = q.z - shadow[y * L + x];
    float r = shadowScale * (.0013f + .0037f * minf(4, maxf(gap, 0)));
    float a = sunlight(q, bias);
    if (gap < .05f && a > .993f)
        return 1;
    float b = sunlight(q + V{r, .27f * r, 0}, bias) + sunlight(q - V{r, .27f * r, 0}, bias) +
              sunlight(q + V{.27f * r, -r, 0}, bias) + sunlight(q - V{.27f * r, -r, 0}, bias);
    return a * .25f + b * .1875f;
}
// The same oriented leaf outline casts the shadow and forms the camera silhouette.
template <bool casting> static void drawLeaf(const Leaf &l) {
    V start = casting ? light(l.base) : project(l.base);
    V d = (casting ? light(l.base + l.axis) : project(l.base + l.axis)) - start;
    V w = (casting ? light(l.base + l.halfWidth) : project(l.base + l.halfWidth)) - start;
    float area = d.x * w.y - w.x * d.y;
    if (absf(area) < .08f)
        return;
    V mid = start + d * .5f;
    float rx = .5f * absf(d.x) + absf(w.x), ry = .5f * absf(d.y) + absf(w.y);
    constexpr int width = casting ? L : W;
    int x0 = clamp(floori(mid.x - rx), width), x1 = clamp(floori(mid.x + rx), width);
    int y0 = clamp(floori(mid.y - ry), width), y1 = clamp(floori(mid.y + ry), width);
    V base = {}, direct = {}, gleam = {}, ls = {}, la = {}, lw = {};
    float facing = 0, shine = 0, gloss = 0, incidence = 0, tilt = 0, pitch = 0, sky = 0, bounce = 0;
    if (!casting) {
        V pos = l.base + l.axis * .51f;
        V normal = unit(cross(l.axis, l.halfWidth));
        V view = unit(V{0, eye, -camera} - pos);
        if (dot(normal, view) < 0)
            normal = normal * -1;
        V half = unit(view + sun);
        facing = dot(normal, half);
        shine = dot(unit(l.halfWidth), half);
        gloss = dot(unit(l.axis), half);
        incidence = dot(normal, sun);
        tilt = dot(unit(l.halfWidth), sun);
        pitch = dot(unit(l.axis), sun);
        sky = skyLight(pos);
        bounce = sampleVolume(veiling, pos);
        float tint = sat(l.tint + .14f * sky - .05f);
        V pigment = mix(V{.028f, .075f, .011f}, V{.256f, .357f, .059f}, sq(tint));
        base = pigment * (V{.55f, .66f, 1.04f} * (.103f + sky * (.58f + .34f * normal.y)) +
                          V{.49f, .55f, .093f} * bounce) +
               V{.007f, .009f, .012f} * (.83f + sky);
        V translucence = mix(V{2.14f, 1.68f, .96f}, V{1, .96f, .88f}, ramp(-.27f, .28f, incidence));
        direct = V{3.09f, 2.77f, 2.06f} * pigment * translucence;
        gleam = {2.61f, 2.31f, 1.98f};
        ls = light(l.base);
        la = light(l.base + l.axis) - ls;
        lw = light(l.base + l.halfWidth) - ls;
    }
    float ia = 1 / area;
    for (int y = y0; y <= y1; y++) {
        float yy = y + .5f - start.y;
        for (int x = x0; x <= x1; x++) {
            float xx = x + .5f - start.x;
            float u = (xx * w.y - yy * w.x) * ia, v = (yy * d.x - xx * d.y) * ia;
            if (u < 0 || u > 1 || absf(v) > 1)
                continue;
            float t = maxf(0, (u - .096f) * 1.1062f);
            float belly = 4 * t * (1 - t);
            float transverse = v;
            v += .175f * belly * (t - l.tint);
            if (absf(v) > maxf(.033f, 1.14f * belly))
                continue;
            float rib = cos1((6.7f + l.tint * 1.7f) * t - 1.87f * absf(v) + .39f * v);
            float margin =
                maxf(.00085f * (1 - u), belly * belly * (1.124f - .43f * t + .065f * rib)) - v * v;
            if (margin < 0)
                continue;
            float z = start.z + u * d.z + transverse * w.z;
            int index = y * width + x;
            if (casting) {
                shadow[index] = minf(shadow[index], z);
                continue;
            }
            Pixel &pixel = image[index];
            if (pixel.depth <= z)
                continue;
            V q = ls + la * u + lw * transverse;
            float visible = dapple(q, .012f);
            float fold = (v < 0 ? -.254f : .254f) - v * .141f + .082f * rib + (u - .5f) * .27f;
            float bend = (u - .49f) * (.52f + .63f * l.tint) + .081f * absf(v);
            float spec =
                sat((facing + shine * fold + gloss * bend) * (1 - .5f * (fold * fold + bend * bend)));
            spec = sq(sq(sq(sq(sq(spec)))));
            float vein = .36f * sat(1 - absf(v) * 19) + .139f * sat(rib * 4 - 3);
            float diffuse = .066f + .86f * absf(incidence + fold * tilt + bend * pitch);
            float reflected = sky * (.004f + .057f * sq(facing + fold * shine));
            V color = base * (1 + fold * .61f + bend * .38f) +
                      direct * (diffuse * (visible + .051f * bounce)) + gleam * (spec * visible * .86f) +
                      V{.62f, .81f, 1} * reflected;
            pixel = {color * (.76f + .31f * u + vein + .193f * sat(1 - margin * 15)), z};
        }
    }
}
static V bark(V p, V normal, float radius) {
    float side = ramp(.46f, 1.3f, absf(p.x));
    float y = mix(p.y, absf(p.x), side), across = mix(p.x, p.y - .27f * absf(p.x), side);
    float x = across + .031f * sin1(y * .59f) + .062f * noise(6 * across, 3 * y);
    float broad = noise(x * 15 + p.z * 5, y * 1.9f);
    float fine = noise(x * 150, y * 85);
    float grooves = noise(x * 56 + p.z * 17 + .43f * fine, y * 6 + .74f * broad);
    float furrow = ramp(.24f, .69f, grooves);
    float lichen = ramp(.71f, .87f, noise(x * 10, p.y * 8) + .44f * (fine - .5f));
    float open = skyLight(p);
    float reach = dapple(light(p), .028f);
    float ndl = sat(dot(normal, sun) + .57f * (grooves - .5f));
    V bark = mix(V{.137f, .091f, .056f}, V{.244f, .246f, .189f}, lichen);
    float shade = (.19f + .7f * broad + .77f * furrow) * (.59f + .87f * fine);
    float form = .35f + .96f * sat(.42f - .54f * normal.x + .3f * normal.y);
    V bounce = (V{.43f, .54f, .68f} * (.24f + .63f * open) + V{.134f, .107f, .031f}) * form;
    return bark * (bounce + V{3.4f, 2.76f, 1.57f} * (reach * ndl)) * shade *
               mix(.45f, 1, ramp(0, .35f, p.y)) +
           V{.005f, .007f, .009f} * (1 + radius);
}
template <bool casting> static void drawWood(const Wood &b) {
    V p = casting ? light(b.a) : project(b.a), q = casting ? light(b.b) : project(b.b);
    V d = q - p;
    float inv = 1 / (sq(d.x) + sq(d.y) + 1e-8f);
    float scale = casting ? shadowScale : W * focal / p.z;
    float rad = maxf(.54f, maxf(b.r, b.s) * scale);
    constexpr int width = casting ? L : W;
    int x0 = clamp(floori(minf(p.x, q.x) - rad), width), x1 = clamp(floori(maxf(p.x, q.x) + rad), width);
    int y0 = clamp(floori(minf(p.y, q.y) - rad), width), y1 = clamp(floori(maxf(p.y, q.y) + rad), width);
    V twig = {};
    if (!casting && rad < 3)
        twig = V{.058f, .035f, .014f} * (.4f + skyLight(b.a));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float xx = x + .5f - p.x, yy = y + .5f - p.y;
            float t = sat((xx * d.x + yy * d.y) * inv);
            float r = maxf(.44f, mix(b.r, b.s, t) * scale);
            float u = xx - t * d.x, v = yy - t * d.y;
            float rem = r * r - u * u - v * v;
            if (rem < 0)
                continue;
            float front = root(rem);
            float z = p.z + d.z * t - front / scale;
            int index = y * width + x;
            if (casting) {
                shadow[index] = minf(z, shadow[index]);
                continue;
            }
            if (image[index].depth <= z)
                continue;
            V normal = V{u, -v, -front} / r;
            V pos = mix(b.a, b.b, t) + normal * (r / scale);
            image[index] = {rad < 3 ? twig : bark(pos, normal, r / scale), z};
        }
}
static void lighting() {
    ambient();
    for (float &v : shadow)
        v = 100;
    for (int i = 0; i < sticks; i++)
        drawWood<true>(wood[i]);
    for (int i = 0; i < leaves; i++)
        drawLeaf<true>(foliage[i]);
}
#include "heartwood.h"
static void drawTree() {
    for (int i = scaffold; i < sticks; i++)
        drawWood<false>(wood[i]);
    for (int i = 0; i < leaves; i++)
        drawLeaf<false>(foliage[i]);
    trunk();
}
