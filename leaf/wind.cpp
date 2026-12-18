// Arbor, close focus. Linux x86-64, no runtime or data files.
#ifndef SIZE
#define SIZE 2160
#endif
#ifndef SUBJECT
#define SUBJECT 19261
#endif
#ifndef LIGHTMAP
#define LIGHTMAP 1536
#endif
#ifndef SPAN
#define SPAN .161f
#endif

using U = unsigned;
static_assert(SIZE >= 200 && LIGHTMAP >= 448);
constexpr int border = SIZE / 25, W = SIZE + 2 * border;
constexpr int L = LIGHTMAP;
static float minf(float a, float b) {
    return a < b ? a : b;
}
static float maxf(float a, float b) {
    return a > b ? a : b;
}
static float sat(float a) {
    return minf(1, maxf(0, a));
}
static float sq(float a) {
    return a * a;
}
static float root(float a) {
    return __builtin_sqrtf(a);
}
static float absf(float a) {
    return __builtin_fabsf(a);
}
static int floori(float a) {
    return (int)__builtin_floorf(a);
}
static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
static float smooth(float x) {
    x = sat(x);
    return x * x * (3 - 2 * x);
}
static float ramp(float lo, float hi, float x) {
    return smooth((x - lo) / (hi - lo));
}
static int clamp(int x, int end) {
    return x < 0 ? 0 : x < end ? x : end - 1;
}
struct V {
    float x, y, z;
    V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
    V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
    V operator*(V a) const { return {x * a.x, y * a.y, z * a.z}; }
    V operator*(float f) const { return {x * f, y * f, z * f}; }
    V operator/(float f) const { return *this * (1 / f); }
};
static V mix(V a, V b, float t) {
    return a + (b - a) * t;
}
static float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
static V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static float length(V a) {
    return root(dot(a, a));
}
static V unit(V a) {
    return a / root(dot(a, a) + 1e-18f);
}
constexpr V up = {0, 1, 0}, white = {1, 1, 1};
static V side(V d) {
    return unit(cross(d, absf(d.y) < .92f ? up : V{0, 0, 1}));
}
static U hash(U n) {
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return n ^ (n >> 16);
}
static float fraction(U n) {
    return (n >> 8) * (1.f / 16777216);
}
static U seed;
static float randf() {
    seed = seed * 1664525u + 1013904223u;
    return fraction(seed);
}
static float between(float a, float b) {
    return mix(a, b, randf());
}
static V scatter() {
    return V{randf(), randf(), randf()} * 2 - white;
}
static float noise(float x, float y) {
    int a = floori(x), b = floori(y);
    U n = a + b * 1987u;
    float f = smooth(x - a), g = smooth(y - b);
    return mix(mix(fraction(hash(n)), fraction(hash(n + 1)), f),
               mix(fraction(hash(n + 1987)), fraction(hash(n + 1988)), f), g);
}
static float wave[16385], time;
static float sin1(float turns) {
    float f = turns * 16384;
    int i = floori(f), k = i & 16383;
    return mix(wave[k], wave[k + 1], f - i);
}
static float cos1(float turns) {
    return sin1(turns + .25f);
}
static V around(V dir, float turns) {
    V a = side(dir);
    return a * cos1(turns) + cross(dir, a) * sin1(turns);
}
[[noreturn]] static void quit(int code) {
    __asm__ volatile("syscall" ::"a"(60), "D"(code) : "rcx", "r11", "memory");
    __builtin_unreachable();
}
static void writeall(const void *src, long bytes) {
    auto data = (const char *)src;
    while (bytes) {
        long n;
        __asm__ volatile("syscall"
                         : "=a"(n)
                         : "a"(1), "D"(1), "S"(data), "d"(bytes)
                         : "rcx", "r11", "memory");
        if (n <= 0)
            quit(1);
        data += n;
        bytes -= n;
    }
}

#include "growth.h"
#include "botany.h"
#include "branch.h"
#include "optics.h"

// The kernel puts argc and argv on the initial stack. Accept an optional
// half-open frame range so workers can render the same binary in parallel.
static int number(const char *s) {
    int value = 0;
    if (!*s)
        quit(64);
    while (*s) {
        int digit = *s++ - '0';
        if (U(digit) > 9)
            quit(64);
        value = 10 * value + digit;
        if (value > 600)
            quit(64);
    }
    return value;
}
__asm__(".global _start\n_start:\nmov (%rsp),%rdi\nlea 8(%rsp),%rsi\ncall run\nud2");
extern "C" [[noreturn]] void run(long argc, const char **argv) {
    if (argc != 1 && argc != 3)
        quit(64);
    int first = argc == 3 ? number(argv[1]) : 0;
    int last = argc == 3 ? number(argv[2]) : 600;
    if (last <= first)
        quit(64);
    for (int i = 0; i <= 16384; i++) {
        double a = i * 6.283185307179586 / 16384;
        __asm__("fsin" : "=t"(wave[i]) : "0"(a));
    }
    setup();
    for (int f = first; f < last; f++) {
        render(f / 600.f);
    }
    quit(0);
}
