/* hr_frame.c - one rendered frame. */

static mesh DM;   /* dynamic: hedgehog, fox, supper, nest, sprinkler */
static vec3 MOON_DIR;
static int g_nohud, g_muted_flash_t;
static float g_mute_t;

static void pick_lights(frame_ubo *u, vec3 c) {
    int idx[MAXL]; float sc[MAXL]; int n = 0;
    float t = G.t;
    for (int i = 0; i < nlt; i++) {
        light *l = &LT[i];
        float k = 1;
        if (l->kind == 1) k = 0.88f + 0.12f * (vnoise(t * 7 + l->phase, l->phase) * 0.7f + vnoise(t * 19, l->phase * 3) * 0.3f);
        else if (l->kind == 2) { float s = floorf(t * 2.7f + l->phase); k = 0.45f + 0.75f * hash2f((int)s, 7); }
        else if (l->kind == 3) k = 0;
        else if (l->kind == 4) k = 0.85f + 0.15f * sinf(t * 1.3f + l->phase);
        float inten = l->base * k;
        if (l->kind == 3) inten = clampf(G.flood, 0, 1) * 5.0f;
        if (inten <= 0.001f) continue;
        float d = v3_len(v3_sub(l->p, c)) - l->range;
        if (d > 14) continue;
        idx[n] = i; sc[n] = d - inten * 0.8f; LT[i].col = v3_scale(l->c0, inten);
        if (l->kind == 2) { float s = floorf(t * 2.7f + l->phase); vec3 tc = v3_lerp(TV_COL, v3(1, 0.9f, 0.8f), hash2f((int)s, 3) * 0.5f); LT[i].col = v3_scale(tc, inten); }
        n++;
    }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && sc[j] < sc[j - 1]; j--) { float a = sc[j]; sc[j] = sc[j - 1]; sc[j - 1] = a; int b = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = b; }
    if (n > 8) n = 8;   /* the eight nearest/brightest lights */
    if (n > NL_MAX) n = NL_MAX;
    for (int i = 0; i < n; i++) {
        light *l = &LT[idx[i]];
        u->lp[i][0] = l->p.x; u->lp[i][1] = l->p.y; u->lp[i][2] = l->p.z; u->lp[i][3] = l->range;
        u->lc[i][0] = l->col.x; u->lc[i][1] = l->col.y; u->lc[i][2] = l->col.z; u->lc[i][3] = 0;
    }
    u->misc[2] = (float)n;
}

