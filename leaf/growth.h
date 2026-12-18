// Rest positions determine the growth pattern. Wind only acts on the posed copy.
struct Wood {
    V a, b;
    float r, s;
};
struct Leaf {
    V base, axis, halfWidth;
    float tint;
};
static Wood wood[110000];
static Leaf foliage[300000];
static int scaffold, sticks, leaves;

static float pressure(V p) {
    float t = time - .028f * p.x - .012f * p.z;
    return .62f + .49f * smooth(.44f + .58f * cos1(t - .024f) + .35f * sin1(2 * t - .18f));
}
static float breeze(V p) {
    float q = .054f * p.x + .023f * p.z + .018f * p.y;
    float flow = .42f * sin1(2 * time - q) + .34f * sin1(3 * time - 1.7f * q + .18f) +
                 .18f * cos1(5 * time - 3.6f * q) + .11f * sin1(time - .5f * q + .12f);
    return (flow + .31f) * pressure(p) - .21f;
}
static V bend(V p) {
    float load = breeze(p), flex = sq(sat(.14f * (p.y - .45f)));
    return p + V{.055f + .159f * load, -.016f * load * p.x, .042f * sin1(time * 3 - .1f * p.y)} * flex;
}
// Integrate from parent to child, bending each segment without stretching it.
static V deflect(V delta, V rotation) {
    return unit(delta + cross(rotation, delta)) * length(delta);
}
static V torque(V p, float compliance, float phase) {
    float wind = breeze(p);
    float lag = phase * .17f + compliance * .68f;
    float a = sin1(time * 6 - .19f * p.x - .122f * p.y - .045f * p.z - lag) * pressure(p) * .75f;
    float b = cos1(time * 9 - .37f * p.x + .29f * p.z + .213f * p.y - 1.58f * lag) * pressure(p) * .56f;
    return V{.44f * a + .26f * b, .21f * b - .24f * a + .24f * wind, -wind - .19f - .3f * a - .19f * b} *
           compliance;
}
static void branch(V a, V b, float r, float s) {
    if (sticks >= int(sizeof wood / sizeof *wood))
        quit(2);
    wood[sticks++] = {a, b, r, s};
}
static void spray(V rootPos, V base, V dir, float size, float tone, V parent) {
    // One shoot, with alternating petioles. The tip bends more than the base.
    int count = 8 + int(6 * randf());
    float angle = randf(), advance = between(.36f, .49f);
    float tilt = between(-.5f, .46f);
    float q = randf();
    float strength = .49f * pressure(rootPos) + .45f * breeze(rootPos);
    float tip = .053f * strength * sin1(12 * time + q - rootPos.x * .48f);
    V end = dir * size + up * (tilt * size);
    V rest = end * .52f + up * (size * .087f);
    V rotation = torque(rootPos, .143f, q) + V{tip, .58f * tip, -tip};
    V mid = base + deflect(rest, parent + rotation * .52f);
    V top = mid + deflect(end - rest, parent + rotation);
    branch(base, mid, .0033f, .0024f);
    branch(mid, top, .0024f, .0007f);
    for (int j = 0; j < count; j++) {
        float s = (j + 1.f) / count;
        V point = s < .5f ? mix(base, mid, s * 2) : mix(mid, top, 2 * s - 1);
        angle += advance + between(-.055f, .055f);
        V radial = around(dir, angle);
        float t = between(0, 1);
        float flutter =
            sin1((14 + floori(16 * t)) * time + randf()) + .19f * cos1(time * 38 + angle + .3f * q);
        float gust = sin1(time * 9 - .34f * rootPos.x + rootPos.y * .48f + .27f * q);
        V axis = unit(radial + dir * between(.46f, 1.3f) + up * between(-.76f, -.06f));
        V spine = unit(cross(axis, up + scatter() * .66f));
        V tiltWind = parent + rotation * s + spine * (strength * (.157f * flutter + .207f * gust));
        axis = deflect(axis, tiltWind);
        spine = unit(cross(axis, cross(deflect(spine, tiltWind), axis)));
        float twist = between(-.075f, .075f) + strength * .054f * flutter;
        V across = spine * cos1(twist) + cross(axis, spine) * sin1(twist);
        float length = between(.077f, .138f) * (1 - .19f * s * s);
        if (leaves >= int(sizeof foliage / sizeof *foliage))
            quit(3);
        foliage[leaves++] = {point, axis * length, across * (length * between(.232f, .349f)),
                             sat(tone + .29f * s * s + between(-.23f, .18f))};
    }
}

static void fork(V start, V posed, V dir, float len, float radius, int order, V inherited) {
    int steps = order ? 5 + int(3 * randf()) : 8 + int(5 * randf());
    float angle = randf(), growth = between(.67f, .84f);
    float hue = between(.04f, .72f);
    float droop = between(-.21f, .17f);
    float last = radius;
    for (int j = 0; j < steps; j++) {
        float s = (j + 1.f) / steps;
        dir = unit(dir + scatter() * .157f + up * (droop * s * .48f));
        V next = start + dir * (len / steps * between(.77f, 1.27f));
        float flex = .026f + .019f * (3 - order);
        V rotation = inherited + torque(next, flex * (.32f + .85f * s), hue);
        V p = posed + deflect(next - start, rotation);
        float r = radius * (1 - .67f * s);
        branch(posed, p, last, r);
        start = next;
        posed = p;
        last = r;
        if (j == 0 || s < .22f)
            continue;
        angle += between(.306f, .5f);
        V radial = around(dir, angle);
        V out = unit(dir * between(.34f, 1.32f) + radial + up * between(-.09f, .48f));
        if (order == 0) {
            if (randf() < .94f)
                spray(start, p, out, between(.19f, .51f), hue, rotation);
        } else if (randf() < .75f || j == steps - 1) {
            if (j == steps - 1)
                out = unit(dir + radial * .39f + up * .18f);
            if (out.y < -.4f && start.y < 4)
                out.y *= .34f;
            fork(start, p, out, len * growth * between(.76f, 1.13f), r * .776f, order - 1, rotation);
        }
    }
}

