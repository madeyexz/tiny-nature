// Render the distant crown separately. Its tiny sky holes are much brighter
// than foliage, so integrate light across the pupil before mapping it to RGB.
constexpr int B = 320, pad = 40, D = B + 2 * pad;
static Pixel farField[D * D];
static V bokeh[D * D], sums[D * (D + 1)];
static void canopy() {
    for (int j = 0; j < D; j++)
        for (int i = 0; i < D; i++) {
            float u = float(i) / D, v = float(j) / D;
            float glare = 1 / (1 + 4 * sq(u - .21f) + 5 * sq(v - .13f));
            V sky = mix(V{.58f, .931f, 1.43f}, V{5.15f, 4.61f, 2.76f}, glare);
            farField[j * D + i] = {sky, 80};
        }
    for (int k = 0; k < leaves; k++) {
        const Leaf &l = foliage[k];
        V c = local(l.base + l.axis * .53f);
        if (restDepth[k] <= .255f || c.z < -.46f)
            continue;
        float scale = B * distance / (span * (distance + c.z));
        float x0 = D * .5f + c.x * scale, y0 = D * .5f - c.y * scale;
        float r = .078f * scale;
        if (x0 < -r || x0 > D + r || y0 < -r || y0 > D + r)
            continue;
        V d = {dot(l.axis, right) * scale * .47f, -dot(l.axis, high) * scale * .47f,
               dot(l.axis, view) * .47f};
        V w = {dot(l.halfWidth, right) * scale, -dot(l.halfWidth, high) * scale, dot(l.halfWidth, view)};
        float det = d.x * w.y - w.x * d.y;
        if (absf(det) < .01f)
            continue;
        V n = unit(cross(l.axis, l.halfWidth));
        float glow = absf(dot(n, sun));
        float open = sq(sq(fraction(hash(k * 899))));
        float flash = sq(sq(sq(sq(sq(absf(dot(n, unit(view - sun))))))));
        V hue = mix(V{.006f, .023f, .009f}, V{.137f, .267f, .022f}, l.tint * l.tint);
        V color = hue * (.29f + open * (.64f + 3.6f * glow)) + V{.004f, .011f, .014f} +
                  V{11, 10.4f, 9.6f} * (flash * open);
        for (int y = clamp(y0 - r, D); y <= clamp(y0 + r, D); y++)
            for (int x = clamp(x0 - r, D); x <= clamp(x0 + r, D); x++) {
                Pixel &p = farField[y * D + x];
                if (p.depth < c.z - .09f)
                    continue;
                float u = ((x - x0) * w.y - (y - y0) * w.x) / det,
                      v = ((y - y0) * d.x - (x - x0) * d.y) / det;
                if (sq(u) + absf(v) >= 1)
                    continue;
                // Nearby leaves can cross in depth. Resolve the incline across
                // each blade, not the depth of its center for the whole shape.
                float z = c.z + u * d.z + v * w.z;
                float weight = ramp(-.007f, .007f, p.depth - z);
                p = {mix(p.rgb, color, weight), minf(z, p.depth)};
            }
    }
    for (int j = 0; j < D; j++) {
        V sum = {};
        for (int i = 0; i < D; i++) {
            sum = sum + farField[j * D + i].rgb;
            sums[j * (D + 1) + i + 1] = sum;
        }
    }
    for (int j = pad; j <= B + pad; j++)
        for (int i = pad; i <= B + pad; i++) {
            V sum = {};
            float area = 0;
            for (int k = -18; k <= 18; k++) {
                int r = int(root(18.25f * 18.25f - k * k));
                int c = (j + k) * (D + 1) + i;
                sum = sum + sums[c + r + 1] - sums[c - r];
                area += 2 * r + 1;
            }
            bokeh[j * D + i] = sum / area;
        }
}
static V skyAt(float u, float v) {
    float x = pad + B * u, y = pad + B * v;
    int i = int(x), j = int(y);
    V *p = bokeh + i + j * D;
    return mix(mix(p[0], p[1], x - i), mix(p[D], p[D + 1], x - i), y - j);
}
// Spread each point over the circular aperture. For each scanline of its
// disc only the two endpoints change the running integral of radiance.
using RGBA = float __attribute__((vector_size(16)));
static RGBA edges[W * (W + 1)];
static V sensor[W * W];
struct Disk {
    int height, extent[border + 1];
    float invArea;
};
static Disk pupil[16 * border + 1];
static void aperture() {
    for (int i = 0; i <= 16 * border; i++) {
        float r = i / 16.f;
        Disk &d = pupil[i];
        d.height = int(r);
        int area = 0;
        for (int j = 0; j <= d.height; j++) {
            int h = int(root(maxf(0, sq(r) - j * j)));
            d.extent[j] = h;
            area += (j ? 2 : 1) * (2 * h + 1);
        }
        d.invArea = 1.f / area;
    }
}
static void splat(int x, int y, int size, RGBA light) {
    const Disk &d = pupil[size];
    light *= d.invArea;
    int first = clamp(y - d.height, W), last = clamp(y + d.height, W);
    for (int j = first; j <= last; j++) {
        int r = d.extent[j < y ? y - j : j - y];
        RGBA *row = edges + j * (W + 1);
        row[clamp(x - r, W)] += light;
        row[clamp(x + r, W) + 1] -= light;
    }
}
static void expose(bool near) {
    for (Pixel &p : film)
        p.depth = 30;
    shoot<false>(near);
    for (RGBA &p : edges)
        p = RGBA{};
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++) {
            const Pixel &p = film[y * W + x];
            if (p.depth >= 1)
                continue;
            float z = p.depth;
            float r = minf(border, absf(z) * .141f * W / (distance + z) *
                                       mix(.28f, 1, ramp(.009f, .059f, absf(z))));
            RGBA light = {p.rgb.x, p.rgb.y, p.rgb.z, 1};
            if (r < 7) {
                int a = int(r);
                float f = smooth(r - a);
                splat(x, y, 16 * a, light * (1 - f));
                splat(x, y, 16 * (a + 1), light * f);
            } else
                splat(x, y, int(16 * r), light);
        }
    for (int y = 0; y < W; y++) {
        RGBA row = {};
        for (int x = 0; x < W; x++) {
            row += edges[x + y * (W + 1)];
            V color = {row[0], row[1], row[2]};
            V &p = sensor[y * W + x];
            float alpha = ramp(.03f, .91f, row[3]);
            p = mix(p, color / maxf(.001f, row[3]), alpha);
        }
    }
}
static unsigned char tone(float x, float grain) {
    x = maxf(0, x - .0031f);
    float curve = x * (1.91f * x + .26f) / (x * (1.85f * x + 1.14f) + .29f);
    return 255 * sat(root(curve) + grain);
}
static V aim() {
    const Leaf &l = foliage[subject];
    return l.base + l.axis * .544f;
}
static V pan[10], tilt[10];
static void setup() {
    sun = unit({-.83f, .681f, .08f});
    view = unit({-.429f, .409f, .81f});
    right = unit(cross(up, view));
    high = cross(view, right);
    lightX = unit(cross(up, sun));
    lightY = cross(sun, lightX);
    aperture();
    for (int k = 0; k < N; k++)
        cuticle(k);
    time = 0;
    grow();
    focus = aim();
    for (int i = 0; i < leaves; i++)
        restDepth[i] = local(foliage[i].base + foliage[i].axis * .55f).z;
    for (int i = 0; i < sticks; i++)
        woodDepth[i] = local((wood[i].a + wood[i].b) * .5f).z;
    // The camera follows the low frequencies of the branch's motion, not
    // the much faster flutter of individual blades.
    for (int k = 0; k < 64; k++) {
        time = k / 64.f;
        grow();
        V offset = aim() - focus;
        mean = mean + offset / 64;
        for (int h = 1; h <= 9; h++) {
            pan[h] = pan[h] + offset * (cos1(time * h) / 32);
            tilt[h] = tilt[h] + offset * (sin1(time * h) / 32);
        }
    }
    mean = mean + focus;
}
static void render(float phase) {
    time = phase;
    grow();
    focus = mean;
    for (int h = 1; h <= 9; h++) {
        V offset = pan[h] * cos1(time * h) + tilt[h] * sin1(time * h);
        focus = focus + offset * (.851f - .17f * ramp(4, 10, h));
    }
    focus = focus + view * (.005f + .72f * dot(aim() - focus, view)) + right * .005f - high * .0015f;
    canopy();
    for (float &s : shadow)
        s = 30;
    shoot<true>();
    penumbra();
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++)
            sensor[y * W + x] = skyAt((x + .5f) / W, (y + .5f) / W);
    expose(false);
    expose(true);
    for (int y = 0; y < SIZE; y++) {
        unsigned char row[SIZE * 3];
        for (int x = 0; x < SIZE; x++) {
            float u = (x + .5f) / SIZE, v = (y + .5f) / SIZE;
            V *c = sensor + (y + border) * W + x + border;
            V rgb = c[0] * .52f + (c[-1] + c[1] + c[-W] + c[W]) * .12f;
            float flare = 1 / (1 + 3 * sq(u + .12f) + 4 * sq(v + .02f));
            rgb = (rgb + V{.227f, .165f, .048f} * sq(sq(flare))) *
                  (1 - .73f * (sq(u - .5f) + sq(v - .47f)));
            float grain = (fraction(hash(x + y * W)) - .5f) * .011f;
            row[x * 3] = tone(rgb.x, grain);
            row[x * 3 + 1] = tone(rgb.y, grain);
            row[x * 3 + 2] = tone(rgb.z, grain);
        }
        writeall(row, sizeof row);
    }
}
