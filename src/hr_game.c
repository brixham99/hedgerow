/* hr_game.c - Hedgerow's night: a hedgehog, four gardens, supper, a fox, and a nest before dawn. */

#define GOAL 24
#define NIGHT_LEN 900.0f

typedef struct { vec3 a, b; float life, max; int kind; } wisp_src;
enum { PH_PLAY, PH_NEST, PH_END, PH_FREE };
enum { FX_PATROL, FX_NOTICE, FX_STALK, FX_INSPECT, FX_RETREAT, FX_LEAP };

static struct {
    float t, night, dawn;
    vec3 pos; float y, yaw, speed, vx, vz, step;
    float curl; int curling;
    float sniff, sniffcd, nibble; int nib_target; float look;
    float stamina; int dashing;
    float squeeze; int gap;
    float daze, wet, wetcd;
    int supper, eaten_total; unsigned seen; int garden, highways;
    float camyaw, campitch, camdist, camidle; vec3 cam, look_at; int cam_init;
    struct { vec3 pos; float yaw, speed, step, timer, head_down, tail, alert, eyeshine, crouch, cooldown; int state, wp; vec3 lf, lt; float lu, ldur; int noticed_curled; } fox;
    float flood, flood_arm; float sprink;
    float nest; int phase; float end_t;
    char msg[128], sub[128]; float msg_t, msg_dur;
    char prompt[96];
    float title;
    int demo; float demo_sniff, demo_stuck, demo_rand; float demo_lastd; vec3 demo_dir;
    float shake; int scene; int frozen; float scy, scp, scd;
    wisp_src wisp[8]; int nwisp;
    /* events for the sound engine, consumed each frame */
    int ev_step, ev_eat, ev_sniff, ev_curl, ev_uncurl, ev_disc, ev_garden, ev_fox_alert, ev_fox_yelp, ev_splash, ev_flood, ev_nest, ev_done, ev_bump, ev_fox_land;
    int eat_type;
} G;

static void msg(const char *a, const char *b, float dur) {
    snprintf(G.msg, sizeof G.msg, "%s", a ? a : ""); snprintf(G.sub, sizeof G.sub, "%s", b ? b : ""); G.msg_t = 0; G.msg_dur = dur;
}

static void spawn_morsels(void) {
    nmo = 0;
    for (int i = 0; i < nspot; i++) {
        morsel *o = &MO[nmo++];
        o->x = o->hx = SPOTS[i].x; o->z = o->hz = SPOTS[i].z; o->type = SPOTS[i].type;
        o->yaw = frand() * TAU; o->phase = frand() * 10; o->alive = 1; o->glow = 0; o->garden = garden_at(o->x, o->z);
    }
}

static void game_init(void) {
    memset(&G, 0, sizeof G);
    G.pos = v3(START_X, 0, START_Z); G.yaw = PI; G.y = ground_h(G.pos.x, G.pos.z);
    G.stamina = 1; G.camyaw = PI; G.campitch = 0.32f; G.camdist = 1.05f;
    G.garden = garden_at(G.pos.x, G.pos.z); G.seen = 1u << G.garden;
    G.fox.pos = v3(FOXWP[0].x, 0, FOXWP[0].z); G.fox.wp = 1; G.fox.state = FX_PATROL; G.fox.cooldown = 25;
    G.title = 0; G.nib_target = -1;
    spawn_morsels();
}

