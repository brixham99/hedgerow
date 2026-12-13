/* hr_sound.c - Hedgerow's soundscape, synthesised from engine/audio.c voices: no samples anywhere.
 *   close   : tiny paws on grass / soil / gravel / stone, wet snuffling sniffs, crunchy supper,
 *             the dry rattle of spines when curling, leaf rustle squeezing through hedges
 *   garden  : breeze in the hedges, crickets, the far hum of the town, water lapping at the pond,
 *             the tick-tick-tick of a sprinkler, the clunk of a security light
 *   night   : tawny owls calling and answering (ke-wick ... hoo, hu-hoooo), a vixen's bark
 *   music   : soft bell chords when a hedgehog highway is found, a lullaby at the end */
#include "audio.h"

enum { E_STEP = 1, E_EAT, E_SNIFF, E_CURL, E_UNCURL, E_DISC, E_GARDEN, E_FOXALERT, E_YELP, E_SPLASH, E_FLOOD, E_NEST, E_DONE, E_BUMP, E_FOXLAND };
enum { C_HX, C_HY, C_HZ, C_SPEED, C_SQUEEZE, C_POND, C_SPRINK, C_NIGHT, C_FX, C_FZ, C_FSPEED, C_SPX, C_SPZ, C_DAWN };

static float S_h[3];
static mgs_voice *nv(float x, float y, float z) { mgs_voice *v = mgs_voice_new(); v->spatial = 1; v->x = x; v->y = y; v->z = z; return v; }
static mgs_voice *nv2d(void) { mgs_voice *v = mgs_voice_new(); v->spatial = 0; v->pan = 0; return v; }

static void s_dust(float x, float y, float z, float amp, float dur, float dens, float f, float q, int filt, float d) {
    mgs_voice *v = nv(x, y, z);
    v->src = MGS_DUST; v->filt = filt; v->f0 = f; v->f1 = f * mgs_arange(0.8f, 1.2f); v->q = q; v->dens = dens;
    v->dur = dur; v->att = 0.003f; v->rel = dur * 0.5f; v->amp = amp; v->delay = d; v->rev = 0.08f;
}
static void s_noise(float x, float y, float z, float amp, float dur, float f0, float f1, float q, int filt, float att, float d, float rev) {
    mgs_voice *v = nv(x, y, z);
    v->src = MGS_NOISE; v->filt = filt; v->f0 = f0; v->f1 = f1; v->q = q;
    v->dur = dur; v->att = att; v->rel = dur * 0.5f; v->amp = amp; v->delay = d; v->rev = rev;
}
static void s_tone(float x, float y, float z, float f0, float f1, float dur, float amp, float decay, float d, float rev) {
    mgs_voice *v = nv(x, y, z);
    v->src = MGS_OSC; v->f0 = f0; v->f1 = f1; v->dur = dur; v->att = 0.003f; v->rel = dur * 0.4f; v->decay = decay; v->amp = amp; v->delay = d; v->rev = rev;
}
static void s_bell(float f, float amp, float d, float dur) {
    mgs_voice *v = nv2d();
    v->src = MGS_OSC; v->f0 = v->f1 = f; v->fmr = 3.5f; v->fmi = 1.6f; v->fmdecay = 3.0f;
    v->dur = dur; v->att = 0.004f; v->rel = dur * 0.6f; v->decay = 1.6f; v->amp = amp; v->delay = d; v->rev = 0.45f; v->h2 = 0.1f;
    v->pan = mgs_arange(-0.3f, 0.3f);
}
static void s_snuffle(float amp) {
    int n = 2 + (int)(mgs_arand() * 4); float d = 0;
    for (int i = 0; i < n; i++) {
        float f = mgs_arange(1600, 3200);
        s_noise(S_h[0], S_h[1] + 0.05f, S_h[2], amp * mgs_arange(0.6f, 1), mgs_arange(0.04f, 0.09f), f, f * 0.8f, 2.2f, MGS_F_BP, 0.01f, d, 0.03f);
        if (mgs_arand() < 0.4f) s_dust(S_h[0], S_h[1], S_h[2], amp * 0.4f, 0.05f, 400, 5000, 1, MGS_F_HP, d);   /* wet clicks */
        d += mgs_arange(0.07f, 0.13f);
    }
}

