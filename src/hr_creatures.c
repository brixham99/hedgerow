/* hr_creatures.c - the hedgehog (articulated, curls into a ball), the fox, and supper. All built fresh each frame. */

/* ------------------------------------------------------------------ hedgehog */
#define HOG_L 0.25f
static const float HT[9]  = { 0, .08f, .25f, .45f, .62f, .72f, .82f, .92f, 1.0f };
static const float HW_[9] = { .018f, .05f, .068f, .07f, .06f, .047f, .032f, .017f, .005f };
static const float HU[9]  = { .014f, .048f, .072f, .077f, .066f, .05f, .034f, .02f, .006f };
static const float HD[9]  = { .012f, .03f, .038f, .04f, .036f, .031f, .024f, .015f, .005f };
static const float HY[9]  = { .042f, .048f, .052f, .052f, .05f, .047f, .043f, .037f, .033f };
static float hprof(const float *a, float t) {
    if (t <= 0) return a[0]; if (t >= 1) return a[8];
    int i = 0; while (i < 7 && t > HT[i + 1]) i++;
    float u = (t - HT[i]) / (HT[i + 1] - HT[i]); u = u * u * (3 - 2 * u);
    return a[i] + (a[i + 1] - a[i]) * u;
}
static float mantle_front(float phi) { float q = fabsf(phi) / 1.95f; return 0.775f - 0.17f * q * q; }

typedef struct {
    vec3 pos; float yaw, y;          /* world */
    float step, speed, curl, sniff, nibble, t, squeeze, look;   /* look: head turn -1..1 */
} hogpose;

static struct { float yc0, R, a_k, curl, squash, lift; int bent; } HB;
static void hog_bend_setup(float curl) {
    float c = curl * curl * (3 - 2 * curl);
    HB.curl = c; HB.yc0 = 0.06f; HB.squash = 1 - 0.32f * c;
    float th = c * 1.78f * PI;
    HB.bent = th > 1e-3f;
    HB.R = HB.bent ? HOG_L / th : 1e9f;
}
/* local straight-body point (x, Y relative to yc0, zc along body) -> curled local point; normal rotated too */
static vec3 hog_bend(vec3 p, vec3 *n) {
    if (!HB.bent) { if (n) {} return v3(p.x, HB.yc0 + p.y, p.z); }
    float a = p.z / HB.R, ca = cosf(a), sa = sinf(a), r = HB.R + p.y;
    if (n) { vec3 m = *n; *n = v3(m.x, m.y * ca - m.z * sa, m.y * sa + m.z * ca); }
    return v3(p.x, HB.yc0 - HB.R + r * ca, r * sa);
}
/* body surface in straight local space at (t, phi): offset (x, Y) from yc0 and zc, plus outward normal */
static vec3 hog_surf(float t, float phi, vec3 *n) {
    float W = hprof(HW_, t), H = cosf(phi) > 0 ? hprof(HU, t) : hprof(HD, t), Yc = hprof(HY, t);
    float sp = sinf(phi), cp = cosf(phi), e = 2.0f / 2.6f;
    float sx = (sp < 0 ? -1 : 1) * powf(fabsf(sp), e), sy = (cp < 0 ? -1 : 1) * powf(fabsf(cp), e);
    float squash = cp > 0 ? HB.squash : 1 - 0.5f * HB.curl;
    vec3 p = v3(W * sx, (Yc - 0.06f) + H * sy * squash, (t - 0.5f) * HOG_L);
    if (n) *n = v3_norm(v3(sx / (W + 1e-4f), sy / (H + 1e-4f), 0));
    return p;
}

