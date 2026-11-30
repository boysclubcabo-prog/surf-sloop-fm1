/* SPDX-License-Identifier: GPL-3.0-only */
/* FILTER SURFER, the hidden surf game: hold GLO + SAVE for 1 s. Your SLOOP music keeps playing and the game plays it:
 *   KNOB 1, or F3 (the lowest key) up / G3 (the lowest G) down, moves the surfer up and down the wave face, and the master DJ filter (G_FILT) with
 *   him: low in the trough the music closes into a low-pass (under water), up at the lip it opens into a high-pass.
 *   It starts slow and keeps speeding up, and the song's tempo rises with it (up to +40 %). Rocks and gold notes come
 *   in on the beat, more and more rocks. Hit a rock: a wipeout, the filter slams shut, one of three boards lost.
 *   F5 jumps straight up and down, anywhere (over a rock: +200; on the beat: +100). Hold A3 to tuck: faster, double
 *   points. Ride high in the pocket for a moment: BARREL! (an echo wash, triple points). A wipeout is a tape stop.
 *   Day turns to sunset then night as you go. The best score stays until the FM-1 is switched off. HOME quits; the filter and tempo go back as they were.
 * Cheap: the sky, the breaking wave, the rocks and the notes are drawn by code; the surfer is RLE (surf_data.h, ~5 KB);
 * one 240 x 124 band is redrawn per frame (20 frames/s), the score only when it changes. */
#include "surf_data.h"

#define S_FRAME_MS 50u
#define S_BAND_Y 30u                         /* the play band: rows 30 .. 153 */
#define S_BAND_H 124u
#define S_X 72                               /* the surfer's place: in the pocket, ahead of the curl */
#define S_NOBJ 6
enum { SK_UP = 0, SK_DOWN = 2, SK_TUCK = 4, SK_TRICK = 24 };      /* note keys: F3 (lowest), G3 (lowest G), A3, F5 */
#define S_KEY_STEP 26                        /* height a frame while F3 / G5 is held: the face in ~0.2 s */
#define S_KNOB_STEP 14                       /* height per KNOB 1 detent */
enum { SO_ROCK = 1, SO_NOTE = 2 };

static struct {
    int32_t h;                               /* height on the face: 0 the trough .. 100 the lip */
    int32_t air;                             /* height above the face in a trick */
    uint32_t air_t0, wipe_t0, score, scroll, spd16, sub, ride_ms, spawned;   /* spd16: px a frame x 16 */
    uint8_t lives, wiping, tuck, over, barrel;
    uint32_t ride_total, pocket_ms, barrel_t0; /* riding time (day -> night); in the pocket; the barrel's start */
    int8_t steering;                         /* turning: +1 up, -1 down, 0 riding straight */
    uint32_t pose_until;                     /* the turn's pose holds until (ms) */
    struct { int32_t x; int8_t h; uint8_t type; } o[S_NOBJ];
    uint32_t beat_at;                        /* the last beat (ms) */
    uint32_t say_until;
    const char *say;
} sf;