/* tawny owls: the female's ke-wick, the male's quavering hoot */
static void s_kewick(float x, float y, float z, float amp, float d) {
    mgs_voice *v = nv(x, y, z);
    v->src = MGS_OSC; v->f0 = 1250; v->f1 = 1650; v->curve = 0.6f; v->dur = 0.16f; v->att = 0.01f; v->rel = 0.06f; v->nz = 0.35f; v->h2 = 0.35f; v->amp = amp; v->delay = d; v->rev = 0.55f;
    v = nv(x, y, z);
    v->src = MGS_OSC; v->f0 = 1700; v->f1 = 1350; v->dur = 0.2f; v->att = 0.01f; v->rel = 0.1f; v->nz = 0.3f; v->h2 = 0.3f; v->amp = amp * 0.9f; v->delay = d + 0.2f; v->rev = 0.55f;
}
static void s_hoot(float x, float y, float z, float amp, float d) {
    mgs_voice *v = nv(x, y, z);
    v->src = MGS_OSC; v->f0 = 410; v->f1 = 380; v->dur = 0.9f; v->att = 0.08f; v->rel = 0.35f; v->nz = 0.2f; v->h2 = 0.15f; v->amp = amp; v->delay = d; v->rev = 0.6f; v->vibf = 5; v->vibd = 0.004f;
    float t = d + 3.2f;
    for (int i = 0; i < 3; i++) { v = nv(x, y, z); v->src = MGS_OSC; v->f0 = 400; v->f1 = 390; v->dur = 0.12f; v->att = 0.02f; v->rel = 0.05f; v->nz = 0.2f; v->amp = amp * 0.7f; v->delay = t; v->rev = 0.6f; t += 0.18f; }
    v = nv(x, y, z);
    v->src = MGS_OSC; v->f0 = 420; v->f1 = 360; v->dur = 1.8f; v->att = 0.06f; v->rel = 0.8f; v->nz = 0.18f; v->h2 = 0.15f; v->amp = amp; v->delay = t + 0.1f; v->rev = 0.6f; v->vibf = 9; v->vibd = 0.022f;
}
static void s_bark(float x, float y, float z, float amp) {
    for (int i = 0; i < 2; i++) {
        mgs_voice *v = nv(x, y + 0.4f, z);
        v->src = MGS_OSC; v->f0 = 620; v->f1 = 380; v->dur = 0.22f; v->att = 0.005f; v->rel = 0.1f; v->nz = 0.85f; v->h2 = 0.6f; v->fmr = 1.01f; v->fmi = 2.5f;
        v->amp = amp; v->delay = i * 0.42f; v->rev = 0.4f;
    }
}

