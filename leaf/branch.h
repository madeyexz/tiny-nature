constexpr float distance = .78f, span = SPAN, mapWidth = .435f;
static V sun, view, right, high, lightX, lightY, focus, mean;
static int subject = SUBJECT;
// Classify once, before the breeze starts. A moving leaf must not switch
// between a close-up mesh and a distant silhouette halfway through a shot.
static float restDepth[300000], woodDepth[110000];
static int caster, occluder[L * L];
static V local(V p) {
    V d = p - focus;
    return {dot(d, right), dot(d, high), dot(d, view)};
}
static V light(V p) {
    V d = p - focus;
    return {L * (.5f + dot(d, lightX) / mapWidth), L * (.5f + dot(d, lightY) / mapWidth), -dot(d, sun)};
}
static V project(V p) {
    V d = local(p);
    float scale = distance / (span * (distance + d.z));
    return {W * (.5f + scale * d.x), W * (.5f - scale * d.y), d.z};
}
static float shadow[L * L];
struct Pixel {
    V rgb;
    float depth;
};
static Pixel film[W * W];
// Integrate light from the sun disc on the focal leaf. Each texel is either
// directly lit, or sees light filtered through the leaves above it.
static float soft[L * L];
static void penumbra() {
    constexpr int extent = L / 5;
    constexpr int radius = L / 224;
    Blade target(subject);
    V origin = light(target.stem);
    float scale = mapWidth / (L * dot(target.normal, sun));
    float dx = scale * dot(target.normal, lightX), dy = scale * dot(target.normal, lightY);
    for (int y = L / 2 - extent - radius; y <= L / 2 + extent + radius; y++) {
        float sum = 0;
        int start = y * L + L / 2 - extent;
        auto lit = [&](int k) {
            float depth = origin.z + (k - y * L - origin.x) * dx + (y - origin.y) * dy;
            return occluder[k] == subject + 1 || shadow[k] > depth - .011f;
        };
        for (int x = start - radius; x <= start + radius; x++)
            sum += lit(x);
        for (int x = start; x <= start + 2 * extent; x++) {
            soft[x] = sum / (2 * radius + 1);
            sum += lit(x + radius + 1) - lit(x - radius);
        }
    }
    // Save a column before replacing it with its vertical running average.
    for (int x = L / 2 - extent; x <= L / 2 + extent; x++) {
        float sum = 0, column[2 * (extent + radius) + 1];
        int start = (L / 2 - extent) * L + x;
        for (int j = -radius; j <= 2 * extent + radius; j++)
            column[j + radius] = soft[start + j * L];
        for (int j = 0; j <= 2 * radius; j++)
            sum += column[j];
        for (int j = 0; j <= 2 * extent; j++) {
            if (j > 0)
                sum += column[j + 2 * radius] - column[j - 1];
            soft[start + j * L] = sum / (2 * radius + 1);
        }
    }
}
static float clearSun(V p) {
    int x = floori(p.x - .5f), y = floori(p.y - .5f);
    if (x < 3 || y < 3 || x >= L - 3 || y >= L - 3)
        return 1;
    float z = p.z - .00128f;
    float sum = 0, fx = p.x - x - .5f, fy = p.y - y - .5f;
    if (caster == subject + 1) {
        float *s = soft + x + y * L;
        return .105f + .895f * sat(mix(mix(s[0], s[1], fx), mix(s[L], s[L + 1], fx), fy));
    }
    for (int j = -1; j <= 2; j++)
        for (int i = -1; i <= 2; i++) {
            int k = x + i + (y + j) * L;
            if (shadow[k] > z || occluder[k] == caster)
                sum += (2 - absf(i - fx)) * (2 - absf(j - fy));
        }
    return sum / 16;
}
static void imprint(int index, float z) {
    if (z < shadow[index]) {
        shadow[index] = z;
        occluder[index] = caster;
    }
}
struct Vertex {
    V screen, lightPos, details, normal;
};
static V shade(const Blade &l, V uv, V normal, V lightPos) {
    float u = uv.x, v = uv.y;
    Tissue t = sampleLeaf(l.type, u, v);
    float rim = ramp(.966f, 1, absf(uv.z));
    float tinge = sat(.098f + .51f * l.shade + .68f * t.pigment + .098f * rim - .19f * v);
    V green = mix(V{.004f, .027f, .001f}, V{.193f, .427f, .009f}, sq(tinge));
    green = mix(green, V{.077f, .021f, .002f}, t.spot * .91f);
    float sunlit = clearSun(lightPos);
    float incidence = dot(normal, sun);
    float diffuse = .085f + .91f * absf(incidence + .33f * t.bump);
    float thin = sat(.54f + 3 * incidence * dot(normal, view));
    float opening = .5f + .5f * normal.y;
    V transmitted = mix(V{1.72f, 1.72f, 1.21f}, V{4.12f, 3.14f, 1.36f}, thin);
    V glow = green * (transmitted * (sunlit * diffuse) +
                      V{.18f, .245f, .45f} * (.64f + .47f * opening + .24f * t.bump));
    float mid = v / (.004f + .014f * (1 - u));
    float roundness =
        1 + .37f * ramp(1.6f, 0, absf(mid + .41f)) - .35f * ramp(1.55f, 0, absf(mid - .65f));
    V vein = V{.58f, .62f, .118f} * ((.155f + sunlit * (.38f + 1.08f * diffuse)) * roundness);
    float spec = absf(dot(unit(sun - view), normal));
    float shine = sq(sq(sq(sq(sq(sat(spec + .16f * t.bump))))));
    V color = mix(glow, vein, sat(t.ribs * .84f + rim * .173f));
    float fresnel = sq(sq(1 - absf(dot(normal, view))));
    return color * (.87f + .62f * t.bump - .18f * v) + V{.004f, .009f, .009f} * (1 + opening) +
           V{1.24f, 1.09f, .87f} * (shine * sunlit) + V{.31f, .31f, .116f} * (sq(rim) * sunlit) +
           V{.19f, .23f, .26f} * fresnel;
}
template <bool cast> static void triangle(Vertex a, Vertex b, Vertex c, const Blade &l) {
    V p = a.screen, q = b.screen, r = c.screen;
    V d = q - p, e = r - p;
    float det = d.x * e.y - d.y * e.x;
    if (absf(det) < .00001f)
        return;
    constexpr int M = cast ? L : W;
    int x0 = clamp(floori(minf(p.x, minf(q.x, r.x))), M),
        x1 = clamp(floori(maxf(p.x, maxf(q.x, r.x))), M);
    int y0 = clamp(floori(minf(p.y, minf(q.y, r.y))), M),
        y1 = clamp(floori(maxf(p.y, maxf(q.y, r.y))), M);
    float inv = 1 / det;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float xx = x + .5f - p.x, yy = y + .5f - p.y;
            float i = (xx * e.y - yy * e.x) * inv, j = (yy * d.x - xx * d.y) * inv;
            if (i < 0 || j < 0 || i + j > 1)
                continue;
            int index = x + y * M;
            float z = p.z + d.z * i + e.z * j;
            if (cast) {
                imprint(index, z);
                continue;
            }
            Pixel &pixel = film[index];
            if (z >= pixel.depth)
                continue;
            float k = 1 - i - j;
            V uv = a.details * k + b.details * i + c.details * j;
            V n = unit(a.normal * k + b.normal * i + c.normal * j);
            V s = a.lightPos * k + b.lightPos * i + c.lightPos * j;
            pixel = {shade(l, uv, n, s), z};
        }
}
template <bool cast> static void leaf(int id, int slices, int sides) {
    Blade l(id);
    Vertex rows[2][25];
    for (int i = 0; i <= slices; i++) {
        Vertex *row = rows[i % 2], *old = rows[1 - i % 2];
        float u = float(i) / slices;
        for (int j = 0; j <= sides; j++) {
            float s = 2.f * j / sides - 1, v;
            V p = l.point(u, s, v);
            V pos = light(p);
            V n = {};
            if (!cast) {
                float roll = (s < 0 ? -.229f : .229f) + l.twist * (u - .5f) +
                             .19f * v * sin1(5 * u + l.seed + .26f * s);
                float bend = (1 - 2 * u) * l.curl * 1.4f + .217f * v * cos1(u * 4 + l.seed + .46f * s) +
                             .31f * v * v * cos1(5 * u + l.seed + .26f * s);
                n = l.normal - unit(l.axis) * bend - unit(l.across) * roll;
            }
            row[j] = {cast ? pos : project(p), pos, {u, v, s}, n};
            if (i > 0 && j > 0) {
                triangle<cast>(old[j - 1], old[j], row[j], l);
                triangle<cast>(old[j - 1], row[j - 1], row[j], l);
            }
        }
    }
}
template <bool cast> static void stalk(V a, V b, float ra, float rb, bool petiole) {
    V p = cast ? light(a) : project(a), q = cast ? light(b) : project(b), d = q - p;
    constexpr int M = cast ? L : W;
    float scale = cast ? L / mapWidth : W * distance / (span * (distance + p.z));
    float width = scale * maxf(ra, rb) * 1.45f + 1;
    int x0 = clamp(minf(p.x, q.x) - width, M), x1 = clamp(maxf(p.x, q.x) + width, M);
    int y0 = clamp(minf(p.y, q.y) - width, M), y1 = clamp(maxf(p.y, q.y) + width, M);
    float inv = 1 / (sq(d.x) + sq(d.y) + 1e-8f);
    float len = length(b - a), normalX = -d.y * root(inv), normalY = d.x * root(inv);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float xx = x + .5f - p.x, yy = y + .5f - p.y;
            float t = sat((d.x * xx + d.y * yy) * inv);
            float u = t * len, base = mix(ra, rb, t) * scale;
            if (sq(xx - t * d.x) + sq(yy - t * d.y) > sq(1.45f * base))
                continue;
            float q = petiole
                          ? .235f * sin1(t * .5f)
                          : (.19f * sin1(11 * u) + .057f * sin1(40 * u) + .041f * noise(223 * u, 0)) *
                                ramp(0, .055f, t) * ramp(1, .945f, t);
            float r = base * (petiole ? 1 + .21f * ramp(.46f, .18f, t)
                                      : .906f + .135f * noise(u * 85, 7) + .055f * noise(u * 336, 1));
            float dx = xx - t * d.x - base * q * normalX, dy = yy - t * d.y - base * q * normalY;
            float h = sq(r) - sq(dx) - sq(dy);
            if (h < 0)
                continue;
            float front = root(h);
            int index = y * M + x;
            float z = p.z + t * d.z - front / scale;
            if (cast) {
                imprint(index, z);
                continue;
            }
            Pixel &pix = film[index];
            if (z >= pix.depth)
                continue;
            V n = (right * dx - high * dy - view * front) / r;
            V pos = mix(a, b, t) + n * (r / scale);
            float lightness = clearSun(light(pos));
            float across = (normalX * dx + normalY * dy) / r;
            float grain = textureNoise(171 * u, 5 * across + .15f * sin1(27 * u));
            float speck = noise(2635 * u, 15 * across);
            float s = sat(.123f + dot(sun, n) + .087f * (grain - .5f));
            float rim = sq(1 - front / r);
            V hue = petiole ? V{.227f, .349f, .027f}
                            : mix(V{.128f, .049f, .012f}, V{.155f, .161f, .018f}, sat(1.26f - ra * 312));
            V col =
                hue * ((.126f + lightness * (.14f + 2.64f * s)) * (.18f + 1.07f * grain + .38f * speck));
            col = col + V{.87f, .60f, .19f} * (lightness * rim * (.043f + .34f * grain)) +
                  V{.29f, .19f, .104f} * (ramp(.78f, .97f, .69f * speck + .31f * grain) * lightness);
            if (petiole)
                col = col + V{.44f, .435f, .041f} * (.24f + .94f * lightness) * ramp(.23f, 1, t);
            pix = {col + V{.006f, .009f, .007f}, z};
        }
}
template <bool cast> static void shoot(bool near = false) {
    for (int i = 0; i < sticks; i++) {
        float depth = woodDepth[i];
        if (depth < -.30f || depth > .26f || (!cast && (near != (depth < .06f))))
            continue;
        Wood w = wood[i];
        V c = local((w.a + w.b) * .5f);
        if (dot(c, c) > .49f)
            continue;
        caster = -(i + 1);
        stalk<cast>(w.a, w.b, w.r, w.s, false);
    }
    for (int i = 0; i < leaves; i++) {
        float depth = restDepth[i];
        if (depth < -.27f || depth > .255f || (!cast && (near != (depth < .058f))))
            continue;
        const Leaf &l = foliage[i];
        V center = l.base + l.axis * .55f;
        V c = local(center);
        if (cast) {
            V p = light(center);
            if (absf(p.x - L * .5f) > L * .65f || absf(p.y - L * .5f) > L * .65f)
                continue;
        } else if (maxf(absf(c.x), absf(c.y)) > .09f + span * .52f * (1 + c.z / distance))
            continue;
        caster = i + 1;
        stalk<cast>(l.base, l.base + l.axis * .033f, .00176f, .00104f, false);
        stalk<cast>(l.base, l.base + l.axis * .106f, .00115f, .00049f, true);
        if (i == subject)
            leaf<cast>(i, 336, 24);
        else if (absf(depth) < .09f)
            leaf<cast>(i, 128, 12);
        else
            leaf<cast>(i, 36, 6);
    }
}