static uint32_t s_best;                     /* the record, until the FM-1 is switched off */
static int16_t s_base_bpm;                   /* the song's tempo when the game opened (it rises with the speed) */
#define S_SPD_START 64u                      /* 4 px a frame: a lively start */
#define S_SPD_MAX 176u                       /* 11 px a frame */
static uint32_t s_rng = 0x9E3779B9u;
static uint32_t s_rand(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
static uint32_t s_tri(uint32_t x, uint32_t p) { uint32_t m = x % p; return m < p / 2u ? m : p - m; }

/* ---- the scene, by code: a day sky with clouds, a flat sea to the horizon, and a big wave breaking from the left:
 * whitewater chasing the surfer, the curl's lip throwing over just behind him (a light tube under it, spray), the clean
 * face ahead sloping down into the shoulder. The wave keeps its shape (it travels with him); its texture scrolls. */
#define S_HORIZON 66                         /* band rows */
#define S_CURL 34                            /* the curl's x: whitewater to the left of it */
static uint32_t s_hash(uint32_t x, uint32_t y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static uint32_t s_cloud;                    /* the clouds' drift (pixels), slow and steady */
/* day -> sunset -> night as the run goes on: s_tod 0 (day) .. 256 (sunset) .. 512 (night); the colours below are
 * worked out once a frame (s_palette), the pixels only look them up */
static uint32_t s_tod;
enum { C_SKY_T, C_SKY_B, C_CLOUD_L, C_CLOUD_D, C_SEA, C_SEA_L, C_FACE_L, C_FACE_M, C_FACE_D, C_STREAK, C_FOAM,
       C_FOAM_M, C_FOAM_D, C_TUBE_D, C_TUBE_M, C_TUBE_L, C_SHALLOW, C_SHALLOW_L, C_NCOL };
static uint16_t S_COL[C_NCOL];
static const uint32_t S_DAY[C_NCOL] = {0x2270BE, 0x3084CC, 0x96C8EC, 0x70ACDE, 0x126884, 0x288CA0, 0x188CA0, 0x0E7088,
                                       0x08546C, 0x2EA0B0, 0xF6FCFF, 0xCCE8F6, 0x96CCE4, 0x1C7C90, 0x46B4C0, 0x86E0E0,
                                       0x1E96AA, 0x78C8D6};
static const uint32_t S_DUSK[C_NCOL] = {0x5A3C8C, 0xF8965A, 0xFABEC8, 0xDC8C96, 0x3A5478, 0x8C7090, 0x2C7A94, 0x1C5C7C,
                                        0x10405C, 0xE0A08C, 0xFFE8D8, 0xF0C0B0, 0xC0909C, 0x284E70, 0x5C8CA8, 0xF0B898,
                                        0x306E8C, 0xC09CA8};
static const uint32_t S_NIGHT[C_NCOL] = {0x080C24, 0x141C40, 0x3C4060, 0x2C3050, 0x0A1C30, 0x203C58, 0x0E3048, 0x0A2438,
                                         0x061828, 0x2A5070, 0xB8C8DC, 0x8494B0, 0x5A6888, 0x0C2A40, 0x1C4C68, 0x4C7C98,
                                         0x0C2C44, 0x40688C};
static uint32_t s_lerp(uint32_t a, uint32_t b, uint32_t t)                /* 0xRRGGBB, t 0 .. 256 */
{
    uint32_t r = ((a >> 16) * (256u - t) + (b >> 16) * t) >> 8, g = (((a >> 8) & 255u) * (256u - t) + ((b >> 8) & 255u) * t) >> 8,
             bl = ((a & 255u) * (256u - t) + (b & 255u) * t) >> 8;
    return r << 16 | g << 8 | bl;
}
static void s_palette(void)
{
    uint32_t k;
    for (k = 0; k < C_NCOL; k++) {
        uint32_t c = s_tod < 256u ? s_lerp(S_DAY[k], S_DUSK[k], s_tod) : s_lerp(S_DUSK[k], S_NIGHT[k], s_tod - 256u);
        S_COL[k] = RGB(c >> 16, (c >> 8) & 255u, c & 255u);
    }
}
static uint16_t sky_px(uint32_t x, uint32_t y)                            /* y: screen row */
{
    static const uint8_t CX[5] = {40, 104, 168, 210, 70}, CY[5] = {36, 30, 44, 62, 70}, CW[5] = {26, 18, 30, 20, 22};
    uint32_t k;
    if (s_tod > 300u) {                                                   /* night: the moon, then the stars */
        int32_t mx = (int32_t)x - 196, my = (int32_t)y - 46;
        if (mx * mx + my * my < 100)
            return (mx + 3) * (mx + 3) + (my - 2) * (my - 2) < 6 ? RGB(200, 200, 190) : RGB(240, 238, 220);
        if (s_tod > 360u && y < 90u && s_hash(x, y) % 211u == 0u)
            return RGB(230, 232, 255);
    }
    for (k = 0; k < 5u; k++) {                                            /* pixel clouds, stepped, drifting */
        int32_t dy = (int32_t)y - CY[k], dx = (int32_t)((x + s_cloud) % 300u) - CX[k];   /* (wraps round) */
        if (dy >= -3 && dy <= 2 && dx > -(int32_t)CW[k] + (dy < 0 ? -dy : dy) * 5 && dx < (int32_t)CW[k] - (dy < 0 ? -dy : dy) * 5)
            return dy < 0 ? S_COL[C_CLOUD_L] : S_COL[C_CLOUD_D];
    }
    return y < 50u ? S_COL[C_SKY_T] : S_COL[C_SKY_B];
}
#define S_CURL_Y 66                          /* the curl's centre (band rows) and size */
#define S_CURL_RX 20
#define S_CURL_RY 24
static int32_t crest_at(uint32_t x)                                       /* band row of the wave's top */
{
    int32_t t;
    if ((int32_t)x <= S_CURL)
        return 44;
    t = ((int32_t)x - S_CURL) * 256 / (240 - S_CURL);                     /* 0 .. 256: steep by the curl, then flat */
    return 44 + 42 * t * (512 - t) / (256 * 256);
}
static uint16_t water_px(uint32_t x, uint32_t yy, int32_t d)              /* the face, d rows under its top */
{
    if (yy < 110u && (yy % 3u) == 0u && ((x + sf.scroll * 2u + yy * 2u) % 37u) < 3u)
        return S_COL[C_STREAK];                                           /* streaks rushing along the face */
    return d < 10 ? S_COL[C_FACE_L] : d < 30 ? S_COL[C_FACE_M] : S_COL[C_FACE_D];
}
static uint16_t foam_px(uint32_t n)
{
    n &= 255u;
    return n < 140u ? S_COL[C_FOAM] : n < 205u ? S_COL[C_FOAM_M] : S_COL[C_FOAM_D];
}
/* a curling lip as a crescent: inside the outer circle (centre cx, cy, radius R) but outside the inner one (shifted
 * down and right by sh, radius r): the lip, thick where it throws over (top left), thin where it pours down; inside the
 * inner circle: the tube. Only the upper-left part (the opening faces down-right, onto the face). 2 lip, 1 tube, 0 out */
static int s_crescent(int32_t x, int32_t y, int32_t cx, int32_t cy, int32_t R, int32_t r, int32_t sh)
{
    int32_t dx = x - cx, dy = y - cy, ix = dx - sh, iy = dy - sh;
    if (dx * dx + dy * dy >= R * R || (dx > 0 && dy > 0) || dy > R / 3)
        return 0;
    return ix * ix + iy * iy < r * r ? 1 : 2;
}
static uint16_t wave_px(uint32_t x, uint32_t yy)
{
    int32_t c = crest_at(x), d = (int32_t)yy - c, dx = (int32_t)x - S_CURL, top;
    uint32_t n = s_hash(x + sf.scroll, yy);
    {   /* the curl: a crescent lip throwing over a tube (dark deep in, light toward its mouth) */
        int k = s_crescent((int32_t)x, (int32_t)yy, S_CURL + 4, S_CURL_Y - 4, 22, 17, 5);
        if (k == 2)
            return (n & 7u) < 2u ? S_COL[C_FOAM_M] : S_COL[C_FOAM];
        if (k == 1)
            return dx < -6 ? S_COL[C_TUBE_D] : dx < 4 ? S_COL[C_TUBE_M] : ((n & 15u) < 3u ? S_COL[C_FOAM_M] : S_COL[C_TUBE_L]);
    }
    if (dx < -8) {                                                        /* the whitewater, billowing */
        top = 46 + (int32_t)s_tri(x * 2u + sf.scroll / 3u, 28u) / 3 - (int32_t)((n >> 8) & 3u);
        if ((int32_t)yy >= top) {                                         /* thins out into the water below */
            if (yy > 88u && (n & 255u) < (yy - 88u) * 9u)
                return water_px(x, yy, (int32_t)yy - 44);
            return foam_px(n);
        }
        if ((int32_t)yy > top - 10 && (n & 255u) < (uint32_t)(30 - (top - (int32_t)yy) * 3))
            return S_COL[C_FOAM];                                         /* its spray */
    } else if (d >= 0) {
        if (d < 4)                                                        /* the lip along the face, white */
            return (n & 7u) < 2u ? S_COL[C_FOAM_M] : S_COL[C_FOAM];
        return water_px(x, yy, d);
    } else if (dx < 70 && d > -12 && (n & 255u) < (uint32_t)(40 - dx / 2 + d * 3)) {
        return S_COL[C_FOAM];                                             /* spray off the lip */
    }
    if (yy >= S_HORIZON)                                                  /* the flat sea behind */
        return ((x * 3u + yy * 17u + sf.scroll / 4u) % 29u) < 2u ? S_COL[C_SEA_L] : S_COL[C_SEA];
    return sky_px(x, S_BAND_Y + yy);
}

static int32_t feet_y(int32_t h) { return 120 - h * 54 / 100; }           /* band row of the board, at height h */

/* the surfer: frame fr at band (x, y) of the board's middle, 1.5x; spin, white, sinking handled by the caller */
static void s_sprite(uint32_t fr, int32_t x, int32_t y)
{
    const sfrm_t *f = &SFRM[fr];
    const uint8_t *r = SDATA + f->off;
    int32_t w = f->w, pos = 0, i, x0 = x + f->ox * SURF_K4 / 4, y0 = y + f->oy * SURF_K4 / 4;
    for (i = 0; i < f->len; i++) {
        int32_t run = (r[i] >> 4) + 1, col = r[i] & 15, p;
        if (col) {
            uint16_t v = swap16(SPAL[col]);
            for (p = pos; p < pos + run; p++) {
                int32_t sx = p % w, sy = p / w, xx, yy;
                for (yy = y0 + sy * SURF_K4 / 4; yy < y0 + (sy + 1) * SURF_K4 / 4; yy++)
                    for (xx = x0 + sx * SURF_K4 / 4; xx < x0 + (sx + 1) * SURF_K4 / 4; xx++)
                        if (xx >= 0 && xx < 240 && yy >= 0 && yy < (int32_t)S_BAND_H)
                            cv_px[yy * 240 + xx] = v;
            }
        }
        pos += run;
    }
}

static void s_dot(int32_t x, int32_t y, uint16_t c)
{
    if (x >= 0 && x < 240 && y >= 0 && y < (int32_t)S_BAND_H)
        cv_px[y * 240 + x] = swap16(c);
}

/* a rock (a dark lump with a light top) or a gold note, sitting on the face at height h */
static void s_object(int32_t x, int32_t h, uint32_t type)
{
    int32_t y = feet_y(h), dx, dy;
    if (x >= 0 && x < 240 && y < crest_at((uint32_t)x) + 8)
        y = crest_at((uint32_t)x) + 8;
    if (type == SO_ROCK) {
        for (dy = -10; dy <= 2; dy++)
            for (dx = -9; dx <= 9; dx++)
                if (dx * dx * 2 + dy * dy * 3 < 170)
                    s_dot(x + dx, y + dy, dy < -6 ? RGB(150, 150, 160) : dx < -3 ? RGB(60, 58, 70) : RGB(96, 94, 108));
        for (dx = -11; dx <= 11; dx += 2)
            s_dot(x + dx, y + 3, RGB(240, 250, 255));                     /* foam around it */
    } else {
        for (dy = -4; dy <= 0; dy++)                                      /* an eighth note: head, stem, flag */
            for (dx = -4; dx <= 1; dx++)
                if (dx * dx + dy * dy * 2 < 14)
                    s_dot(x + dx, y - 6 + dy, RGB(255, 210, 60));
        for (dy = -20; dy <= -6; dy++)
            s_dot(x + 1, y + dy, RGB(255, 210, 60));
        for (dx = 2; dx <= 5; dx++)
            s_dot(x + dx, y - 20 + dx, RGB(255, 210, 60));
    }
}

/* one frame of the band: the wave, the objects, the surfer (riding, tucking, spinning in the air, or wiping out) */
static void s_band(uint32_t now)
{
    s_cloud = now / 45u;                                                  /* ~22 px a second across the sky */
    uint32_t x, y, i, fr;
    int32_t fy = feet_y(sf.h) - sf.air;
    cv_begin(240, S_BAND_H, 0);
    for (y = 0; y < S_BAND_H; y++)
        for (x = 0; x < 240u; x++)
            cv_px[y * 240u + x] = swap16(wave_px(x, y));
    for (i = 0; i < S_NOBJ; i++)
        if (sf.o[i].type)
            s_object(sf.o[i].x, sf.o[i].h, sf.o[i].type);
    if (sf.barrel) {                                                      /* the tube round him (behind) */
        int32_t xx, yy, cx = S_X - 4, cy = fy - 26;
        for (yy = cy - 52; yy <= fy + 2; yy++)
            for (xx = S_CURL; xx <= S_X + 40; xx++)
                if (yy >= 0 && yy < (int32_t)S_BAND_H && s_crescent(xx, yy, cx, cy, 52, 44, 8) == 1)
                    cv_px[yy * 240 + xx] = swap16(xx < S_X - 24 ? S_COL[C_TUBE_D] : xx < S_X + 8 ? S_COL[C_TUBE_M]
                                                                                       : S_COL[C_TUBE_L]);
    }
    if (sf.wiping) {                                                      /* tumbling and sinking, spray around */
        uint32_t t = now - sf.wipe_t0, k;
        fr = SANIM[SA_SPIN].first + (t / 80u) % SANIM[SA_SPIN].n;
        if (t < 900u)
            s_sprite(fr, S_X, fy + (int32_t)(t / 25u));
        for (k = 0; k < 14u; k++) {
            int32_t a = (int32_t)(k * 37u % 23u) - 11, r = (int32_t)(t / 30u);
            s_dot(S_X + a * r / 6, fy - 10 - (int32_t)((k * 13u) % 9u) * r / 5 + r * r / 40, RGB(240, 250, 255));
        }
    } else {
        const sanim_t *a = &SANIM[sf.air ? SA_RIDE : sf.steering > 0 ? SA_UP : sf.steering < 0 ? SA_DOWN :
                                  sf.tuck ? SA_TUCK : SA_RIDE];       /* UP only going up, DOWN only going down */
        fr = a->first + (now / a->ms) % a->n;
        s_sprite(fr, S_X, fy);
    }
    if (sf.barrel) {                                                      /* the lip pouring over him (in front) */
        int32_t xx, yy, cx = S_X - 4, cy = fy - 26;
        for (yy = cy - 52; yy <= fy + 2; yy++)
            for (xx = S_CURL; xx <= S_X + 52; xx++)
                if (yy >= 0 && yy < (int32_t)S_BAND_H && xx < 240 && s_crescent(xx, yy, cx, cy, 52, 44, 8) == 2)
                    cv_px[yy * 240 + xx] = swap16((s_hash((uint32_t)xx + sf.scroll, (uint32_t)yy) & 7u) < 2u ? S_COL[C_FOAM_M]
                                                                                                      : S_COL[C_FOAM]);
    }
    cv_blit(0, S_BAND_Y);
}

/* the top bar: score, boards left, a message */
static void s_hud(void)
{
    char b[12];
    uint32_t v = sf.score, n = 0, i;
    cv_begin(240, 24, RGB(20, 16, 40));
    do {
        b[10 - n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v && n < 10u);
    b[11] = 0;
    cv_text(6, 4, &FONT_S, &b[11 - n], RGB(255, 210, 60));
    for (i = 0; i < 3u; i++) {                                            /* boards left */
        uint32_t x, y;
        for (y = 9; y < 13u; y++)
            for (x = 0; x < 14u; x++)
                cv_px[y * 240u + 186u + i * 18u + x] = swap16(i < sf.lives ? RGB(250, 200, 80) : RGB(60, 50, 70));
    }
    if (sf.say) {
        cv_text(120 - text_w(&FONT_S, sf.say) / 2, 4, &FONT_S, sf.say, RGB(240, 250, 255));
    } else {                                                              /* BEST, the record to beat */
        char t[16] = "BEST ";
        uint32_t m = s_best, k = 0;
        char d[11];
        do {
            d[k++] = (char)('0' + m % 10u);
            m /= 10u;
        } while (m && k < 10u);
        for (i = 0; i < k; i++)
            t[5 + i] = d[k - 1u - i];
        t[5 + k] = 0;
        cv_text(120 - text_w(&FONT_S, t) / 2, 4, &FONT_S, t, RGB(150, 170, 200));
    }
    cv_blit(0, 0);
}

static void s_static(void)
{
    uint32_t y, x;
    cv_begin(240, 6, 0);                                                  /* the sky above the band */
    for (y = 0; y < 6u; y++)
        for (x = 0; x < 240u; x++)
            cv_px[y * 240u + x] = swap16(sky_px(x, 24u + y));
    cv_blit(0, 24);
    cv_begin(240, 86, 0);                                                 /* the bottom of the face, foam, shallows */
    for (y = 0; y < 86u; y++)
        for (x = 0; x < 240u; x++) {
            uint32_t sy = 154u + y, n = s_hash(x, sy);
            uint16_t c = sy < 176u ? S_COL[C_FACE_D]
                         : sy < 184u ? ((n & 255u) < 170u ? S_COL[C_FOAM] : S_COL[C_FOAM_M])
                         : ((x + sy * 5u) % 23u) < 2u ? S_COL[C_SHALLOW_L] : S_COL[C_SHALLOW];
            cv_px[y * 240u + x] = swap16(c);
        }
    cv_blit(0, 154);
}

static void s_message(const char *a, const char *b)
{
    cv_begin(240, 40, S_COL[C_SHALLOW]);
    cv_text(120 - text_w(&FONT_L, a) / 2, 0, &FONT_L, a, RGB(255, 210, 60));
    if (b)
        cv_text(120 - text_w(&FONT_S, b) / 2, 26, &FONT_S, b, RGB(240, 250, 255));
    cv_blit(0, 192);
}

/* the filter follows the surfer: low on the face a low-pass, high a high-pass, open in between; shut in a wipeout */
static void s_filter(void)
{
    int32_t v = 0;
    if (sf.wiping)
        v = -64;
    else if (sf.h < 40)
        v = -(40 - sf.h) * 64 / 40;
    else if (sf.h > 70)
        v = (sf.h - 70) * 50 / 30;
    song.g[G_FILT] = (int16_t)(v < -64 ? -64 : v > 63 ? 63 : v);
}

static void s_say(const char *s, uint32_t now, uint32_t ms)
{
    sf.say = s;
    sf.say_until = now + ms;
}

/* one run: returns 0 to play again, -1 HOME */
static int s_run(void)
{
    uint32_t now = fm1_ms, last = 0, acc = 0, prev_beat = clk_beat, next_beat = now, hb = 1u << panel.btn[B_HOME];
    uint32_t shown_score = 0xFFFFFFFFu, shown_lives = 0xFFu;
    const char *shown_say = 0;
    memset(&sf, 0, sizeof sf);
    sf.h = 55;
    sf.lives = 3;
    sf.spd16 = S_SPD_START;
    song.g[G_BPM] = s_base_bpm;                                           /* a new run: the song's own tempo */
    punch.req = -1;
    s_tod = 0;
    s_palette();
    s_static();
    s_message("FILTER SURFER", "F3 UP  G3 DOWN  F5 JUMP");
    for (;;) {
        uint32_t keys = fm1_in.notes, nedge, ob, i, beat = 0;
        int32_t steer;
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        now = fm1_ms;
        acc |= fm1_input_edges(0);
        if (acc & hb)
            return -1;
        if (now - last < S_FRAME_MS)
            continue;
        last = now;
        ob = acc;
        acc = 0;
        nedge = fm1_input_note_edges();
        steer = panel_enc(EN_K1) * S_KNOB_STEP + (((keys >> SK_UP) & 1u) ? S_KEY_STEP : 0) - (((keys >> SK_DOWN) & 1u) ? S_KEY_STEP : 0);
        if (song.playing) {                                               /* the beat: the song's, or its BPM */
            if (clk_beat != prev_beat) {
                prev_beat = clk_beat;
                beat = 1;
            }
        } else if ((int32_t)(now - next_beat) >= 0) {
            next_beat = now + 60000u / (uint32_t)(song.g[G_BPM] ? song.g[G_BPM] : 120);
            beat = 1;
        }
        if (beat)
            sf.beat_at = now;
        if (sf.over) {                                                    /* game over: F5 again */
            if ((nedge >> SK_TRICK) & 1u || ob & (1u << panel.btn[B_PLAY]))
                return 0;
            s_band(now);
            continue;
        }
        sf.tuck = (uint8_t)((keys >> SK_TUCK) & 1u);
        {   /* the turn's pose, only while he really moves: UP going up, DOWN going down (a knob detent holds it
             * 150 ms, so it does not flicker); still at the top or bottom, or not steering: the ride */
            int8_t dir = (int8_t)(steer > 0 && sf.h < 100 ? 1 : steer < 0 && sf.h > 0 ? -1 : 0);
            if (dir) {
                sf.steering = dir;
                sf.pose_until = now + 150u;
            } else if (now >= sf.pose_until) {
                sf.steering = 0;
            }
        }
        if (!sf.wiping) {
            sf.h += steer;
            sf.h = sf.h < 0 ? 0 : sf.h > 100 ? 100 : sf.h;
            if ((nedge >> SK_TRICK) & 1u && !sf.air_t0) {                 /* F5: a straight jump, anywhere */
                int on_beat = now - sf.beat_at < 140u || (60000u / (uint32_t)(song.g[G_BPM] ? song.g[G_BPM] : 120)) -
                                                          (now - sf.beat_at) < 140u;
                sf.air_t0 = now;
                if (on_beat) {
                    sf.score += 100u;
                    s_say("BEAT JUMP +100", now, 700u);
                }
            }
        }
        if (sf.air_t0) {                                                  /* up and down, 650 ms, ~34 px */
            uint32_t t = now - sf.air_t0;
            sf.air = t < 650u ? (int32_t)(t * (650u - t) / 3100u) : 0;
            if (t >= 650u)
                sf.air_t0 = 0;
        }
        {   /* the speed: a slow start, then faster the longer you ride; the song's tempo rises with it */
            uint32_t px;
            if (!sf.wiping && (sf.ride_ms += S_FRAME_MS) >= 300u) {
                sf.ride_ms = 0;
                if (sf.spd16 < S_SPD_MAX && ++sf.spd16 % 32u == 0u)
                    s_say("FASTER!", now, 700u);
            }
            if (s_base_bpm > 0) {
                int32_t bpm = s_base_bpm + s_base_bpm * (int32_t)(sf.spd16 - S_SPD_START) * 40 /
                                               (100 * (int32_t)(S_SPD_MAX - S_SPD_START));
                song.g[G_BPM] = (int16_t)(bpm > 240 ? 240 : bpm);
            }
            sf.sub += sf.spd16 + (sf.tuck ? 48u : 0u);
            px = sf.sub >> 4;
            sf.sub &= 15u;
            sf.scroll += px;
            for (i = 0; i < S_NOBJ; i++)
                if (sf.o[i].type) {
                    int32_t before = sf.o[i].x;
                    sf.o[i].x -= (int32_t)px;
                    if (sf.o[i].type == SO_ROCK && sf.air >= 8 && before >= S_X && sf.o[i].x < S_X) {
                        sf.score += 200u;                                 /* jumped clean over it */
                        s_say("CLEARED +200", now, 600u);
                    }
                }
        }
        for (i = 0; i < S_NOBJ; i++) {                                    /* objects come at the surfer */
            if (!sf.o[i].type)
                continue;
            if (sf.o[i].x < -16) {
                sf.o[i].type = 0;
                continue;
            }
            if (!sf.wiping && sf.air < 8 && sf.o[i].x > S_X - 12 && sf.o[i].x < S_X + 12 &&
                sf.o[i].h > sf.h - 13 && sf.o[i].h < sf.h + 13) {
                if (sf.o[i].type == SO_NOTE) {
                    sf.score += sf.tuck ? 200u : 100u;
                    sf.o[i].type = 0;
                } else {                                                  /* a rock: wipeout */
                    sf.wiping = 1;
                    sf.barrel = 0;
                    sf.pocket_ms = 0;
                    punch.req = PX_STOP;                                  /* the music grinds to a halt (a tape stop) */
                    sf.wipe_t0 = now;
                    sf.lives--;
                    s_say("WIPEOUT!", now, 1400u);
                }
            }
        }
        if (beat && !sf.wiping) {                     /* something new on the beat: more, and more rocks, as it speeds up */
            uint32_t pace = (sf.spd16 - S_SPD_START) * 100u / (S_SPD_MAX - S_SPD_START), k;   /* 0 .. 100 */
            for (k = 0; k < (pace > 50u ? 2u : 1u); k++) {
                for (i = 0; i < S_NOBJ && sf.o[i].type; i++) {}
                if (i < S_NOBJ && s_rand() % 100u < 60u + pace * 35u / 100u) {
                    sf.o[i].x = 250 + (int32_t)k * 70;
                    sf.o[i].h = (int8_t)(s_rand() % 101u);
                    sf.o[i].type = s_rand() % 100u < 35u + pace * 40u / 100u ? SO_ROCK : SO_NOTE;
                    sf.spawned++;
                }
            }
        }
        if (sf.wiping && now - sf.wipe_t0 > 1500u) {                      /* back on the board, or out */
            sf.wiping = 0;
            punch.req = -1;                                               /* and springs back */
            for (i = 0; i < S_NOBJ; i++)
                sf.o[i].type = 0;
            if (!sf.lives) {
                sf.over = 1;
                if (sf.score > s_best) {
                    s_best = sf.score;
                    s_message("NEW RECORD!", "F5 AGAIN   HOME QUIT");
                } else {
                    s_message("WIPED OUT", "F5 AGAIN   HOME QUIT");
                }
                s_hud();
            }
        }
        if (!sf.wiping && !sf.over)
            sf.score += (sf.spd16 >> 4) * (sf.tuck ? 2u : 1u) * (sf.barrel ? 3u : 1u);   /* distance: more the faster */
        if (sf.say && now > sf.say_until)
            sf.say = 0;
        if (!sf.wiping && !sf.over) {
            uint32_t tod;
            sf.ride_total += S_FRAME_MS;                                  /* day for 30 s, then to night over 60 s */
            tod = sf.ride_total < 30000u ? 0u : (sf.ride_total - 30000u) * 512u / 60000u;
            tod = tod > 512u ? 512u : tod;
            if (tod >= s_tod + 8u || (tod == 512u && s_tod != 512u)) {
                s_tod = tod;
                s_palette();
                s_static();                                               /* the parts drawn once, in the new light */
            }
            /* the barrel: ride high in the pocket for 1.2 s and the wave closes over you: an echo wash on the music,
             * triple distance points; out after 3.5 s (+500), or when you leave the pocket */
            if (!sf.air && sf.h >= 60 && sf.h <= 92) {
                sf.pocket_ms += S_FRAME_MS;
                if (!sf.barrel && sf.pocket_ms >= 1200u) {
                    sf.barrel = 1;
                    sf.barrel_t0 = now;
                    punch.req = PX_ECHO;
                    s_say("BARREL!", now, 900u);
                }
            } else {
                sf.pocket_ms = 0;
                if (sf.barrel) {
                    sf.barrel = 0;
                    punch.req = -1;
                }
            }
            if (sf.barrel && now - sf.barrel_t0 > 3500u) {
                sf.barrel = 0;
                sf.pocket_ms = 0;
                punch.req = -1;
                sf.score += 500u;
                s_say("SPIT OUT +500", now, 900u);
            }
        }
        s_filter();
        if (sf.score / 10u != shown_score || sf.lives != shown_lives || sf.say != shown_say) {
            shown_score = sf.score / 10u;
            shown_lives = sf.lives;
            shown_say = sf.say;
            s_hud();
        }
        s_band(now);
    }
}

/* the game: the music plays on (the game plays its filter), the keys stop playing notes, the UI waits */
static void surf_run(void)
{
    int16_t filt = song.g[G_FILT];
    s_base_bpm = song.g[G_BPM];
    game_on = 1;
    s_rng ^= fm1_ms * 2654435761u;
    fm1_input_edges(0);
    fm1_input_note_edges();
    fm1_enc_take(panel.enc[EN_K1]);
    while (s_run() == 0) {}
    song.g[G_FILT] = filt;                                                /* the filter and the tempo as they were */
    song.g[G_BPM] = s_base_bpm;
    punch.req = -1;                                                       /* no tape stop or echo left on */
    s_tod = 0;
    game_on = 0;
    fm1_input_edges(0);
    fm1_input_note_edges();
    fm1_enc_take(panel.enc[EN_K1]);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}

/* main loop: GLO + SAVE held 1 s opens the game */
static void surf_poll(void)
{
    static uint32_t t0;
    uint32_t both = (1u << panel.btn[B_GLO]) | (1u << panel.btn[B_SAVE]);
    if ((fm1_in.buttons & both) != both) {
        t0 = fm1_ms;
        return;
    }
    if (fm1_ms - t0 >= 1000u) {
        surf_run();
        t0 = fm1_ms;
    }
}