static float A_t, A_owl = 9, A_owl2 = -1, A_cricket, A_sprink, A_pond, A_gust = 0.5f, A_gustw = 0.5f, A_gustt, A_rust, A_fstep;
static float O_pos[2][3];
static void snd_tick(float dt) {
    A_t += dt;
    float lx, ly, lz; mgs_audio_listener_pos(&lx, &ly, &lz);
    S_h[0] = mgs_audio_ctl(C_HX); S_h[1] = mgs_audio_ctl(C_HY); S_h[2] = mgs_audio_ctl(C_HZ);
    /* owls: a pair either side of the gardens, one calls and the other answers */
    A_owl -= dt;
    if (A_owl <= 0) {
        for (int k = 0; k < 2; k++) { float a = mgs_arand() * 6.283f, r = mgs_arange(18, 40); O_pos[k][0] = 16 + cosf(a) * r; O_pos[k][2] = 22 + sinf(a) * r; O_pos[k][1] = mgs_arange(6, 12); }
        if (mgs_arand() < 0.5f) { s_kewick(O_pos[0][0], O_pos[0][1], O_pos[0][2], 0.5f, 0); A_owl2 = mgs_arange(1.2f, 2.5f); }
        else s_hoot(O_pos[1][0], O_pos[1][1], O_pos[1][2], 0.55f, 0);
        A_owl = mgs_arange(22, 45);
    }
    if (A_owl2 > 0) { A_owl2 -= dt; if (A_owl2 <= 0) s_hoot(O_pos[1][0], O_pos[1][1], O_pos[1][2], 0.5f, 0); }
    /* crickets: short pulse trains from the borders */
    A_cricket -= dt;
    if (A_cricket <= 0) {
        float a = mgs_arand() * 6.283f, r = mgs_arange(3, 12), x = lx + cosf(a) * r, z = lz + sinf(a) * r, f = mgs_arange(4200, 5200);
        int n = 2 + (int)(mgs_arand() * 3), reps = 1 + (int)(mgs_arand() * 4); float d = 0;
        for (int k = 0; k < reps; k++) { for (int i = 0; i < n; i++) { s_tone(x, 0.1f, z, f, f * 0.98f, 0.018f, 0.06f, 60, d, 0.25f); d += 0.035f; } d += mgs_arange(0.18f, 0.35f); }
        A_cricket = mgs_arange(0.12f, 0.7f);
    }
    /* sprinkler ratchet */
    float sd = mgs_audio_ctl(C_SPRINK);
    A_sprink -= dt;
    if (A_sprink <= 0 && sd < 16) { s_noise(mgs_audio_ctl(C_SPX), 0.2f, mgs_audio_ctl(C_SPZ), 0.22f, 0.05f, 3500, 4500, 1.2f, MGS_F_HP, 0.002f, 0, 0.1f);
                                    s_dust(mgs_audio_ctl(C_SPX), 0.3f, mgs_audio_ctl(C_SPZ), 0.08f, 0.12f, 900, 6000, 1, MGS_F_HP, 0.04f); A_sprink = 0.13f; }
    /* water: little plips and laps near the pond */
    float pd = mgs_audio_ctl(C_POND);
    A_pond -= dt;
    if (A_pond <= 0 && pd < 12) {
        float px = 7 + mgs_arange(-2.5f, 2.5f), pz = 31.5f + mgs_arange(-1.6f, 1.6f);
        if (mgs_arand() < 0.4f) s_tone(px, 0, pz, mgs_arange(900, 1500), mgs_arange(1800, 2600), 0.06f, 0.07f, 30, 0, 0.3f);
        else s_noise(px, 0, pz, 0.06f, mgs_arange(0.25f, 0.5f), 500, 300, 1.5f, MGS_F_BP, 0.08f, 0, 0.2f);
        A_pond = mgs_arange(0.2f, 0.9f);
    }
    /* leaf rustle while squeezing through a hedge */
    float sq = mgs_audio_ctl(C_SQUEEZE), sp = mgs_audio_ctl(C_SPEED);
    A_rust -= dt;
    if (A_rust <= 0 && sq > 0.15f) {
        s_dust(S_h[0] + mgs_arange(-.2f, .2f), 0.2f, S_h[2] + mgs_arange(-.2f, .2f), 0.25f * sq * (0.4f + sp), mgs_arange(0.1f, 0.25f), mgs_arange(300, 900), mgs_arange(2500, 5000), 1.2f, MGS_F_BP, 0);
        s_noise(S_h[0], 0.2f, S_h[2], 0.06f * sq, 0.3f, 1500, 3000, 0.8f, MGS_F_BP, 0.05f, 0, 0.05f);
        A_rust = mgs_arange(0.06f, 0.16f);
    }
    /* the fox's soft pads */
    float fs = mgs_audio_ctl(C_FSPEED);
    A_fstep -= dt * (fs > 0.1f ? 1 : 0);
    if (A_fstep <= 0 && fs > 0.1f) { s_dust(mgs_audio_ctl(C_FX), 0, mgs_audio_ctl(C_FZ), 0.08f, 0.06f, 300, 1800, 1, MGS_F_BP, 0); A_fstep = 0.55f / (0.5f + fs); }
    A_gustt -= dt;
    if (A_gustt <= 0) { A_gustw = mgs_arange(0.2f, 1); A_gustt = mgs_arange(2, 8); }
    A_gust += (A_gustw - A_gust) * fminf(1, dt * 0.3f);
}

