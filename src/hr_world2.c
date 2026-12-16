
/* ------------------------------------------------------------------ garden props */
static void cross_cards(float x, float z, float w, float h, int tile, int n, vec3 tint, float wind) {
    float y = ground_h(x, z);
    for (int i = 0; i < n; i++) {
        float a = PI * i / n + frand() * 0.4f, tv = frr(0.8f, 1.15f);
        BR.col = v3_scale(tint, tv); BR.wind = wind;
        vec3 side = v3(cosf(a) * w, 0, sinf(a) * w), up = v3(frr(-0.05f, 0.05f), h * frr(0.85f, 1.1f), frr(-0.05f, 0.05f));
        card(v3(x + frr(-0.05f, 0.05f), y - 0.02f, z + frr(-0.05f, 0.05f)), up, side, tile, v3n(cosf(a + PI / 2) * 0.3f, 1, sinf(a + PI / 2) * 0.3f));
    }
    BR.wind = 0;
}
static void flower_clump(float x, float z, int tile, float sz, vec3 tint) { br_reset(); br_paint(tint, L_FLOWERS, M_FOLIAGE); cross_cards(x, z, sz * 0.9f, sz, tile, 3, tint, 0.5f); }
static void plant_clump(float x, float z, int tile, float sz, vec3 tint) { br_reset(); br_paint(tint, L_PLANTS, M_FOLIAGE); cross_cards(x, z, sz * 0.9f, sz, tile, 3, tint, 0.6f); }

static void leaf_ball(vec3 c, float r, int n, int tile, vec3 tint, float wind, float sz) {
    br_paint(tint, L_LEAVES, M_FOLIAGE);
    for (int i = 0; i < n; i++) {
        vec3 d = v3n(frr(-1, 1), frr(-0.6f, 1), frr(-1, 1));
        vec3 p = v3_add(c, v3(d.x * r * frr(0.5f, 1), d.y * r * frr(0.4f, 0.9f), d.z * r * frr(0.5f, 1)));
        vec3 up = v3_norm(v3_add(d, v3(frr(-.4f, .4f), 0.3f, frr(-.4f, .4f))));
        vec3 side = v3_norm(v3_cross(up, v3n(frr(-1, 1), frr(-1, 1), frr(-1, 1))));
        float s = sz * frr(0.8f, 1.2f), tv = frr(0.75f, 1.2f);
        BR.col = v3_scale(tint, tv); BR.wind = wind;
        card(v3_sub(p, v3_scale(up, s * 0.4f)), v3_scale(up, s), v3_scale(side, s * 0.8f), tile, v3_norm(d));
    }
    BR.wind = 0;
}

static void pot(float x, float z, float r, float h, int plant) {
    float y = ground_h(x, z);
    br_place(x, y, z, frand() * TAU, 1); br_paint(rgb(220, 200, 190), L_TERRACOTTA, M_OPAQUE);
    float prof[] = { r * 0.62f, 0, r * 0.8f, h * 0.5f, r, h * 0.86f, r * 1.08f, h * 0.88f, r * 1.08f, h, r * 0.95f, h, r * 0.92f, h * 0.93f };
    lathe(prof, 7, 14, 2);
    br_paint(rgb(60, 44, 32), L_SOIL, M_OPAQUE); disc(v3(0, h * 0.92f, 0), v3(0, 1, 0), r * 0.92f, 12);
    br_reset();
    if (plant == 0) { br_paint(rgb(200, 200, 220), L_FLOWERS, M_FOLIAGE); cross_cards(x, z, r * 2.2f, r * 2.6f + h, 2, 3, rgb(230, 230, 240), 0.5f); }
    else if (plant == 1) { leaf_ball(v3(x, y + h + r * 0.5f, z), r * 0.9f, 26, 3, rgb(150, 190, 120), 0.4f, r * 0.9f);
                           br_paint(rgb(240, 90, 90), L_FLOWERS, M_FOLIAGE); cross_cards(x, z, r * 1.8f, r * 1.6f + h, 0, 2, rgb(255, 150, 150), 0.4f); }
    else { br_paint(rgb(200, 210, 190), L_PLANTS, M_FOLIAGE); cross_cards(x, z, r * 2.4f, r * 2.2f + h, 1, 3, rgb(180, 210, 160), 0.5f); }
    coll_circ(x, z, r + 0.02f);
}

static void rose_bush(float x, float z, float s) {
    float y = ground_h(x, z);
    br_reset(); leaf_ball(v3(x, y + s * 0.5f, z), s * 0.55f, 40, 3, rgb(130, 170, 110), 0.35f, s * 0.42f);
    br_paint(rgb(255, 255, 255), L_FLOWERS, M_FOLIAGE);
    for (int i = 0; i < 4; i++) {
        float a = frand() * TAU; cross_cards(x + cosf(a) * s * 0.25f, z + sinf(a) * s * 0.25f, s * 0.6f, s * 0.9f, 0, 2, rgb(255, 235, 235), 0.4f);
    }
    coll_circ(x, z, s * 0.35f);
}

static int add_solar(float x, float z) {
    float y = ground_h(x, z);
    br_reset(); br_paint(rgb(30, 30, 34), L_PLANK, M_GLOSS);
    tube(v3(x, y, z), v3(x, y + 0.42f, z), 0.01f, 0.01f, 5, 1);
    br_paint(rgb(40, 40, 44), L_PLANK, M_GLOSS); tube(v3(x, y + 0.42f, z), v3(x, y + 0.5f, z), 0.035f, 0.035f, 8, 1);
    br_paint(rgb(255, 235, 200), L_GLASS, M_EMISSIVE); BR.emis = 0.9f;
    blob(v3(x, y + 0.455f, z), 0.03f, 0.03f, 0.03f, 4, 8, 0, 0);
    br_paint(rgb(50, 50, 56), L_PLANK, M_GLOSS); disc(v3(x, y + 0.5f, z), v3(0, 1, 0), 0.04f, 8);
    return add_light(v3(x, y + 0.45f, z), SOLAR, 0.35f, 1.9f, 0);
}

static void stepping_stone(float x, float z, float r) {
    float y = ground_h(x, z);
    br_place(x, y - 0.02f, z, frand() * TAU, 1); br_paint(rgb(200, 192, 176), L_STONE, M_OPAQUE);
    float prof[] = { r, 0, r * 1.02f, 0.03f, r * 0.9f, 0.05f, 0, 0.055f }; lathe(prof, 4, 14, 1);
    br_reset();
    map_disc(0, x, z, r + 0.05f, r + 0.05f, 0.1f, 0.25f, 2);   /* shorter grass round the stone */
}

static void birdbath(float x, float z) {
    float y = ground_h(x, z);
    br_place(x, y, z, 0, 1); br_paint(rgb(200, 196, 184), L_STONE, M_OPAQUE);
    float prof[] = { 0.22f, 0, 0.2f, 0.08f, 0.09f, 0.14f, 0.07f, 0.4f, 0.09f, 0.62f, 0.12f, 0.68f, 0.34f, 0.74f, 0.36f, 0.8f, 0.32f, 0.8f, 0.05f, 0.74f };
    lathe(prof, 10, 18, 1);
    br_reset();
    BR.m = &WAT; br_paint(rgb(255, 255, 255), L_WATER, M_OPAQUE); disc(v3(x, y + 0.775f, z), v3(0, 1, 0), 0.31f, 18); BR.m = &WS;
    coll_circ(x, z, 0.22f);
}

static void bistro_set(float x, float z) {
    float y = ground_h(x, z);
    br_place(x, y, z, 0.3f, 1); br_paint(rgb(40, 52, 46), L_PLANK, M_GLOSS);
    disc(v3(0, 0.72f, 0), v3(0, 1, 0), 0.35f, 18); disc(v3(0, 0.71f, 0), v3(0, -1, 0), 0.35f, 18);
    for (int i = 0; i < 3; i++) { float a = TAU * i / 3; tube(v3(cosf(a) * 0.28f, 0, sinf(a) * 0.28f), v3(0, 0.7f, 0), 0.012f, 0.015f, 5, 1); }
    for (int c = 0; c < 2; c++) {
        float a = c ? 2.6f : -0.5f, cx = cosf(a) * 0.62f, cz = sinf(a) * 0.62f;
        disc(v3(cx, 0.44f, cz), v3(0, 1, 0), 0.19f, 14);
        for (int i = 0; i < 4; i++) { float b = TAU * i / 4 + 0.7f; tube(v3(cx + cosf(b) * 0.17f, 0, cz + sinf(b) * 0.17f), v3(cx + cosf(b) * 0.15f, 0.44f, cz + sinf(b) * 0.15f), 0.01f, 0.01f, 4, 1); }
        float bx = cx + cosf(a) * 0.18f, bz = cz + sinf(a) * 0.18f;
        tube(v3(bx - sinf(a) * 0.15f, 0.44f, bz + cosf(a) * 0.15f), v3(bx - sinf(a) * 0.15f, 0.85f, bz + cosf(a) * 0.15f), 0.01f, 0.01f, 4, 1);
        tube(v3(bx + sinf(a) * 0.15f, 0.44f, bz - cosf(a) * 0.15f), v3(bx + sinf(a) * 0.15f, 0.85f, bz - cosf(a) * 0.15f), 0.01f, 0.01f, 4, 1);
        tube(v3(bx - sinf(a) * 0.15f, 0.84f, bz + cosf(a) * 0.15f), v3(bx + sinf(a) * 0.15f, 0.84f, bz - cosf(a) * 0.15f), 0.015f, 0.015f, 4, 1);
        tube(v3(bx - sinf(a) * 0.15f, 0.7f, bz + cosf(a) * 0.15f), v3(bx + sinf(a) * 0.15f, 0.7f, bz - cosf(a) * 0.15f), 0.01f, 0.01f, 4, 1);
    }
    br_reset();
    coll_circ(x, z, 0.2f);
}