/* ---------------------------------------------------------------- collision */
static void collide(vec3 *p, float r) {
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < nab; i++) {
            aabb *b = &AB[i]; if (b->top <= 0) continue;
            float cx = clampf(p->x, b->x0, b->x1), cz = clampf(p->z, b->z0, b->z1);
            float dx = p->x - cx, dz = p->z - cz, d2 = dx * dx + dz * dz;
            if (d2 < r * r) {
                if (d2 < 1e-8f) {     /* inside: push out the shortest way */
                    float l = p->x - b->x0, rr = b->x1 - p->x, u = p->z - b->z0, dn = b->z1 - p->z, m = fminf(fminf(l, rr), fminf(u, dn));
                    if (m == l) p->x = b->x0 - r; else if (m == rr) p->x = b->x1 + r; else if (m == u) p->z = b->z0 - r; else p->z = b->z1 + r;
                } else { float d = sqrtf(d2); p->x = cx + dx / d * r; p->z = cz + dz / d * r; }
            }
        }
        for (int i = 0; i < nci; i++) {
            float dx = p->x - CI[i].x, dz = p->z - CI[i].z, d2 = dx * dx + dz * dz, rr = r + CI[i].r;
            if (d2 < rr * rr && d2 > 1e-8f) { float d = sqrtf(d2); p->x = CI[i].x + dx / d * rr; p->z = CI[i].z + dz / d * rr; }
        }
    }
}
/* camera may not pass through solid things; tunnels (top < 0) only block above their opening */
static int cam_blocked(vec3 p) {
    if (p.y < ground_h(p.x, p.z) + 0.03f) return 1;
    for (int i = 0; i < nab; i++) {
        aabb *b = &AB[i]; if (!b->cam) continue;
        if (p.x < b->x0 - 0.06f || p.x > b->x1 + 0.06f || p.z < b->z0 - 0.06f || p.z > b->z1 + 0.06f) continue;
        if (b->top > 0) { if (p.y < b->top + 0.15f) return 1; }
        else if (p.y > 0.26f && p.y < -b->top + 0.15f) return 1;
    }
    /* round props (hog house, water butt, pots, tree trunks...): the camera used to pass straight into them.
       Pond circles (r >= 0.9) are skipped: the camera may look across the water. */
    for (int i = 0; i < nci; i++) {
        if (CI[i].r >= 0.9f) continue;
        float top = CI[i].r >= 0.17f ? 3.0f : 0.8f;          /* trees/hog house/butt vs pots, cans, posts */
        float dx = p.x - CI[i].x, dz = p.z - CI[i].z, rr = CI[i].r + 0.06f;
        if (p.y < top && dx * dx + dz * dz < rr * rr) return 1;
    }
    return 0;
}

static int nearest_morsel(vec3 p, float maxd, int same_garden) {
    int best = -1; float bd = maxd * maxd;
    for (int i = 0; i < nmo; i++) {
        if (!MO[i].alive) continue;
        if (same_garden >= 0 && MO[i].garden != same_garden) continue;
        float dx = MO[i].x - p.x, dz = MO[i].z - p.z, d2 = dx * dx + dz * dz;
        if (d2 < bd) { bd = d2; best = i; }
    }
    return best;
}

static void add_wisp(vec3 a, vec3 b, int kind) {
    if (G.nwisp >= 8) return;
    G.wisp[G.nwisp++] = (wisp_src){ a, b, 3.2f, 3.2f, kind };
}
static void do_sniff(void) {
    G.sniff = 3.2f; G.sniffcd = 1.6f; G.ev_sniff = 1; G.nwisp = 0;
    vec3 sn = v3(G.pos.x + sinf(G.yaw) * 0.15f, G.y + 0.05f, G.pos.z + cosf(G.yaw) * 0.15f);
    /* three nearest morsels */
    int used[3] = { -1, -1, -1 };
    for (int k = 0; k < 3; k++) {
        int best = -1; float bd = 20 * 20;
        for (int i = 0; i < nmo; i++) {
            if (!MO[i].alive || i == used[0] || i == used[1]) continue;
            float dx = MO[i].x - G.pos.x, dz = MO[i].z - G.pos.z, d2 = dx * dx + dz * dz;
            if (d2 < bd) { bd = d2; best = i; }
        }
        if (best < 0) break;
        used[k] = best; add_wisp(sn, v3(MO[best].x, ground_h(MO[best].x, MO[best].z) + 0.03f, MO[best].z), 0);
    }
    /* nearest undiscovered highway */
    int bh = -1; float bd = 1e9f;
    for (int i = 0; i < nhw; i++) {
        if (HW[i].found) continue;
        float dx = HW[i].x - G.pos.x, dz = HW[i].z - G.pos.z, d2 = dx * dx + dz * dz;
        if (d2 < bd) { bd = d2; bh = i; }
    }
    if (bh >= 0) add_wisp(sn, v3(HW[bh].x, 0.1f, HW[bh].z), 1);
    if (G.supper >= GOAL && G.phase == PH_PLAY) add_wisp(sn, v3(NEST_X, 0.1f, NEST_Z), 2);
}