static void build_particles(void) {
    npv = 0; float t = G.t;
    /* scent wisps */
    for (int w = 0; w < G.nwisp; w++) {
        wisp_src *s = &G.wisp[w];
        float life = clampf(s->life / s->max, 0, 1), fade = clampf(life * 3, 0, 1) * clampf((1 - life) * 6, 0, 1);
        vec3 a = s->a, b = s->b, mid = v3_lerp(a, b, 0.5f);
        float L = v3_len(v3_sub(b, a)); mid.y += 0.15f + L * 0.06f;
        vec3 col = s->kind == 0 ? v3(1.0f, 0.62f, 0.2f) : s->kind == 1 ? v3(0.45f, 1.0f, 0.75f) : v3(1.0f, 0.5f, 0.6f);
        int n = 30 + (int)(L * 4); if (n > 120) n = 120;
        for (int i = 0; i < n; i++) {
            float u = fmodf(i / (float)n + t * 0.35f, 1.0f);
            float k = (1 - u) * (1 - u), m = 2 * u * (1 - u), q = u * u;
            vec3 p = v3(a.x * k + mid.x * m + b.x * q, a.y * k + mid.y * m + b.y * q, a.z * k + mid.z * m + b.z * q);
            p.x += sinf(t * 3 + i * 1.7f) * 0.03f * m * 4; p.y += sinf(t * 2.3f + i) * 0.02f * m * 4; p.z += cosf(t * 2.7f + i * 1.3f) * 0.03f * m * 4;
            float tw = 0.6f + 0.4f * sinf(t * 9 + i * 2.1f);
            pt(p, 0.014f + 0.01f * m, v3_scale(col, 1.6f * fade * tw * (0.3f + 0.7f * sinf(u * PI))), 0.0f);
        }
    }
    /* moths fluttering round the nearest lamps */
    for (int i = 0; i < nlt; i++) {
        light *l = &LT[i]; if (l->kind == 2 || l->kind == 3 || l->base < 0.5f) continue;
        if (v3_len(v3_sub(l->p, G.cam)) > 14) continue;
        for (int m = 0; m < 3; m++) {
            float ph = l->phase + m * 2.1f;
            vec3 p = v3_add(l->p, v3(sinf(t * 1.9f + ph) * 0.35f + sinf(t * 7.1f + ph) * 0.05f, sinf(t * 1.3f + ph * 2) * 0.2f + 0.1f, cosf(t * 2.3f + ph) * 0.35f + 0.25f));
            float flap = 0.5f + 0.5f * fabsf(sinf(t * 31 + ph * 5));
            pt(p, 0.018f, v3_scale(v3(1.0f, 0.85f, 0.65f), 0.5f * flap), 1.0f);
        }
    }
    /* glow-worms in the orchard grass */
    for (int i = 0; i < nglow; i++) {
        float p = 0.5f + 0.5f * sinf(t * 0.6f + i * 1.7f);
        pt(GLOW_WORM[i], 0.02f, v3_scale(v3(0.55f, 1.0f, 0.35f), 0.8f * p * p), 0.0f);
    }
    /* halos round fairy & festoon bulbs */
    for (int i = 0; i < nbulb; i++) {
        float tw = 0.75f + 0.25f * sinf(t * 2.1f + i * 0.73f);
        pt(BULB[i].p, 0.09f, v3_scale(BULB[i].col, 0.18f * tw), 0.0f);
    }
    /* sprinkler jet */
    {
        float ja = G.sprink; vec3 jd = v3(sinf(ja), 0, cosf(ja));
        for (int i = 0; i < 90; i++) {
            float u = fmodf(i / 90.0f + t * 1.2f, 1.0f), d = u * 3.8f;
            vec3 p = v3(SPRINKLER.x + jd.x * d + sinf(i * 3.1f) * 0.05f * u, 0.12f + sinf(u * PI) * 0.9f, SPRINKLER.z + jd.z * d + cosf(i * 2.3f) * 0.05f * u);
            pt(p, 0.012f, v3(0.18f, 0.22f, 0.3f), 1.0f);
        }
    }
    /* drips off a wet hedgehog */
    if (G.wet > 0) for (int i = 0; i < 12; i++) {
        float u = fmodf(t * 1.5f + i * 0.37f, 1.0f);
        pt(v3(G.pos.x + sinf(i * 2.4f) * 0.07f, G.y + 0.12f - u * 0.12f, G.pos.z + cosf(i * 1.9f) * 0.07f), 0.006f, v3(0.25f, 0.3f, 0.4f), 1.0f);
    }
    /* sparkle where a highway was just found */
    for (int h = 0; h < nhw; h++) if (HW[h].found && G.msg_t < 2.5f && G.ev_disc == 0 && strstr(G.sub, HW[h].name)) {
        for (int i = 0; i < 50; i++) {
            float u = fmodf(G.msg_t * 0.6f + i / 50.0f, 1.0f);
            vec3 p = v3(HW[h].x + sinf(i * 2.4f + G.msg_t) * 0.3f * u, 0.05f + u * 0.5f, HW[h].z + cosf(i * 1.7f + G.msg_t) * 0.3f * u);
            pt(p, 0.012f, v3_scale(v3(0.6f, 1.0f, 0.8f), (1 - u) * 1.5f), 0);
        }
    }
}

static void build_dynamic(void) {
    DM.n = 0;
    hogpose hp = { G.pos, G.yaw, G.y, G.step, G.speed, G.curl, clampf(G.sniff, 0, 1), G.nibble, G.t, G.squeeze, G.look };
    build_hog(&DM, &hp);
    foxpose fp = { G.fox.pos, G.fox.yaw, G.fox.step, G.fox.speed, G.fox.head_down, G.fox.tail, G.fox.alert, G.fox.eyeshine, G.fox.crouch };
    if (v3_len(v3_sub(G.fox.pos, G.cam)) < 40) build_fox(&DM, &fp);
    for (int i = 0; i < nmo; i++) if (MO[i].alive && fabsf(MO[i].x - G.cam.x) < 25 && fabsf(MO[i].z - G.cam.z) < 25) build_morsel(&DM, &MO[i], G.t);
    build_nest(&DM, G.nest);
    /* sprinkler head */
    BR.m = &DM; br_place(SPRINKLER.x, ground_h(SPRINKLER.x, SPRINKLER.z), SPRINKLER.z, G.sprink, 1);
    br_paint(rgb(60, 140, 70), L_PLANK, M_GLOSS); box(v3(-0.08f, 0, -0.05f), v3(0.08f, 0.04f, 0.05f));
    br_paint(rgb(200, 200, 200), L_STONE, M_GLOSS); tube(v3(0, 0.04f, 0), v3(0, 0.1f, 0), 0.008f, 0.008f, 5, 1); tube(v3(-0.12f, 0.1f, 0), v3(0.12f, 0.1f, 0), 0.006f, 0.006f, 5, 1);
    br_reset();
}