typedef struct { float t, phi, len, jt, jp, tone; } spine_def;
#define NSPINE 2600
static spine_def SPD[NSPINE];
static float SPI[NSPINE * 8];      /* instance data: base xyz, tip offset xyz, tone, spare */
static int nspine_live;
static void hog_init_spines(void) {
    uint32_t keep = RS; RS = 0x5EB1u;
    int n = 0;
    while (n < NSPINE) {
        float t = frr(0.03f, 0.72f), phi = frr(-2.0f, 2.0f);
        if (t > mantle_front(phi)) continue;
        if (fabsf(phi) > 1.95f - 0.6f * smoothstepf(0.12f, 0.02f, t)) continue;
        float w = hprof(HW_, t) / 0.07f; if (frand() > w) continue;      /* density follows girth */
        SPD[n].t = t; SPD[n].phi = phi;
        SPD[n].len = frr(0.027f, 0.037f) * (1 - 0.45f * smoothstepf(0.5f, 0.72f, t)) * (1 - 0.3f * smoothstepf(1.2f, 1.95f, fabsf(phi)));
        SPD[n].jt = frr(-1, 1); SPD[n].jp = frr(-1, 1); SPD[n].tone = frand();
        n++;
    }
    RS = keep;
}

static vec3 HOGC_DARK, HOGC_FACE, HOGC_BELLY, HOGC_MUZZLE;
/* transform curled-local to world */
static vec3 HW_pos; static float HW_c, HW_s;
static inline vec3 hog_w(vec3 p) { return v3(HW_pos.x + p.x * HW_c + p.z * HW_s, HW_pos.y + p.y, HW_pos.z - p.x * HW_s + p.z * HW_c); }
static inline vec3 hog_wn(vec3 n) { return v3(n.x * HW_c + n.z * HW_s, n.y, -n.x * HW_s + n.z * HW_c); }