static void snd_event(const mgs_aevent *e) {
    float x = e->x, y = e->y, z = e->z;
    switch (e->type) {
    case E_STEP: {
        int surf = (int)e->a; float sp = e->b, amp = 0.12f + 0.12f * fminf(sp, 2);
        if (surf == 0) s_dust(x, y, z, amp * 0.8f, 0.05f, 900, mgs_arange(3500, 6000), 0.9f, MGS_F_HP, 0);
        else if (surf == 1) { s_tone(x, y, z, 140, 90, 0.05f, amp * 0.5f, 30, 0, 0.02f); s_dust(x, y, z, amp * 0.5f, 0.04f, 500, 1500, 1, MGS_F_BP, 0); }
        else if (surf == 2) { s_dust(x, y, z, amp * 1.4f, 0.07f, 2200, mgs_arange(2000, 4000), 1.4f, MGS_F_BP, 0); }
        else { s_tone(x, y, z, mgs_arange(2500, 3500), 2000, 0.015f, amp * 0.35f, 120, 0, 0.05f); s_dust(x, y, z, amp * 0.3f, 0.02f, 800, 5000, 1, MGS_F_HP, 0); }
        break; }
    case E_EAT: {
        int ty = (int)e->a;
        for (int i = 0; i < 4; i++) {
            float d = i * mgs_arange(0.1f, 0.14f);
            if (ty == 4) { s_noise(x, y, z, 0.25f, 0.09f, 1800, 1200, 1.5f, MGS_F_BP, 0.003f, d, 0.05f); s_dust(x, y, z, 0.3f, 0.08f, 3000, 2500, 1.2f, MGS_F_BP, d); }
            else if (ty == 0) { s_dust(x, y, z, 0.45f, 0.06f, 4000, mgs_arange(3000, 6000), 1.5f, MGS_F_BP, d); s_tone(x, y, z, 1800, 900, 0.02f, 0.05f, 80, d, 0.02f); }
            else { s_noise(x, y, z, 0.12f, 0.12f, 700, 400, 1.2f, MGS_F_BP, 0.01f, d, 0.03f); s_dust(x, y, z, 0.15f, 0.1f, 1200, 2000, 1, MGS_F_BP, d); }
        }
        s_tone(x, y, z, 220, 160, 0.08f, 0.1f, 20, 0.55f, 0.03f);   /* gulp */
        break; }
    case E_SNIFF: s_snuffle(0.32f); break;
    case E_CURL:
        s_dust(x, y, z, 0.5f, 0.18f, 3500, 6500, 1, MGS_F_HP, 0);
        s_noise(x, y, z, 0.18f, 0.25f, 900, 400, 0.8f, MGS_F_LP, 0.02f, 0.02f, 0.03f);
        s_tone(x, y, z, 110, 70, 0.12f, 0.2f, 20, 0.08f, 0.02f);
        break;
    case E_UNCURL: s_dust(x, y, z, 0.25f, 0.2f, 1800, 5000, 1, MGS_F_HP, 0); s_snuffle(0.15f); break;
    case E_DISC: { const float ch[5] = { 523.25f, 659.25f, 783.99f, 987.77f, 1046.5f }; for (int i = 0; i < 5; i++) s_bell(ch[i], 0.13f, i * 0.11f, 2.8f); break; }
    case E_GARDEN: { const float ch[3] = { 392.0f, 587.33f, 739.99f }; for (int i = 0; i < 3; i++) s_bell(ch[i], 0.09f, i * 0.22f, 2.2f); break; }
    case E_FOXALERT: s_bark(x, y, z, 0.7f); break;
    case E_YELP: { mgs_voice *v = nv(x, y + 0.4f, z); v->src = MGS_OSC; v->f0 = 900; v->f1 = 1500; v->curve = 0.5f; v->dur = 0.25f; v->att = 0.005f; v->rel = 0.12f; v->nz = 0.5f; v->h2 = 0.5f; v->amp = 0.6f; v->rev = 0.4f;
                   v = nv(x, y + 0.4f, z); v->src = MGS_OSC; v->f0 = 1300; v->f1 = 700; v->dur = 0.3f; v->att = 0.005f; v->rel = 0.15f; v->nz = 0.5f; v->h2 = 0.4f; v->amp = 0.45f; v->delay = 0.28f; v->rev = 0.4f; break; }
    case E_SPLASH: s_noise(x, y, z, 0.35f, 0.4f, 3000, 1200, 0.7f, MGS_F_BP, 0.01f, 0, 0.1f); s_dust(x, y, z, 0.3f, 0.5f, 3000, 4000, 1, MGS_F_HP, 0.05f); break;
    case E_FLOOD: s_tone(x, y, z, 1900, 1700, 0.02f, 0.4f, 100, 0, 0.2f); s_tone(x, y, z, 100, 100, 1.5f, 0.05f, 1, 0.05f, 0.1f); break;
    case E_NEST: s_dust(x, y, z, 0.35f, 0.35f, 900, mgs_arange(1500, 3500), 1, MGS_F_BP, 0); s_noise(x, y, z, 0.08f, 0.3f, 2500, 1800, 0.7f, MGS_F_BP, 0.05f, 0, 0.05f); break;
    case E_DONE: { const float m[10] = { 659.25f, 587.33f, 523.25f, 587.33f, 659.25f, 659.25f, 659.25f, 587.33f, 587.33f, 523.25f };
                   for (int i = 0; i < 10; i++) { s_bell(m[i], 0.12f, 0.8f + i * 0.55f, 2.4f); if (i % 2 == 0) s_bell(m[i] * 0.5f, 0.06f, 0.8f + i * 0.55f, 3); } break; }
    case E_BUMP: s_tone(x, y, z, 90, 50, 0.2f, 0.35f, 10, 0, 0.05f); s_dust(x, y, z, 0.4f, 0.3f, 3000, 5000, 1, MGS_F_HP, 0.02f);
                 s_noise(x, y, z, 0.2f, 0.25f, 1200, 700, 2, MGS_F_BP, 0.01f, 0.15f, 0.05f); break;
    case E_FOXLAND: s_dust(x, y, z, 0.25f, 0.1f, 900, 1500, 1, MGS_F_BP, 0); s_tone(x, y, z, 120, 70, 0.08f, 0.15f, 25, 0, 0.05f); break;
    }
}