static void set_frame_ubo(frame_ubo *u, mat4 vp, mat4 svp) {
    memcpy(u->vp, vp.m, 64); memcpy(u->svp, svp.m, 64);
    mat4 iv = m4_inverse(vp); memcpy(u->ivp, iv.m, 64);
    u->cam[0] = G.cam.x; u->cam[1] = G.cam.y; u->cam[2] = G.cam.z; u->cam[3] = G.t;
    u->moon[0] = MOON_DIR.x; u->moon[1] = MOON_DIR.y; u->moon[2] = MOON_DIR.z; u->moon[3] = 0;
    float dawn = G.dawn;
    vec3 mc = v3_lerp(v3(0.21f, 0.27f, 0.48f), v3(0.4f, 0.38f, 0.45f), dawn);
    u->moonc[0] = mc.x; u->moonc[1] = mc.y; u->moonc[2] = mc.z; u->moonc[3] = 1;
    vec3 sa = v3_lerp(v3(0.05f, 0.075f, 0.16f), v3(0.25f, 0.24f, 0.32f), dawn), ga = v3_lerp(v3(0.022f, 0.026f, 0.03f), v3(0.1f, 0.09f, 0.08f), dawn);
    u->sky[0] = sa.x; u->sky[1] = sa.y; u->sky[2] = sa.z; u->sky[3] = 0.6f + 0.4f * sinf(G.t * 0.11f);
    u->gnd[0] = ga.x; u->gnd[1] = ga.y; u->gnd[2] = ga.z; u->gnd[3] = dawn;
    vec3 fc = v3_lerp(v3(0.016f, 0.024f, 0.05f), v3(0.2f, 0.17f, 0.2f), dawn);
    u->fog[0] = fc.x; u->fog[1] = fc.y; u->fog[2] = fc.z; u->fog[3] = 0.022f;
    u->hog[0] = G.pos.x; u->hog[1] = G.y; u->hog[2] = G.pos.z; u->hog[3] = G.curl;
    u->misc[0] = G.sniff; u->misc[1] = G.flood; u->misc[3] = 10;
}