static void washing_line(float x, float z) {
    float y = ground_h(x, z);
    br_reset(); br_paint(rgb(190, 192, 196), L_PLANK, M_GLOSS);
    tube(v3(x, y, z), v3(x, y + 1.8f, z), 0.025f, 0.02f, 8, 1);
    float H = y + 1.75f;
    for (int i = 0; i < 4; i++) {
        float a = TAU * i / 4 + 0.4f;
        tube(v3(x, H, z), v3(x + cosf(a) * 1.4f, H + 0.15f, z + sinf(a) * 1.4f), 0.012f, 0.01f, 5, 1);
        tube(v3(x, y + 1.2f, z), v3(x + cosf(a) * 0.5f, H + 0.05f, z + sinf(a) * 0.5f), 0.008f, 0.008f, 4, 1);
    }
    br_paint(rgb(220, 220, 220), L_PLANK, M_OPAQUE);
    for (int r = 1; r <= 4; r++) {
        float rr = r * 0.33f;
        for (int i = 0; i < 4; i++) {
            float a0 = TAU * i / 4 + 0.4f, a1 = TAU * (i + 1) / 4 + 0.4f, h = H + 0.15f * rr / 1.4f;
            tube(v3(x + cosf(a0) * rr, h, z + sinf(a0) * rr), v3(x + cosf(a1) * rr, h, z + sinf(a1) * rr), 0.003f, 0.003f, 3, 1);
        }
    }
    /* a forgotten tea towel and a pair of socks */
    br_paint(rgb(200, 70, 70), L_PLANK, M_OPAQUE);
    { float a = 0.4f + PI / 4, rr = 0.99f, h = H + 0.1f; vec3 c = v3(x + cosf(a) * rr, h, z + sinf(a) * rr), sd = v3(-sinf(a) * 0.22f, 0, cosf(a) * 0.22f);
      quad_uv(v3_sub(c, sd), v3_add(c, sd), v3_add(v3_add(c, sd), v3(0, -0.4f, 0)), v3_add(v3_sub(c, sd), v3(0, -0.4f, 0)), 0, 0, 1, 1); }
    coll_circ(x, z, 0.05f);
}

static void hog_house(float x, float z, float yaw) {
    float y = ground_h(x, z);
    br_place(x, y, z, yaw, 1); br_paint(rgb(150, 116, 80), L_PLANK, M_OPAQUE); BR.uvs = 0.4f;
    box(v3(-0.25f, 0, -0.3f), v3(0.25f, 0.3f, 0.3f));
    br_paint(rgb(70, 76, 66), L_ROOF, M_OPAQUE);
    quad_uv(v3(-0.3f, 0.28f, 0.36f), v3(0.0f, 0.42f, 0.36f), v3(0.0f, 0.42f, -0.36f), v3(-0.3f, 0.28f, -0.36f), 0, 0, 1, 1);
    quad_uv(v3(0.0f, 0.42f, 0.36f), v3(0.3f, 0.28f, 0.36f), v3(0.3f, 0.28f, -0.36f), v3(0.0f, 0.42f, -0.36f), 0, 0, 1, 1);
    br_paint(rgb(150, 116, 80), L_PLANK, M_OPAQUE);
    tri_n(v3(-0.25f, 0.3f, 0.301f), v3(0.25f, 0.3f, 0.301f), v3(0, 0.415f, 0.301f), v3(0, 0, 1), v3(0, 0, 1), v3(0, 0, 1), 0, 0, 1, 0, .5f, .3f);
    tri_n(v3(0.25f, 0.3f, -0.301f), v3(-0.25f, 0.3f, -0.301f), v3(0, 0.415f, -0.301f), v3(0, 0, -1), v3(0, 0, -1), v3(0, 0, -1), 0, 0, 1, 0, .5f, .3f);   /* back gable */
    br_paint(rgb(8, 6, 5), L_SOIL, M_OPAQUE); disc(v3(0, 0.1f, 0.305f), v3(0, 0, 1), 0.075f, 12);
    /* little name plate */
    br_paint(rgb(220, 210, 180), L_PLANK, M_OPAQUE); box(v3(-0.07f, 0.2f, 0.3f), v3(0.07f, 0.25f, 0.31f));
    br_reset(); coll_circ(x, z, 0.3f);
    plant_clump(x - 0.35f, z - 0.2f, 1, 0.5f, rgb(170, 200, 150));
}

/* ---- veg patch ---- */
static void raised_bed(float x0, float z0, float x1, float z1, int crop) {
    br_reset(); br_paint(rgb(150, 120, 90), L_PLANK, M_OPAQUE); BR.uvs = 0.8f;
    float h = 0.32f, t = 0.05f;
    box(v3(x0, 0, z0), v3(x1, h, z0 + t)); box(v3(x0, 0, z1 - t), v3(x1, h, z1));
    box(v3(x0, 0, z0 + t), v3(x0 + t, h, z1 - t)); box(v3(x1 - t, 0, z0 + t), v3(x1, h, z1 - t));
    br_paint(rgb(110, 90, 70), L_SOIL, M_OPAQUE); BR.uvs = 1.2f; box_skip(v3(x0 + t, 0, z0 + t), v3(x1 - t, h - 0.04f, z1 - t), 1 | 2 | 4 | 16 | 32);
    coll_box(x0, z0, x1, z1, h, 0);
    float yb = h - 0.04f;
    if (crop == 0) {          /* cabbages */
        for (float x = x0 + 0.45f; x < x1 - 0.3f; x += 0.6f) for (float z = z0 + 0.45f; z < z1 - 0.3f; z += 0.6f) {
            br_paint(rgb(110, 150, 100), L_LEAVES, M_OPAQUE); blob(v3(x, yb + 0.1f, z), 0.13f, 0.11f, 0.13f, 6, 10, 0.25f, (uint32_t)(x * 10 + z));
            leaf_ball(v3(x, yb + 0.08f, z), 0.18f, 10, 3, rgb(140, 180, 130), 0.2f, 0.2f);
        }
    } else if (crop == 1) {   /* runner bean wigwams */
        for (float x = x0 + 0.7f; x < x1 - 0.5f; x += 1.5f) {
            float zc = (z0 + z1) * 0.5f, H = 2.0f;
            vec3 top = v3(x, H, zc);
            for (int i = 0; i < 6; i++) {
                float a = TAU * i / 6;
                vec3 b = v3(x + cosf(a) * 0.45f, yb, zc + sinf(a) * 0.45f);
                br_paint(rgb(170, 140, 90), L_BARK, M_OPAQUE); tube(b, v3_add(top, v3(cosf(a) * 0.06f, 0.15f, sinf(a) * 0.06f)), 0.012f, 0.008f, 4, 2);
                br_paint(rgb(255, 255, 255), L_PLANTS, M_FOLIAGE);
                for (int k = 0; k < 5; k++) {
                    float t = (k + 0.5f) / 5.5f; vec3 p = v3_lerp(b, top, t);
                    vec3 side = v3(-sinf(a) * 0.32f, 0, cosf(a) * 0.32f);
                    BR.col = v3_scale(rgb(220, 240, 210), frr(0.8f, 1.1f)); BR.wind = 0.5f;
                    card(v3_add(p, v3(cosf(a) * 0.05f, -0.15f, sinf(a) * 0.05f)), v3(0, 0.38f, 0), side, 2, v3(cosf(a), 0.2f, sinf(a)));
                }
            }
            BR.wind = 0;
        }
    } else if (crop == 2) {   /* lettuces and a pumpkin */
        for (float x = x0 + 0.35f; x < x1 - 0.25f; x += 0.4f) for (float z = z0 + 0.35f; z < z1 - 0.8f; z += 0.45f) {
            br_paint(rgb(150, 200, 110), L_LEAVES, M_OPAQUE); blob(v3(x, yb + 0.06f, z), 0.1f, 0.07f, 0.1f, 5, 8, 0.4f, (uint32_t)(x * 13 + z));
        }
        br_paint(rgb(230, 120, 40), L_SHELL, M_GLOSS); blob(v3(x1 - 0.6f, yb + 0.16f, z1 - 0.45f), 0.26f, 0.18f, 0.24f, 8, 14, 0.12f, 9);
        br_paint(rgb(80, 100, 50), L_BARK, M_OPAQUE); tube(v3(x1 - 0.6f, yb + 0.32f, z1 - 0.45f), v3(x1 - 0.58f, yb + 0.4f, z1 - 0.42f), 0.02f, 0.015f, 5, 1);
        leaf_ball(v3(x1 - 0.9f, yb + 0.15f, z1 - 0.3f), 0.3f, 12, 3, rgb(140, 180, 120), 0.3f, 0.3f);
    } else {                  /* strawberries and rhubarb */
        br_reset(); br_paint(rgb(255, 255, 255), L_PLANTS, M_FOLIAGE);
        for (float x = x0 + 0.5f; x < x1 - 0.3f; x += 0.7f) for (float z = z0 + 0.4f; z < z1 - 0.3f; z += 0.7f) {
            BR.col = rgb(200, 230, 180); cross_cards(x, z, 0.5f, 0.6f, 2, 3, rgb(200, 220, 170), 0.4f);
        }
    }
}

