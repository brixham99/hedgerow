/* Hedgerow - Modern Game Studio's fourth game, and the first with crafted assets.
 * A lone hedgehog's night across four English back gardens: supper, hedgehog highways, a fox, a nest before dawn.
 * C on Raspberry Pi OS Lite: EGL + OpenGL ES 3.1 straight onto DRM/KMS through GBM, evdev input, procedural audio.
 * Textures and the font are baked offline by tools/genassets.py and tools/genfont.py into assets/; every mesh,
 * including the articulated hedgehog, is crafted in code at start-up or each frame. */
#include "hr_core.h"
#include "gl.h"
#include "input.h"
#include "audio.h"
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>
#include <libgen.h>
#include "hr_shaders.h"
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

#define NL_MAX 12
#define vert_world(p, n, u, v, c) vert(p, n, u, v, c)
#define blob_world(c, rx, ry, rz, la, lo) blob(c, rx, ry, rz, la, lo, 0, 0)
#define tube_world(a, b, ra, rb, s) tube(a, b, ra, rb, s, 1)

static mat4 m4_ortho(float l, float r, float b, float t, float n, float f) {
    mat4 m = {{0}};
    m.m[0] = 2 / (r - l); m.m[5] = 2 / (t - b); m.m[10] = -2 / (f - n);
    m.m[12] = -(r + l) / (r - l); m.m[13] = -(t + b) / (t - b); m.m[14] = -(f + n) / (f - n); m.m[15] = 1;
    return m;
}
static mat4 m4_inverse(mat4 a) {
    const float *m = a.m; float inv[16]; mat4 r;
    inv[0] = m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    det = det != 0 ? 1.0f / det : 0;
    for (int i = 0; i < 16; i++) r.m[i] = inv[i] * det;
    return r;
}

#include "hr_world.c"
#include "hr_world2.c"
#include "hr_creatures.c"
#include "hr_game.c"
#include "hr_render.c"
#include "hr_frame.c"
#include "hr_sound.c"

/* ---------------------------------------------------------------- screenshot scenes */
static void apply_scene(int s) {
    G.scene = s; G.title = 30; G.night = 0.25f;
    for (int i = 0; i < nhw; i++) if (s != 3) HW[i].found = 0;
    switch (s) {
    case 1: G.pos = v3(6.6f, 0, 9.0f); G.yaw = 0.5f; G.scy = 0.5f + PI - 0.7f; G.scp = 0.12f; G.scd = 0.5f; break;          /* hero close-up */
    case 2: G.pos = v3(8.2f, 0, 12.5f); G.yaw = PI + 0.15f; G.scy = PI + 0.1f; G.scp = 0.16f; G.scd = 2.4f; break;           /* vista to the house */
    case 3: G.pos = v3(15.5f, 0, 12.4f); G.yaw = PI / 2; G.scy = PI / 2 - 0.12f; G.scp = 0.2f; G.scd = 1.0f; break;   /* the fence-hole highway */                      /* the laurel highway */
    case 4: G.pos = v3(11.2f, 0, 33.6f); G.yaw = -PI / 2 - 0.35f; G.scy = -PI / 2 - 0.15f; G.scp = 0.24f; G.scd = 2.0f; break; /* pond and lanterns */
    case 5: G.pos = v3(12.0f, 0, 8.6f); G.yaw = 0.8f; G.curl = 1; G.curling = 1; G.scy = -PI / 2 + 0.35f; G.scp = 0.17f; G.scd = 1.2f;
            G.fox.pos = v3(12.0f - 0.55f, 0, 8.6f + 0.25f); G.fox.yaw = atan2f(0.55f, -0.25f); G.fox.state = FX_INSPECT; G.fox.timer = 1e9f; G.fox.head_down = 1; break;
    case 6: G.pos = v3(23.0f, 0, 31.0f); G.yaw = 0.7f; G.scy = 0.55f; G.scp = 0.5f; G.scd = 2.0f; break;                     /* orchard, fairy lights */
    case 7: G.pos = v3(3.5f - 0.13f * sinf(1.1f), 0, 7.2f - 0.13f * cosf(1.1f)); G.yaw = 1.1f; G.scy = 1.1f + 2.2f; G.scp = 0.2f; G.scd = 0.55f; G.sniff = 3; break;  /* about to eat a beetle */
    case 8: G.pos = v3(13.0f, 0, 18.5f); G.yaw = PI; G.scy = PI + 0.5f; G.scp = 0.45f; G.scd = 7.0f; break;                   /* crane over the gardens */
    case 9: G.pos = v3(21.0f, 0, 10.0f); G.yaw = PI + 0.5f; G.scy = PI - 0.45f; G.scp = 0.24f; G.scd = 1.8f; break;                    /* veg patch and sprinkler */
    }
    if (s == 99 && getenv("HR_SHOT")) {   /* QA: HR_SHOT=x,z,yaw,camyaw,campitch,camdist */
        float a[6] = { 0 }; sscanf(getenv("HR_SHOT"), "%f,%f,%f,%f,%f,%f", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]);
        G.pos = v3(a[0], 0, a[1]); G.yaw = a[2]; G.scy = a[3]; G.scp = a[4]; G.scd = a[5];
    }
    if (s == 7) { MO[0].x = MO[0].hx = 3.5f; MO[0].z = MO[0].hz = 7.2f; }
    G.y = ground_h(G.pos.x, G.pos.z);
    G.garden = garden_at(G.pos.x, G.pos.z);
    G.cam_init = 0;
}