/* ---------------------------------------------------------------- the fox */
static float hog_noise(void) {       /* how noticeable the hedgehog is */
    if (G.curl > 0.6f) return 0;
    return G.speed > 1.2f ? 6.5f : G.speed > 0.2f ? 4.2f : 2.0f;
}
static void fox_update(float dt) {
    typeof(G.fox) *f = &G.fox;
    float dx = G.pos.x - f->pos.x, dz = G.pos.z - f->pos.z, dist = sqrtf(dx * dx + dz * dz);
    int fg = garden_at(f->pos.x, f->pos.z), hg = garden_at(G.pos.x, G.pos.z);
    f->cooldown -= dt;
    float target_speed = 0; vec3 goal = f->pos;
    f->alert = fmaxf(0, f->alert - dt * 0.5f);
    switch (f->state) {
    case FX_PATROL: {
        waypoint w = FOXWP[f->wp];
        goal = v3(w.x, 0, w.z); target_speed = 0.85f;
        float gx = w.x - f->pos.x, gz = w.z - f->pos.z, gd = sqrtf(gx * gx + gz * gz);
        if (w.leap && gd < 2.2f + 0.9f && gd > 0.5f) {
            /* find the boundary crossing and leap it */
            f->state = FX_LEAP; f->lf = f->pos; f->lt = v3(w.x, 0, w.z); f->lu = 0; f->ldur = 1.1f;
            break;
        }
        if (gd < 0.4f) f->wp = (f->wp + 1) % nfoxwp;
        if (f->cooldown <= 0 && fg == hg && fg >= 0 && G.phase != PH_END) {
            float n = hog_noise();
            if (G.flood > 0 && (fg == G_COTTAGE || fg == G_VEG) && hg == G_COTTAGE) n = 20;
            if (dist < n) { f->state = FX_NOTICE; f->timer = 0.9f; G.ev_fox_alert = 1; f->alert = 1;
                            msg("A fox!", "Curl up - press B - and let your spines do the talking", 4); }
        }
        break; }
    case FX_LEAP: {
        f->lu += dt / f->ldur;
        float u = clampf(f->lu, 0, 1);
        f->pos = v3_lerp(f->lf, f->lt, u);
        f->pos.y = sinf(u * PI) * 2.7f;
        f->crouch = u < 0.15f ? (0.15f - u) * 5 : 0;
        f->yaw = atan2f(f->lt.x - f->lf.x, f->lt.z - f->lf.z);
        f->speed = 1.2f; f->step += dt * 6;
        if (f->lu >= 1) { f->pos.y = 0; f->state = FX_PATROL; f->wp = (f->wp + 1) % nfoxwp; G.ev_fox_land = 1; }
        return; }
    case FX_NOTICE:
        f->timer -= dt; f->speed *= 0.85f; f->alert = 1;
        f->yaw += (atan2f(dx, dz) - f->yaw) * 0; { float ty = atan2f(dx, dz), d = ty - f->yaw; while (d > PI) d -= TAU; while (d < -PI) d += TAU; f->yaw += d * fminf(1, dt * 6); }
        if (f->timer <= 0) f->state = FX_STALK;
        goal = f->pos; target_speed = 0;
        break;
    case FX_STALK:
        goal = G.pos; target_speed = dist > 1.5f ? 2.3f : 1.0f;
        if (hg != fg || G.phase == PH_END) { f->state = FX_PATROL; f->cooldown = 8; break; }
        if (dist < 0.42f) { f->state = FX_INSPECT; f->timer = 1.7f; f->noticed_curled = G.curl > 0.6f; }
        break;
    case FX_INSPECT:
        f->timer -= dt; target_speed = 0; f->head_down = fminf(1, f->head_down + dt * 3);
        { float ty = atan2f(dx, dz), d = ty - f->yaw; while (d > PI) d -= TAU; while (d < -PI) d += TAU; f->yaw += d * fminf(1, dt * 5); }
        if (f->timer < 0.8f && f->timer + dt >= 0.8f) {
            if (G.curl > 0.6f) { G.ev_fox_yelp = 1; msg("Prickly!", "The fox got a nose full of spines", 3); f->alert = 1; }
            else {
                G.ev_bump = 1; G.daze = 2.0f; G.shake = 0.6f;
                int lost = G.supper >= 1 ? 1 : 0; G.supper -= lost;
                /* the morsel isn't gone forever: it turns up somewhere else */
                for (int i = 0; i < nmo && lost; i++) if (!MO[i].alive) { MO[i].alive = 1; lost = 0; }
                G.vx += dx / (dist + 1e-3f) * 1.2f; G.vz += dz / (dist + 1e-3f) * 1.2f;
                msg("Bowled over!", "The fox snatched a morsel. Curl up next time", 3.5f);
            }
        }
        if (f->timer <= 0) { f->state = FX_RETREAT; f->timer = 3.0f; f->cooldown = 14; }
        break;
    case FX_RETREAT:
        f->timer -= dt; f->head_down = fmaxf(0, f->head_down - dt * 3);
        goal = v3(f->pos.x - dx * 3, 0, f->pos.z - dz * 3); target_speed = 2.0f;
        if (f->timer <= 0) f->state = FX_PATROL;
        break;
    }
    if (f->state != FX_INSPECT) f->head_down = fmaxf(0, f->head_down - dt * 2);
    if (f->state == FX_PATROL) f->head_down = 0.35f + 0.25f * sinf(G.t * 0.7f);
    /* steer */
    float gx = goal.x - f->pos.x, gz = goal.z - f->pos.z, gd = sqrtf(gx * gx + gz * gz);
    if (gd > 0.05f && target_speed > 0) {
        float ty = atan2f(gx, gz), d = ty - f->yaw; while (d > PI) d -= TAU; while (d < -PI) d += TAU;
        f->yaw += d * fminf(1, dt * 4);
    }
    f->speed += (target_speed - f->speed) * fminf(1, dt * 3);
    vec3 np = v3(f->pos.x + sinf(f->yaw) * f->speed * dt, 0, f->pos.z + cosf(f->yaw) * f->speed * dt);
    if (f->state == FX_STALK || f->state == FX_RETREAT) {
        /* keep inside its garden while hunting */
        int g2 = garden_at(np.x, np.z); if (g2 != fg) np = f->pos;
    }
    for (int i = 0; i < nci; i++) {      /* skirt round the pond and pots */
        float ddx = np.x - CI[i].x, ddz = np.z - CI[i].z, d2 = ddx * ddx + ddz * ddz, rr = CI[i].r + 0.15f;
        if (d2 < rr * rr && d2 > 1e-6f) { float d = sqrtf(d2); np.x = CI[i].x + ddx / d * rr; np.z = CI[i].z + ddz / d * rr; }
    }
    np.y = ground_h(np.x, np.z); f->pos = np;
    f->step += dt * (2 + f->speed * 6.5f);
    f->tail = sinf(G.t * 1.3f) * 0.4f;
    /* eyeshine when the fox faces the camera */
    vec3 tc = v3_norm(v3_sub(G.cam, f->pos));
    float facing = sinf(f->yaw) * tc.x + cosf(f->yaw) * tc.z;
    f->eyeshine = clampf((facing - 0.6f) * 2.5f, 0, 1) * (1 - f->head_down);
}

