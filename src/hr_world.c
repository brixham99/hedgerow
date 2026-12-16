/* hr_world.c - the neighbourhood: layout, ground map, colliders, hedges, fences, houses.
 * Four back gardens of a pair of semis and the pair behind them, x east, z south, y up, metres. */

/* ------------------------------------------------------------------ layout */
enum { G_COTTAGE, G_VEG, G_POND, G_ORCHARD, G_N };
static const char *GARDEN_NAME[G_N] = { "The Cottage Lawn", "The Veg Patch", "The Pond Garden", "The Wild Orchard" };
static int garden_at(float x, float z) { if (x < 0 || x > 32 || z < 0 || z > 44) return -1; return (x < 16 ? 0 : 1) + (z < 22 ? 0 : 2); }

/* ground material map: 0.1 m texels over the gardens */
#define MAPW 320
#define MAPH 440
static uint8_t MAP1[MAPH][MAPW][4];   /* grass, soil, gravel, patio weights */
static uint8_t MAP2[MAPH][MAPW][4];   /* grass height, lawn stripes, hedge-foot shade, long-grass flag */

static float ground_h(float x, float z) {
    float h = (vnoise(x * 0.18f + 3, z * 0.18f + 7) - 0.5f) * 0.12f + (vnoise(x * 0.6f, z * 0.6f) - 0.5f) * 0.03f;
    /* patios and paths near the houses are laid flat */
    float flat = smoothstepf(4.5f, 3.0f, z) + smoothstepf(39.5f, 41.0f, z);
    return h * (1 - clampf(flat, 0, 1));
}

static void map_paint(int ch, float x0, float z0, float x1, float z1, float soft, float val, int which) {
    /* which 1: MAP1 weights (sets channel ch to val, others scaled down), 2: MAP2 channel ch */
    int i0 = (int)floorf((x0 - soft) * 10), i1 = (int)ceilf((x1 + soft) * 10), j0 = (int)floorf((z0 - soft) * 10), j1 = (int)ceilf((z1 + soft) * 10);
    for (int j = j0 > 0 ? j0 : 0; j < (j1 < MAPH ? j1 : MAPH); j++) for (int i = i0 > 0 ? i0 : 0; i < (i1 < MAPW ? i1 : MAPW); i++) {
        float x = (i + 0.5f) * 0.1f, z = (j + 0.5f) * 0.1f;
        float dx = fmaxf(x0 - x, x - x1), dz = fmaxf(z0 - z, z - z1), d = fmaxf(dx, dz);
        float wob = (vnoise(x * 3, z * 3) - 0.5f) * soft * 0.8f;
        float a = soft > 0 ? clampf(0.5f - (d + wob) / soft, 0, 1) : (d <= 0);
        if (a <= 0) continue;
        if (which == 1) {
            for (int c = 0; c < 4; c++) MAP1[j][i][c] = (uint8_t)(MAP1[j][i][c] * (1 - a) + (c == ch ? val * 255 : 0) * a);
        } else MAP2[j][i][ch] = (uint8_t)(MAP2[j][i][ch] * (1 - a) + val * 255 * a);
    }
}
static void map_disc(int ch, float cx, float cz, float rx, float rz, float soft, float val, int which) {
    int i0 = (int)((cx - rx - soft) * 10), i1 = (int)((cx + rx + soft) * 10) + 1, j0 = (int)((cz - rz - soft) * 10), j1 = (int)((cz + rz + soft) * 10) + 1;
    for (int j = j0 > 0 ? j0 : 0; j < (j1 < MAPH ? j1 : MAPH); j++) for (int i = i0 > 0 ? i0 : 0; i < (i1 < MAPW ? i1 : MAPW); i++) {
        float x = (i + 0.5f) * 0.1f, z = (j + 0.5f) * 0.1f;
        float d = (sqrtf(((x - cx) / rx) * ((x - cx) / rx) + ((z - cz) / rz) * ((z - cz) / rz)) - 1) * fminf(rx, rz);
        float a = soft > 0 ? clampf(0.5f - d / soft, 0, 1) : (d <= 0);
        if (a <= 0) continue;
        if (which == 1) { for (int c = 0; c < 4; c++) MAP1[j][i][c] = (uint8_t)(MAP1[j][i][c] * (1 - a) + (c == ch ? val * 255 : 0) * a); }
        else MAP2[j][i][ch] = (uint8_t)(MAP2[j][i][ch] * (1 - a) + val * 255 * a);
    }
}
static float map_grass_h(float x, float z) {
    int i = (int)(x * 10), j = (int)(z * 10); if (i < 0 || j < 0 || i >= MAPW || j >= MAPH) return 0;
    return MAP2[j][i][0] / 255.0f * MAP1[j][i][0] / 255.0f;
}
/* surface under a point for footsteps: 0 grass, 1 soil, 2 gravel, 3 stone */
static int surface_at(float x, float z) {
    int i = (int)(x * 10), j = (int)(z * 10); if (i < 0 || j < 0 || i >= MAPW || j >= MAPH) return 3;
    int best = 0; for (int c = 1; c < 4; c++) if (MAP1[j][i][c] > MAP1[j][i][best]) best = c;
    return best;
}