static void build_hog(mesh *m, const hogpose *hp) {
    hog_bend_setup(hp->curl);
    float c = HB.curl;
    HW_c = cosf(hp->yaw); HW_s = sinf(hp->yaw);
    float bob = sinf(hp->step * 2) * 0.003f * clampf(hp->speed, 0, 1) * (1 - c);
    /* ground offset: lift the ball so it rests on the ground */
    float lift = 0;
    if (c > 0.01f) {
        float miny = 1;
        for (int i = 0; i <= 16; i++) for (int j = 0; j < 12; j++) {
            vec3 p = hog_surf(i / 16.0f, TAU * j / 12, 0);
            vec3 q = hog_bend(p, 0); if (q.y < miny) miny = q.y;
        }
        lift = (0.005f - miny) * c + (1 - c) * 0;
        lift = fmaxf(lift, -0.02f);
    }
    HW_pos = v3(hp->pos.x, hp->y + bob + lift * 1.0f, hp->pos.z);
    BR.m = m; br_reset();
    /* --- skin grid --- */
    enum { NT = 30, NP = 28 };
    static vec3 P[NT + 1][NP + 1], N[NT + 1][NP + 1]; static vec3 C[NT + 1][NP + 1];
    float headturn = hp->look * 0.35f * (1 - c);
    for (int i = 0; i <= NT; i++) {
        float t = (float)i / NT;
        for (int j = 0; j <= NP; j++) {
            float phi = -PI + TAU * j / NP; vec3 n;
            vec3 p = hog_surf(t, phi, &n);
            /* head turn & sniff-lift for the face */
            float hf = smoothstepf(0.66f, 0.95f, t);
            if (hf > 0) {
                float a = headturn * hf, ca = cosf(a), sa = sinf(a), z0 = (0.66f - 0.5f) * HOG_L;
                float dz = p.z - z0, x = p.x;
                p.x = x * ca + dz * sa; p.z = z0 - x * sa + dz * ca;
                p.y += hf * hf * (0.008f * hp->sniff + 0.004f * sinf(hp->nibble * 25) * (hp->nibble > 0)) - hf * 0.012f * (hp->nibble > 0);
                float nx = n.x; n.x = nx * ca + n.z * sa; n.z = -nx * sa + n.z * ca;
            }
            vec3 q = hog_bend(p, &n);
            P[i][j] = hog_w(q); N[i][j] = hog_wn(n);
            /* colour: spiny mantle dark, face cream-tan with darker mask & muzzle, belly warm brown */
            float mant = (t < mantle_front(phi) && fabsf(phi) < 1.95f) ? 1 : 0;
            float edge = clampf((mantle_front(phi) - t) * 25, 0, 1) * clampf((1.95f - fabsf(phi)) * 6, 0, 1);
            vec3 face = v3_lerp(HOGC_FACE, HOGC_MUZZLE, smoothstepf(0.8f, 0.97f, t));
            float eyeband = expf(-powf((t - 0.84f) / 0.05f, 2)) * expf(-powf((fabsf(phi) - 1.0f) / 0.35f, 2));
            face = v3_lerp(face, HOGC_MUZZLE, eyeband * 0.8f);
            vec3 skin = cosf(phi) < -0.2f ? v3_lerp(face, HOGC_BELLY, smoothstepf(-0.2f, -0.7f, cosf(phi))) : face;
            C[i][j] = v3_lerp(skin, HOGC_DARK, mant * edge);
        }
    }
    BR.layer = L_FUR; BR.mat = M_FUR;
    for (int i = 0; i < NT; i++) for (int j = 0; j < NP; j++) {
        vec3 a = P[i][j], b = P[i][j + 1], cc = P[i + 1][j], d = P[i + 1][j + 1];
        float u0 = (float)j / NP * 3, u1 = (float)(j + 1) / NP * 3, v0 = (float)i / NT * 2.2f, v1 = (float)(i + 1) / NT * 2.2f;
        BR.col = C[i][j]; vert_world(a, N[i][j], u0, v0, C[i][j]); vert_world(cc, N[i + 1][j], u0, v1, C[i + 1][j]); vert_world(d, N[i + 1][j + 1], u1, v1, C[i + 1][j + 1]);
        vert_world(a, N[i][j], u0, v0, C[i][j]); vert_world(d, N[i + 1][j + 1], u1, v1, C[i + 1][j + 1]); vert_world(b, N[i][j + 1], u1, v0, C[i][j + 1]);
    }
    /* nose tip */
    {
        float tw = sinf(hp->t * 31) * 0.0012f * (0.3f + hp->sniff) + sinf(hp->t * 7.3f) * 0.0006f;
        vec3 n0; vec3 p = hog_surf(1.0f, 0, &n0); p.z += 0.004f; p.y += tw - 0.002f;
        float hf = 1, a = headturn * hf, z0 = (0.66f - 0.5f) * HOG_L, dz = p.z - z0;
        p.x = dz * sinf(a); p.z = z0 + dz * cosf(a);
        p.y += 0.008f * hp->sniff;
        vec3 q = hog_bend(p, 0);
        br_paint(rgb(18, 14, 14), L_SHELL, M_GLOSS);
        blob_world(hog_w(q), 0.0085f * (1 + 0.08f * sinf(hp->t * 31) * hp->sniff), 0.0075f, 0.0085f, 5, 9);
    }
    /* eyes */
    for (int s = -1; s <= 1; s += 2) {
        vec3 n; vec3 p = hog_surf(0.835f, s * 0.95f, &n);
        p = v3_add(p, v3_scale(n, 0.0012f));
        float a = headturn * smoothstepf(0.66f, 0.95f, 0.835f), z0 = (0.66f - 0.5f) * HOG_L, dz = p.z - z0, x = p.x;
        p.x = x * cosf(a) + dz * sinf(a); p.z = z0 - x * sinf(a) + dz * cosf(a);
        p.y += 0.008f * hp->sniff * 0.6f;
        vec3 q = hog_bend(p, 0);
        br_paint(rgb(8, 6, 6), L_SHELL, M_EYE);
        blob_world(hog_w(q), 0.0072f, 0.0068f, 0.0072f, 6, 10);
    }
    /* ears */
    for (int s = -1; s <= 1; s += 2) {
        vec3 n; vec3 p = hog_surf(0.75f, s * 0.7f, &n);
        vec3 base = hog_w(hog_bend(p, 0));
        vec3 nn = n; vec3 up = hog_wn(hog_bend(v3_add(p, v3_scale(nn, 0.01f)), 0)); (void)up;
        vec3 tip = hog_w(hog_bend(v3_add(p, v3_add(v3_scale(n, 0.011f), v3(0, 0.002f, -0.003f))), 0));
        vec3 sd = hog_wn(v3(0, 0, 0.007f));
        br_paint(rgb(120, 86, 66), L_FUR, M_FUR);
        vec3 en = hog_wn(v3(s * 0.3f, 0.2f, 1));
        vert_world(v3_sub(base, sd), en, 0, 0, BR.col); vert_world(v3_add(base, sd), en, 1, 0, BR.col); vert_world(tip, en, .5f, 1, rgb(150, 110, 90));
    }
    /* legs and paws (trot), tucked away when curled */
    for (int L = 0; L < 4; L++) {
        int front = L < 2, side = (L & 1) ? 1 : -1;
        float ph = hp->step + ((L == 0 || L == 3) ? 0 : PI);
        float sp = clampf(hp->speed * 1.2f, 0, 1);
        float zc = front ? 0.055f : -0.065f;
        vec3 hip = v3(side * 0.04f, -0.03f, zc);
        float stride = 0.024f * sp, lift = fmaxf(0, cosf(ph)) * 0.014f * sp;
        vec3 paw = v3(side * 0.046f, -HB.yc0 + 0.006f + lift, zc + sinf(ph) * stride + (front ? 0.008f : 0));
        paw = v3_lerp(paw, v3_add(hip, v3(0, 0.0f, 0)), c);
        vec3 hw = hog_w(hog_bend(hip, 0)), pw = hog_w(hog_bend(paw, 0));
        if (c < 0.95f) {
            br_paint(rgb(58, 42, 32), L_FUR, M_FUR);
            tube_world(hw, pw, 0.012f, 0.009f, 6);
            br_paint(rgb(40, 29, 23), L_FUR, M_FUR);
            vec3 fw = hog_wn(v3(0, 0, 1));
            blob_world(v3_add(pw, v3_scale(fw, 0.006f)), 0.0095f, 0.0055f, 0.011f, 4, 8);
            br_paint(rgb(210, 200, 180), L_SHELL, M_GLOSS);   /* claws */
            for (int k = -1; k <= 1; k++) {
                vec3 cpos = v3_add(pw, v3_add(v3_scale(fw, 0.016f), hog_wn(v3(k * 0.004f, -0.002f, 0))));
                blob_world(cpos, 0.0016f, 0.0012f, 0.003f, 2, 4);
            }
        }
    }
    /* spines: instance data for the GPU (base, tip offset, tone) */
    int n = 0;
    for (int i = 0; i < NSPINE; i++) {
        spine_def *s = &SPD[i]; vec3 nn;
        vec3 p = hog_surf(s->t, s->phi, &nn);
        p = v3_sub(p, v3_scale(nn, 0.004f));
        vec3 back = v3(0, 0, -1);
        float bris = 0.55f + 0.5f * c + 0.15f * hp->squeeze * -1.0f;
        vec3 d = v3_norm(v3_add(v3_add(v3_scale(nn, bris), v3_scale(back, 1.0f - 0.7f * c)), v3(s->jp * 0.18f, s->jt * 0.12f, s->jt * 0.1f)));
        vec3 q = hog_bend(p, &d);
        vec3 bw = hog_w(q), dw = hog_wn(d);
        float len = s->len * (1 + 0.12f * c);
        float *o = &SPI[n * 8];
        o[0] = bw.x; o[1] = bw.y; o[2] = bw.z; o[3] = s->tone;
        o[4] = dw.x * len; o[5] = dw.y * len; o[6] = dw.z * len; o[7] = 0;
        n++;
    }
    nspine_live = n;
}

