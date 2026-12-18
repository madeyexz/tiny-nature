// Focus on the crown. Blur the distant landscape before drawing the leaves so
// that no dark fringes from the branches leak into the bright sky behind them.
static V lens(int x, int y, float radius) {
    float r = radius * SIZE;
    if (r < .5f)
        return output[y * SIZE + x];
    V sum = {};
    float angle = fraction(hash(x + y * SIZE));
    for (int i = 0; i < 64; i++) {
        float d = r * root((i + .5f) / 64);
        int a = clamp(floori(x + .5f + d * cos1(angle)), SIZE),
            b = clamp(floori(y + .5f + d * sin1(angle)), SIZE);
        sum = sum + output[a + SIZE * b];
        angle += .381966f;
    }
    return sum / 64;
}
static void focus() {
    for (int i = 0; i < SIZE * SIZE; i++)
        output[i] = panorama[i];
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            panorama[y * SIZE + x] = lens(x, y, .00285f);
}
static V sampleFilm(int x, int y) {
    V sum = {};
    for (int i = 0; i < SAMPLES; i++)
        for (int j = 0; j < SAMPLES; j++)
            sum = sum + image[(y * SAMPLES + i) * W + x * SAMPLES + j].rgb;
    return sum * (1.f / (SAMPLES * SAMPLES));
}
static void farGrass() {
    for (int y = int(.672f * SIZE); y < int(.83f * SIZE); y++)
        for (int x = 0; x < SIZE; x++)
            output[y * SIZE + x] = sampleFilm(x, y);
    for (int y = int(.69f * SIZE); y < int(.81f * SIZE); y++) {
        float r = .00285f * ramp(.81f, .708f, (y + .5f) / SIZE);
        if (r * SIZE < .5f)
            break;
        for (int x = 0; x < SIZE; x++) {
            V color = lens(x, y, r);
            for (int i = 0; i < SAMPLES; i++)
                for (int j = 0; j < SAMPLES; j++)
                    image[(y * SAMPLES + i) * W + x * SAMPLES + j].rgb = color;
        }
    }
}
static unsigned char tone(float x, float grain) {
    float f = maxf(.0f, x - .006f);
    float y = f * (1.98f * f + .31f) / (f * (1.92f * f + 1.06f) + .29f);
    return 255 * sat(root(y) + grain);
}
constexpr int Q = (SIZE + 7) / 8;
static V blur[Q * Q];
static V halation(int x, int y) {
    V sum = {};
    float total = 0;
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++) {
            int a = clamp((x + 4) / 8 + i, Q), b = clamp((y + 4) / 8 + j, Q);
            float w = 1 / sq(1 + (sq(x - a * 8 - 4) + sq(y - b * 8 - 4)) * .009f);
            sum = sum + blur[b * Q + a] * w;
            total += w;
        }
    return sum / total;
}
static V film[SIZE * SIZE];
static float defocus[SIZE * SIZE];
static void expose(int pass) {
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            V &p = film[y * SIZE + x];
            V value = sampleFilm(x, y) * (1.f / EXPOSURES);
            p = pass ? p + value : value;
            float z = image[(y * SAMPLES + SAMPLES / 2) * W + x * SAMPLES + SAMPLES / 2].depth;
            float radius = .00285f * SIZE * absf(1 - camera / z);
            float blur = z > 30 || z < 15 ? 0 : .32f * sat(radius * radius);
            float &d = defocus[y * SIZE + x];
            d = pass ? d + blur / EXPOSURES : blur / EXPOSURES;
        }
}
static void photograph() {
    for (V &v : blur)
        v = {};
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            // Finite lens resolution softens the tiny sky holes in the canopy.
            int n = y * SIZE + x;
            V neighbors = film[y * SIZE + clamp(x - 1, SIZE)] + film[y * SIZE + clamp(x + 1, SIZE)] +
                          film[clamp(y - 1, SIZE) * SIZE + x] + film[clamp(y + 1, SIZE) * SIZE + x];
            float amount = .194f + defocus[n];
            V rgb = mix(film[n], neighbors * .25f, amount);
            output[n] = rgb;
            V &glow = blur[y / 8 * Q + x / 8];
            glow = glow + rgb * (1.f / 64);
        }
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            float u = (x + .5f) / SIZE, v = (y + .5f) / SIZE;
            V rgb = lens(x, y, .0067f * ramp(.823f, 1.04f, v));
            rgb = mix(rgb, halation(x, y), .036f);
            float flare = 1 / (1 + 7 * sq(u + .12f) + 9 * sq(v - .28f));
            rgb = rgb + V{.228f, .146f, .072f} * sq(sq(flare));
            float vignette = 1 - .68f * (sq(u - .5f) + sq(v - .48f));
            float grain = (fraction(hash(y * SIZE + x)) - .5f) * .0098f;
            scan[3 * x] = tone(rgb.x * vignette, grain);
            scan[3 * x + 1] = tone(rgb.y * vignette, grain);
            scan[3 * x + 2] = tone(rgb.z * vignette, grain);
        }
        writeall(scan, sizeof scan);
    }
}