/* ------------------------------------------------------------------ colliders */
typedef struct { float x0, z0, x1, z1, top; int cam; } aabb;
typedef struct { float x, z, r; } circ;
#define MAXAB 512
static aabb AB[MAXAB]; static int nab;
static circ CI[256]; static int nci;
static void coll_box(float x0, float z0, float x1, float z1, float top, int cam) { if (nab < MAXAB) AB[nab++] = (aabb){ x0, z0, x1, z1, top, cam }; }
static void coll_circ(float x, float z, float r) { if (nci < 256) CI[nci++] = (circ){ x, z, r }; }

/* hedgehog highways: gaps between gardens */
typedef struct { float x, z, nx, nz; float w, h, depth, top; int a, b, found; const char *name; } highway;
static highway HW[8]; static int nhw;

/* ------------------------------------------------------------------ lights */
typedef struct { vec3 p, col, c0; float range, base; int kind; float phase; } light;   /* kind: 0 steady, 1 candle flicker, 2 TV, 3 floodlight, 4 twinkle */
#define MAXL 64
static light LT[MAXL]; static int nlt;
static int add_light(vec3 p, vec3 col, float intensity, float range, int kind) {
    if (nlt >= MAXL) return nlt - 1;
    LT[nlt] = (light){ p, v3_scale(col, intensity), col, range, intensity, kind, frand() * 10 };
    return nlt++;
}
static const vec3 WARM = { 1.0f, 0.62f, 0.30f }, LAMPC = { 1.0f, 0.72f, 0.42f }, SOLAR = { 0.95f, 0.85f, 0.70f };

/* ------------------------------------------------------------------ meshes */
static mesh WS, GLS, WAT;    /* lit static world, glass, pond water */
typedef struct { float x, z; } pt2;