/* ---------------------------------------------------------------- per-tick update */
static void game_update(const mgs_input *in, float dt) {
    G.t += dt; G.msg_t += dt; G.title += dt;
    if (G.frozen) { G.t -= dt * 0; }
    G.night = fminf(1.2f, G.night + dt / NIGHT_LEN);
    float dawn_target = G.phase >= PH_END ? 0.35f : G.night > 1 ? (G.night - 1) * 4 : 0;
    G.dawn += (clampf(dawn_target, 0, 0.6f) - G.dawn) * fminf(1, dt * 0.2f);
    if (G.night >= 1 && G.night - dt / NIGHT_LEN < 1 && G.phase == PH_PLAY) msg("The sky is paling", "Dawn is coming - find the log pile in the orchard", 5);

    /* ---------- input (or the demo autopilot) ---------- */
    float lx = in->lx, ly = in->ly, rx = in->rx, ry = in->ry;
    int curl_h = (in->held & MGS_B) || in->lt > 0.4f, dash_h = (in->held & MGS_RB) || in->rt > 0.4f;
    int sniff_p = (in->pressed & (MGS_X | MGS_Y)) != 0, eat_p = (in->pressed & MGS_A) != 0, eat_h = (in->held & MGS_A) != 0;
    G.demo = !in->pad_connected && !in->kbd_connected;
    if (G.scene) { lx = ly = rx = ry = 0; curl_h = G.scene == 5; dash_h = 0; sniff_p = 0; eat_p = 0; eat_h = 0; }
    else if (G.demo) {
        /* attract mode: hunt the nearest morsel in this garden, else head for a highway */
        vec3 tgt = G.pos;
        int m = nearest_morsel(G.pos, 40, G.garden);
        if (G.phase == PH_PLAY && G.supper >= GOAL) tgt = v3(NEST_X, 0, NEST_Z);
        else if (m >= 0) tgt = v3(MO[m].x, 0, MO[m].z);
        else {
            static const int nextg[4] = { 1, 3, 0, 2 };   /* cottage->veg->orchard->pond->cottage */
            int want = nextg[G.garden < 0 ? 0 : G.garden];
            for (int i = 0; i < nhw; i++) if ((HW[i].a == G.garden && HW[i].b == want) || (HW[i].b == G.garden && HW[i].a == want)) {
                float side = (HW[i].nx ? (G.pos.x - HW[i].x) : (G.pos.z - HW[i].z)) > 0 ? 1 : -1;
                float dn = HW[i].nx ? fabsf(G.pos.x - HW[i].x) : fabsf(G.pos.z - HW[i].z);
                float dtn = HW[i].nx ? fabsf(G.pos.z - HW[i].z) : fabsf(G.pos.x - HW[i].x);
                if (dtn < 0.12f || dn < HW[i].depth * 0.5f + 0.1f) tgt = v3(HW[i].x - HW[i].nx * side * 2, 0, HW[i].z - HW[i].nz * side * 2);   /* line up, then push through */
                else tgt = v3(HW[i].x + HW[i].nx * side * (HW[i].depth * 0.5f + 0.6f), 0, HW[i].z + HW[i].nz * side * (HW[i].depth * 0.5f + 0.6f));
            }
        }
        float tx = tgt.x - G.pos.x, tz = tgt.z - G.pos.z, td = sqrtf(tx * tx + tz * tz);
        G.demo_stuck += dt;
        if (G.demo_stuck > 2.5f) { if (G.demo_lastd - td < 0.3f) { G.demo_rand = 1.2f; G.demo_dir = v3n(frr(-1, 1), 0, frr(-1, 1)); } G.demo_lastd = td; G.demo_stuck = 0; }
        vec3 wdir = td > 1e-3f ? v3(tx / td, 0, tz / td) : v3(0, 0, 0);
        if (G.gap >= 0) G.demo_rand = 0;   /* QA: in a highway the random unstick nudge made the demo reverse out of the narrow fence hole and dither for ~8 s */
        if (G.demo_rand > 0) { G.demo_rand -= dt; wdir = G.demo_dir; }
        /* convert world direction into stick space relative to the camera */
        float cy = G.camyaw; vec3 f = v3(sinf(cy), 0, cosf(cy)), r = v3(-cosf(cy), 0, sinf(cy));
        float sc = td < 0.25f && m >= 0 ? 0.0f : 0.8f;
        ly = v3_dot(wdir, f) * sc; lx = v3_dot(wdir, r) * sc;
        if (m >= 0 && td < 0.3f) eat_p = 1;
        if (G.phase == PH_NEST || (G.supper >= GOAL && td < 0.8f)) eat_h = 1;
        G.demo_sniff -= dt; if (G.demo_sniff <= 0) { sniff_p = 1; G.demo_sniff = 14; }
        curl_h = (G.fox.state == FX_STALK || G.fox.state == FX_INSPECT) && G.fox.state != FX_PATROL && sqrtf((G.fox.pos.x - G.pos.x) * (G.fox.pos.x - G.pos.x) + (G.fox.pos.z - G.pos.z) * (G.fox.pos.z - G.pos.z)) < 2.0f;
        dash_h = td > 6 && G.fox.state == FX_PATROL;
        rx = 0; ry = 0;
    }
    if (G.phase == PH_END) { lx = ly = 0; curl_h = 1; dash_h = 0; sniff_p = 0; }

    /* ---------- curl ---------- */
    int was = G.curling;
    G.curling = curl_h && G.daze <= 0;
    if (G.curling && !was) G.ev_curl = 1;
    if (!G.curling && was) G.ev_uncurl = 1;
    G.curl += ((G.curling ? 1.0f : 0.0f) - G.curl) * fminf(1, dt * (G.curling ? 9.0f : 4.0f));

    /* ---------- sniff ---------- */
    G.sniff = fmaxf(0, G.sniff - dt); G.sniffcd -= dt;
    if (sniff_p && G.sniffcd <= 0 && G.curl < 0.3f) do_sniff();
    for (int i = 0; i < G.nwisp; i++) { G.wisp[i].life -= dt; G.wisp[i].a = v3(G.pos.x + sinf(G.yaw) * 0.15f, G.y + 0.05f, G.pos.z + cosf(G.yaw) * 0.15f); }
    while (G.nwisp > 0 && G.wisp[G.nwisp - 1].life <= 0) G.nwisp--;

    /* ---------- movement ---------- */
    float cy = G.camyaw;
    vec3 fwd = v3(sinf(cy), 0, cosf(cy)), right = v3(-cosf(cy), 0, sinf(cy));
    float mag = sqrtf(lx * lx + ly * ly); if (mag < 0.18f) { lx = ly = 0; mag = 0; } if (mag > 1) { lx /= mag; ly /= mag; mag = 1; }
    vec3 want = v3_add(v3_scale(fwd, ly), v3_scale(right, lx));
    float maxs = 0.85f;
    G.dashing = dash_h && G.stamina > 0.05f && mag > 0.3f;
    if (G.dashing) { maxs = 2.0f; G.stamina = fmaxf(0, G.stamina - dt * 0.28f); } else G.stamina = fminf(1, G.stamina + dt * 0.18f);
    if (G.wet > 0) maxs *= 0.65f;
    if (G.squeeze > 0.3f) maxs *= 0.5f;
    if (G.curl > 0.3f || G.nibble > 0 || G.daze > 0) maxs = 0;
    float k = fminf(1, dt * (maxs > 1 ? 6.0f : 9.0f));
    G.vx += (want.x * maxs - G.vx) * k; G.vz += (want.z * maxs - G.vz) * k;
    if (G.daze > 0) { G.daze -= dt; G.vx *= 0.94f; G.vz *= 0.94f; }
    G.speed = sqrtf(G.vx * G.vx + G.vz * G.vz);
    if (G.speed > 0.05f && G.curl < 0.3f) {
        float ty = atan2f(G.vx, G.vz), d = ty - G.yaw; while (d > PI) d -= TAU; while (d < -PI) d += TAU;
        G.yaw += d * fminf(1, dt * 10);
    }
    vec3 np = v3(G.pos.x + G.vx * dt, 0, G.pos.z + G.vz * dt);
    /* hedgehog highways: squeeze & discovery */
    G.gap = -1; float sq = 0;
    for (int i = 0; i < nhw; i++) {
        highway *h = &HW[i];
        float dn = h->nx ? np.x - h->x : np.z - h->z, dtg = h->nx ? np.z - h->z : np.x - h->x;
        if (fabsf(dtg) < h->w * 0.5f + 0.05f && fabsf(dn) < h->depth * 0.5f + 0.25f) {
            G.gap = i; sq = 1 - clampf((fabsf(dn) - h->depth * 0.5f) / 0.25f, 0, 1);
            /* gently centre the hedgehog in the opening */
            float pull = -dtg * fminf(1, dt * 6);
            if (h->nx) np.z += pull; else np.x += pull;
            if (!h->found && fabsf(dn) < h->depth * 0.5f) {
                h->found = 1; G.highways++; G.ev_disc = 1;
                char b[128]; snprintf(b, sizeof b, "You found %s  (%d of %d)", h->name, G.highways, nhw);
                msg("Hedgehog highway", b, 4);
            }
        }
    }
    G.squeeze += (sq - G.squeeze) * fminf(1, dt * 8);
    collide(&np, 0.1f);
    G.pos = np; G.y = ground_h(G.pos.x, G.pos.z);
    G.step += G.speed * dt * (PI / 0.075f);
    { static float last; float ph = floorf(G.step / PI); if (ph != last && G.speed > 0.1f) G.ev_step = 1; last = ph; }
    G.look = sinf(G.t * 0.7f) * 0.4f * (G.speed < 0.1f) * (1 - G.curl) + (G.sniff > 0 ? sinf(G.t * 3.1f) * 0.5f : 0);

    /* ---------- gardens ---------- */
    int g = garden_at(G.pos.x, G.pos.z);
    if (g >= 0 && g != G.garden) {
        G.garden = g;
        if (!(G.seen & (1u << g))) { G.seen |= 1u << g; G.ev_garden = 1; msg(GARDEN_NAME[g], g == G_ORCHARD ? "Windfalls in the long grass... and a log pile" : g == G_POND ? "Snails love the damp ferns" : g == G_VEG ? "Slugs on the lettuces" : "", 4); }
    }

    /* ---------- eating ---------- */
    if (G.nibble > 0) {
        float before = G.nibble; G.nibble -= dt;
        if (before > 0.35f && G.nibble <= 0.35f && G.nib_target >= 0 && MO[G.nib_target].alive) {
            MO[G.nib_target].alive = 0; G.supper++; G.eaten_total++; G.ev_eat = 1; G.eat_type = MO[G.nib_target].type;
            if (G.supper == GOAL && G.phase == PH_PLAY) msg("Supper's done!", "Now find the log pile in the Wild Orchard and make a nest", 6);
        }
        if (G.nibble <= 0) G.nib_target = -1;
    } else if (G.curl < 0.2f) {
        vec3 sn = v3(G.pos.x + sinf(G.yaw) * 0.14f, 0, G.pos.z + cosf(G.yaw) * 0.14f);
        int m = nearest_morsel(sn, eat_p ? 0.26f : 0.1f, -1);
        if (m >= 0) { G.nibble = 0.75f; G.nib_target = m; G.vx *= 0.2f; G.vz *= 0.2f;
                      float ty = atan2f(MO[m].x - G.pos.x, MO[m].z - G.pos.z); G.yaw = ty; }
    }
    /* morsels potter about; the sniffed ones glow */
    for (int i = 0; i < nmo; i++) {
        morsel *o = &MO[i]; if (!o->alive) continue;
        float glow = 0;
        for (int w = 0; w < G.nwisp; w++) if (G.wisp[w].kind == 0 && fabsf(G.wisp[w].b.x - o->x) < 0.01f && fabsf(G.wisp[w].b.z - o->z) < 0.01f) glow = 1;
        o->glow += (glow * clampf(G.sniff, 0, 1) - o->glow) * fminf(1, dt * 3);
        if (o->type == MO_BEETLE || o->type == MO_SLUG || o->type == MO_SNAIL) {
            float sp = o->type == MO_BEETLE ? 0.035f : 0.008f;
            o->yaw += sinf(G.t * 0.5f + o->phase) * dt * 1.5f;
            float nx = o->x + sinf(o->yaw) * sp * dt, nz = o->z + cosf(o->yaw) * sp * dt;
            if ((nx - o->hx) * (nx - o->hx) + (nz - o->hz) * (nz - o->hz) > 0.4f * 0.4f) o->yaw += PI * dt * 2; else { o->x = nx; o->z = nz; }
        }
    }

    /* ---------- hazards: floodlight and sprinkler ---------- */
    G.flood = fmaxf(0, G.flood - dt);
    if (g == G_COTTAGE && G.pos.z < 7.5f && G.speed > 0.25f && G.curl < 0.5f) { G.flood_arm += dt; if (G.flood_arm > 0.35f && G.flood <= 0) { G.flood = 9; G.ev_flood = 1; msg("Click!", "The security light caught you - keep still or curl up", 3); } }
    else G.flood_arm = fmaxf(0, G.flood_arm - dt);
    if (G.flood > 0 && G.speed > 0.25f && G.curl < 0.5f && g == G_COTTAGE && G.pos.z < 7.5f) G.flood = fmaxf(G.flood, 6);
    G.sprink = sinf(G.t * 0.55f) * 1.35f;
    G.wet = fmaxf(0, G.wet - dt); G.wetcd -= dt;
    {
        float sx = G.pos.x - SPRINKLER.x, sz = G.pos.z - SPRINKLER.z, sd = sqrtf(sx * sx + sz * sz);
        float ja = G.sprink, jx = sinf(ja), jz = cosf(ja);
        if (sd < 3.8f && sd > 0.15f) {
            float c = (sx * jx + sz * jz) / sd;
            if (c > 0.985f && G.curl < 0.6f) {
                if (G.wetcd <= 0) { G.ev_splash = 1; G.wetcd = 1.2f; if (G.wet <= 0) msg("Soaked!", "Curl up and let the sprinkler roll off your spines", 3); }
                G.wet = 4; G.vx += sx / sd * 1.0f; G.vz += sz / sd * 1.0f;
            }
        }
    }

    /* ---------- the fox ---------- */
    if (!G.scene || G.scene == 5) fox_update(dt);

    /* ---------- the nest and the end of the night ---------- */
    G.prompt[0] = 0;
    float ndx = NEST_X - G.pos.x, ndz = NEST_Z - G.pos.z, nd = sqrtf(ndx * ndx + ndz * ndz);
    if (G.phase == PH_PLAY || G.phase == PH_NEST) {
        if (G.supper >= GOAL && nd < 0.9f) {
            snprintf(G.prompt, sizeof G.prompt, "Hold A to gather leaves for a nest");
            if (eat_h && G.curl < 0.3f) { G.phase = PH_NEST; float b = G.nest; G.nest = fminf(1, G.nest + dt / 3.5f); if (floorf(b * 8) != floorf(G.nest * 8)) G.ev_nest = 1; G.nibble = 0; }
            if (G.nest >= 1) { G.phase = PH_END; G.end_t = 0; G.ev_done = 1; msg("Snug as a hedgehog", "Goodnight, little one", 7); }
        } else if (G.supper < GOAL && nd < 1.2f && G.phase == PH_PLAY) snprintf(G.prompt, sizeof G.prompt, "A fine spot for a nest... once you've had your supper");
    }
    if (G.phase == PH_END) {
        G.end_t += dt;
        G.pos.x += (NEST_X - G.pos.x) * fminf(1, dt * 2); G.pos.z += (NEST_Z - G.pos.z) * fminf(1, dt * 2);
        if (G.end_t > 14) { G.phase = PH_FREE; G.night = 0.6f; msg("Free roam", "The night is yours - wander the gardens as you like", 5); }
    }
    G.shake = fmaxf(0, G.shake - dt);

    /* ---------- camera ---------- */
    float rmag = sqrtf(rx * rx + ry * ry);
    if (rmag > 0.15f) { G.camyaw -= rx * 2.6f * dt; G.campitch = clampf(G.campitch - ry * 1.5f * dt, -0.05f, 1.2f); G.camidle = 0; }
    else G.camidle += dt;
    if (G.camidle > 1.0f && G.speed > 0.15f) {
        float d = G.yaw - G.camyaw; while (d > PI) d -= TAU; while (d < -PI) d += TAU;
        G.camyaw += d * fminf(1, dt * 1.6f * clampf(G.speed, 0.3f, 1.5f));
    }
    float dist = 1.05f + 0.25f * G.dashing - 0.2f * G.curl - 0.3f * G.squeeze;
    if (G.scene) { G.camyaw = G.scy; G.campitch = G.scp; dist = G.scd; G.camdist = dist; }
    G.camdist += (dist - G.camdist) * fminf(1, dt * 3);
    vec3 look = v3(G.pos.x + sinf(G.yaw) * 0.08f, G.y + 0.12f - 0.03f * G.curl, G.pos.z + cosf(G.yaw) * 0.08f);
    float pitch = G.campitch + 0.15f * G.squeeze;
    vec3 dir = v3(sinf(G.camyaw) * cosf(pitch), -sinf(pitch), cosf(G.camyaw) * cosf(pitch));
    vec3 want_cam = v3_sub(look, v3_scale(dir, G.camdist));
    /* pull in in front of hedges and walls */
    vec3 c = look;
    for (int i = 1; i <= 24; i++) {
        vec3 p = v3_sub(look, v3_scale(dir, G.camdist * i / 24.0f));
        if (cam_blocked(p)) break;
        c = p;
    }
    want_cam = c;
    if (G.phase == PH_END) {        /* craning up over the orchard as the night ends */
        float u = smoothstepf(1, 10, G.end_t);
        vec3 a = want_cam, b = v3(NEST_X - 3.5f, 2.6f, NEST_Z + 3.2f);
        want_cam = v3_lerp(a, b, u);
        look = v3_lerp(look, v3(NEST_X - 1.0f, 0.6f, NEST_Z), u);
    }
    if (!G.cam_init) { G.cam = want_cam; G.look_at = look; G.cam_init = 1; }
    float cs = fminf(1, dt * 9);
    G.cam = v3_lerp(G.cam, want_cam, cs); G.look_at = v3_lerp(G.look_at, look, fminf(1, dt * 12));
    /* the smoothed camera can swing through a corner or prop on its way to a clear target: keep it outside */
    if (!G.scene && cam_blocked(G.cam)) {
        vec3 d = v3_sub(want_cam, look); float L = v3_len(d);
        if (L > 1e-4f) for (int i = 0; i <= 24; i++) {
            vec3 p = v3_add(look, v3_scale(d, (float)i / 24.0f));
            if (cam_blocked(p)) break;
            G.cam = p;
        }
    }
    if (G.shake > 0) { G.cam.x += sinf(G.t * 61) * 0.02f * G.shake; G.cam.y += sinf(G.t * 53) * 0.015f * G.shake; }
}