static void hud_draw(void);
#define GCK 12
typedef struct { float sp, radius; int ncx, ncz; uint8_t *has; GLuint vbo; } grass_field;
static grass_field GF[2] = { { 0.11f, 3.96f }, { 0.3f, 10.8f } };
static void grass_bake(void) {        /* per clump (H, meadow), stored chunk by chunk so each chunk is one instanced draw */
    for (int r = 0; r < 2; r++) {
        grass_field *g = &GF[r]; float cs = g->sp * GCK;
        g->ncx = (int)ceilf(32.0f / cs); g->ncz = (int)ceilf(44.0f / cs);
        int nch = g->ncx * g->ncz; uint8_t *d = calloc((size_t)nch * GCK * GCK, 2); g->has = calloc(nch, 1);
        for (int cj = 0; cj < g->ncz; cj++) for (int ci = 0; ci < g->ncx; ci++) {
            int k = cj * g->ncx + ci; uint8_t *o = d + (size_t)k * GCK * GCK * 2;
            for (int y = 0; y < GCK; y++) for (int x = 0; x < GCK; x++) {
                float wx = ci * cs + x * g->sp, wz = cj * cs + y * g->sp;
                int mi = (int)(wx * 10), mj = (int)(wz * 10); float h = 0, m = 0;
                if (mi >= 0 && mj >= 0 && mi < MAPW && mj < MAPH) { h = map_grass_h(wx, wz); m = MAP2[mj][mi][3] / 255.0f; }
                o[(y * GCK + x) * 2] = (uint8_t)(clampf(h, 0, 1) * 255); o[(y * GCK + x) * 2 + 1] = (uint8_t)(clampf(m, 0, 1) * 255);
                if (h > 0.03f) g->has[k] = 1;
            }
        }
        glGenBuffers(1, &g->vbo); glBindBuffer(GL_ARRAY_BUFFER, g->vbo); glBufferData(GL_ARRAY_BUFFER, (size_t)nch * GCK * GCK * 2, d, GL_STATIC_DRAW); free(d);
    }
    glBindVertexArray(R.vaoGrass); glEnableVertexAttribArray(1); glVertexAttribDivisor(1, 1); glBindVertexArray(0);
}
static void gl_render(void) {
    R.tris = R.draws = 0;
    float aspect = (float)R.iw / R.ih;
    mat4 proj = m4_perspective(52.0f * PI / 180, aspect, 0.025f, 180.0f);
    vec3 up = v3(0, 1, 0);
    mat4 view = m4_look_at(G.cam, G.look_at, up);
    R.vp = m4_mul(proj, view); m4_frustum(&R.vp, R.fr);
    int reshadow = !R.shadow_valid;
    if (reshadow) {
        R.shadow_valid = 1;
        vec3 c = v3(16, 0, 20);
        mat4 lv = m4_look_at(v3_add(c, v3_scale(MOON_DIR, 70)), c, v3(0, 1, 0));
        R.svp = m4_mul(m4_ortho(-40, 40, -40, 40, 1, 150), lv);
    }
    {   /* creature shadow box rides with the hedgehog */
        vec3 c = v3(G.pos.x, G.y, G.pos.z);
        mat4 lv = m4_look_at(v3_add(c, v3_scale(MOON_DIR, 20)), c, v3(0, 1, 0));
        R.dvp = m4_mul(m4_ortho(-3.5f, 3.5f, -3.5f, 3.5f, 1, 60), lv);
    }
    sort_cells(G.cam);
    frame_ubo u; memset(&u, 0, sizeof u);
    set_frame_ubo(&u, R.vp, R.svp);
    memcpy(u.dvp, R.dvp.m, 64);
    pick_lights(&u, G.look_at);
    glBindBuffer(GL_UNIFORM_BUFFER, R.ubo); glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, &u);

    build_dynamic();
    glBindBuffer(GL_ARRAY_BUFFER, R.vboDyn); glBufferData(GL_ARRAY_BUFFER, sizeof(V) * DM.n, DM.v, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, R.vboSpineI); glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 8 * nspine_live, SPI, GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, R.texAlb);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D_ARRAY, R.texDet);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, R.texMap1);
    glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, R.texMap2);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glDisable(GL_BLEND);

    /* ---- shadow ---- */
    plane sf[6]; m4_frustum(&R.svp, sf);
    if (reshadow) {
        glViewport(0, 0, R.shadowSize, R.shadowSize);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fboShadowStatic); glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 2.0f);
        glUseProgram(R.P_worldS); draw_world_cells(sf);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    {   /* the dynamic pass reuses the shadow shaders with the creature box as their light matrix */
        frame_ubo u2 = u; memcpy(u2.svp, R.dvp.m, 64);
        glBindBuffer(GL_UNIFORM_BUFFER, R.ubo2); glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u2, &u2); glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.ubo2);
        glViewport(0, 0, R.dynSize, R.dynSize);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fboShadow); glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.2f, 1.5f);
        glUseProgram(R.P_worldS); glBindVertexArray(R.vaoDyn); glDrawArrays(GL_TRIANGLES, 0, DM.n);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.ubo);
    }
    mgs_gl_mark(1);

    /* ---- scene ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboScene); glViewport(0, 0, R.iw, R.ih);
    glClear(GL_DEPTH_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, R.shadowStatic);
    glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, R.shadowTex);
    glUseProgram(R.P_world);
    glBindVertexArray(R.vaoDyn); glDrawArrays(GL_TRIANGLES, 0, DM.n); R.tris += DM.n / 3;
    glUseProgram(R.P_spine); glBindVertexArray(R.vaoSpine); glDrawArraysInstanced(GL_TRIANGLES, 0, R.nspinev, nspine_live); R.tris += R.nspinev / 3 * nspine_live;
    {
        /* depth pre-pass (cheap alpha test only), then shade each visible world pixel exactly once */
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glUseProgram(R.P_worldZ); draw_world_cells(R.fr);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthFunc(GL_EQUAL); glDepthMask(GL_FALSE);
        glUseProgram(R.P_worldEq); draw_world_cells(R.fr);
        glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    }
    /* grass: dense near ring, sparser far ring */
    glUseProgram(R.P_grass); glBindVertexArray(R.vaoGrass);
    {   /* grass: dense near ring, sparser far ring, in world-fixed chunks whose clump data is baked on the CPU */
        vec3 c = G.cam; vec3 fw = v3_norm(v3_sub(G.look_at, G.cam));
        for (int ring = 0; ring < 2; ring++) {
            grass_field *gf = &GF[ring];
            float cs = gf->sp * GCK, rin = ring ? GF[0].radius - 0.6f : 0.0f, rout = gf->radius;
            float ccx = c.x + fw.x * (ring ? 9.0f : 2.5f), ccz = c.z + fw.z * (ring ? 9.0f : 2.5f);
            glUniform4f(R.u_grass_grid2, rin, rout, ring ? 2 : 4, ring ? 2.0f : 1.25f);
            int blades = ring ? 2 : 4;
            int i0 = (int)floorf((ccx - rout) / cs), i1 = (int)floorf((ccx + rout) / cs), j0 = (int)floorf((ccz - rout) / cs), j1 = (int)floorf((ccz + rout) / cs);
            if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 >= gf->ncx) i1 = gf->ncx - 1; if (j1 >= gf->ncz) j1 = gf->ncz - 1;
            glBindBuffer(GL_ARRAY_BUFFER, gf->vbo);
            for (int cj = j0; cj <= j1; cj++) for (int ci = i0; ci <= i1; ci++) {
                int k = cj * gf->ncx + ci; if (!gf->has[k]) continue;
                float lo[3] = { ci * cs - 0.2f, -0.2f, cj * cs - 0.2f }, hi[3] = { (ci + 1) * cs + 0.2f, 0.9f, (cj + 1) * cs + 0.2f };
                if (!box_visible(R.fr, lo, hi)) continue;
                float nxp = fmaxf(lo[0], fminf(c.x, hi[0])) - c.x, nzp = fmaxf(lo[2], fminf(c.z, hi[2])) - c.z;
                if (sqrtf(nxp * nxp + nzp * nzp) > rout) continue;
                float fxp = fmaxf(fabsf(lo[0] - c.x), fabsf(hi[0] - c.x)), fzp = fmaxf(fabsf(lo[2] - c.z), fabsf(hi[2] - c.z));
                if (ring && sqrtf(fxp * fxp + fzp * fzp) < rin * 0.85f) continue;
                glVertexAttribPointer(1, 2, GL_UNSIGNED_BYTE, GL_TRUE, 2, (void *)(size_t)(k * GCK * GCK * 2));
                glUniform4f(R.u_grass_grid, ci * cs, cj * cs, gf->sp, (float)GCK);
                glDrawElementsInstanced(GL_TRIANGLES, R.ngrassv * blades, GL_UNSIGNED_SHORT, 0, GCK * GCK);
                R.tris += blades * 5 * GCK * GCK; R.draws++;
            }
        }
    }
    mgs_gl_mark(2);
    glUseProgram(R.P_ground); glUniform4i(R.u_ground_layers, L_GRASS, L_SOIL, L_GRAVEL, L_PATIO); draw_ground_cells(R.fr);
    /* sky behind everything */
    glDepthMask(GL_FALSE); glUseProgram(R.P_sky); quad();
    /* pond & birdbath */
    glDepthMask(GL_TRUE); glUseProgram(R.P_water); glUniform1f(R.u_water_layer, (float)L_WATER); glBindVertexArray(R.vaoWater); glDrawArrays(GL_TRIANGLES, 0, R.nwater);
    /* glass */
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glUseProgram(R.P_glass); glBindVertexArray(R.vaoGlass); glDrawArrays(GL_TRIANGLES, 0, R.nglass);
    /* glows */
    build_particles();
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(R.P_pts); glUniform1f(R.u_pts_px, R.ih / (2 * tanf(26.0f * PI / 180)));
    glBindVertexArray(R.vaoPts); glBindBuffer(GL_ARRAY_BUFFER, R.vboPts); glBufferData(GL_ARRAY_BUFFER, sizeof(pv) * npv, PV, GL_STREAM_DRAW);
    glDrawArrays(GL_POINTS, 0, npv);
    glDisable(GL_BLEND); glDepthMask(GL_TRUE); glDisable(GL_DEPTH_TEST);
    mgs_gl_mark(3);
    /* ---- bloom ---- */
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb1); glViewport(0, 0, R.bw, R.bh); glUseProgram(R.P_bright); glBindTexture(GL_TEXTURE_2D, R.sceneTex); quad();
    glUseProgram(R.P_blur);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb2); glUniform2f(R.u_blur_dir, 1, 0); glBindTexture(GL_TEXTURE_2D, R.b1); quad();
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb1); glUniform2f(R.u_blur_dir, 0, 1); glBindTexture(GL_TEXTURE_2D, R.b2); quad();
    glBindFramebuffer(GL_FRAMEBUFFER, R.fc1); glViewport(0, 0, R.cw, R.ch); glUniform2f(R.u_blur_dir, 1, 0); glBindTexture(GL_TEXTURE_2D, R.b1); quad();
    glBindFramebuffer(GL_FRAMEBUFFER, R.fc2); glUniform2f(R.u_blur_dir, 0, 1); glBindTexture(GL_TEXTURE_2D, R.c1); quad();
    /* ---- final ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboLdr); glViewport(0, 0, R.iw, R.ih);
    glUseProgram(R.P_final);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.sceneTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, R.b1);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, R.c2);
    float fade = G.title < 1.5f ? 1 - G.title / 1.5f : 0;
    glUniform4f(R.u_final_post, R.exposure * 2.15f, 0.42f, 0.6f, fade);
    quad();
    mgs_gl_mark(4);
    if (!g_nohud) hud_draw();
}

static void hud_draw(void) {
    nhv = 0;
    float W = R.iw, H = R.ih, s = H / 540.0f;
    float fin = G.title < 3 ? 0 : clampf((G.title - 3) / 1.0f, 0, 1);
    vec4 ink = { 0.96f, 0.92f, 0.82f, 0.9f * fin }, dim = { 0.85f, 0.82f, 0.74f, 0.65f * fin };
    /* title card */
    if (G.title < 9) {
        float a = clampf((G.title - 0.8f) / 1.2f, 0, 1) * clampf((8.5f - G.title) / 1.2f, 0, 1);
        text(W * 0.5f, H * 0.42f, 86 * s, "Hedgerow", (vec4){ 1, 0.95f, 0.85f, a }, 1, 0);
        text(W * 0.5f, H * 0.42f + 34 * s, 24 * s, "a night in the gardens", (vec4){ 0.9f, 0.85f, 0.75f, a * 0.85f }, 1, 0);
        float b = clampf((G.title - 2.5f) / 1.0f, 0, 1) * clampf((8.5f - G.title) / 1.2f, 0, 1);
        text(W * 0.5f, H * 0.86f, 17 * s, "left stick: wander     A: eat     X / Y: sniff     B: curl up     RB: scurry", (vec4){ 0.9f, 0.88f, 0.8f, b * 0.8f }, 1, 1);
        text(W * 0.5f, H * 0.86f + 24 * s, 17 * s, "Find 24 morsels of supper, then make a nest in the orchard log pile before dawn", (vec4){ 0.9f, 0.88f, 0.8f, b * 0.7f }, 1, 0);
    }
    /* supper counter (bottom-left) */
    char buf[160];
    float bx = 34 * s, by = H - 40 * s;
    for (int i = 0; i < GOAL; i++) {
        float x = bx + (i % 12) * 11 * s, y = by - 26 * s + (i / 12) * 11 * s;
        int got = i < G.supper;
        hdisc(x, y, 3.6f * s, got ? (vec4){ 1.0f, 0.74f, 0.35f, 0.95f * fin } : (vec4){ 0.8f, 0.8f, 0.85f, 0.25f * fin });
    }
    snprintf(buf, sizeof buf, "Supper %d / %d", G.supper, GOAL);
    text(bx - 4 * s, by + 12 * s, 21 * s, buf, ink, 0, 0);
    snprintf(buf, sizeof buf, "hedgehog highways %d / %d", G.highways, nhw);
    text(bx - 4 * s, by + 30 * s, 15 * s, buf, dim, 0, 0);
    /* scurry stamina */
    if (G.stamina < 0.99f) { hrect(bx - 3 * s, by - 50 * s, 130 * s, 3 * s, (vec4){ 0, 0, 0, 0.35f * fin }); hrect(bx - 3 * s, by - 50 * s, 130 * s * G.stamina, 3 * s, (vec4){ 0.9f, 0.85f, 0.7f, 0.8f * fin }); }
    /* the night's progress: moon arcs to dawn (top-right) */
    {
        float x0 = W - 190 * s, x1 = W - 34 * s, y = 34 * s;
        for (int i = 0; i <= 24; i++) { float u = i / 24.0f; hdisc(x0 + (x1 - x0) * u, y + 10 * s * (1 - sinf(u * PI)), 1.2f * s, (vec4){ 0.9f, 0.9f, 1.0f, 0.3f * fin }); }
        float u = clampf(G.night, 0, 1);
        float mx = x0 + (x1 - x0) * u, my = y + 10 * s * (1 - sinf(u * PI));
        hdisc(mx, my, 6.5f * s, (vec4){ 1.0f, 0.97f, 0.88f, 0.95f * fin });
        hdisc(mx + 2.6f * s, my - 1.6f * s, 5.6f * s, (vec4){ 0.05f, 0.07f, 0.14f, 0.95f * fin });
        hdisc(x1 + 10 * s, y + 10 * s, 4 * s, (vec4){ 1.0f, 0.6f, 0.3f, (0.25f + 0.6f * G.dawn) * fin });
        text(x1 + 4 * s, y + 30 * s, 14 * s, G.garden >= 0 ? GARDEN_NAME[G.garden] : "", dim, 2, 0);
    }
    /* message */
    if (G.msg[0] && G.msg_t < G.msg_dur) {
        float a = clampf(G.msg_t / 0.4f, 0, 1) * clampf((G.msg_dur - G.msg_t) / 0.8f, 0, 1) * fmaxf(fin, G.phase == PH_END ? 1 : 0);
        text(W * 0.5f, H * 0.2f, 40 * s, G.msg, (vec4){ 1, 0.95f, 0.84f, a }, 1, 0);
        if (G.sub[0]) text(W * 0.5f, H * 0.2f + 30 * s, 19 * s, G.sub, (vec4){ 0.92f, 0.88f, 0.78f, a * 0.9f }, 1, 0);
    }
    if (G.prompt[0]) text(W * 0.5f, H - 46 * s, 20 * s, G.prompt, (vec4){ 1, 0.92f, 0.75f, 0.9f * fin * (0.75f + 0.25f * sinf(G.t * 4)) }, 1, 0);
    if (G.demo && !G.scene) text(24 * s, 30 * s, 15 * s, "demo - connect a controller to play", dim, 0, 0);
    if (g_mute_t > 0) { text(W - 34 * s, H - 30 * s, 16 * s, mgs_audio_muted() ? "sound off" : "sound on", ink, 2, 0); }
    if (G.phase == PH_END && G.end_t > 7) {
        float a = clampf((G.end_t - 7) / 1.5f, 0, 1) * clampf((14 - G.end_t) / 1.0f, 0, 1);
        text(W * 0.5f, H * 0.48f, 70 * s, "Hedgerow", (vec4){ 1, 0.95f, 0.85f, a }, 1, 0);
        snprintf(buf, sizeof buf, "%d morsels eaten  -  %d hedgehog highways  -  %d gardens", G.eaten_total, G.highways, __builtin_popcount(G.seen));
        text(W * 0.5f, H * 0.48f + 32 * s, 18 * s, buf, (vec4){ 0.92f, 0.88f, 0.78f, a * 0.9f }, 1, 0);
        text(W * 0.5f, H * 0.48f + 56 * s, 15 * s, "Size Coding Master  -  Modern Game Studio", (vec4){ 0.85f, 0.8f, 0.7f, a * 0.7f }, 1, 0);
    }
    if (!nhv) return;
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(R.P_hud); glUniform2f(R.u_hud_screen, W, H);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.texFont);
    glBindVertexArray(R.vaoHud); glBindBuffer(GL_ARRAY_BUFFER, R.vboHud); glBufferData(GL_ARRAY_BUFFER, sizeof(hv) * nhv, HV, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, nhv);
    glDisable(GL_BLEND);
}