/* ---- hedges: rounded lumpy box + hundreds of leafy sprig cards ---- */
static void rbox_point(vec3 lo, vec3 hi, float rr, int round_bottom, vec3 p, vec3 *outp, vec3 *outn, float lump, uint32_t seed) {
    vec3 ilo = v3(lo.x + rr, round_bottom ? lo.y + rr : lo.y - 10, lo.z + rr), ihi = v3(hi.x - rr, hi.y - rr, hi.z - rr);
    vec3 q = v3(clampf(p.x, ilo.x, ihi.x), clampf(p.y, ilo.y, ihi.y), clampf(p.z, ilo.z, ihi.z));
    vec3 d = v3_sub(p, q); float l = v3_len(d);
    vec3 n = l > 1e-5f ? v3_scale(d, 1 / l) : v3(0, 1, 0);
    float k = (fbm2(p.x * 1.7f + p.y * 0.9f + seed, p.z * 1.7f - p.y * 1.3f) - 0.5f) * lump;
    if (!round_bottom && p.y < lo.y + 0.15f) k *= p.y / 0.15f;    /* keep the foot on the ground */
    *outp = v3_add(q, v3_scale(n, rr + k)); *outn = n;
}
static void hedge_piece(float x0, float y0, float z0, float x1, float y1, float z1, int tile, vec3 tint, float density, int bridge, uint32_t seed) {
    vec3 lo = v3(x0, y0, z0), hi = v3(x1, y1, z1);
    float rr = fminf(0.42f, fminf(x1 - x0, z1 - z0) * 0.45f); if (bridge) rr = fminf(rr, (y1 - y0) * 0.45f);
    br_reset(); br_paint(v3_scale(tint, 0.8f), L_HEDGE, M_OPAQUE); BR.wind = 0.08f;
    /* six faces as grids */
    for (int f = 0; f < 6; f++) {
        if (f == 2 && !bridge) continue;           /* no underside on the ground */
        int ax = f < 2 ? 0 : f < 4 ? 1 : 2;        /* 0:x faces 1:y faces 2:z faces */
        int sgn = (f & 1) ? 1 : -1;
        float ua0, ua1, va0, va1; int uax, vax;
        if (ax == 0) { uax = 2; vax = 1; } else if (ax == 1) { uax = 0; vax = 2; } else { uax = 0; vax = 1; }
        float L0[3] = { x0, y0, z0 }, L1[3] = { x1, y1, z1 };
        ua0 = L0[uax]; ua1 = L1[uax]; va0 = L0[vax]; va1 = L1[vax];
        int nu = (int)ceilf((ua1 - ua0) / 0.28f) + 1, nv = (int)ceilf((va1 - va0) / 0.28f) + 1;
        vec3 *P = malloc(sizeof(vec3) * (nu + 1) * (nv + 1)), *N = malloc(sizeof(vec3) * (nu + 1) * (nv + 1));
        for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) {
            float c[3]; c[ax] = sgn > 0 ? L1[ax] : L0[ax];
            c[uax] = ua0 + (ua1 - ua0) * i / nu; c[vax] = va0 + (va1 - va0) * j / nv;
            rbox_point(lo, hi, rr, bridge, v3(c[0], c[1], c[2]), &P[j * (nu + 1) + i], &N[j * (nu + 1) + i], 0.22f, seed);
        }
        for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
            int a = j * (nu + 1) + i, b = a + 1, c = a + nu + 1, d = c + 1;
            vec3 pa = P[a], pb = P[b], pc = P[c], pd = P[d];
            float s = 1.0f / 1.6f;
            #define HUV(p) (ax == 0 ? (p).z * s : (p).x * s), (ax == 1 ? (p).z * s : -(p).y * s)
            tri_n(pa, pb, pd, N[a], N[b], N[d], HUV(pa), HUV(pb), HUV(pd));
            tri_n(pa, pd, pc, N[a], N[d], N[c], HUV(pa), HUV(pd), HUV(pc));
            #undef HUV
        }
        free(P); free(N);
    }
    /* sprig cards over the surface */
    float area = 2 * (x1 - x0) * (y1 - y0) + 2 * (z1 - z0) * (y1 - y0) + (x1 - x0) * (z1 - z0) * (bridge ? 2 : 1);
    int ncard = (int)(area * density);
    BR.mat = M_FOLIAGE; BR.layer = L_LEAVES;
    for (int k = 0; k < ncard; k++) {
        float r = frand() * area, wx = (x1 - x0) * (y1 - y0), wz = (z1 - z0) * (y1 - y0), wt = (x1 - x0) * (z1 - z0);
        vec3 c;
        if (r < 2 * wx) c = v3(frr(x0, x1), frr(y0, y1), r < wx ? z0 : z1);
        else if (r < 2 * wx + 2 * wz) c = v3(r < 2 * wx + wz ? x0 : x1, frr(y0, y1), frr(z0, z1));
        else c = v3(frr(x0, x1), (bridge && frand() < 0.5f) ? y0 : y1, frr(z0, z1));
        vec3 p, n; rbox_point(lo, hi, rr, bridge, c, &p, &n, 0.22f, seed);
        if (p.y < 0.03f) continue;
        vec3 rt = v3_norm(v3_cross(n, v3n(frr(-1, 1), frr(-1, 1), frr(-1, 1))));
        vec3 up = v3_norm(v3_add(v3_scale(n, frr(0.45f, 0.9f)), v3_scale(rt, frr(-0.5f, 0.5f))));
        if (n.y > 0.7f) up = v3_norm(v3_add(up, v3(frr(-.3f, .3f), 0.6f, frr(-.3f, .3f))));
        vec3 side = v3_norm(v3_cross(up, n)); if (v3_len(v3_cross(up, n)) < 0.1f) side = rt;
        float sz = frr(0.38f, 0.62f);
        vec3 base = v3_sub(p, v3_scale(up, sz * frr(0.35f, 0.6f)));
        float tv = frr(0.75f, 1.2f);
        BR.col = v3(tint.x * tv, tint.y * tv * frr(0.95f, 1.05f), tint.z * tv);
        BR.wind = 0.25f + 0.5f * clampf(p.y / 2.0f, 0, 1);
        vec3 cn = v3_norm(v3_add(n, v3_scale(up, 0.3f)));
        card(base, v3_scale(up, sz), v3_scale(side, sz * 0.8f), tile, cn);
    }
    BR.wind = 0;
}