static int shed_light;
static void shed(float x0, float z0, float x1, float z1) {
    br_reset(); br_paint(rgb(120, 150, 128), L_PLANK, M_OPAQUE); BR.uvs = 1.2f;
    float h = 2.0f, rh = 2.45f;
    box(v3(x0, 0, z0), v3(x1, h, z1));
    /* pent roof, felt */
    br_paint(rgb(60, 62, 66), L_ROOF, M_OPAQUE);
    box(v3(x0 - 0.15f, h, z0 - 0.15f), v3(x1 + 0.15f, h + 0.06f, z1 + 0.15f));
    br_paint(rgb(120, 150, 128), L_PLANK, M_OPAQUE);
    box(v3(x0, h, z0), v3(x1, h + 0.3f, z0 + 0.06f));
    (void)rh;
    /* window facing the path (west face x0) */
    float zc = (z0 + z1) * 0.5f;
    br_paint(rgb(240, 236, 226), L_PLANK, M_OPAQUE);
    box(v3(x0 - 0.05f, 0.95f, zc - 0.55f), v3(x0, 1.6f, zc + 0.55f));
    br_paint(rgb(255, 190, 110), L_GLASS, M_EMISSIVE); BR.emis = 0.8f;
    quad_uv(v3(x0 - 0.06f, 1.0f, zc + 0.5f), v3(x0 - 0.06f, 1.0f, zc - 0.5f), v3(x0 - 0.06f, 1.55f, zc - 0.5f), v3(x0 - 0.06f, 1.55f, zc + 0.5f), 0, 0, 1, 1);
    br_paint(rgb(240, 236, 226), L_PLANK, M_OPAQUE);
    box(v3(x0 - 0.07f, 1.0f, zc - 0.02f), v3(x0 - 0.05f, 1.55f, zc + 0.02f)); box(v3(x0 - 0.07f, 1.26f, zc - 0.5f), v3(x0 - 0.05f, 1.3f, zc + 0.5f));
    /* door on the north face */
    br_paint(rgb(90, 120, 100), L_PLANK, M_OPAQUE); box(v3(x0 + 0.5f, 0.05f, z0 - 0.03f), v3(x0 + 1.3f, 1.85f, z0));
    br_paint(rgb(40, 40, 40), L_PLANK, M_GLOSS); box(v3(x0 + 1.15f, 0.95f, z0 - 0.06f), v3(x0 + 1.2f, 1.0f, z0 - 0.04f));
    /* door frame: jambs, lintel, threshold - the door was a bare slab flush with the cladding */
    br_paint(rgb(226, 222, 210), L_PLANK, M_OPAQUE); BR.uvs = 0.4f;
    box(v3(x0 + 0.42f, 0.0f, z0 - 0.05f), v3(x0 + 0.50f, 1.93f, z0));
    box(v3(x0 + 1.30f, 0.0f, z0 - 0.05f), v3(x0 + 1.38f, 1.93f, z0));
    box(v3(x0 + 0.42f, 1.85f, z0 - 0.05f), v3(x0 + 1.38f, 1.93f, z0));
    br_paint(rgb(150, 146, 138), L_STONE, M_OPAQUE);
    box(v3(x0 + 0.40f, -0.02f, z0 - 0.20f), v3(x0 + 1.40f, 0.05f, z0));
    coll_box(x0, z0, x1, z1, h, 1);
    shed_light = add_light(v3(x0 - 0.5f, 1.25f, zc), v3(1.0f, 0.66f, 0.36f), 1.3f, 5.5f, 1);
}

static void compost(float x0, float z0, float x1, float z1) {
    br_reset(); br_paint(rgb(130, 104, 74), L_PLANK, M_OPAQUE); BR.uvs = 0.6f;
    for (float y = 0.02f; y < 0.9f; y += 0.16f) {
        box(v3(x0, y, z0), v3(x1, y + 0.12f, z0 + 0.03f)); box(v3(x0, y, z1 - 0.03f), v3(x1, y + 0.12f, z1));
        box(v3(x0, y, z0), v3(x0 + 0.03f, y + 0.12f, z1)); box(v3(x1 - 0.03f, y, z0), v3(x1, y + 0.12f, z1));
    }
    br_paint(rgb(80, 60, 44), L_SOIL, M_OPAQUE); blob(v3((x0 + x1) / 2, 0.75f, (z0 + z1) / 2), (x1 - x0) * 0.45f, 0.2f, (z1 - z0) * 0.45f, 6, 12, 0.3f, 3);
    br_paint(rgb(170, 150, 90), L_PLANTS, M_FOLIAGE); cross_cards((x0 + x1) / 2, (z0 + z1) / 2, 0.5f, 0.4f, 0, 2, rgb(190, 170, 100), 0.2f);
    coll_box(x0, z0, x1, z1, 0.9f, 1);
}

static void water_butt(float x, float z) {
    br_place(x, 0, z, 0, 1); br_paint(rgb(40, 70, 46), L_PLANK, M_GLOSS);
    float prof[] = { 0.25f, 0, 0.3f, 0.2f, 0.31f, 0.6f, 0.29f, 0.95f, 0.27f, 1.0f, 0, 1.02f }; lathe(prof, 6, 16, 1);
    br_paint(rgb(60, 60, 60), L_PLANK, M_GLOSS); tube(v3(-0.3f, 0.2f, 0), v3(-0.38f, 0.2f, 0), 0.02f, 0.02f, 5, 1);
    br_reset(); coll_circ(x, z, 0.32f);
}
static void watering_can(float x, float z, float yaw) {
    float y = ground_h(x, z);
    br_place(x, y, z, yaw, 1); br_paint(rgb(150, 156, 160), L_STONE, M_GLOSS);
    float prof[] = { 0.12f, 0, 0.13f, 0.02f, 0.12f, 0.26f, 0.06f, 0.29f, 0.0f, 0.3f }; lathe(prof, 5, 14, 1);
    tube(v3(0.08f, 0.05f, 0), v3(0.42f, 0.32f, 0), 0.025f, 0.012f, 6, 1);
    tube(v3(0.42f, 0.32f, 0), v3(0.46f, 0.34f, 0), 0.03f, 0.04f, 8, 1);
    tube(v3(-0.1f, 0.3f, 0), v3(0.0f, 0.42f, 0), 0.012f, 0.012f, 5, 1); tube(v3(0.0f, 0.42f, 0), v3(0.08f, 0.3f, 0), 0.012f, 0.012f, 5, 1);
    br_reset(); coll_circ(x, z, 0.15f);
}