/* beds: breeze in the hedges, distant town hum */
static float W[2][6]; static uint32_t WR = 0x9E3779B9u;
static void snd_bed(float *l, float *r, int n) {
    float g = A_gust;
    float roar = 0.02f * (0.4f + 0.6f * g), hiss = 0.016f * g * g, hum = 0.012f;
    float hc = 1 - expf(-6.2832f * 2600 / MGS_SR), lc = 1 - expf(-6.2832f * 200 / MGS_SR), tc = 1 - expf(-6.2832f * 90 / MGS_SR);
    for (int i = 0; i < n; i++) {
        for (int c = 0; c < 2; c++) {
            WR ^= WR << 13; WR ^= WR >> 17; WR ^= WR << 5;
            float x = (float)(int32_t)WR * (1.0f / 2147483648.0f);
            float *w = W[c];
            w[0] += (x - w[0]) * lc; w[1] += (w[0] - w[1]) * lc;
            w[2] += (x - w[2]) * hc; w[3] += (w[2] - w[3]) * hc; w[4] = w[2] - w[3];
            w[5] += (x - w[5]) * tc;
            float y = w[1] * 4 * roar + w[4] * hiss * 6 + w[5] * hum * 10;
            if (c) r[i] += y; else l[i] += y;
        }
    }
}
static const mgs_audio_cb SND_CB = { snd_tick, snd_event, snd_bed };