/* hedge run between two points along x or z, with an optional hedgehog tunnel at 'gap' (coordinate along the run) */
static void hedge_run(float x0, float z0, float x1, float z1, float h, int tile, vec3 tint, float gap, float gapw, float gaph, uint32_t seed) {
    int alongx = (x1 - x0) > (z1 - z0);
    float a0 = alongx ? x0 : z0, a1 = alongx ? x1 : z1;
    #define PIECE(s0, s1, yy0, yy1, br) do { if (alongx) hedge_piece(s0, yy0, z0, s1, yy1, z1, tile, tint, 11, br, seed + (uint32_t)(s0 * 7)); \
                                             else hedge_piece(x0, yy0, s0, x1, yy1, s1, tile, tint, 11, br, seed + (uint32_t)(s0 * 7)); } while (0)
    /* split long runs into ~4 m sections so they cull and light well */
    float cuts[64]; int nc = 0; cuts[nc++] = a0;
    for (float s = a0 + 4; s < a1 - 1; s += 4) {
        if (gap > 0 && s > gap - gapw && s < gap + gapw) continue;
        cuts[nc++] = s;
    }
    cuts[nc++] = a1;
    for (int i = 0; i < nc - 1; i++) {
        float s0 = cuts[i], s1 = cuts[i + 1];
        if (gap > 0 && gap > s0 && gap < s1) {
            float g0 = gap - gapw * 0.5f, g1 = gap + gapw * 0.5f;
            PIECE(s0, g0, 0, h, 0);
            PIECE(g1, s1, 0, h, 0);
            PIECE(g0 - 0.05f, g1 + 0.05f, gaph, h, 1);
        } else PIECE(s0, s1, 0, h, 0);
    }
    #undef PIECE
    /* colliders (hog + camera) */
    if (gap > 0) {
        float g0 = gap - gapw * 0.5f, g1 = gap + gapw * 0.5f;
        if (alongx) { coll_box(x0, z0, g0, z1, h, 1); coll_box(g1, z0, x1, z1, h, 1); coll_box(g0, z0, g1, z1, -h, 1); }
        else { coll_box(x0, z0, x1, g0, h, 1); coll_box(x0, g1, x1, z1, h, 1); coll_box(x0, g0, x1, g1, -h, 1); }
    } else coll_box(x0, z0, x1, z1, h, 1);
    /* shaded leaf litter along the foot */
    map_paint(2, x0 - 0.5f, z0 - 0.5f, x1 + 0.5f, z1 + 0.5f, 0.6f, 1.0f, 2);
}