/* ---- pond garden ---- */
#define POND_X 7.0f
#define POND_Z 31.5f
#define POND_RX 3.3f
#define POND_RZ 2.3f
static int in_pond(float x, float z, float pad) { float a = (x - POND_X) / (POND_RX + pad), b = (z - POND_Z) / (POND_RZ + pad); return a * a + b * b < 1; }
static void pond(void) {
    map_disc(1, POND_X, POND_Z, POND_RX + 0.3f, POND_RZ + 0.3f, 0.2f, 1, 1);
    map_disc(0, POND_X, POND_Z, POND_RX + 0.3f, POND_RZ + 0.3f, 0.2f, 0, 2);
    /* edging stones */
    br_reset();
    int n = 34;
    for (int i = 0; i < n; i++) {
        float a = TAU * i / n + frr(-0.03f, 0.03f);
        float x = POND_X + cosf(a) * (POND_RX + 0.12f), z = POND_Z + sinf(a) * (POND_RZ + 0.12f);
        br_paint(v3_scale(rgb(190, 184, 170), frr(0.8f, 1.1f)), L_STONE, M_OPAQUE);
        blob(v3(x, 0.03f, z), frr(0.22f, 0.3f), frr(0.08f, 0.12f), frr(0.18f, 0.24f), 5, 9, 0.35f, (uint32_t)i * 7);
    }
    /* water surface */
    BR.m = &WAT; br_reset(); br_paint(rgb(255, 255, 255), L_WATER, M_OPAQUE);
    for (int i = 0; i < 48; i++) {
        float a0 = TAU * i / 48, a1 = TAU * (i + 1) / 48;
        vec3 c = v3(POND_X, 0.0f, POND_Z), p0 = v3(POND_X + cosf(a0) * (POND_RX + 0.1f), 0.0f, POND_Z + sinf(a0) * (POND_RZ + 0.1f)), p1 = v3(POND_X + cosf(a1) * (POND_RX + 0.1f), 0.0f, POND_Z + sinf(a1) * (POND_RZ + 0.1f));
        tri_n(c, p1, p0, v3(0, 1, 0), v3(0, 1, 0), v3(0, 1, 0), c.x, c.z, p1.x, p1.z, p0.x, p0.z);
    }
    BR.m = &WS;
    /* lily pads (flat cards) with a couple of flowers */
    br_paint(rgb(255, 255, 255), L_PLANTS, M_GROUNDCARD);
    for (int i = 0; i < 16; i++) {
        float a = frand() * TAU, r = sqrtf(frand()) * 0.8f;
        float x = POND_X + cosf(a) * r * POND_RX, z = POND_Z + sinf(a) * r * POND_RZ, s = frr(0.25f, 0.42f), rot = frand() * TAU;
        vec3 u = v3(cosf(rot) * s, 0, sinf(rot) * s), w = v3(-sinf(rot) * s, 0, cosf(rot) * s);
        BR.col = v3_scale(rgb(230, 250, 220), frr(0.75f, 1.05f));
        vec3 b = v3_sub(v3(x, 0.012f, z), v3_scale(w, 0.5f));
        card(b, w, u, 3, v3(0, 1, 0));
        if (i % 5 == 0) { br_paint(rgb(250, 235, 240), L_SHELL, M_OPAQUE); blob(v3(x, 0.04f, z), 0.06f, 0.035f, 0.06f, 4, 8, 0.3f, i); br_paint(rgb(255, 255, 255), L_PLANTS, M_GROUNDCARD); }
    }
    /* reeds & irises on the north bank */
    br_paint(rgb(255, 255, 255), L_PLANTS, M_FOLIAGE);
    for (int i = 0; i < 9; i++) { float a = frr(3.6f, 5.6f); cross_cards(POND_X + cosf(a) * (POND_RX - 0.2f), POND_Z + sinf(a) * (POND_RZ - 0.2f), 0.6f, frr(0.9f, 1.3f), 0, 3, rgb(160, 200, 140), 0.7f); }
    /* colliders: ring of circles approximating the ellipse */
    for (int i = 0; i < 18; i++) { float a = TAU * i / 18; coll_circ(POND_X + cosf(a) * (POND_RX - 0.6f), POND_Z + sinf(a) * (POND_RZ - 0.6f), 0.95f); }
    coll_circ(POND_X, POND_Z, fminf(POND_RX, POND_RZ) - 0.2f);
}

static int add_lantern(float x, float z, float h) {
    float y = ground_h(x, z);
    br_reset(); br_paint(rgb(28, 28, 30), L_PLANK, M_GLOSS);
    tube(v3(x, y, z), v3(x, y + h, z), 0.018f, 0.015f, 6, 1);
    tube(v3(x, y + h, z), v3(x + 0.25f, y + h + 0.05f, z), 0.012f, 0.012f, 5, 1);
    float lx = x + 0.25f, ly = y + h - 0.16f;
    tube(v3(lx, y + h + 0.05f, z), v3(lx, ly + 0.14f, z), 0.004f, 0.004f, 3, 1);
    box(v3(lx - 0.08f, ly + 0.11f, z - 0.08f), v3(lx + 0.08f, ly + 0.14f, z + 0.08f));
    box(v3(lx - 0.07f, ly - 0.14f, z - 0.07f), v3(lx + 0.07f, ly - 0.12f, z + 0.07f));
    br_paint(rgb(255, 196, 120), L_GLASS, M_EMISSIVE); BR.emis = 1.0f;
    box(v3(lx - 0.06f, ly - 0.12f, z - 0.06f), v3(lx + 0.06f, ly + 0.11f, z + 0.06f));
    coll_circ(x, z, 0.05f);
    return add_light(v3(lx, ly, z), WARM, 1.1f, 4.8f, 1);
}

/* festoon / fairy light strings: catenaries of bulbs (also used by the particle pass for glints) */
typedef struct { vec3 p; vec3 col; } bulb;
static bulb BULB[600]; static int nbulb;
static void festoon(vec3 a, vec3 b, float sag, int n, int fairy, int nlights) {
    br_reset(); br_paint(rgb(20, 20, 20), L_PLANK, M_OPAQUE);
    vec3 prev = a;
    for (int i = 1; i <= n; i++) {
        float t = (float)i / n; vec3 p = v3_lerp(a, b, t); p.y -= sag * 4 * t * (1 - t);
        tube(prev, p, 0.003f, 0.003f, 3, 1); prev = p;
        if (i < n && nbulb < 600) {
            vec3 c = fairy ? (i % 3 == 0 ? rgb(255, 200, 120) : i % 3 == 1 ? rgb(255, 230, 170) : rgb(255, 170, 90)) : rgb(255, 190, 110);
            BULB[nbulb++] = (bulb){ v3(p.x, p.y - (fairy ? 0.01f : 0.05f), p.z), c };
            br_paint(c, L_GLASS, M_EMISSIVE); BR.emis = 1.0f;
            if (fairy) blob(v3(p.x, p.y - 0.01f, p.z), 0.012f, 0.012f, 0.012f, 3, 5, 0, 0);
            else { blob(v3(p.x, p.y - 0.06f, p.z), 0.03f, 0.04f, 0.03f, 4, 8, 0, 0); br_paint(rgb(20, 20, 20), L_PLANK, M_OPAQUE); tube(p, v3(p.x, p.y - 0.03f, p.z), 0.008f, 0.008f, 4, 1); }
            br_paint(rgb(20, 20, 20), L_PLANK, M_OPAQUE);
        }
    }
    for (int k = 0; k < nlights; k++) {
        float t = (k + 0.5f) / nlights; vec3 p = v3_lerp(a, b, t); p.y -= sag * 4 * t * (1 - t) + 0.1f;
        add_light(p, fairy ? v3(1.0f, 0.7f, 0.4f) : WARM, fairy ? 0.5f : 0.8f, fairy ? 3.4f : 4.2f, 4);
    }
}

static void fern_clump(float x, float z, float s) { plant_clump(x, z, 1, s, rgb(170, 210, 150)); }

/* ---- orchard ---- */
typedef struct { float x, z, h, r; } tree;
static tree TR[16]; static int ntr;
static void apple_tree(float x, float z, float s, uint32_t seed) {
    RS = seed * 2654435761u + 1;
    float y = ground_h(x, z);
    br_reset(); br_paint(rgb(150, 140, 130), L_BARK, M_OPAQUE);
    /* gnarled trunk: leaning segments */
    vec3 p = v3(x, y - 0.1f, z); float r = 0.13f * s; vec3 dir = v3n(frr(-.25f, .25f), 1, frr(-.25f, .25f));
    for (int i = 0; i < 4; i++) {
        vec3 q = v3_add(p, v3_scale(dir, 0.45f * s));
        tube(p, q, r, r * 0.88f, 9, 1.2f); p = q; r *= 0.88f;
        dir = v3_norm(v3_add(dir, v3(frr(-.35f, .35f), 0.1f, frr(-.35f, .35f))));
    }
    /* scaffold branches with leaf clouds */
    vec3 crown = p;
    for (int b = 0; b < 6; b++) {
        float a = TAU * b / 6 + frr(-0.4f, 0.4f);
        vec3 d = v3n(cosf(a), frr(0.35f, 0.9f), sinf(a));
        vec3 q = crown, qq;
        float br_r = r * 0.75f;
        for (int k = 0; k < 3; k++) {
            qq = v3_add(q, v3_scale(d, frr(0.45f, 0.65f) * s));
            br_paint(rgb(150, 140, 130), L_BARK, M_OPAQUE);
            tube(q, qq, br_r, br_r * 0.7f, 6, 1.5f); q = qq; br_r *= 0.7f;
            d = v3_norm(v3_add(d, v3(frr(-.4f, .4f), frr(-.25f, .1f), frr(-.4f, .4f))));
        }
        leaf_ball(q, 0.75f * s, 70, 3, rgb(150, 190, 120), 0.45f, 0.5f * s);
        /* apples hanging */
        for (int k = 0; k < 4; k++) {
            vec3 ap = v3_add(q, v3(frr(-.5f, .5f) * s, frr(-.5f, 0.1f) * s, frr(-.5f, .5f) * s));
            br_paint(frand() < 0.6f ? rgb(200, 40, 30) : rgb(150, 170, 50), L_SHELL, M_GLOSS);
            blob(ap, 0.04f, 0.038f, 0.04f, 4, 7, 0.1f, k);
        }
    }
    if (ntr < 16) TR[ntr++] = (tree){ x, z, crown.y, 1.6f * s };
    coll_circ(x, z, 0.18f * s);
}

