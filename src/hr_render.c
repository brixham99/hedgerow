/* hr_render.c - GLES 3.1: moonlit shadow map, lit world, grass, spines, sky, water, glass, glows, bloom, HUD. */

typedef struct {
    float vp[16], svp[16], ivp[16];
    float cam[4], moon[4], moonc[4], sky[4], gnd[4], fog[4], hog[4], misc[4];
    float lp[NL_MAX][4], lc[NL_MAX][4];
    float dvp[16];
} frame_ubo;

#define CELL 8.0f
#define CX0 (-24.0f)
#define CZ0 (-24.0f)
#define NCX 10
#define NCZ 12
typedef struct { int first, count; float lo[3], hi[3]; int gfirst, gcount; } cellr;
static cellr CELLS[NCX * NCZ];

static struct {
    int iw, ih;
    GLuint P_world, P_worldS, P_worldZ, P_worldEq, P_ground, P_grass, P_spine, P_spineS, P_sky, P_water, P_glass, P_pts, P_bright, P_blur, P_final, P_hud;
    GLint u_ground_layers, u_grass_grid, u_grass_grid2, u_water_layer, u_pts_px, u_blur_dir, u_final_post, u_hud_screen;
    GLuint ubo;
    GLuint vaoWorld, vboWorld, vaoGlass, vboGlass, vaoWater, vboWater, vaoDyn, vboDyn, vaoGround, vboGround, iboGround;
    GLuint vaoGrass, vboGrass, vaoSpine, vboSpineT, vboSpineI, vaoPts, vboPts, vaoHud, vboHud, vaoEmpty;
    int nglass, nwater, ngrassv, nspinev;
    GLuint texAlb, texDet, texMap1, texMap2, texFont;
    GLuint shadowStatic, shadowTex, fboShadowStatic, fboShadow, ubo2; int shadowSize, dynSize; mat4 dvp;
    GLuint sceneTex, depthTex, fboScene, ldrTex, fboLdr;
    GLuint b1, b2, c1, c2, fb1, fb2, fc1, fc2; int bw, bh, cw, ch;
    float shadow_cx, shadow_cz; int shadow_valid;
    mat4 vp, svp; plane fr[6];
    int tris, draws;
    float exposure;
} R;

typedef struct { int16_t x, y, w, h, xo, yo, adv4; } glyph;
static glyph GLY[190]; static int font_px = 60, font_asc = 48;

static GLuint mkprog(const char *name, const char *vs, const char *fs, int shadow, int light, int sky) {
    const char *v[8], *f[10]; int nv = 0, nf = 0;
    static const char *ver = "#version 310 es\n", *sh = "#define SHADOW\n", *pre = "#define SHADOW\n#define PREPASS\n", *nd = "#define NODISCARD\n";
    const char *def = shadow == 1 ? sh : shadow == 2 ? pre : shadow == 4 ? nd : 0;
    v[nv++] = ver; if (def) v[nv++] = def; v[nv++] = S_common_glsl; v[nv++] = vs; v[nv] = 0;
    f[nf++] = ver; if (def) f[nf++] = def; f[nf++] = S_common_glsl; if (light) f[nf++] = S_light_glsl; if (sky) f[nf++] = S_sky_glsl; f[nf++] = fs; f[nf] = 0;
    return mgs_gl_program(name, v, f);
}
static GLuint tex2d(GLenum ifmt, int w, int h, GLenum fmt, GLenum type, GLenum filt, const void *data) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt == GL_LINEAR_MIPMAP_LINEAR ? GL_LINEAR : filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
static GLuint mkfbo(GLuint color, GLuint depth) {
    GLuint f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
    if (color) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (depth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    if (!color) { GLenum none = GL_NONE; glDrawBuffers(1, &none); glReadBuffer(GL_NONE); }
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "hedgerow: framebuffer incomplete 0x%x\n", st); exit(1); }
    return f;
}
static void vattr_world(void) {
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(V), (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, 0, sizeof(V), (void *)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, 0, sizeof(V), (void *)24);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, sizeof(V), (void *)32);
    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, 0, sizeof(V), (void *)36);
}