/* ---- closeboard fence with concrete gravel boards and an optional hedgehog hole ---- */
static void fence_run(float x0, float z0, float x1, float z1, float h, float hole) {
    int alongx = (x1 - x0) > (z1 - z0);
    float a0 = alongx ? x0 : z0, a1 = alongx ? x1 : z1, c = alongx ? (z0 + z1) * 0.5f : (x0 + x1) * 0.5f;
    br_reset();
    #define FBOX(s0, s1, yy0, yy1, t0, t1) box(alongx ? v3(s0, yy0, c + (t0)) : v3(c + (t0), yy0, s0), alongx ? v3(s1, yy1, c + (t1)) : v3(c + (t1), yy1, s1))
    float gb = 0.26f;
    for (float s = a0; s < a1 - 0.01f; s += 1.83f) {
        float e = fminf(s + 1.83f, a1);
        /* post */
        br_paint(rgb(110, 84, 60), L_FENCE, M_OPAQUE); BR.uvs = 0.6f;
        FBOX(s - 0.05f, s + 0.05f, 0, h + 0.08f, -0.05f, 0.05f);
        br_paint(rgb(96, 76, 56), L_PLANK, M_OPAQUE); FBOX(s - 0.065f, s + 0.065f, h + 0.08f, h + 0.11f, -0.065f, 0.065f);
        /* gravel board (with the hole) */
        br_paint(rgb(150, 148, 140), L_STONE, M_OPAQUE); BR.uvs = 1.2f;
        if (hole > 0 && hole > s && hole < e) {
            FBOX(s + 0.05f, hole - 0.13f, 0, gb, -0.025f, 0.025f);
            FBOX(hole + 0.13f, e - 0.05f, 0, gb, -0.025f, 0.025f);
            FBOX(hole - 0.13f, hole + 0.13f, 0.2f, gb, -0.025f, 0.025f);
            /* little painted sign above the hole */
            br_paint(rgb(60, 96, 60), L_PLANK, M_OPAQUE); BR.uvs = 0.3f;
            FBOX(hole - 0.11f, hole + 0.11f, 0.34f, 0.46f, -0.045f, 0.045f);
            br_paint(rgb(236, 226, 196), L_PLANK, M_OPAQUE);
            FBOX(hole - 0.06f, hole + 0.06f, 0.37f, 0.43f, -0.05f, 0.05f);
        } else FBOX(s + 0.05f, e - 0.05f, 0, gb, -0.025f, 0.025f);
        /* feather-edge boards */
        br_paint(rgb(170, 140, 108), L_FENCE, M_OPAQUE); BR.uvs = 0.9f;
        FBOX(s + 0.05f, e - 0.05f, gb, h, -0.02f, 0.02f);
        /* rails visible on one side, capping on top */
        br_paint(rgb(120, 96, 70), L_PLANK, M_OPAQUE); BR.uvs = 1.0f;
        FBOX(s + 0.05f, e - 0.05f, 0.5f, 0.58f, 0.02f, 0.06f); FBOX(s + 0.05f, e - 0.05f, h - 0.4f, h - 0.32f, 0.02f, 0.06f);
        FBOX(s + 0.05f, e - 0.05f, h, h + 0.03f, -0.04f, 0.04f);
    }
    #undef FBOX
    if (hole > 0) {
        float g0 = hole - 0.13f, g1 = hole + 0.13f;
        if (alongx) { coll_box(x0, z0, g0, z1, h, 1); coll_box(g1, z0, x1, z1, h, 1); coll_box(g0, z0, g1, z1, -h, 1); }
        else { coll_box(x0, z0, x1, g0, h, 1); coll_box(x0, g1, x1, z1, h, 1); coll_box(x0, g0, x1, g1, -h, 1); }
    } else coll_box(x0, z0, x1, z1, h, 1);
}

static void brick_wall(float x0, float z0, float x1, float z1, float h) {
    br_reset(); br_paint(rgb(196, 170, 150), L_BRICK, M_OPAQUE); BR.uvs = 1.4f;
    box(v3(x0, 0, z0), v3(x1, h, z1));
    br_paint(rgb(160, 156, 146), L_STONE, M_OPAQUE); BR.uvs = 1.0f;
    box(v3(x0 - 0.04f, h, z0 - 0.04f), v3(x1 + 0.04f, h + 0.07f, z1 + 0.04f));
    coll_box(x0, z0, x1, z1, h, 1);
}