/* ------------------------------------------------------------------ fox */
typedef struct { vec3 pos; float yaw, step, speed, head_down, tail, alert, eyeshine, crouch; } foxpose;
static void build_fox(mesh *m, const foxpose *fp) {
    BR.m = m; br_place(fp->pos.x, fp->pos.y, fp->pos.z, fp->yaw, 1.0f);
    vec3 RUF = rgb(150, 70, 34), WHITE = rgb(192, 184, 172), DARK = rgb(40, 28, 24);
    float bob = fabsf(sinf(fp->step)) * 0.015f * clampf(fp->speed, 0, 1), cr = fp->crouch * 0.08f;
    float by = 0.36f + bob - cr;
    BR.layer = L_FOXFUR; BR.mat = M_FUR;
    /* torso and chest */
    BR.col = RUF; blob(v3(0, by, 0), 0.105f, 0.12f, 0.3f, 8, 14, 0.06f, 1);
    BR.col = WHITE; blob(v3(0, by - 0.05f, 0.2f), 0.07f, 0.08f, 0.1f, 5, 9, 0.1f, 2);
    /* neck & head */
    float hd = fp->head_down, hy = by + 0.08f - hd * 0.22f, hz = 0.38f - hd * 0.02f;
    BR.col = RUF; tube(v3(0, by + 0.03f, 0.22f), v3(0, hy, hz - 0.04f), 0.075f, 0.06f, 8, 1);
    blob(v3(0, hy, hz), 0.075f, 0.068f, 0.085f, 6, 10, 0.05f, 3);
    vec3 sn = v3(0, hy - 0.035f - hd * 0.03f, hz + 0.17f);
    tube(v3(0, hy - 0.01f, hz + 0.04f), sn, 0.042f, 0.014f, 8, 1);
    BR.col = WHITE; blob(v3(0, hy - 0.035f, hz + 0.06f), 0.05f, 0.03f, 0.07f, 5, 8, 0.05f, 4);
    BR.col = DARK; BR.mat = M_GLOSS; blob(v3(0, sn.y, sn.z + 0.005f), 0.014f, 0.012f, 0.012f, 4, 7, 0, 0); BR.mat = M_FUR;
    /* ears */
    for (int s = -1; s <= 1; s += 2) {
        vec3 b0 = v3(s * 0.035f, hy + 0.045f, hz - 0.02f), b1 = v3(s * 0.065f, hy + 0.03f, hz - 0.01f), tip = v3(s * 0.06f, hy + 0.13f + fp->alert * 0.01f, hz - 0.03f);
        BR.col = RUF; tri_n(b0, b1, tip, v3(0, 0, 1), v3(0, 0, 1), v3(0, 0, 1), 0, 0, 1, 0, .5f, 1);
        BR.col = DARK; tri_n(b1, b0, v3_add(tip, v3(0, 0, -0.008f)), v3(0, 0, -1), v3(0, 0, -1), v3(0, 0, -1), 0, 0, 1, 0, .5f, 1);
        BR.col = WHITE; tri_n(v3_lerp(b0, b1, 0.2f), v3_lerp(b0, b1, 0.8f), v3_add(v3_lerp(b0, tip, 0.7f), v3(0, 0, 0.004f)), v3(0, 0, 1), v3(0, 0, 1), v3(0, 0, 1), 0, 0, 1, 0, .5f, 1);
        /* eyes with eyeshine */
        if (fp->eyeshine > 0.05f) { br_paint(rgb(200, 255, 150), L_GLASS, M_EMISSIVE); BR.emis = clampf(fp->eyeshine, 0, 1); }
        else br_paint(rgb(20, 16, 10), L_SHELL, M_EYE);
        blob(v3(s * 0.04f, hy + 0.012f, hz + 0.07f), 0.011f, 0.009f, 0.008f, 4, 7, 0, 0);
        BR.layer = L_FOXFUR; BR.mat = M_FUR;
    }
    /* legs: trot, black socks */
    for (int L = 0; L < 4; L++) {
        int front = L < 2, side = (L & 1) ? 1 : -1;
        float ph = fp->step + ((L == 0 || L == 3) ? 0 : PI);
        float sp = clampf(fp->speed, 0, 1.5f);
        float zc = front ? 0.2f : -0.2f;
        vec3 hip = v3(side * 0.06f, by - 0.02f, zc);
        float sw = sinf(ph) * 0.12f * sp, lf = fmaxf(0, cosf(ph)) * 0.06f * sp;
        vec3 knee = v3(side * 0.06f, by * 0.5f + lf * 0.6f - cr * 0.5f, zc + sw * 0.5f + (front ? 0.02f : -0.04f));
        vec3 foot = v3(side * 0.055f, 0.02f + lf, zc + sw);
        BR.col = RUF; tube(hip, knee, 0.04f, 0.022f, 6, 1);
        BR.col = DARK; tube(knee, foot, 0.02f, 0.016f, 6, 1); blob(v3(foot.x, 0.018f + lf, foot.z + 0.02f), 0.02f, 0.014f, 0.03f, 3, 6, 0, 0);
    }
    /* brush: bushy tail in segments */
    vec3 p = v3(0, by + 0.02f, -0.28f);
    for (int i = 0; i < 11; i++) {
        float t = i / 10.0f;
        vec3 q = v3(sinf(fp->tail + t * 2) * 0.05f * t, by - 0.03f - t * 0.2f + t * t * 0.06f + fp->alert * t * 0.12f, -0.31f - t * 0.36f);
        float r = 0.035f + 0.04f * sinf(fminf(t * 1.25f, 1.0f) * PI * 0.9f);
        BR.col = i >= 9 ? WHITE : v3_lerp(RUF, rgb(110, 60, 36), t * 0.6f);
        blob(v3_lerp(p, q, 0.5f), r, r * 0.95f, 0.08f, 5, 8, 0.15f, 10 + i);
        p = q;
    }
    br_reset();
}

