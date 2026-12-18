// Beyond the focus plane, the sky and the valley do not need supersampling.
static V panorama[SIZE * SIZE];
static float fbm(float x, float y, int octaves) {
    float sum = 0, scale = .53f;
    for (int i = 0; i < octaves; i++) {
        sum += scale * noise(x, y);
        float next = 1.63f * x - 1.27f * y;
        y = 1.27f * x + 1.63f * y;
        x = next;
        scale *= .51f;
    }
    return sum;
}
#include "air.h"
static V sky(float u, float v) {
    float altitude = maxf(0, horizon - v);
    float haze = sq(1 - sat(altitude * 1.31f));
    float glow = 1 / (1 + 8 * sq(u + .185f) + 9 * sq(v - .21f));
    V tint = {1, .747f, .416f};
    V clear = mix(V{.041f, .251f, .579f}, V{1.55f, 1.73f, 1.9f}, haze) + tint * (.8f * glow);
    V clouds = weatherMap[clamp(u * skySize, skySize) + skySize * clamp(v * skySize, skyRows)];
    V scattering =
        V{.73f, .884f, 1.19f} * clouds.y + V{3.97f, 3.56f, 3.07f} * clouds.z + tint * (glow * clouds.x);
    return clear + (scattering - clear * clouds.x) * (.92f - .61f * haze) + tint * (1.11f * sq(glow));
}
static V distanceView(float u, float v) {
    V rgb = sky(u, v);
    if (v < .462f)
        return rgb;
    float glow = sq(1 - u);
    V warmth = V{1, .697f, .417f} * glow;
    for (int i = 0; i < 4; i++) {
        float a = 1.7f + u * (3.3f + i * .9f), b = i * 18.35f;
        float valley = 1 - sq((u - .48f) * 1.8f);
        float ridge = .556f + i * .034f + (.066f - .016f * i) * valley;
        ridge += .113f * (fbm(a, b + 1, 8) - .5f);
        if (i > 1)
            ridge -= .017f * fbm(u * 180, b + 2, 4);
        float h = v - ridge;
        if (h < -.004f)
            continue;
        float air = sat(h * 9.8f);
        float thicket = fbm(u * 118 + 16 * i, v * 173, 5);
        float detail = fbm(u * 15 + v * 17, b + v * 12, 6);
        float spur = fbm(u * 32 + v * 25 + detail * .9f, b + v * 9, 5);
        float sunlit = ramp(.42f, .74f, .36f * thicket + .42f * detail + .22f * spur);
        float aspect =
            fbm((u - .012f) * 19 + detail, 7.4f * v + b, 4) - fbm(u * 19 + detail, 7.4f * v + b, 4);
        V color = mix(V{.49f, .697f, .912f}, V{.056f, .118f, .139f}, i * .32f);
        color = color + V{.155f, .159f, .082f} *
                            (sq(i * .32f) * sunlit * sat(.72f + 3 * aspect) * (.33f + 1.26f * thicket));
        color =
            mix(color, V{.83f, 1.04f, 1.33f}, air * (.46f - .105f * i)) + warmth * (.63f - .128f * i);
        rgb = mix(rgb, color, ramp(-.0013f, .0013f, h));
    }
    if (v < .60f)
        return rgb;
    // Irregular, overlapping tree crowns at the edge of the far pasture.
    float brow = .732f - .009f * sin1(u * 1.27f + .73f) + .006f * (noise(u * 13, 32) - .5f);
    float d = v - brow;
    float pastureLight = fbm(u * 8 + v * 23, v * 263, 5);
    float fold = .014f * sin1(u * 1.24f + .17f) + .009f * noise(u * 10, 52);
    V field = mix(V{.094f, .127f, .051f}, V{.402f, .372f, .125f}, pastureLight);
    if (d > -.015f - fold)
        rgb = mix(rgb, field + V{.07f, .096f, .114f} + warmth * .26f, .86f);
    if (d < .008f) {
        float shrub = fbm(u * 210 + 12, v * 239 + 6, 5);
        float cover = fbm(u * 8, 12, 5);
        for (int k = 0; k < 2; k++) {
            float column = u * (56 + 21 * k);
            for (int j = -2; j <= 2; j++) {
                int tile = floori(column) + j;
                U id = hash(tile + k * 537u);
                float r = .014f + .009f * fraction(hash(id));
                float a = (column - tile - fraction(id)) / (r * (60 + 27 * k));
                float b = (d + .009f * (1 - k)) / (r * (.91f + fraction(hash(id + 13)) * .48f));
                b += .13f + .86f * ramp(.42f, .77f, cover) - .64f * k;
                float edge = sq(a) + sq(b) + .67f * (.5f - shrub);
                if (edge > 1)
                    continue;
                float lit = sat(.24f - .51f * a - .36f * b + .73f * (shrub - .5f));
                V green = mix(V{.035f, .067f, .048f}, V{.247f, .284f, .075f}, lit * (.32f + shrub));
                rgb = green + V{.061f, .091f, .114f} * (1 - .29f * k) + warmth * (.32f - .079f * k);
            }
        }
    }
    V pasture = mix(V{.211f, .227f, .072f}, V{.482f, .424f, .167f}, fbm(u * 12, v * 85, 5));
    return mix(rgb, pasture + warmth * .139f, ramp(-.0005f, .0005f, d));
}
static void scenery() {
    cumulus();
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            float u = (x + .5f) / SIZE, v = (y + .5f) / SIZE;
            panorama[y * SIZE + x] = distanceView(u, v);
        }
}
static float grassLevel(float x, float z) {
    return -.002f * z + .145f * sin1(x * .053f + .027f * z) + .089f * (noise(x * .28f, z * .23f) - .5f) +
           .037f * (noise(x * .76f, z * .97f) - .5f);
}
static float groundShade(V p) {
    V q = light(p);
    float sum = 0;
    for (int i = 0; i < 12; i++) {
        float r = shadowScale * .031f * root((i + .5f) / 12);
        sum += sunlight(q + V{cos1(i * .381966f) * r, sin1(i * .381966f) * r, 0}, .083f);
    }
    return sum / 12;
}
static void flower(V p, float size, V color, float phase) {
    float sy = size * between(.27f, .77f);
    float tilt = between(-.53f, .53f);
    int x0 = clamp(p.x - size - 1, W), x1 = clamp(p.x + size + 1, W);
    int y0 = clamp(p.y - size - 1, W), y1 = clamp(p.y + size + 1, W);
    for (int i = y0; i <= y1; i++)
        for (int j = x0; j <= x1; j++) {
            float x = (j + .5f - p.x) / size;
            float y = (i + .5f - p.y - x * size * tilt) / sy;
            float r = x * x + y * y;
            if (r > 1)
                continue;
            float a = x * x - y * y, b = 2 * x * y;
            float t = a * a - b * b, k = 2 * a * b;
            if (r > .55f + .43f * ((t * t - k * k) * cos1(phase) + 2 * t * k * sin1(phase)) /
                               (r * r * r * r + .0001f))
                continue;
            Pixel &pix = image[i * W + j];
            if (pix.depth > p.z)
                pix = {r < .096f ? color * V{.7f, .31f, .011f} : color * (.78f + .28f * r), p.z - .004f};
        }
}
static void blade(V start, float lean, float lift, float width, V c, float glint, float curve = .62f) {
    int lo = clamp(floori(start.y - lift), W), hi = clamp(floori(start.y), W);
    for (int y = lo; y <= hi; y++) {
        float t = sat((start.y - y) / lift);
        float x = start.x + lean * t * (1 - curve * (1 - t));
        float r = width * (1 - .84f * t);
        V tint = c * ((.21f + .99f * t) + glint * sq(t));
        for (int j = floori(x - r); j <= floori(x + r); j++) {
            if (U(j) >= W)
                continue;
            Pixel &pix = image[y * W + j];
            if (pix.depth <= start.z)
                continue;
            float a = sat(minf(x + r, j + 1) - maxf(x - r, j));
            float ridge = sat((x - j - .5f) / (r + .11f) + .35f);
            pix.rgb = mix(pix.rgb, tint * (.76f + .58f * ridge), a);
            if (a > .45f)
                pix.depth = start.z;
        }
    }
}
static void seedHead(V p, float lean, float h, float scale, V c, float phase) {
    blade(p, lean, h, .0014f * scale, c, .1f, .095f);
    for (int n = 0; n < 8; n++) {
        float s = n * .114f;
        float side = n % 2 ? 1 : -1;
        float width = 1 - .63f * s;
        V base = p + V{lean * s * (.905f + .095f * s), -h * s, -.002f};
        float r = side * width * h * (.087f + .038f * cos1(phase + s * 3));
        blade(base, lean * .29f + r, h * .29f, width * .0045f * scale, c * (.93f + .21f * side), .11f,
              .25f);
    }
}
static void meadow() {
    // Project clumps from the valley toward the camera. World position sets the
    // gust phase so grass, flowers, and the branches above move together.
    seed = 924;
    for (int k = 0; k < 48100; k++) {
        float v = between(.738f, .751f) + .485f * k / 48100;
        float z = eye * focal / (v - horizon);
        float x = (between(-.036f, 1.036f) - center) * z / focal;
        V foot = {x, grassLevel(x, z - camera), z - camera};
        float scale = W * focal / z;
        float contact = sat((sq(x) + sq(foot.z)) * .59f);
        float patch = fbm(x * .29f + 1, foot.z * .37f, 4);
        float lit = groundShade(foot + up * .13f);
        float dry = sat(2.19f * (patch - .365f) + between(-.236f, .28f));
        float reach = between(.122f, .368f) * (.61f + .96f * patch) * (.66f + .34f * contact);
        float gust = breeze(foot);
        float slip = .129f + .33f * gust + .104f * sin1(6 * time - .39f * x + .12f * foot.z) +
                     .051f * sin1(11 * time - .65f * x - .34f * foot.z);
        float drift = between(-.22f, .22f) + slip;
        V green = mix(V{.074f, .156f, .024f}, V{.538f, .398f, .117f}, dry * dry);
        float shadow = .37f + .63f * contact;
        V light = V{.213f, .279f, .463f} + V{1.46f, 1.12f, .74f} * lit;
        V tint = green * light * (between(.49f, 1.22f) * shadow);
        float distance = sat((z - 23) * .029f);
        tint = mix(tint, V{.26f, .273f, .104f}, distance * .57f);
        int n = 4 + int(randf() * 8);
        for (int j = 0; j < n; j++) {
            V p = project(foot + V{between(-.107f, .107f), 0, between(-.091f, .091f)});
            float height = reach * between(.45f, 1.25f) * scale;
            float lean = drift + between(-.72f, .74f);
            float width = maxf(.19f, scale * between(.0016f, .0066f));
            float purity = randf();
            float shine = lit * sq(sq(sq(purity))) * (1.26f + .65f * gust);
            height /= root(1 + sq(lean));
            blade(p, height * lean, height, width, tint * between(.47f, 1.32f), shine,
                  .36f + .65f * purity);
        }
        float kind = randf();
        if (kind < .067f) {
            V pos = project(foot);
            float h = between(1.03f, 1.64f) * reach * scale;
            float angle = .73f * drift + between(-.34f, .34f);
            h /= root(1 + sq(angle));
            float lean = h * angle;
            blade(pos, lean, h, maxf(.25f, scale * .0021f), tint, .17f, .43f);
            V bud = pos + V{lean, -h, -.012f};
            if (kind < .016f) {
                V bloom = kind < .006f ? V{1.52f, .67f, .043f} : V{1.58f, 1.48f, 1.21f};
                flower(bud, scale * between(.012f, .037f), bloom * light * (.68f + .45f * patch),
                       randf());
            } else {
                float spike = between(.148f, .318f);
                V straw = mix(V{.299f, .303f, .083f}, V{.879f, .574f, .174f}, dry);
                seedHead(bud, lean * 1.72f * spike, h * spike, scale,
                         straw * light * between(.68f, 1.75f), kind * 71);
            }
        }
    }
}
// Two advected copies dissolve into each other. Both move east through the
// join. The mountains below stay registered to the camera.
static V cloudSample(int row, float x) {
    int a = floori(x);
    return mix(panorama[row + clamp(a, SIZE)], panorama[row + clamp(a + 1, SIZE)], x - a);
}
static void driftClouds() {
    float phase = time - floori(time);
    float f = smooth(phase);
    for (int y = 0; y < SIZE; y++) {
        int row = y * SIZE;
        float v = float(y) / SIZE;
        float shift = .016f * SIZE * ramp(.53f, .21f, v);
        for (int x = 0; x < SIZE; x++) {
            if (shift == 0) {
                output[row + x] = panorama[row + x];
                continue;
            }
            float u = x - shift * phase;
            output[row + x] = mix(cloudSample(row, u), cloudSample(row, u + shift), f);
        }
    }
}
static void landscape() {
    driftClouds();
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++) {
            float u = (x + .5f) / W, v = (y + .5f) / W;
            V rgb = output[(y / SAMPLES) * SIZE + x / SAMPLES];
            float z = 1000;
            if (v > .745f) {
                float depth = eye * focal / (v - horizon);
                V p = {(u - center) * depth / focal, 0, depth - camera};
                V dirt = mix(V{.031f, .046f, .017f}, V{.194f, .18f, .046f}, sunlight(light(p), .17f));
                float turf = noise(p.x * .71f, p.z * .53f);
                dirt = mix(dirt, V{.218f, .222f, .074f} * (.59f + .66f * turf), ramp(.791f, .749f, v));
                rgb = mix(rgb, dirt, ramp(.745f, .766f, v));
                if (absf(p.x) < 1.6f && depth < camera - .89f)
                    z = depth + 2;
            }
            image[y * W + x] = {rgb, z};
        }
    meadow();
}