/* ---------------- game thread ---------------- */
static int SND_ON;
static void snd_start(int live) { SND_ON = mgs_audio_init(live, &SND_CB, 0x4EDCE0u); }
static void snd_frame(void) {
    if (!SND_ON) return;
    float hx = G.pos.x, hy = G.y + 0.05f, hz = G.pos.z;
    mgs_audio_set_ctl(C_HX, hx); mgs_audio_set_ctl(C_HY, hy); mgs_audio_set_ctl(C_HZ, hz);
    mgs_audio_set_ctl(C_SPEED, G.speed); mgs_audio_set_ctl(C_SQUEEZE, G.squeeze);
    float pdx = (hx - POND_X) / POND_RX, pdz = (hz - POND_Z) / POND_RZ;
    mgs_audio_set_ctl(C_POND, sqrtf(pdx * pdx + pdz * pdz) * 3);
    mgs_audio_set_ctl(C_SPRINK, sqrtf((hx - SPRINKLER.x) * (hx - SPRINKLER.x) + (hz - SPRINKLER.z) * (hz - SPRINKLER.z)));
    mgs_audio_set_ctl(C_SPX, SPRINKLER.x); mgs_audio_set_ctl(C_SPZ, SPRINKLER.z);
    mgs_audio_set_ctl(C_FX, G.fox.pos.x); mgs_audio_set_ctl(C_FZ, G.fox.pos.z); mgs_audio_set_ctl(C_FSPEED, G.fox.pos.y > 0.05f ? 0 : G.fox.speed);
    vec3 f = v3_norm(v3_sub(G.look_at, G.cam));
    /* listen from just behind the hedgehog's ears so its own sounds sit close */
    vec3 L = v3_lerp(G.cam, v3(hx, hy, hz), 0.5f);
    mgs_audio_listener(L.x, L.y, L.z, f.x, f.y, f.z);
    if (G.ev_step) mgs_audio_post(E_STEP, (float)surface_at(hx, hz), G.speed, hx, G.y, hz);
    if (G.ev_eat) mgs_audio_post(E_EAT, (float)G.eat_type, 0, hx + sinf(G.yaw) * 0.15f, G.y + 0.03f, hz + cosf(G.yaw) * 0.15f);
    if (G.ev_sniff) mgs_audio_post(E_SNIFF, 0, 0, hx, hy, hz);
    if (G.ev_curl) mgs_audio_post(E_CURL, 0, 0, hx, hy, hz);
    if (G.ev_uncurl) mgs_audio_post(E_UNCURL, 0, 0, hx, hy, hz);
    if (G.ev_disc) mgs_audio_post(E_DISC, 0, 0, hx, hy, hz);
    if (G.ev_garden) mgs_audio_post(E_GARDEN, 0, 0, hx, hy, hz);
    if (G.ev_fox_alert) mgs_audio_post(E_FOXALERT, 0, 0, G.fox.pos.x, G.fox.pos.y, G.fox.pos.z);
    if (G.ev_fox_yelp) mgs_audio_post(E_YELP, 0, 0, G.fox.pos.x, G.fox.pos.y, G.fox.pos.z);
    if (G.ev_splash) mgs_audio_post(E_SPLASH, 0, 0, hx, hy, hz);
    if (G.ev_flood) mgs_audio_post(E_FLOOD, 0, 0, 12.8f, 2.8f, 0.3f);
    if (G.ev_nest) mgs_audio_post(E_NEST, 0, 0, hx, hy, hz);
    if (G.ev_done) mgs_audio_post(E_DONE, 0, 0, hx, hy, hz);
    if (G.ev_bump) mgs_audio_post(E_BUMP, 0, 0, hx, hy, hz);
    if (G.ev_fox_land) mgs_audio_post(E_FOXLAND, 0, 0, G.fox.pos.x, 0, G.fox.pos.z);
}
static void snd_clear(void) {
    G.ev_step = G.ev_eat = G.ev_sniff = G.ev_curl = G.ev_uncurl = G.ev_disc = G.ev_garden = G.ev_fox_alert = G.ev_fox_yelp = 0;
    G.ev_splash = G.ev_flood = G.ev_nest = G.ev_done = G.ev_bump = G.ev_fox_land = 0;
}