// The old scaffold gives the crown its asymmetric silhouette. All younger wood grows from it.
static void limb(V a, V b, float r, float s) {
    int count = 2 + int(length(b - a) * 3.6f);
    V prev = a;
    float width = r;
    for (int i = 1; i <= count; i++) {
        float t = float(i) / count;
        float arc = .097f * sin1(t * .5f) * sat(absf(a.x - b.x) * 2);
        V p = mix(a, b, t) + scatter() * (i == count ? 0 : minf(.028f, r * .32f)) - up * arc;
        float w = mix(r, s, t) * (i == count ? 1 : between(.973f, 1.025f));
        branch(bend(prev), bend(p), width, w);
        prev = p;
        width = w;
    }
}
static void crown(V p, V dir, float size) {
    fork(p, bend(p), unit(dir), size, .064f * size, 3, torque(p, .019f, 0));
}
static void grow() {
    seed = 1225;
    sticks = leaves = 0;
    for (int i = 0; i < 10; i++) {
        float a = i * .1f + between(-.025f, .025f);
        V d = {cos1(a), 0, sin1(a)};
        V p = d * between(.38f, .56f) + up * .14f;
        limb({0, between(.22f, .7f), 0}, p, .19f, .14f);
        limb(p, d * between(.74f, 1.37f) - up * .1f, .142f, .025f);
    }
    V low = {-.105f, 1.18f, .049f}, elbow = {.018f, 2.58f, 0}, heart = {-.21f, 3.46f, .065f};
    limb({0, -.28f, 0}, low, .475f, .339f);
    limb(low, elbow, .338f, .325f);
    limb(elbow, heart, .315f, .243f);
    V left = {-1.24f, 3.43f, -.12f}, l2 = {-2.74f, 3.94f, .26f}, l3 = {-2.21f, 4.96f, -1.13f};
    limb(elbow, left, .189f, .15f);
    limb(left, l2, .146f, .098f);
    limb(left, l3, .121f, .078f);
    V rightFork = {1.23f, 4.06f, .094f}, r2 = {2.81f, 4.44f, -.21f}, r3 = {1.83f, 4.95f, 1.63f};
    limb(heart, rightFork, .192f, .168f);
    limb(rightFork, r2, .15f, .1f);
    limb(rightFork, r3, .128f, .08f);
    V central = {-.53f, 4.64f, .43f}, highFork = {.36f, 5.76f, -.14f}, top = {-.32f, 6.75f, .18f};
    limb(heart, central, .219f, .164f);
    limb(central, highFork, .159f, .119f);
    limb(highFork, top, .125f, .081f);
    V back = {-.84f, 4.86f, 2.12f}, front = {.35f, 5.04f, -1.81f}, farLeft = {-1.71f, 5.97f, .12f};
    limb(heart, back, .133f, .076f);
    limb(elbow, front, .141f, .086f);
    limb(central, farLeft, .116f, .08f);
    scaffold = sticks;
    seed = 9205;
    crown(l2, {-1, .26f, -.21f}, 1.36f);
    crown(l2, {-.5f, .7f, .81f}, 1.46f);
    crown(l3, {-.76f, .76f, -.21f}, 1.38f);
    crown(l3, {-.16f, .18f, -1}, 1.38f);
    crown(left, {-.28f, .4f, 1}, 1.34f);
    crown(r2, {1, .28f, .34f}, 1.38f);
    crown(r2, {.57f, .04f, -.8f}, 1.34f);
    crown(r2, {.5f, 1, -.16f}, 1.25f);
    crown(r3, {.39f, .5f, 1}, 1.5f);
    crown(rightFork, {.16f, .76f, -1}, 1.59f);
    crown(central, {.03f, .48f, -1}, 1.38f);
    crown(central, {-.78f, .87f, 1}, 1.69f);
    crown(farLeft, {-.44f, 1, .25f}, 1.46f);
    crown(farLeft, {-.53f, .56f, -.95f}, 1.33f);
    crown(highFork, {1, .78f, .33f}, 1.53f);
    crown(highFork, {.67f, .96f, -.65f}, 1.4f);
    crown(top, {.15f, 1, .04f}, 1.3f);
    crown(top, {.53f, .86f, .87f}, 1.41f);
    crown(back, {-.24f, .13f, 1}, 1.34f);
    crown(back, {-.88f, .33f, 1}, 1.52f);
    crown(front, {-.5f, .33f, -1}, 1.2f);
    crown(front, {.76f, .46f, -1}, 1.28f);
    fork(rightFork, bend(rightFork), unit({-.44f, .17f, -1}), .84f, .052f, 2, {});
    fork(left, bend(left), unit({-.34f, .24f, -1}), .76f, .049f, 2, {});
    fork(highFork, bend(highFork), unit({.77f, .85f, .06f}), 1.3f, .072f, 3, {});
}