/* ---- assets ---- */
static unsigned char *load_file(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(*len); if (fread(b, 1, *len, f) != (size_t)*len) { free(b); fclose(f); return 0; }
    fclose(f); return b;
}
static char g_asset_dir[512] = "assets";
static int load_textures(void) {
    char p[600]; long len; snprintf(p, sizeof p, "%s/hedgerow.pak", g_asset_dir);
    unsigned char *b = load_file(p, &len);
    if (!b || memcmp(b, "HRPK", 4)) { fprintf(stderr, "hedgerow: cannot read %s\n", p); return -1; }
    uint32_t hdr[5]; memcpy(hdr, b + 4, 20);
    int W = hdr[1], H = hdr[2], L = hdr[3]; uLongf raw = hdr[4];
    if (L != L_COUNT) { fprintf(stderr, "hedgerow: pak has %d layers, expected %d\n", L, L_COUNT); return -1; }
    unsigned char *u = malloc(raw);
    if (uncompress(u, &raw, b + 24, len - 24) != Z_OK) { fprintf(stderr, "hedgerow: pak corrupt\n"); return -1; }
    free(b);
    GLuint t[2]; glGenTextures(2, t);
    GLfloat aniso = 0; int has_aniso = strstr((const char *)glGetString(GL_EXTENSIONS), "GL_EXT_texture_filter_anisotropic") != 0;
    if (has_aniso) glGetFloatv(0x84FF, &aniso);
    for (int k = 0; k < 2; k++) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, t[k]);
        int levels = 1; while ((W >> levels) > 0) levels++;
        glTexStorage3D(GL_TEXTURE_2D_ARRAY, levels, GL_RGBA8, W, H, L);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, W, H, L, GL_RGBA, GL_UNSIGNED_BYTE, u + (size_t)k * W * H * 4 * L);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (has_aniso) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, fminf(4.0f, aniso));
    }
    R.texAlb = t[0]; R.texDet = t[1];
    free(u);
    printf("hedgerow: %d texture layers %dx%d (albedo + detail)%s\n", L, W, H, has_aniso ? ", 4x anisotropic" : "");
    /* font */
    snprintf(p, sizeof p, "%s/font.bin", g_asset_dir);
    b = load_file(p, &len);
    if (!b || memcmp(b, "HRFT", 4)) { fprintf(stderr, "hedgerow: cannot read %s\n", p); return -1; }
    int32_t fh[5]; memcpy(fh, b + 4, 20);
    font_px = fh[2]; font_asc = fh[3]; int ng = fh[4] < 190 ? fh[4] : 190;
    memcpy(GLY, b + 24, sizeof(glyph) * ng);
    R.texFont = tex2d(GL_R8, fh[0], fh[1], GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, b + 24 + sizeof(glyph) * fh[4]);
    glGenerateMipmap(GL_TEXTURE_2D);
    free(b);
    return 0;
}