/* ---- houses: back walls with lit windows, gutters, pipes, pitched roofs ---- */
static vec3 TV_COL = { 0.55f, 0.72f, 1.0f };
/* window on a wall facing dir (+1 faces +z) at plane z=wz; lit: 0 dark, >0 glow intensity; tv: blue */
static void window_at(float x0, float x1, float y0, float y1, float wz, float dir, float lit, vec3 glow, int door) {
    br_reset();
    float f = dir * 0.02f;
    /* frame */
    br_paint(rgb(232, 230, 222), L_PLANK, M_GLOSS); BR.uvs = 2;
    /* doors stand proud of the 6 cm damp-course plinth so frame, plinth and glass never share a plane */
    float fd = door ? 0.10f : 0.06f;
    float t = 0.06f, zf0 = wz, zf1 = wz + dir * fd; if (zf0 > zf1) { float s = zf0; zf0 = zf1; zf1 = s; }
    box(v3(x0 - t, y0 - t, zf0), v3(x1 + t, y0, zf1)); box(v3(x0 - t, y1, zf0), v3(x1 + t, y1 + t, zf1));
    box(v3(x0 - t, y0, zf0), v3(x0, y1, zf1)); box(v3(x1, y0, zf0), v3(x1 + t, y1, zf1));
    /* mullion & transom */
    float mx = (x0 + x1) * 0.5f, ty = y0 + (y1 - y0) * (door ? 0.82f : 0.7f);
    box(v3(mx - 0.025f, y0, zf0), v3(mx + 0.025f, ty - 0.025f, zf1)); box(v3(mx - 0.025f, ty + 0.025f, zf0), v3(mx + 0.025f, y1, zf1));
    box(v3(x0, ty - 0.025f, zf0), v3(x1, ty + 0.025f, zf1));   /* mullion stops at the transom: no overlapping coplanar faces */
    if (door) {   /* stone step under the door */
        br_paint(rgb(170, 166, 158), L_STONE, M_OPAQUE); BR.uvs = 1;
        box(v3(x0 - 0.18f, -0.05f, fminf(wz, wz + dir * 0.32f)), v3(x1 + 0.18f, y0 - t, fmaxf(wz, wz + dir * 0.32f)));
    }
    if (!door) { br_paint(rgb(200, 196, 186), L_STONE, M_OPAQUE); box(v3(x0 - 0.1f, y0 - 0.1f, fminf(wz, wz + dir * 0.12f)), v3(x1 + 0.1f, y0 - t, fmaxf(wz, wz + dir * 0.12f))); }
    /* pane */
    if (lit > 0) {
        br_paint(glow, L_GLASS, M_EMISSIVE); BR.emis = clampf(lit / 4.0f, 0, 1);
    } else { br_paint(rgb(30, 40, 58), L_GLASS, M_GLOSS); }
    float zp = wz + (door ? dir * 0.075f : f);
    vec3 a = v3(x0, y0, zp), b = v3(x1, y0, zp), c = v3(x1, y1, zp), d = v3(x0, y1, zp);
    if (dir > 0) quad_uv(a, b, c, d, 0, 0, 1, 1); else quad_uv(b, a, d, c, 0, 0, 1, 1);
    /* half-drawn curtains: darker emissive strips at the sides */
    if (lit > 0) {
        br_paint(v3(glow.x * 0.55f, glow.y * 0.35f, glow.z * 0.3f), L_GLASS, M_EMISSIVE); BR.emis = clampf(lit / 4.0f, 0, 1);
        float cw = (x1 - x0) * 0.18f, zc = zp + dir * 0.002f;
        vec3 e0 = v3(x0, y0, zc), e1 = v3(x0 + cw, y0, zc), e2 = v3(x0 + cw, y1, zc), e3 = v3(x0, y1, zc);
        vec3 g0 = v3(x1 - cw, y0, zc), g1 = v3(x1, y0, zc), g2 = v3(x1, y1, zc), g3 = v3(x1 - cw, y1, zc);
        if (dir > 0) { quad_uv(e0, e1, e2, e3, 0, 0, 1, 1); quad_uv(g0, g1, g2, g3, 0, 0, 1, 1); }
        else { quad_uv(e1, e0, e3, e2, 0, 0, 1, 1); quad_uv(g1, g0, g3, g2, 0, 0, 1, 1); }
    }
}