static int greenhouse_light;
static void greenhouse(float x0, float z0, float x1, float z1) {
    float h = 1.7f, rh = 2.4f, zm = (z0 + z1) * 0.5f;
    br_reset(); br_paint(rgb(190, 192, 196), L_PLANK, M_GLOSS);
    /* frame */
    for (float x = x0; x <= x1 + 0.01f; x += (x1 - x0) / 4) {
        tube(v3(x, 0, z0), v3(x, h, z0), 0.02f, 0.02f, 4, 1); tube(v3(x, 0, z1), v3(x, h, z1), 0.02f, 0.02f, 4, 1);
        tube(v3(x, h, z0), v3(x, rh, zm), 0.02f, 0.02f, 4, 1); tube(v3(x, h, z1), v3(x, rh, zm), 0.02f, 0.02f, 4, 1);
    }
    tube(v3(x0, h, z0), v3(x1, h, z0), 0.02f, 0.02f, 4, 1); tube(v3(x0, h, z1), v3(x1, h, z1), 0.02f, 0.02f, 4, 1); tube(v3(x0, rh, zm), v3(x1, rh, zm), 0.025f, 0.025f, 4, 1);
    br_paint(rgb(160, 150, 140), L_BRICK, M_OPAQUE); BR.uvs = 1.2f;
    box(v3(x0, 0, z0), v3(x1, 0.4f, z0 + 0.1f)); box(v3(x0, 0, z1 - 0.1f), v3(x1, 0.4f, z1));
    box(v3(x0, 0, z0), v3(x0 + 0.1f, 0.4f, z1)); box(v3(x1 - 0.1f, 0, z0), v3(x1, 0.4f, z1));
    /* glass */
    BR.m = &GLS; br_paint(rgb(200, 220, 215), L_GLASS, M_GLASS);
    quad_uv(v3(x0, 0.4f, z1), v3(x1, 0.4f, z1), v3(x1, h, z1), v3(x0, h, z1), 0, 0, 2, 1);
    quad_uv(v3(x1, 0.4f, z0), v3(x0, 0.4f, z0), v3(x0, h, z0), v3(x1, h, z0), 0, 0, 2, 1);
    quad_uv(v3(x0, 0.4f, z0), v3(x0, 0.4f, z1), v3(x0, h, z1), v3(x0, h, z0), 0, 0, 2, 1);
    quad_uv(v3(x1, 0.4f, z1), v3(x1, 0.4f, z0), v3(x1, h, z0), v3(x1, h, z1), 0, 0, 2, 1);
    quad_uv(v3(x0, h, z1), v3(x1, h, z1), v3(x1, rh, zm), v3(x0, rh, zm), 0, 0, 2, 1);
    quad_uv(v3(x1, h, z0), v3(x0, h, z0), v3(x0, rh, zm), v3(x1, rh, zm), 0, 0, 2, 1);
    tri_n(v3(x0, h, z0), v3(x0, h, z1), v3(x0, rh, zm), v3(-1, 0, 0), v3(-1, 0, 0), v3(-1, 0, 0), 0, 1, 1, 1, .5f, 0);
    tri_n(v3(x1, h, z1), v3(x1, h, z0), v3(x1, rh, zm), v3(1, 0, 0), v3(1, 0, 0), v3(1, 0, 0), 0, 1, 1, 1, .5f, 0);
    BR.m = &WS;
    /* tomatoes inside */
    br_paint(rgb(255, 255, 255), L_PLANTS, M_FOLIAGE);
    for (float x = x0 + 0.5f; x < x1 - 0.3f; x += 0.7f) {
        cross_cards(x, z0 + 0.45f, 0.5f, 1.3f, 2, 2, rgb(190, 230, 170), 0.1f);
        cross_cards(x, z1 - 0.45f, 0.5f, 1.2f, 2, 2, rgb(190, 230, 170), 0.1f);
    }
    br_paint(rgb(255, 120, 50), L_GLASS, M_EMISSIVE); BR.emis = 0.9f;   /* paraffin heater glow */
    box(v3((x0 + x1) / 2 - 0.1f, 0, zm - 0.1f), v3((x0 + x1) / 2 + 0.1f, 0.35f, zm + 0.1f));
    coll_box(x0, z0, x1, z1, rh, 1);
    greenhouse_light = add_light(v3((x0 + x1) / 2, 0.8f, zm), v3(1.0f, 0.55f, 0.25f), 1.4f, 5.0f, 1);
}

#define NEST_X 28.6f
#define NEST_Z 26.6f
static void log_pile(float x, float z) {
    br_reset();
    for (int row = 0; row < 4; row++) for (int i = 0; i < 6 - row; i++) {
        float r = frr(0.09f, 0.13f), px = x - 0.75f + (i + row * 0.5f) * 0.27f, py = 0.1f + row * 0.21f;
        br_paint(rgb(130, 120, 110), L_BARK, M_OPAQUE);
        tube(v3(px, py, z - 0.5f), v3(px + frr(-.03f, .03f), py, z + 0.45f), r, r, 9, 1.5f);
        br_paint(rgb(196, 160, 112), L_PLANK, M_OPAQUE);
        disc(v3(px + frr(-.03f, .03f), py, z + 0.45f), v3(0, 0, 1), r, 9); disc(v3(px, py, z - 0.5f), v3(0, 0, -1), r, 9);
    }
    br_paint(rgb(160, 120, 80), L_SHELL, M_OPAQUE);  /* bracket fungi */
    for (int i = 0; i < 5; i++) blob(v3(x - 0.6f + i * 0.3f, 0.2f + (i % 3) * 0.2f, z + 0.47f), 0.05f, 0.015f, 0.04f, 3, 7, 0.2f, i);
    plant_clump(x - 0.9f, z + 0.3f, 1, 0.55f, rgb(170, 200, 150));
    plant_clump(x + 0.95f, z + 0.2f, 1, 0.6f, rgb(160, 200, 140));
    coll_box(x - 0.85f, z - 0.55f, x + 0.95f, z + 0.48f, 0.9f, 0);
}

static void beehive(float x, float z) {
    br_reset(); br_paint(rgb(236, 234, 226), L_PLANK, M_OPAQUE); BR.uvs = 0.5f;
    box(v3(x - 0.3f, 0, z - 0.3f), v3(x - 0.24f, 0.3f, z + 0.3f)); box(v3(x + 0.24f, 0, z - 0.3f), v3(x + 0.3f, 0.3f, z + 0.3f));
    box(v3(x - 0.3f, 0.3f, z - 0.3f), v3(x + 0.3f, 0.5f, z + 0.3f)); box(v3(x - 0.32f, 0.5f, z - 0.32f), v3(x + 0.32f, 0.75f, z + 0.32f));
    box(v3(x - 0.3f, 0.75f, z - 0.3f), v3(x + 0.3f, 0.95f, z + 0.3f));
    quad_uv(v3(x - 0.38f, 0.95f, z + 0.38f), v3(x + 0.38f, 0.95f, z + 0.38f), v3(x + 0.38f, 1.12f, z), v3(x - 0.38f, 1.12f, z), 0, 0, 1, 1);
    quad_uv(v3(x + 0.38f, 0.95f, z - 0.38f), v3(x - 0.38f, 0.95f, z - 0.38f), v3(x - 0.38f, 1.12f, z), v3(x + 0.38f, 1.12f, z), 0, 0, 1, 1);
    coll_box(x - 0.32f, z - 0.32f, x + 0.32f, z + 0.32f, 1.1f, 0);
}