/* ---- static world upload: triangles binned into 8 m cells for culling ---- */
static int cell_index(float x, float z) {
    int i = (int)floorf((x - CX0) / CELL), j = (int)floorf((z - CZ0) / CELL);
    if (i < 0) i = 0; if (i >= NCX) i = NCX - 1; if (j < 0) j = 0; if (j >= NCZ) j = NCZ - 1;
    return j * NCX + i;
}
static void upload_world(void) {
    int ntri = WS.n / 3;
    int *cnt = calloc(NCX * NCZ, sizeof(int)), *cid = malloc(sizeof(int) * ntri);
    for (int t = 0; t < ntri; t++) {
        V *v = &WS.v[t * 3];
        float x = (v[0].p[0] + v[1].p[0] + v[2].p[0]) / 3, z = (v[0].p[2] + v[1].p[2] + v[2].p[2]) / 3;
        cid[t] = cell_index(x, z); cnt[cid[t]]++;
    }
    int acc = 0;
    for (int c = 0; c < NCX * NCZ; c++) { CELLS[c].first = acc * 3; CELLS[c].count = 0; acc += cnt[c];
        CELLS[c].lo[0] = CELLS[c].lo[1] = CELLS[c].lo[2] = 1e9f; CELLS[c].hi[0] = CELLS[c].hi[1] = CELLS[c].hi[2] = -1e9f; }
    V *out = malloc(sizeof(V) * WS.n);
    for (int t = 0; t < ntri; t++) {
        cellr *c = &CELLS[cid[t]];
        memcpy(&out[c->first + c->count], &WS.v[t * 3], sizeof(V) * 3);
        for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) { float q = WS.v[t * 3 + k].p[a]; if (q < c->lo[a]) c->lo[a] = q; if (q > c->hi[a]) c->hi[a] = q; }
        c->count += 3;
    }
    glBindVertexArray(R.vaoWorld); glBindBuffer(GL_ARRAY_BUFFER, R.vboWorld);
    glBufferData(GL_ARRAY_BUFFER, sizeof(V) * WS.n, out, GL_STATIC_DRAW);
    free(out); free(cnt); free(cid);
    glBindVertexArray(R.vaoGlass); glBindBuffer(GL_ARRAY_BUFFER, R.vboGlass); glBufferData(GL_ARRAY_BUFFER, sizeof(V) * GLS.n, GLS.v, GL_STATIC_DRAW); R.nglass = GLS.n;
    glBindVertexArray(R.vaoWater); glBindBuffer(GL_ARRAY_BUFFER, R.vboWater); glBufferData(GL_ARRAY_BUFFER, sizeof(V) * WAT.n, WAT.v, GL_STATIC_DRAW); R.nwater = WAT.n;
    /* ground: a 0.5 m grid per cell */
    int per = 16, nvc = (per + 1) * (per + 1);
    float *gv = malloc(sizeof(float) * 3 * nvc * NCX * NCZ); uint32_t *gi = malloc(sizeof(uint32_t) * per * per * 6 * NCX * NCZ);
    int ni = 0;
    for (int c = 0; c < NCX * NCZ; c++) {
        float x0 = CX0 + (c % NCX) * CELL, z0 = CZ0 + (c / NCX) * CELL;
        for (int j = 0; j <= per; j++) for (int i = 0; i <= per; i++) {
            float x = x0 + i * CELL / per, z = z0 + j * CELL / per; float *o = &gv[(c * nvc + j * (per + 1) + i) * 3];
            o[0] = x; o[1] = ground_h(x, z); o[2] = z;
        }
        CELLS[c].gfirst = ni;
        for (int j = 0; j < per; j++) for (int i = 0; i < per; i++) {
            uint32_t a = c * nvc + j * (per + 1) + i, b = a + 1, cc = a + per + 1, d = cc + 1;
            gi[ni++] = a; gi[ni++] = cc; gi[ni++] = d; gi[ni++] = a; gi[ni++] = d; gi[ni++] = b;
        }
        CELLS[c].gcount = ni - CELLS[c].gfirst;
        if (CELLS[c].lo[1] > -0.2f) CELLS[c].lo[1] = -0.2f;
        if (CELLS[c].count == 0) { CELLS[c].lo[0] = x0; CELLS[c].lo[2] = z0; CELLS[c].hi[0] = x0 + CELL; CELLS[c].hi[2] = z0 + CELL; CELLS[c].hi[1] = 0.2f; }
        CELLS[c].lo[0] = fminf(CELLS[c].lo[0], x0); CELLS[c].lo[2] = fminf(CELLS[c].lo[2], z0);
        CELLS[c].hi[0] = fmaxf(CELLS[c].hi[0], x0 + CELL); CELLS[c].hi[2] = fmaxf(CELLS[c].hi[2], z0 + CELL);
    }
    glBindVertexArray(R.vaoGround); glBindBuffer(GL_ARRAY_BUFFER, R.vboGround);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 3 * nvc * NCX * NCZ, gv, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 12, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, R.iboGround); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(uint32_t) * ni, gi, GL_STATIC_DRAW);
    free(gv); free(gi);
    glBindVertexArray(0);
    /* ground material maps */
    R.texMap1 = tex2d(GL_RGBA8, MAPW, MAPH, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, MAP1);
    R.texMap2 = tex2d(GL_RGBA8, MAPW, MAPH, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, MAP2);
    printf("hedgerow: world %d tris (+%d glass, %d water), %d lights, %d colliders\n", WS.n / 3, GLS.n / 3, WAT.n / 3, nlt, nab + nci);
}