/* a gable triangle wound so it faces along n: the old code used one vertex order for both ends,
   so back-face culling removed one gable of every house and the loft showed through */
static void gable_tri(vec3 a, vec3 b, vec3 c, vec3 n, float s) {
    vec3 e1 = v3(b.x - a.x, b.y - a.y, b.z - a.z), e2 = v3(c.x - a.x, c.y - a.y, c.z - a.z);
    vec3 cr = v3(e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x);
    if (cr.x * n.x + cr.y * n.y + cr.z * n.z < 0) { vec3 t = a; a = b; b = t; }
    float ua = fabsf(n.x) > 0.5f ? a.z : a.x, ub = fabsf(n.x) > 0.5f ? b.z : b.x, uc = fabsf(n.x) > 0.5f ? c.z : c.x;
    tri_n(a, b, c, n, n, n, ua / s, -a.y / s, ub / s, -b.y / s, uc / s, -c.y / s);
}
static void house_block(float x0, float x1, float wz, float dir, vec3 wallcol, int layer) {
    float d = 9, eave = 5.3f, ridge = 8.3f;
    float zb = wz - dir * d, za = fminf(wz, zb), zz = fmaxf(wz, zb);
    br_reset(); br_paint(wallcol, layer, M_OPAQUE); BR.uvs = 1.4f;
    box(v3(x0, 0, za), v3(x1, eave, zz));
    /* gables */
    float zm = (wz + zb) * 0.5f;
    for (int e = 0; e < 2; e++) {
        float x = e ? x1 : x0; vec3 n = v3(e ? 1 : -1, 0, 0);
        vec3 a = v3(x, eave, wz), b = v3(x, eave, zb), c = v3(x, ridge, zm);
        gable_tri(a, b, c, n, 1.4f);
    }
    /* roof planes with overhang */
    br_paint(rgb(150, 120, 110), L_ROOF, M_OPAQUE);
    float ov = 0.35f;
    for (int s = 0; s < 2; s++) {
        float ze = s ? zb : wz, sg = s ? -dir : dir;
        vec3 e0 = v3(x0 - ov, eave - 0.25f, ze + sg * ov), e1 = v3(x1 + ov, eave - 0.25f, ze + sg * ov), r1 = v3(x1 + ov, ridge, zm), r0 = v3(x0 - ov, ridge, zm);
        float L = sqrtf((ridge - eave) * (ridge - eave) + (d * 0.5f) * (d * 0.5f)) / 2.2f;
        quad_uv(e0, e1, r1, r0, x0 / 2.2f, 0, x1 / 2.2f, L);
        quad_uv(e1, e0, r0, r1, x1 / 2.2f, 0, x0 / 2.2f, L);
    }
    /* ridge tiles, gutter, downpipes */
    br_paint(rgb(110, 70, 56), L_ROOF, M_OPAQUE); box(v3(x0 - ov, ridge - 0.05f, zm - 0.12f), v3(x1 + ov, ridge + 0.12f, zm + 0.12f));
    br_paint(rgb(30, 30, 32), L_PLANK, M_GLOSS);
    float gz = wz + dir * 0.4f;
    box(v3(x0 - ov, eave - 0.38f, fminf(gz, gz + dir * 0.1f)), v3(x1 + ov, eave - 0.26f, fmaxf(gz, gz + dir * 0.1f)));
    for (float px = x0 + 0.4f; px < x1; px += (x1 - x0) * 0.5f - 0.4f) tube(v3(px, 0, wz + dir * 0.08f), v3(px, eave - 0.3f, wz + dir * 0.08f), 0.045f, 0.045f, 6, 1);
    /* chimney on the party wall */
    float cx = (x0 + x1) * 0.5f;
    br_paint(wallcol, L_BRICK, M_OPAQUE); box(v3(cx - 0.6f, ridge - 1, zm - 0.45f), v3(cx + 0.6f, ridge + 1.1f, zm + 0.45f));
    br_paint(rgb(160, 90, 60), L_TERRACOTTA, M_OPAQUE);
    tube(v3(cx - 0.25f, ridge + 1.1f, zm), v3(cx - 0.25f, ridge + 1.5f, zm), 0.12f, 0.1f, 8, 1);
    tube(v3(cx + 0.25f, ridge + 1.1f, zm), v3(cx + 0.25f, ridge + 1.45f, zm), 0.12f, 0.1f, 8, 1);
    /* plinth and damp course */
    br_paint(v3(wallcol.x * 0.7f, wallcol.y * 0.7f, wallcol.z * 0.7f), L_BRICK, M_OPAQUE);
    box(v3(x0, 0, fminf(wz, wz + dir * 0.06f)), v3(x1, 0.35f, fmaxf(wz, wz + dir * 0.06f)));
    coll_box(x0 - 1, za, x1 + 1, zz, eave, 1);
}