static void big_tree(float x, float z, float s, int kind) {
    RS = (uint32_t)(x * 100 + z * 7) + 99;
    br_reset(); br_paint(kind ? rgb(220, 216, 206) : rgb(120, 110, 100), L_BARK, M_OPAQUE);
    tube(v3(x, -0.2f, z), v3(x, 5 * s, z), 0.35f * s, 0.22f * s, 10, 0.6f);
    for (int i = 0; i < 9; i++) {
        float a = frand() * TAU, h = frr(3.5f, 6.5f) * s;
        vec3 b = v3(x, h, z), e = v3(x + cosf(a) * 3 * s, h + frr(1, 3) * s, z + sinf(a) * 3 * s);
        tube(b, e, 0.15f * s, 0.05f * s, 6, 0.6f);
        leaf_ball(e, 2.2f * s, 60, kind ? 0 : 2, kind ? rgb(150, 180, 110) : rgb(100, 130, 80), 0.3f, 1.4f * s);
    }
    leaf_ball(v3(x, 8 * s, z), 3 * s, 90, kind ? 0 : 2, kind ? rgb(150, 180, 110) : rgb(100, 130, 80), 0.3f, 1.6f * s);
}

/* ------------------------------------------------------------------ build everything */
typedef struct { float x, z; int type; } spot;
enum { MO_BEETLE, MO_WORM, MO_SLUG, MO_SNAIL, MO_APPLE, MO_N };
static spot SPOTS[64]; static int nspot;
static void add_spot(float x, float z, int t) { if (nspot < 64) SPOTS[nspot++] = (spot){ x, z, t }; }
typedef struct { float x, z; int leap; } waypoint;
static waypoint FOXWP[48]; static int nfoxwp;
static void fox_wp(float x, float z, int leap) { FOXWP[nfoxwp++] = (waypoint){ x, z, leap }; }

static int floodlight, light_french, light_tv;
static vec3 SPRINKLER = { 24.0f, 0, 3.6f };
static float START_X = 13.2f, START_Z = 19.6f;