/* ------------------------------------------------------------------ supper */
typedef struct { float x, z, yaw, hx, hz, phase, glow; int type, alive, garden; } morsel;
static morsel MO[64]; static int nmo;
static void build_morsel(mesh *m, const morsel *o, float t) {
    BR.m = m;
    float y = ground_h(o->x, o->z);
    br_place(o->x, y, o->z, o->yaw, 1);
    float g = o->glow;
    #define GLOWIT() do { if (g > 0.02f) { BR.emis = g * 0.5f; } } while (0)
    switch (o->type) {
    case MO_BEETLE: {
        br_paint(rgb(30, 60, 50), L_SHELL, M_IRID); GLOWIT();
        blob(v3(0, 0.012f, 0), 0.013f, 0.009f, 0.02f, 6, 10, 0, 0);
        br_paint(rgb(14, 14, 16), L_SHELL, M_GLOSS);
        blob(v3(0, 0.01f, 0.022f), 0.008f, 0.006f, 0.007f, 4, 8, 0, 0);
        for (int i = 0; i < 6; i++) {
            int s = i & 1 ? 1 : -1; float zz = (i / 2 - 1) * 0.011f, w = sinf(t * 18 + i * 2.1f + o->phase) * 0.004f;
            tube(v3(s * 0.008f, 0.008f, zz), v3(s * 0.02f, 0.0f, zz + w), 0.0013f, 0.001f, 3, 1);
        }
        tube(v3(-0.003f, 0.012f, 0.028f), v3(-0.01f, 0.016f, 0.042f), 0.0008f, 0.0008f, 3, 1);
        tube(v3(0.003f, 0.012f, 0.028f), v3(0.01f, 0.016f, 0.042f), 0.0008f, 0.0008f, 3, 1);
        break; }
    case MO_WORM: {
        br_paint(rgb(196, 112, 110), L_SHELL, M_GLOSS); GLOWIT();
        vec3 prev = v3(0, -0.01f, 0);
        for (int i = 1; i <= 12; i++) {
            float u = i / 12.0f;
            vec3 p = v3(sinf(t * 3 + u * 5 + o->phase) * 0.012f * u, sinf(u * PI) * 0.035f + u * 0.01f, u * 0.07f);
            tube(prev, p, 0.0055f, 0.0055f - (i == 12) * 0.002f, 6, 1); prev = p;
        }
        br_paint(rgb(90, 66, 50), L_SOIL, M_OPAQUE); blob(v3(0, 0, 0), 0.02f, 0.006f, 0.02f, 3, 8, 0.4f, 0);
        break; }
    case MO_SLUG: {
        float stretch = 1 + 0.12f * sinf(t * 2 + o->phase);
        br_paint(rgb(200, 100, 40), L_SHELL, M_GLOSS); GLOWIT();
        blob(v3(0, 0.009f, 0), 0.011f, 0.009f, 0.04f * stretch, 5, 10, 0.08f, 3);
        tube(v3(-0.004f, 0.013f, 0.035f * stretch), v3(-0.007f, 0.024f, 0.045f * stretch), 0.0012f, 0.0012f, 3, 1);
        tube(v3(0.004f, 0.013f, 0.035f * stretch), v3(0.007f, 0.024f, 0.045f * stretch), 0.0012f, 0.0012f, 3, 1);
        break; }
    case MO_SNAIL: {
        br_paint(rgb(130, 120, 100), L_SHELL, M_GLOSS); GLOWIT();
        blob(v3(0, 0.006f, 0.008f), 0.009f, 0.006f, 0.032f, 4, 8, 0.05f, 4);
        tube(v3(-0.003f, 0.01f, 0.035f), v3(-0.006f, 0.024f, 0.043f), 0.001f, 0.001f, 3, 1);
        tube(v3(0.003f, 0.01f, 0.035f), v3(0.006f, 0.024f, 0.043f), 0.001f, 0.001f, 3, 1);
        br_paint(rgb(230, 200, 150), L_SHELL, M_GLOSS); GLOWIT();
        vec3 prev = v3(0, 0.022f, -0.004f);
        for (int i = 1; i <= 26; i++) {
            float a = i * 0.42f, r = 0.016f * expf(-a * 0.12f);
            vec3 p = v3(0.006f - a * 0.0006f, 0.022f + cosf(a) * r, -0.004f + sinf(a) * r);
            tube(prev, p, r * 0.75f + 0.002f, r * 0.72f + 0.002f, 7, 1); prev = p;
        }
        break; }
    case MO_APPLE: {
        br_paint(((int)(o->phase * 10) & 1) ? rgb(190, 40, 30) : rgb(160, 170, 50), L_SHELL, M_GLOSS); GLOWIT();
        blob(v3(0, 0.03f, 0), 0.034f, 0.03f, 0.034f, 7, 12, 0.06f, 5);
        br_paint(rgb(80, 60, 40), L_BARK, M_OPAQUE); tube(v3(0, 0.058f, 0), v3(0.004f, 0.075f, 0.002f), 0.002f, 0.0015f, 4, 1);
        br_paint(rgb(160, 120, 70), L_SOIL, M_OPAQUE); disc(v3(0.012f, 0.045f, 0.018f), v3n(0.3f, 1, 0.5f), 0.009f, 8);   /* a nibbled bruise */
        break; }
    }
    #undef GLOWIT
    br_reset();
}

/* the nest of gathered leaves */
static void build_nest(mesh *m, float amount) {
    if (amount <= 0) return;
    BR.m = m; br_reset(); br_paint(rgb(200, 150, 90), L_LEAVES, M_FOLIAGE);
    uint32_t keep = RS; RS = 0xBEEF;
    int n = (int)(amount * 140);
    for (int i = 0; i < n; i++) {
        float a = frand() * TAU, r = sqrtf(frand()) * 0.32f, h = (0.32f - r) * 0.5f * amount;
        vec3 p = v3(NEST_X + cosf(a) * r, ground_h(NEST_X, NEST_Z) + h * frand(), NEST_Z + sinf(a) * r);
        vec3 up = v3n(frr(-1, 1), frr(0.2f, 1), frr(-1, 1)), side = v3_norm(v3_cross(up, v3n(frr(-1, 1), frr(-1, 1), frr(-1, 1))));
        BR.col = v3_scale(frand() < 0.5f ? rgb(210, 140, 70) : rgb(180, 160, 90), frr(0.6f, 1.0f));
        card(p, v3_scale(up, 0.14f), v3_scale(side, 0.12f), 3, up);
    }
    RS = keep; br_reset();
}