static uint8_t *read_frame(void) {
    static uint8_t *rgba, *rgb;
    if (!rgba) { rgba = malloc((size_t)R.iw * R.ih * 4); rgb = malloc((size_t)R.iw * R.ih * 3); }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fboLdr);
    glReadPixels(0, 0, R.iw, R.ih, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    for (int y = 0; y < R.ih; y++) {
        const uint8_t *s = rgba + (size_t)(R.ih - 1 - y) * R.iw * 4; uint8_t *d = rgb + (size_t)y * R.iw * 3;
        for (int x = 0; x < R.iw; x++) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d += 3; s += 4; }
    }
    return rgb;
}
static int save_ppm(const char *path) {
    uint8_t *rgb = read_frame(); FILE *f = fopen(path, "wb"); if (!f) { perror(path); return -1; }
    fprintf(f, "P6\n%d %d\n255\n", R.iw, R.ih); fwrite(rgb, 3, (size_t)R.iw * R.ih, f); fclose(f); return 0;
}
static void present(mgs_gl *g) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fboLdr);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mgs_gl_target(g));
    glViewport(0, 0, g->w, g->h);
    if (R.iw != g->w || R.ih != g->h) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); }
    float s = fminf((float)g->w / R.iw, (float)g->h / R.ih); int dw = (int)(R.iw * s), dh = (int)(R.ih * s), ox = (g->w - dw) / 2, oy = (g->h - dh) / 2;
    glBlitFramebuffer(0, 0, R.iw, R.ih, ox, oy + dh, ox + dw, oy, GL_COLOR_BUFFER_BIT, (dw == R.iw) ? GL_NEAREST : GL_LINEAR);
    mgs_gl_swap(g);
}

static volatile sig_atomic_t g_quit;
static void on_quit(int s) { (void)s; g_quit = 1; }
static void on_crash(int s) { mgs_gl_emergency(); signal(s, SIG_DFL); raise(s); }