static void build_world(void) {
    BR.m = &WS; br_reset();
    /* --- base ground map: lawn everywhere --- */
    for (int j = 0; j < MAPH; j++) for (int i = 0; i < MAPW; i++) {
        MAP1[j][i][0] = 255; MAP1[j][i][1] = MAP1[j][i][2] = MAP1[j][i][3] = 0;
        MAP2[j][i][0] = (uint8_t)(255 * 0.1f); MAP2[j][i][1] = 0; MAP2[j][i][2] = 0; MAP2[j][i][3] = 0;
    }
    RS = 0xC0FFEEu;

    /* ================= Cottage Lawn (A) ================= */
    house_block(0, 16, 0, 1, rgb(205, 165, 145), L_BRICK);
    map_paint(3, 0, 0, 16, 4.2f, 0.05f, 1, 1);                 /* york stone patio */
    map_paint(1, 0, 4.0f, 1.8f, 21.2f, 0.3f, 1, 1);            /* rose bed */
    map_paint(1, 14.4f, 4.0f, 16, 21.2f, 0.3f, 1, 1);          /* east border */
    map_paint(1, 0, 0, 16, 4.2f, 0, 0, 2);                     /* no grass on the patio */
    map_paint(1, 1.8f, 4.3f, 14.4f, 20.5f, 0.3f, 1, 2);        /* mown stripes */
    window_at(5.0f, 7.4f, 0.1f, 2.15f, 0, 1, 3.2f, rgb(255, 178, 100), 1);   /* french doors */
    window_at(10.0f, 11.8f, 1.0f, 2.1f, 0, 1, 2.4f, rgb(255, 200, 130), 0);  /* kitchen */
    window_at(2.6f, 4.2f, 3.2f, 4.5f, 0, 1, 1.4f, rgb(255, 150, 90), 0);     /* bedroom, lamp on */
    window_at(11.0f, 12.5f, 3.2f, 4.5f, 0, 1, 0, rgb(0, 0, 0), 0);
    window_at(7.0f, 8.0f, 3.4f, 4.4f, 0, 1, 0, rgb(0, 0, 0), 0);
    light_french = add_light(v3(6.2f, 1.2f, 1.1f), v3(1.0f, 0.6f, 0.3f), 3.0f, 9.0f, 0);
    add_light(v3(10.9f, 1.6f, 0.8f), v3(1.0f, 0.68f, 0.38f), 1.6f, 6.0f, 0);
    /* wall lantern by the doors */
    br_reset(); br_paint(rgb(24, 24, 26), L_PLANK, M_GLOSS);
    box(v3(8.15f, 1.95f, 0.0f), v3(8.45f, 2.0f, 0.18f)); box(v3(8.2f, 2.3f, 0.05f), v3(8.4f, 2.36f, 0.25f));
    br_paint(rgb(255, 200, 130), L_GLASS, M_EMISSIVE); BR.emis = 1; box(v3(8.22f, 2.0f, 0.07f), v3(8.38f, 2.3f, 0.23f));
    add_light(v3(8.3f, 2.1f, 0.45f), LAMPC, 1.5f, 7.5f, 1);
    /* security floodlight (off until something moves on the patio) */
    br_paint(rgb(30, 30, 32), L_PLANK, M_GLOSS); box(v3(12.65f, 2.8f, 0.0f), v3(12.95f, 2.98f, 0.22f));
    br_paint(rgb(200, 210, 220), L_GLASS, M_GLOSS); box(v3(12.67f, 2.75f, 0.18f), v3(12.93f, 2.84f, 0.24f));
    floodlight = add_light(v3(12.8f, 2.7f, 0.6f), v3(0.85f, 0.92f, 1.0f), 0.0f, 13.0f, 3);
    bistro_set(11.2f, 2.4f);
    pot(1.5f, 3.6f, 0.26f, 0.42f, 0); pot(14.5f, 3.6f, 0.3f, 0.5f, 1); pot(4.4f, 0.6f, 0.2f, 0.36f, 1); pot(7.9f, 0.6f, 0.18f, 0.3f, 2); pot(2.2f, 0.7f, 0.22f, 0.4f, 0);
    for (int i = 0; i < 9; i++) rose_bush(0.9f, 5.5f + i * 1.8f + frr(-0.3f, 0.3f), frr(0.7f, 1.0f));
    for (int i = 0; i < 12; i++) { float z = 5 + i * 1.35f; if (i % 3 == 0) flower_clump(15.2f, z, 1, 1.1f, rgb(255, 255, 255)); else if (i % 3 == 1) flower_clump(15.1f, z, 2, 0.7f, rgb(255, 255, 255)); else plant_clump(15.2f, z, 1, 0.8f, rgb(170, 210, 150)); }
    /* stepping stones from the patio to the laurel hedge highway, with solar stakes */
    for (int i = 0; i < 22; i++) {
        float t = i / 21.0f, x = 7.6f + (5.5f - 7.6f) * t + sinf(t * 5) * 1.1f, z = 4.7f + t * 15.9f;
        stepping_stone(x, z, frr(0.2f, 0.24f));
        if (i % 4 == 2) add_solar(x + 0.45f, z + 0.1f);
    }
    add_solar(4.6f, 21.0f); add_solar(6.4f, 21.0f); add_solar(6.5f, 23.1f);   /* the laurel highway, marked on both sides */
    birdbath(10.6f, 12.6f);
    washing_line(11.4f, 16.8f);
    hog_house(13.4f, 20.5f, PI);
    for (int i = 0; i < 6; i++) plant_clump(frr(2.2f, 14), frr(19.6f, 20.8f), 0, 0.4f, rgb(200, 220, 160));
    fence_run(-0.05f, 0, 0.05f, 22, 1.8f, 0);                 /* west boundary */
    fence_run(15.95f, 0, 16.05f, 21.4f, 1.8f, 12.4f);          /* A|B with the hole */
    HW[nhw++] = (highway){ 16.0f, 12.4f, 1, 0, 0.26f, 0.2f, 0.1f, 1.8f, G_COTTAGE, G_VEG, 0, "a hole in the fence" };

    /* ================= Veg Patch (B) ================= */
    house_block(16, 32, 0, 1, rgb(232, 222, 200), L_STONE);
    map_paint(3, 16, 0, 32, 1.4f, 0.05f, 1, 1); map_paint(1, 16, 0, 32, 1.4f, 0, 0, 2);
    window_at(20.4f, 21.4f, 0.1f, 2.05f, 0, 1, 2.2f, rgb(255, 196, 120), 1);  /* back door glazing */
    window_at(25.0f, 27.0f, 1.0f, 2.1f, 0, 1, 2.6f, rgb(255, 214, 150), 0);
    window_at(19.0f, 20.5f, 3.2f, 4.5f, 0, 1, 0, rgb(0, 0, 0), 0);
    window_at(27.5f, 29.0f, 3.2f, 4.5f, 0, 1, 1.0f, rgb(255, 160, 100), 0);
    br_reset(); br_paint(rgb(24, 24, 26), L_PLANK, M_GLOSS); box(v3(21.75f, 2.1f, 0), v3(22.05f, 2.15f, 0.2f));
    br_paint(rgb(255, 214, 150), L_GLASS, M_EMISSIVE); BR.emis = 1; blob(v3(21.9f, 2.25f, 0.15f), 0.08f, 0.1f, 0.08f, 5, 10, 0, 0);
    add_light(v3(21.9f, 2.2f, 0.5f), LAMPC, 1.5f, 7.5f, 0);
    add_light(v3(26.0f, 1.6f, 0.8f), v3(1.0f, 0.72f, 0.45f), 1.5f, 6.0f, 0);
    map_paint(2, 23.4f, 6.4f, 24.6f, 21.5f, 0.15f, 1, 1); map_paint(0, 23.4f, 6.4f, 24.6f, 21.5f, 0.15f, 0, 2);   /* gravel paths */
    map_paint(2, 16.5f, 13.4f, 31.3f, 14.4f, 0.15f, 1, 1); map_paint(0, 16.5f, 13.4f, 31.3f, 14.4f, 0.15f, 0, 2);
    map_paint(1, 16.4f, 6.4f, 31.4f, 21.6f, 0.2f, 0, 2);
    map_paint(0, 16.4f, 6.6f, 23.3f, 13.3f, 0.1f, 0.35f, 2); map_paint(0, 24.7f, 6.6f, 31.2f, 13.3f, 0.1f, 0.35f, 2);
    map_paint(0, 16.4f, 14.5f, 23.3f, 21.4f, 0.1f, 0.35f, 2); map_paint(0, 24.7f, 14.5f, 28.4f, 21.4f, 0.1f, 0.35f, 2);
    raised_bed(17.2f, 7.4f, 22.6f, 12.8f, 0); raised_bed(25.4f, 7.4f, 30.6f, 12.8f, 1);
    raised_bed(17.2f, 15.2f, 22.6f, 19.6f, 2); raised_bed(25.0f, 15.2f, 28.0f, 20.6f, 3);
    shed(28.7f, 15.4f, 31.3f, 20.6f);
    compost(17.0f, 20.0f, 19.4f, 21.3f);
    water_butt(31.0f, 14.9f); watering_can(23.1f, 6.9f, 0.6f);
    for (int i = 0; i < 4; i++) add_solar(24.85f, 8 + i * 3.6f);
    fence_run(31.95f, 0, 32.05f, 14.5f, 1.8f, 0);
    plant_clump(31.5f, 3, 1, 0.8f, rgb(170, 210, 150)); plant_clump(16.6f, 2.5f, 1, 0.7f, rgb(170, 210, 150));

    /* ================= Pond Garden (C) ================= */
    house_block(0, 16, 44, -1, rgb(196, 156, 136), L_BRICK);
    map_paint(3, 0, 40.0f, 16, 44, 0.05f, 1, 1); map_paint(0, 0, 40, 16, 44, 0, 0, 2);
    window_at(3.0f, 6.5f, 0.9f, 2.2f, 44, -1, 2.0f, TV_COL, 0);          /* living room: telly on */
    window_at(9.0f, 11.0f, 1.0f, 2.1f, 44, -1, 2.0f, rgb(255, 200, 130), 0);
    window_at(12.4f, 13.4f, 0.1f, 2.05f, 44, -1, 0, rgb(0, 0, 0), 1);
    window_at(4.0f, 5.5f, 3.2f, 4.5f, 44, -1, 1.2f, rgb(255, 150, 90), 0);
    window_at(10.0f, 11.5f, 3.2f, 4.5f, 44, -1, 0, rgb(0, 0, 0), 0);
    light_tv = add_light(v3(4.75f, 1.4f, 43.0f), TV_COL, 1.4f, 6.5f, 2);
    add_light(v3(10.0f, 1.6f, 43.1f), v3(1.0f, 0.7f, 0.42f), 1.4f, 6.0f, 0);
    /* festoon lights over the patio */
    br_reset(); br_paint(rgb(60, 50, 40), L_BARK, M_OPAQUE);
    tube(v3(1.0f, 0, 39.6f), v3(1.0f, 2.4f, 39.6f), 0.04f, 0.035f, 6, 1); tube(v3(15.0f, 0, 39.6f), v3(15.0f, 2.4f, 39.6f), 0.04f, 0.035f, 6, 1);
    coll_circ(1.0f, 39.6f, 0.06f); coll_circ(15.0f, 39.6f, 0.06f);
    festoon(v3(1.0f, 2.35f, 39.6f), v3(8.0f, 2.6f, 43.95f), 0.35f, 14, 0, 1);
    festoon(v3(15.0f, 2.35f, 39.6f), v3(8.0f, 2.6f, 43.95f), 0.35f, 14, 0, 1);
    festoon(v3(1.0f, 2.35f, 39.6f), v3(15.0f, 2.35f, 39.6f), 0.5f, 22, 0, 2);
    pond();
    /* gravel path around the pond */
    for (int i = 0; i < 64; i++) { float a = TAU * i / 64; map_disc(2, POND_X + cosf(a) * (POND_RX + 1.0f), POND_Z + sinf(a) * (POND_RZ + 1.0f), 0.5f, 0.5f, 0.2f, 1, 1); map_disc(0, POND_X + cosf(a) * (POND_RX + 1.0f), POND_Z + sinf(a) * (POND_RZ + 1.0f), 0.5f, 0.5f, 0.2f, 0, 2); }
    map_paint(2, 6.5f, 34.3f, 7.5f, 40, 0.2f, 1, 1); map_paint(0, 6.5f, 34.3f, 7.5f, 40, 0.2f, 0, 2);
    add_lantern(3.0f, 28.0f, 1.5f); add_lantern(11.6f, 34.6f, 1.5f); add_lantern(10.4f, 26.6f, 1.4f);
    map_paint(1, 0.0f, 22.6f, 1.6f, 40, 0.3f, 1, 1); map_paint(1, 14.6f, 22.6f, 16, 40, 0.3f, 1, 1);
    for (int i = 0; i < 12; i++) { fern_clump(0.8f, 23.5f + i * 1.35f, frr(0.7f, 1.1f)); fern_clump(15.0f, 23.5f + i * 1.35f + 0.6f, frr(0.6f, 1.0f)); }
    for (int i = 0; i < 5; i++) flower_clump(0.9f, 24 + i * 3.1f, 1, 1.2f, rgb(255, 255, 255));
    pot(2.0f, 41.0f, 0.3f, 0.5f, 2); pot(14.0f, 41.0f, 0.28f, 0.46f, 1); pot(8.8f, 41.2f, 0.2f, 0.34f, 0);
    br_reset(); br_paint(rgb(180, 176, 164), L_STONE, M_OPAQUE);   /* stone heron by the water */
    { float hx = POND_X + POND_RX + 0.25f, hz = POND_Z - 0.6f;
      tube(v3(hx, 0, hz), v3(hx, 0.35f, hz), 0.012f, 0.012f, 4, 1); tube(v3(hx + 0.05f, 0, hz), v3(hx + 0.02f, 0.35f, hz), 0.012f, 0.012f, 4, 1);
      blob(v3(hx, 0.45f, hz), 0.08f, 0.1f, 0.16f, 5, 9, 0.1f, 2); tube(v3(hx, 0.5f, hz - 0.1f), v3(hx, 0.72f, hz - 0.16f), 0.025f, 0.02f, 5, 1);
      blob(v3(hx, 0.74f, hz - 0.18f), 0.035f, 0.035f, 0.05f, 4, 7, 0, 0); tube(v3(hx, 0.74f, hz - 0.22f), v3(hx, 0.72f, hz - 0.34f), 0.012f, 0.002f, 4, 1);
      coll_circ(hx, hz, 0.12f); }
    brick_wall(-0.25f, 22.6f, 0.05f, 44, 1.9f);
    hedge_run(15.5f, 22.6f, 16.5f, 44, 2.2f, 0, rgb(120, 170, 100), 34.0f, 0.36f, 0.34f, 101);    /* C|D privet with a tunnel */
    HW[nhw++] = (highway){ 16.0f, 34.0f, 1, 0, 0.36f, 0.34f, 1.0f, 2.2f, G_POND, G_ORCHARD, 0, "a tunnel through the privet" };

    /* ================= Wild Orchard (D) ================= */
    house_block(16, 32, 44, -1, rgb(226, 214, 196), L_STONE);
    map_paint(3, 16, 41.6f, 32, 44, 0.05f, 1, 1); map_paint(0, 16, 41.6f, 32, 44, 0, 0, 2);
    window_at(19.0f, 21.0f, 1.0f, 2.1f, 44, -1, 0, rgb(0, 0, 0), 0);
    window_at(24.5f, 26.0f, 0.1f, 2.05f, 44, -1, 0, rgb(0, 0, 0), 1);
    window_at(27.5f, 29.0f, 3.2f, 4.5f, 44, -1, 1.6f, rgb(255, 170, 100), 0);
    window_at(19.5f, 21.0f, 3.2f, 4.5f, 44, -1, 0, rgb(0, 0, 0), 0);
    /* long meadow grass with a mown path */
    map_paint(0, 16.5f, 22.6f, 31.3f, 41.5f, 0.6f, 0.75f, 2);
    map_paint(3, 16.5f, 22.6f, 31.3f, 41.5f, 0.6f, 1.0f, 2);
    for (int i = 0; i < 40; i++) {
        float t = i / 39.0f, x = 22 + sinf(t * 4.5f) * 3.5f + t * 4, z = 22.8f + t * 17.5f;
        map_disc(0, x, z, 0.75f, 0.75f, 0.4f, 0.12f, 2); map_disc(3, x, z, 0.75f, 0.75f, 0.4f, 0, 2);
    }
    for (int i = 0; i < 12; i++) { float x = 27.2f + i * 0.13f, z = 24.6f + i * 0.15f; map_disc(0, x, z, 0.7f, 0.7f, 0.4f, 0.12f, 2); map_disc(3, x, z, 0.7f, 0.7f, 0.4f, 0, 2); }
    map_disc(1, NEST_X, NEST_Z - 0.4f, 1.3f, 1.0f, 0.4f, 0.8f, 1);
    apple_tree(19.6f, 28.4f, 1.0f, 1); apple_tree(25.4f, 27.6f, 1.1f, 2); apple_tree(20.6f, 36.6f, 1.05f, 3); apple_tree(27.8f, 34.0f, 0.95f, 4); apple_tree(23.8f, 39.4f, 0.9f, 5);
    RS = 777;
    festoon(v3(TR[0].x, 2.1f, TR[0].z), v3(TR[1].x, 2.2f, TR[1].z), 0.4f, 40, 1, 2);
    festoon(v3(TR[1].x, 2.2f, TR[1].z), v3(TR[3].x, 2.0f, TR[3].z), 0.4f, 40, 1, 1);
    festoon(v3(TR[0].x, 2.1f, TR[0].z), v3(TR[2].x, 2.0f, TR[2].z), 0.45f, 50, 1, 1);
    festoon(v3(TR[2].x, 2.0f, TR[2].z), v3(TR[4].x, 2.0f, TR[4].z), 0.4f, 36, 1, 1);
    greenhouse(27.0f, 38.0f, 30.8f, 41.2f);
    log_pile(NEST_X, NEST_Z - 1.2f);
    beehive(30.4f, 30.8f);
    RS = 4242;
    for (int i = 0; i < 70; i++) {
        float x = frr(16.8f, 31.0f), z = frr(23, 41);
        if (map_grass_h(x, z) < 0.2f) continue;
        if (i % 3 == 0) flower_clump(x, z, 3, frr(0.5f, 0.75f), rgb(255, 255, 255)); else plant_clump(x, z, 0, frr(0.5f, 0.8f), rgb(220, 230, 190));
    }
    hedge_run(31.2f, 0.0f + 14.5f, 32.4f, 44, 2.6f, 0, rgb(90, 140, 90), 0, 0, 0, 202);     /* tall east hedge */
    hedge_run(31.2f, 0, 32.4f, 14.5f, 0.01f, 0, rgb(90, 140, 90), 0, 0, 0, 203);

    /* ================= boundaries between front and back gardens ================= */
    hedge_run(0.05f, 21.4f, 15.5f, 22.6f, 2.4f, 1, rgb(120, 170, 110), 5.5f, 0.36f, 0.34f, 303);   /* A|C cherry laurel */
    HW[nhw++] = (highway){ 5.5f, 22.0f, 0, 1, 0.36f, 0.34f, 1.2f, 2.4f, G_COTTAGE, G_POND, 0, "a gap under the laurel" };
    hedge_run(16.5f, 21.5f, 31.2f, 22.5f, 2.2f, 2, rgb(140, 170, 100), 22.0f, 0.36f, 0.34f, 404);  /* B|D hawthorn */
    HW[nhw++] = (highway){ 22.0f, 22.0f, 0, 1, 0.36f, 0.34f, 1.0f, 2.2f, G_VEG, G_ORCHARD, 0, "a gap in the hawthorn" };
    hedge_piece(15.5f, 0, 21.4f, 16.5f, 2.3f, 22.6f, 0, rgb(120, 170, 100), 11, 0, 505);
    coll_box(15.5f, 21.4f, 16.5f, 22.6f, 2.3f, 1);

    /* ================= the wider neighbourhood ================= */
    neighbour_house(-14, 4, 8, 9, 0.0f, 5); neighbour_house(-14, 16, 8, 9, 0.0f, 2); neighbour_house(-14, 30, 8, 9, 0.0f, 8); neighbour_house(-14, 42, 8, 9, 0.0f, 1);
    neighbour_house(46, 6, 8, 9, 0.0f, 4); neighbour_house(46, 20, 8, 9, 0.0f, 0); neighbour_house(46, 34, 8, 9, 0.0f, 9);
    neighbour_house(8, 62, 14, 9, 0, 6); neighbour_house(26, 62, 14, 9, 0, 3); neighbour_house(8, -18, 14, 9, 0, 12); neighbour_house(26, -18, 14, 9, 0, 1);
    big_tree(-6, 34, 1.4f, 0); big_tree(39, 12, 1.1f, 1); big_tree(-5, 8, 1.0f, 1); big_tree(40, 40, 1.5f, 0); big_tree(16, 54, 1.3f, 0);
    coll_box(-30, -30, -0.06f, 80, 3, 0); coll_box(32.4f, -30, 80, 80, 3, 0); coll_box(-30, -30, 80, 0, 3, 0); coll_box(-30, 44, 80, 80, 3, 0);

    /* ================= things to eat (spots) ================= */
    add_spot(3.5f, 7.2f, MO_BEETLE); add_spot(9.0f, 9.5f, MO_WORM); add_spot(12.8f, 6.8f, MO_BEETLE); add_spot(6.0f, 13.4f, MO_WORM);
    add_spot(2.3f, 16.4f, MO_SLUG); add_spot(13.6f, 14.0f, MO_BEETLE); add_spot(8.6f, 18.6f, MO_WORM); add_spot(4.2f, 2.4f, MO_BEETLE);
    add_spot(18.5f, 4.0f, MO_WORM); add_spot(28.8f, 3.2f, MO_BEETLE); add_spot(24.0f, 10.0f, MO_SLUG); add_spot(23.9f, 17.8f, MO_SLUG);
    add_spot(17.3f, 14.0f, MO_SNAIL); add_spot(30.6f, 13.9f, MO_SLUG); add_spot(20.0f, 13.9f, MO_BEETLE); add_spot(27.0f, 21.0f, MO_WORM);
    add_spot(3.0f, 25.0f, MO_SNAIL); add_spot(11.2f, 30.0f, MO_SLUG); add_spot(3.2f, 33.8f, MO_SNAIL); add_spot(12.5f, 37.5f, MO_BEETLE);
    add_spot(7.0f, 36.0f, MO_WORM); add_spot(2.0f, 38.6f, MO_SNAIL); add_spot(13.6f, 25.4f, MO_BEETLE); add_spot(8.5f, 27.8f, MO_SLUG);
    add_spot(19.0f, 29.3f, MO_APPLE); add_spot(25.9f, 28.4f, MO_APPLE); add_spot(21.4f, 35.8f, MO_APPLE); add_spot(28.2f, 33.2f, MO_APPLE);
    add_spot(23.2f, 38.8f, MO_APPLE); add_spot(22.6f, 31.8f, MO_BEETLE); add_spot(29.6f, 37.0f, MO_WORM); add_spot(18.2f, 40.0f, MO_SNAIL);

    /* ================= the fox's rounds ================= */
    fox_wp(3, 10, 0); fox_wp(8, 6, 0); fox_wp(13, 9, 0); fox_wp(13.5f, 15, 0); fox_wp(19, 15, 1); fox_wp(23.9f, 18, 0); fox_wp(24, 10, 0);
    fox_wp(20, 4, 0); fox_wp(28, 5, 0); fox_wp(26, 14, 0); fox_wp(26, 25, 1); fox_wp(22, 31, 0); fox_wp(29, 36, 0); fox_wp(24, 42, 0);
    fox_wp(19, 39, 0); fox_wp(12, 37, 1); fox_wp(7, 38, 0); fox_wp(2.5f, 31, 0); fox_wp(7, 25, 0); fox_wp(12, 28, 0); fox_wp(9, 18, 1); fox_wp(4, 14, 0);
}