static void gpu_init(int iw, int ih) {
    R.iw = iw; R.ih = ih; R.exposure = 1.0f;
    R.P_world = mkprog("world", S_world_vs, S_world_fs, 0, 1, 0);
    R.P_worldS = mkprog("world-shadow", S_world_vs, S_world_fs, 1, 0, 0);
    R.P_worldZ = mkprog("world-prepass", S_world_vs, S_world_fs, 2, 0, 0);
    R.P_worldEq = mkprog("world-equal", S_world_vs, S_world_fs, 4, 1, 0);
    R.P_ground = mkprog("ground", S_ground_vs, S_ground_fs, 0, 1, 0);
    R.P_grass = mkprog("grass", S_grass_vs, S_grass_fs, 0, 1, 0);
    R.P_spine = mkprog("spine", S_spine_vs, S_spine_fs, 0, 1, 0);
    R.P_spineS = mkprog("spine-shadow", S_spine_vs, S_spine_fs, 1, 0, 0);
    R.P_sky = mkprog("sky", S_sky_vs, S_sky_fs, 0, 0, 1);
    R.P_water = mkprog("water", S_world_vs, S_water_fs, 0, 1, 1);
    R.P_glass = mkprog("glass", S_world_vs, S_glass_fs, 0, 1, 1);
    R.P_pts = mkprog("points", S_pts_vs, S_pts_fs, 0, 0, 0);
    R.P_bright = mkprog("bright", S_quad_vs, S_bright_fs, 0, 0, 0);
    R.P_blur = mkprog("blur", S_quad_vs, S_blur_fs, 0, 0, 0);
    R.P_final = mkprog("final", S_quad_vs, S_final_fs, 0, 0, 0);
    R.P_hud = mkprog("hud", S_hud_vs, S_hud_fs, 0, 0, 0);
    R.u_ground_layers = glGetUniformLocation(R.P_ground, "uLayers");
    R.u_grass_grid = glGetUniformLocation(R.P_grass, "uGrid"); R.u_grass_grid2 = glGetUniformLocation(R.P_grass, "uGrid2");
    R.u_water_layer = glGetUniformLocation(R.P_water, "uWaterLayer");
    R.u_pts_px = glGetUniformLocation(R.P_pts, "uPx"); R.u_blur_dir = glGetUniformLocation(R.P_blur, "uDir");
    R.u_final_post = glGetUniformLocation(R.P_final, "uPost"); R.u_hud_screen = glGetUniformLocation(R.P_hud, "uScreen");

    glGenBuffers(1, &R.ubo); glBindBuffer(GL_UNIFORM_BUFFER, R.ubo);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(frame_ubo), 0, GL_DYNAMIC_DRAW); glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.ubo);

    GLuint *vaos[] = { &R.vaoWorld, &R.vaoGlass, &R.vaoWater, &R.vaoDyn }, *vbos[] = { &R.vboWorld, &R.vboGlass, &R.vboWater, &R.vboDyn };
    for (int i = 0; i < 4; i++) { glGenVertexArrays(1, vaos[i]); glBindVertexArray(*vaos[i]); glGenBuffers(1, vbos[i]); glBindBuffer(GL_ARRAY_BUFFER, *vbos[i]); vattr_world(); }
    glGenVertexArrays(1, &R.vaoGround); glBindVertexArray(R.vaoGround); glGenBuffers(1, &R.vboGround); glGenBuffers(1, &R.iboGround);
    glBindBuffer(GL_ARRAY_BUFFER, R.vboGround); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, R.iboGround);
    /* grass blade template: 6 blades x 7 shared verts (2 quads + tip), indexed */
    {
        float t[6 * 7 * 3]; uint16_t ix[6 * 15]; int n = 0, ni = 0;
        const float lv[3] = { 0, 0.4f, 0.75f };
        for (int b = 0; b < 6; b++) {
            int v0 = n / 3;
            for (int s = 0; s < 3; s++) { float q[2][3] = { { b, lv[s], -1 }, { b, lv[s], 1 } }; for (int k = 0; k < 2; k++) { t[n++] = q[k][0]; t[n++] = q[k][1]; t[n++] = q[k][2]; } }
            t[n++] = b; t[n++] = 1; t[n++] = 0;
            for (int s = 0; s < 2; s++) { int a0 = v0 + s * 2; uint16_t q[6] = { a0, a0 + 1, a0 + 3, a0, a0 + 3, a0 + 2 }; for (int k = 0; k < 6; k++) ix[ni++] = q[k]; }
            ix[ni++] = v0 + 4; ix[ni++] = v0 + 5; ix[ni++] = v0 + 6;
        }
        R.ngrassv = 15;    /* indices per blade */
        glGenVertexArrays(1, &R.vaoGrass); glBindVertexArray(R.vaoGrass); glGenBuffers(1, &R.vboGrass); glBindBuffer(GL_ARRAY_BUFFER, R.vboGrass);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * n, t, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 12, 0);
        GLuint ib; glGenBuffers(1, &ib); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof ix, ix, GL_STATIC_DRAW);
    }
    /* spine template: 5-sided cone in 3 rings */
    {
        float t[4 * 2 * 6 * 3]; int n = 0; const float lv[3] = { 0, 0.5f, 1.0f };
        for (int r = 0; r < 2; r++) for (int s = 0; s < 4; s++) {
            float a0 = TAU * s / 4 + 0.785f, a1 = TAU * (s + 1) / 4 + 0.785f;
            float q[6][3] = { { cosf(a0), sinf(a0), lv[r] }, { cosf(a1), sinf(a1), lv[r] }, { cosf(a1), sinf(a1), lv[r + 1] },
                              { cosf(a0), sinf(a0), lv[r] }, { cosf(a1), sinf(a1), lv[r + 1] }, { cosf(a0), sinf(a0), lv[r + 1] } };
            for (int k = 0; k < 6; k++) { t[n++] = q[k][0]; t[n++] = q[k][1]; t[n++] = q[k][2]; }
        }
        R.nspinev = n / 3;
        glGenVertexArrays(1, &R.vaoSpine); glBindVertexArray(R.vaoSpine);
        glGenBuffers(1, &R.vboSpineT); glBindBuffer(GL_ARRAY_BUFFER, R.vboSpineT); glBufferData(GL_ARRAY_BUFFER, sizeof(float) * n, t, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, 12, 0);
        glGenBuffers(1, &R.vboSpineI); glBindBuffer(GL_ARRAY_BUFFER, R.vboSpineI); glBufferData(GL_ARRAY_BUFFER, sizeof(SPI), 0, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, 0, 32, 0); glVertexAttribDivisor(1, 1);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 32, (void *)16); glVertexAttribDivisor(2, 1);
    }
    glGenVertexArrays(1, &R.vaoPts); glBindVertexArray(R.vaoPts); glGenBuffers(1, &R.vboPts); glBindBuffer(GL_ARRAY_BUFFER, R.vboPts);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, 0, 32, 0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, 0, 32, (void *)16);
    glGenVertexArrays(1, &R.vaoHud); glBindVertexArray(R.vaoHud); glGenBuffers(1, &R.vboHud); glBindBuffer(GL_ARRAY_BUFFER, R.vboHud);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, 32, 0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, 0, 32, (void *)8);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 32, (void *)16);
    glGenVertexArrays(1, &R.vaoEmpty);
    glBindVertexArray(0);

    /* one moonlight shadow map for the whole static world, rendered once; a small one each frame for the creatures */
    R.shadowSize = mgs_env_int("MGS_SHADOW", 4096);
    R.shadowStatic = tex2d(GL_DEPTH_COMPONENT16, R.shadowSize, R.shadowSize, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, GL_LINEAR, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    R.fboShadowStatic = mkfbo(0, R.shadowStatic);
    R.dynSize = mgs_env_int("MGS_DYNSHADOW", 1024);
    R.shadowTex = tex2d(GL_DEPTH_COMPONENT16, R.dynSize, R.dynSize, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, GL_LINEAR, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    R.fboShadow = mkfbo(0, R.shadowTex);
    glGenBuffers(1, &R.ubo2); glBindBuffer(GL_UNIFORM_BUFFER, R.ubo2); glBufferData(GL_UNIFORM_BUFFER, sizeof(frame_ubo), 0, GL_DYNAMIC_DRAW);
    R.sceneTex = tex2d(GL_R11F_G11F_B10F, iw, ih, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0);
    R.depthTex = tex2d(GL_DEPTH_COMPONENT24, iw, ih, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST, 0);
    R.fboScene = mkfbo(R.sceneTex, R.depthTex);
    R.ldrTex = tex2d(GL_RGBA8, iw, ih, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, 0); R.fboLdr = mkfbo(R.ldrTex, 0);
    R.bw = iw / 4; R.bh = ih / 4; R.cw = iw / 16; R.ch = ih / 16;
    R.b1 = tex2d(GL_R11F_G11F_B10F, R.bw, R.bh, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0); R.fb1 = mkfbo(R.b1, 0);
    R.b2 = tex2d(GL_R11F_G11F_B10F, R.bw, R.bh, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0); R.fb2 = mkfbo(R.b2, 0);
    R.c1 = tex2d(GL_R11F_G11F_B10F, R.cw, R.ch, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0); R.fc1 = mkfbo(R.c1, 0);
    R.c2 = tex2d(GL_R11F_G11F_B10F, R.cw, R.ch, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0); R.fc2 = mkfbo(R.c2, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/* ---- culling ---- */
static int box_visible(const plane *f, const float *lo, const float *hi) {
    for (int i = 0; i < 6; i++) {
        float x = f[i].a > 0 ? hi[0] : lo[0], y = f[i].b > 0 ? hi[1] : lo[1], z = f[i].c > 0 ? hi[2] : lo[2];
        if (f[i].a * x + f[i].b * y + f[i].c * z + f[i].d < 0) return 0;
    }
    return 1;
}
static int cell_order[NCX * NCZ], ncell_order;
static void sort_cells(vec3 cam) {      /* front to back, so early depth rejects the hidden */
    float d[NCX * NCZ]; ncell_order = 0;
    for (int c = 0; c < NCX * NCZ; c++) {
        float cx = (CELLS[c].lo[0] + CELLS[c].hi[0]) * 0.5f - cam.x, cz = (CELLS[c].lo[2] + CELLS[c].hi[2]) * 0.5f - cam.z;
        d[c] = cx * cx + cz * cz; cell_order[ncell_order++] = c;
    }
    for (int i = 1; i < ncell_order; i++) { int v = cell_order[i], j = i; while (j > 0 && d[cell_order[j - 1]] > d[v]) { cell_order[j] = cell_order[j - 1]; j--; } cell_order[j] = v; }
}
static void draw_world_cells(const plane *f) {
    glBindVertexArray(R.vaoWorld);
    for (int k = 0; k < NCX * NCZ; k++) { int c = ncell_order ? cell_order[k] : k;
        if (!CELLS[c].count || !box_visible(f, CELLS[c].lo, CELLS[c].hi)) continue;
        glDrawArrays(GL_TRIANGLES, CELLS[c].first, CELLS[c].count); R.tris += CELLS[c].count / 3; R.draws++;
    }
}
static void draw_ground_cells(const plane *f) {
    glBindVertexArray(R.vaoGround);
    for (int k = 0; k < NCX * NCZ; k++) { int c = ncell_order ? cell_order[k] : k;
        if (!box_visible(f, CELLS[c].lo, CELLS[c].hi)) continue;
        glDrawElements(GL_TRIANGLES, CELLS[c].gcount, GL_UNSIGNED_INT, (void *)(sizeof(uint32_t) * CELLS[c].gfirst)); R.tris += CELLS[c].gcount / 3; R.draws++;
    }
}
static void quad(void) { glBindVertexArray(R.vaoEmpty); glDrawArrays(GL_TRIANGLES, 0, 3); }

/* ---- particles ---- */
typedef struct { float x, y, z, s, r, g, b, soft; } pv;
#define MAXP 6000
static pv PV[MAXP]; static int npv;
static inline void pt(vec3 p, float s, vec3 c, float soft) { if (npv < MAXP) PV[npv++] = (pv){ p.x, p.y, p.z, s, c.x, c.y, c.z, soft }; }
static vec3 GLOW_WORM[40]; static int nglow;

/* ---- HUD ---- */
typedef struct { float x, y, u, v, r, g, b, a; } hv;
#define MAXH 12000
static hv HV[MAXH]; static int nhv;
static void hquad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, vec4 c) {
    if (nhv + 6 > MAXH) return;
    hv a = { x0, y0, u0, v0, c.x, c.y, c.z, c.w }, b = { x1, y0, u1, v0, c.x, c.y, c.z, c.w }, cc = { x1, y1, u1, v1, c.x, c.y, c.z, c.w }, d = { x0, y1, u0, v1, c.x, c.y, c.z, c.w };
    HV[nhv++] = a; HV[nhv++] = b; HV[nhv++] = cc; HV[nhv++] = a; HV[nhv++] = cc; HV[nhv++] = d;
}
static void hrect(float x, float y, float w, float h, vec4 c) { hquad(x, y, x + w, y + h, -1, 0, -1, 0, c); }
static void hdisc(float cx, float cy, float r, vec4 c) {
    for (int i = 0; i < 16; i++) {
        float a0 = TAU * i / 16, a1 = TAU * (i + 1) / 16;
        if (nhv + 3 > MAXH) return;
        hv p0 = { cx, cy, -1, 0, c.x, c.y, c.z, c.w }, p1 = { cx + cosf(a0) * r, cy + sinf(a0) * r, -1, 0, c.x, c.y, c.z, c.w }, p2 = { cx + cosf(a1) * r, cy + sinf(a1) * r, -1, 0, c.x, c.y, c.z, c.w };
        HV[nhv++] = p0; HV[nhv++] = p1; HV[nhv++] = p2;
    }
}
static float text_w(const char *s, float size, int face) {
    float sc = size / font_px, w = 0;
    for (; *s; s++) { int c = (unsigned char)*s; if (c < 32 || c > 126) c = 32; w += GLY[face * 95 + c - 32].adv4 / 4.0f * sc; }
    return w;
}
static void text(float x, float y, float size, const char *s, vec4 col, int align, int face) {   /* y = baseline; align 0 left 1 centre 2 right */
    float sc = size / font_px, w = text_w(s, size, face);
    if (align == 1) x -= w * 0.5f; else if (align == 2) x -= w;
    for (int pass = 0; pass < 2; pass++) {
        float cx = x + (pass ? 0 : size * 0.05f), cy = y + (pass ? 0 : size * 0.06f);
        vec4 c = pass ? col : (vec4){ 0, 0, 0, col.w * 0.55f };
        for (const char *p = s; *p; p++) {
            int ch = (unsigned char)*p; if (ch < 32 || ch > 126) ch = 32;
            glyph *g = &GLY[face * 95 + ch - 32];
            if (ch != 32) {
                float x0 = cx + g->xo * sc, y0 = cy + (g->yo - font_asc) * sc;
                hquad(x0, y0, x0 + g->w * sc, y0 + g->h * sc, g->x / 1024.0f, g->y / 1024.0f, (g->x + g->w) / 1024.0f, (g->y + g->h) / 1024.0f, c);
            }
            cx += g->adv4 / 4.0f * sc;
        }
    }
}