int main(int argc, char **argv) {
    int headless = 0, bench = 0, shot_frame = 120, burst = 1; double seconds = 0; const char *shot = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
        if (!strcmp(a, "--headless")) headless = 1;
        else if (!strcmp(a, "--seconds") && v) { seconds = atof(v); i++; }
        else if (!strcmp(a, "--shot") && v) { shot = v; i++; }
        else if (!strcmp(a, "--shot-frame") && v) { shot_frame = atoi(v); i++; }
        else if (!strcmp(a, "--burst") && v) { burst = atoi(v); i++; }
        else if (!strcmp(a, "--bench")) bench = 1;
        else if (!strcmp(a, "--assets") && v) { snprintf(g_asset_dir, sizeof g_asset_dir, "%s", v); i++; }
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) {
            printf("usage: %s [--headless] [--seconds S] [--shot out.ppm|DIR] [--shot-frame N] [--burst K] [--bench] [--assets DIR]\n"
                   "env: MGS_RES=WxH (default 960x540), MGS_SHADOW=N, HR_SCENE=1..9, HR_NOHUD=1, MGS_VOLUME, MGS_MUTE\n", argv[0]);
            return 0;
        }
    }
    if (!strcmp(g_asset_dir, "assets")) {      /* assets live beside bin/ */
        char exe[512]; ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        if (n > 0) { exe[n] = 0; char *d = dirname(exe); snprintf(g_asset_dir, sizeof g_asset_dir, "%s/../assets", d); }
    }
    signal(SIGINT, on_quit); signal(SIGTERM, on_quit); signal(SIGHUP, on_quit);
    signal(SIGSEGV, on_crash); signal(SIGABRT, on_crash); signal(SIGFPE, on_crash);
    setvbuf(stdout, 0, _IOLBF, 0);
    if (!getenv("MGS_FILTER")) setenv("MGS_FILTER", "default", 0);   /* smooth upscale, not chunky pixels */
    mgs_gl_set_default_res(960, 540);
    int ew = 960, eh = 540; mgs_gl_env_res(&ew, &eh);
    mgs_gl g;
    if (mgs_gl_open(&g, headless, eh)) return 1;
    int iw = ew, ih = eh;
    g_nohud = getenv("HR_NOHUD") && atoi(getenv("HR_NOHUD"));

    double t0 = now_s();
    MOON_DIR = v3_norm(v3(-0.5f, 0.62f, 0.6f));
    HOGC_DARK = rgb(30, 21, 15); HOGC_FACE = rgb(176, 140, 104); HOGC_BELLY = rgb(140, 110, 84); HOGC_MUZZLE = rgb(92, 66, 48);
    build_world();
    hog_init_spines();
    RS = 99;
    for (int i = 0; i < 40 && nglow < 40; i++) { float x = frr(17, 31), z = frr(23, 41); if (map_grass_h(x, z) > 0.2f) GLOW_WORM[nglow++] = v3(x, ground_h(x, z) + frr(0.05f, 0.3f), z); }
    game_init();
    if (getenv("HR_SCENE")) apply_scene(atoi(getenv("HR_SCENE")));
    gpu_init(iw, ih);
    if (load_textures()) return 1;
    upload_world();
    grass_bake();
    printf("hedgerow: %dx%d -> %dx%d, built in %.2f s. Left stick wander, A eat, X/Y sniff, B curl, RB scurry, Start mute, Back quits\n",
           iw, ih, headless ? iw : g.w, headless ? ih : g.h, now_s() - t0);

    mgs_input in; memset(&in, 0, sizeof in);
    if (!headless) mgs_input_init(&in);
    snd_start(!headless && !G.scene);
    printf("hedgerow: procedural sound %s (Start toggles mute; MGS_VOLUME=0..4, MGS_MUTE=1)\n", SND_ON ? "on" : "off");
    const double DT = 1.0 / 60.0;
    { long sk = mgs_env_int("MGS_SKIP", 0); mgs_input z; memset(&z, 0, sizeof z); for (long i = 0; i < sk; i++) { game_update(&z, (float)DT); snd_clear(); } }
    int fps_cap = (int)mgs_env_int("HR_FPS", 30); double pace = 0;
    double start = now_s(), prev = start, acc = 0, stat_t = start, rsum = 0, rmax = 0;
    long frame = 0, sframes = 0, glerr = 0, tri_sum = 0;
    while (!g_quit && !in.quit) {
        if (!headless && fps_cap > 0 && fps_cap < 60) {   /* even frame pacing: one new image every 1/cap s */
            double want = pace + 1.0 / fps_cap - 0.006, tn;
            while ((tn = now_s()) < want) { double d = want - tn; struct timespec ts = { 0, (long)(d * 1e9 * 0.9) }; nanosleep(&ts, 0); }
            pace = (tn - pace > 0.1) ? tn : pace + 1.0 / fps_cap; if (pace > tn + 0.01) pace = tn;
        }
        double now = now_s();
        if (headless) acc += DT; else { double d = now - prev; acc += d > 0.25 ? 0.25 : d; }
        prev = now;
        if (!headless) mgs_input_poll(&in, now);
        int stepped = 0;
        while (acc >= DT) { game_update(&in, (float)DT); snd_frame(); snd_clear(); acc -= DT; stepped = 1; g_mute_t -= (float)DT; }
        if (in.pressed & MGS_START) { mgs_audio_toggle_mute(); g_mute_t = 2; }
        if (stepped) mgs_input_clear_pressed(&in);
        double r0 = now_s();
        gl_render(); mgs_gl_mark(5);
        if (bench) glFinish();
        double rms = (now_s() - r0) * 1000; rsum += rms; if (rms > rmax) rmax = rms; tri_sum += R.tris;
        if (shot) {
            size_t len = strlen(shot); int ppm = len > 4 && !strcmp(shot + len - 4, ".ppm");
            if (ppm ? frame == shot_frame : (frame >= shot_frame && frame < shot_frame + burst)) {
                char path[512];
                if (ppm) snprintf(path, sizeof path, "%s", shot); else snprintf(path, sizeof path, "%s/frame_%05ld.ppm", shot, frame);
                if (save_ppm(path) == 0) printf("screenshot: %s (frame %ld, %dx%d)\n", path, frame, iw, ih);
                if (ppm && seconds <= 0) g_quit = 1;
            }
        }
        if (!headless) present(&g);
        mgs_gl_tick();
        for (GLenum e; (e = glGetError()) != GL_NO_ERROR;) { if (glerr < 5) fprintf(stderr, "hedgerow: GL error 0x%x\n", e); glerr++; }
        frame++; sframes++;
        double t = now_s();
        if (t - stat_t >= 2.0) {
            printf("hedgerow: %.1f fps, cpu+submit %.2f ms avg / %.2f max, %ld tris, %d draws, supper %d, pad %s\n",
                   sframes / (t - stat_t), rsum / sframes, rmax, tri_sum / sframes, R.draws, G.supper, in.pad_connected ? in.pad_name : "none (demo autopilot)");
            if (!headless) { printf("  (vsync wait %.2f ms)\n", g.wait_ms / sframes); g.wait_ms = 0; }
            stat_t = t; sframes = 0; rsum = rmax = 0; tri_sum = 0;
        }
        double elapsed = headless ? frame * DT : t - start;
        if (seconds > 0 && elapsed >= seconds) break;
    }
    double wall = now_s() - start;
    printf("hedgerow: %ld frames in %.1f s (%.1f fps), %ld GL errors, supper %d, highways %d\n", frame, wall, frame / wall, glerr, G.supper, G.highways);
    if (SND_ON) mgs_audio_close();
    if (!headless) mgs_input_close(&in);
    mgs_gl_flipstats(); mgs_gl_close(&g);
    return 0;
}
