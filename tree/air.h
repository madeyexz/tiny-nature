// Each layer attenuates the sun on its way down. Integrate towards the eye,
// storing optical coverage and the ambient and direct parts separately.
constexpr int skySize = SIZE < 960 ? SIZE : 960, skyRows = skySize * 3 / 4;
static V weatherMap[skySize * skyRows];
static float beam[2][skyRows * skySize];
static float billows(float x, float y, float z) {
    float sum = 0, amp = .53f;
    for (int i = 0; i < 5; i++) {
        int n = floori(z);
        float t = smooth(z - n);
        float a = x + 31 * n, b = y + 23 * n;
        sum += amp * mix(noise(a, b), noise(a + 31, b + 23), t);
        float u = 1.46f * x - 1.43f * y;
        y = 1.43f * x + 1.46f * y;
        x = u;
        z *= 2.047f;
        amp *= .512f;
    }
    return sum;
}
static void cumulus() {
    constexpr int steps = 38;
    for (float &p : beam[0])
        p = 1;
    for (int k = 0; k < steps; k++) {
        float z = (k + .5f) / steps;
        const float *above = beam[k % 2];
        float *below = beam[1 - k % 2];
        for (int j = 0; j < skyRows; j++)
            for (int i = 0; i < skySize; i++) {
                float u = (i + .5f) / skySize, v = (j + .5f) / skySize;
                float scale = (1.147f - v) * (1 + .104f * (z - .5f));
                float x = 3.46f * (u - .48f) / scale + 15.33f;
                float y = 6.1f / scale + 11.24f;
                float base = fbm(x, y, 6);
                float cloud =
                    fbm(x + base * .35f, y + .29f * noise(x * 3, y * 3), 7) * .59f + .41f * base;
                float density = cloud - .574f - .295f * sq(2 * z - 1);
                if (density > -.15f) {
                    density += .327f * (billows(8 * x, 8 * y, 3 * z + 6) - .51f);
                    density = ramp(-.021f, .146f, density);
                } else
                    density = 0;
                float opacity = .29f * density;
                int a = clamp(i - skySize * .0047f, skySize), b = clamp(j - skySize * .0057f, skyRows);
                int n = j * skySize + i;
                float transmission = above[b * skySize + a];
                below[n] = transmission * (1 - .22f * density);
                V scatter = {1, 1.38f - .64f * z, transmission * (1 - .11f * density)};
                weatherMap[n] = mix(weatherMap[n], scatter, opacity);
            }
    }
}