/* distant neighbours: simple roofs with the odd lit window over the fences */
static void neighbour_house(float cx, float cz, float w, float dpt, float yaw, int lit) {
    br_place(cx, 0, cz, yaw, 1);
    br_paint(rgb(150, 120, 100), L_BRICK, M_OPAQUE); BR.uvs = 1.6f;
    box(v3(-w / 2, 0, -dpt / 2), v3(w / 2, 5.2f, dpt / 2));
    br_paint(rgb(120, 96, 90), L_ROOF, M_OPAQUE);
    vec3 a = v3(-w / 2 - .3f, 5.0f, dpt / 2 + .3f), b = v3(w / 2 + .3f, 5.0f, dpt / 2 + .3f), c = v3(w / 2 + .3f, 8.0f, 0), d = v3(-w / 2 - .3f, 8.0f, 0);
    quad_uv(a, b, c, d, 0, 0, w / 2.2f, 2); quad_uv(b, a, d, c, 0, 0, w / 2.2f, 2);
    vec3 e = v3(-w / 2 - .3f, 5.0f, -dpt / 2 - .3f), f = v3(w / 2 + .3f, 5.0f, -dpt / 2 - .3f);
    quad_uv(f, e, d, c, 0, 0, w / 2.2f, 2); quad_uv(e, f, c, d, 0, 0, w / 2.2f, 2);
    /* gable ends under the roof (were open: sky showed through) */
    br_paint(rgb(150, 120, 100), L_BRICK, M_OPAQUE);
    for (int e = 0; e < 2; e++) {
        float x = e ? w / 2 : -w / 2; vec3 n = v3(e ? 1 : -1, 0, 0);
        gable_tri(v3(x, 5.2f, -dpt / 2), v3(x, 5.2f, dpt / 2), v3(x, 7.98f, 0), n, 1.6f);
    }
    br_paint(rgb(140, 110, 90), L_BRICK, M_OPAQUE); box(v3(w * 0.2f, 7, -0.4f), v3(w * 0.2f + 0.9f, 9, 0.4f));
    for (int i = 0; i < 4; i++) {
        int on = (lit >> i) & 1;
        float x = -w / 2 + w * (i % 2 ? 0.7f : 0.25f), y = i < 2 ? 1.2f : 3.4f;
        if (on) { br_paint(rgb(255, 176, 96), L_GLASS, M_EMISSIVE); BR.emis = 0.7f; } else br_paint(rgb(24, 30, 44), L_GLASS, M_GLOSS);
        for (int s = 0; s < 2; s++) {
            float z = s ? dpt / 2 + 0.02f : -dpt / 2 - 0.02f;
            vec3 p0 = v3(x - 0.6f, y, z), p1 = v3(x + 0.6f, y, z), p2 = v3(x + 0.6f, y + 1.2f, z), p3 = v3(x - 0.6f, y + 1.2f, z);
            if (s) quad_uv(p0, p1, p2, p3, 0, 0, 1, 1); else quad_uv(p1, p0, p3, p2, 0, 0, 1, 1);
        }
    }
    br_reset();
}
