// beam.c - an animated border beam for the workbench.
//
// The maths follows ismnoiet/border-beam-ios (MIT): the border is parameterised by
// distance along the edge, not by angle, and the glow is a run of soft blobs laid
// along that same path. CUI has no blur, so the blobs become three stacked
// polylines of increasing thickness and falling alpha - the same read, a fraction
// of the work.
#include "beam.h"

#include "../core/ds_core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

#define DS_BEAM_ARC 0.36f     /* comet length as a fraction of one lap */
#define DS_BEAM_SEGMENTS 36
#define DS_BEAM_LINE 2.0f

void ds_beam_init(ds_beam *b) {
    memset(b, 0, sizeof *b);
    b->phase = 0.25;
}

static bool reduce_motion(void) {
#if defined(__APPLE__)
    CFTypeRef value = CFPreferencesCopyAppValue(CFSTR("reduceMotion"),
                                                CFSTR("com.apple.universalaccess"));
    bool reduced = value && CFGetTypeID(value) == CFBooleanGetTypeID()
                   && CFBooleanGetValue((CFBooleanRef)value);
    if (value) CFRelease(value);
#else
    bool reduced = false;
#endif
    const char *forced = getenv("DSAUDIO_REDUCED_MOTION");
    if (forced && *forced) return forced[0] != '0';
    return reduced;
}

bool ds_beam_reduce_motion(const ds_beam *b) { return b->reduce_motion; }

void ds_beam_frame(ds_beam *b, bool active, double now) {
    b->active = active;
    bool reduced = reduce_motion();
    if (reduced != b->reduce_motion) {
        b->reduce_motion = reduced;
        if (reduced) b->phase = 0.15;      /* a still beam, like the source library */
    }

    double dt = b->last_t > 0.0 ? now - b->last_t : 0.0;
    if (!(dt > 0.0)) dt = 0.0;
    if (dt > 0.1) dt = 0.1;                /* a stalled run loop must not leap */
    b->last_t = now;

    if (!reduced && active) {
        b->phase += dt / 2.4;              /* one lap every 2.4 s at speed 1 */
        b->phase -= floor(b->phase);
    }

    float target = active ? 1.0f : 0.0f;
    float step = (float)(dt * 5.0);        /* ~0.5 s fade each way */
    if (step > 1.0f) step = 1.0f;
    b->alpha += (target - b->alpha) * step;
    if (b->alpha < 0.01f && !active) b->alpha = 0.0f;
}

static float fmod_pos(float value, float modulus) {
    float r = fmodf(value, modulus);
    return r < 0.0f ? r + modulus : r;
}

/* Point on the rounded-rect border at `s` points along it, measured clockwise
   from the right-edge midpoint. `hs` is half the rect, `r` the corner radius. */
static void beam_point(float s, float hsx, float hsy, float r,
                       float *ox, float *oy) {
    float ihx = hsx - r > 0.0f ? hsx - r : 0.0f;
    float ihy = hsy - r > 0.0f ? hsy - r : 0.0f;
    float q = (float)(M_PI * r * 0.5);
    float total = 4.0f * ihx + 4.0f * ihy + 4.0f * q;
    if (!(total > 0.0f)) { *ox = hsx; *oy = 0.0f; return; }
    s = fmod_pos(s, total);
    float l;
    l = ihy;     if (s < l) { *ox = hsx; *oy = s; return; } s -= l;
    l = q;       if (s < l) { float a = s / r; *ox = ihx + r * cosf(a); *oy = ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihx; if (s < l) { *ox = ihx - s; *oy = hsy; return; } s -= l;
    l = q;       if (s < l) { float a = (float)(M_PI * 0.5) + s / r; *ox = -ihx + r * cosf(a); *oy = ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihy; if (s < l) { *ox = -hsx; *oy = ihy - s; return; } s -= l;
    l = q;       if (s < l) { float a = (float)M_PI + s / r; *ox = -ihx + r * cosf(a); *oy = -ihy + r * sinf(a); return; } s -= l;
    l = 2.0f * ihx; if (s < l) { *ox = -ihx + s; *oy = -hsy; return; } s -= l;
    l = q;       if (s < l) { float a = (float)(M_PI * 1.5) + s / r; *ox = ihx + r * cosf(a); *oy = -ihy + r * sinf(a); return; } s -= l;
    *ox = hsx;
    *oy = -ihy + s;
}

void ds_beam_draw(cui_ctx *ui, const ds_beam *b, cui_rect rect, cui_color accent) {
    if (b->alpha <= 0.001f || rect.w < 8.0f || rect.h < 8.0f) return;

    float hsx = rect.w * 0.5f, hsy = rect.h * 0.5f;
    float radius = hsy < hsx ? hsy : hsx;
    if (radius > 24.0f) radius = 24.0f;
    float ihx = hsx - radius > 0.0f ? hsx - radius : 0.0f;
    float ihy = hsy - radius > 0.0f ? hsy - radius : 0.0f;
    float arc_len = (float)(M_PI * radius * 0.5);
    float perimeter = 4.0f * ihx + 4.0f * ihy + 4.0f * arc_len;
    if (!(perimeter > 1.0f)) return;

    cui_color head = cui_mix(accent, (cui_color){ 255, 255, 255, 255 }, 0.55f);

    /* three glow passes then the crisp line, tail to head */
    /* A comet of roughly the same visual length whatever the shape: a fixed
     * fraction would swallow a whole long edge and read as an outline. */
    float frac = 320.0f / perimeter;
    if (frac < 0.18f) frac = 0.18f;
    if (frac > 0.5f) frac = 0.5f;

    static const float widths[3] = { DS_BEAM_LINE * 3.0f, DS_BEAM_LINE * 1.7f, DS_BEAM_LINE * 1.0f };
    static const float gains[3] = { 0.10f, 0.16f, 0.30f };
    /* `phase` is a fraction of one lap; the border maths want points. */
    float head_at = b->phase * perimeter;

    for (int pass = 0; pass < 4; pass++) {
        float width = pass < 3 ? widths[pass] : DS_BEAM_LINE;
        float gain = pass < 3 ? gains[pass] : 0.95f;
        for (int segment = 0; segment < DS_BEAM_SEGMENTS; segment++) {
            float t0 = (float)segment / (float)DS_BEAM_SEGMENTS;
            float t1 = (float)(segment + 1) / (float)DS_BEAM_SEGMENTS;
            float s0 = fmod_pos(head_at - frac * perimeter + t0 * frac * perimeter,
                                perimeter);
            float s1 = fmod_pos(head_at - frac * perimeter + t1 * frac * perimeter,
                                perimeter);

            float x0, y0, x1, y1;
            beam_point(s0, hsx, hsy, radius, &x0, &y0);
            beam_point(s1, hsx, hsy, radius, &x1, &y1);

            float tm = (t0 + t1) * 0.5f;
            cui_color color = cui_mix(accent, head, tm);
            float bell = powf(sinf((float)M_PI * tm), 1.6f);   /* a clear head, a fading tail */
            color = cui_alpha(color, b->alpha * gain * bell);

            cui_vec2 pts[2] = {
                { rect.x + hsx + x0, rect.y + hsy + y0 },
                { rect.x + hsx + x1, rect.y + hsy + y1 },
            };
            cui_draw_polyline(ui, pts, 2, width, color, false);
        }
    }

    /* round caps at the head so the comet does not end in a flat cut */
    float hx, hy;
    beam_point(fmod_pos(head_at, perimeter), hsx, hsy, radius, &hx, &hy);
    cui_draw_circle(ui, (cui_vec2){ rect.x + hsx + hx, rect.y + hsy + hy },
                    DS_BEAM_LINE * 0.75f, cui_alpha(head, b->alpha));
}

void ds_beam_paint(cui_ctx *ui, cui_rect rect, void *user) {
    ds_beam_host *host = (ds_beam_host *)user;
    if (!host || !host->beam) return;
    ds_beam_frame(host->beam, host->beam->active, ds_now_sec());
    ds_beam_draw(ui, host->beam, rect, cui_color_of(ui, CUI_COLOR_ACCENT));
}

static void ds_beam_pill_paint(cui_ctx *ui, cui_rect rect, void *user) {
    ds_beam_pill *pill = (ds_beam_pill *)user;
    if (!pill || !pill->beam) return;
    ds_beam_frame(pill->beam, pill->beam->active, ds_now_sec());

    /* container: muted fill and a hairline so it reads as one surface */
    cui_corners rad = CUI_CORNERS(rect.h * 0.5f);
    cui_draw_rect(ui, rect, rad, cui_color_of(ui, CUI_COLOR_SURFACE_MUTED));
    cui_draw_rect_border(ui, rect, rad,
                         (cui_color){ 0, 0, 0, 0 },
                         cui_alpha(cui_color_of(ui, CUI_COLOR_BORDER_SUBTLE), 0.9f), 1.0f);

    if (pill->beam->alpha > 0.001f) {
        ds_beam_draw(ui, pill->beam, rect, cui_color_of(ui, CUI_COLOR_ACCENT));
    }

    float x = rect.x + 14.0f;
    float top = rect.y + (rect.h - 17.0f) * 0.5f;   /* metrics height at size 12 */
    if (pill->label && pill->label[0]) {
        cui_text_metrics m = cui_measure_text(ui, CUI_FONT_BODY, 12, pill->label, -1);
        cui_draw_text(ui, CUI_FONT_BODY, 12, (cui_vec2){ x, top },
                      cui_color_of(ui, CUI_COLOR_TEXT_SECONDARY), pill->label, -1);
        x += m.width + 10.0f;
    }
    const char *value = pill->value ? pill->value : "";
    cui_text_metrics m = cui_measure_text(ui, CUI_FONT_MONO, 12, value, -1);
    float room = rect.x + rect.w - 14.0f - x;
    char fitted[160];
    if (m.width > room && room > 24.0f) {
        /* cut and mark with an ellipsis rather than spilling past the pill */
        int keep = (int)strlen(value);
        while (keep > 1) {
            snprintf(fitted, sizeof fitted, "%.*s", keep, value);
            if (cui_measure_text(ui, CUI_FONT_MONO, 12, fitted, -1).width <= room - 9.0f) break;
            keep--;
        }
        strncat(fitted, "\xE2\x80\xA6", sizeof fitted - strlen(fitted) - 1);
        value = fitted;
        m = cui_measure_text(ui, CUI_FONT_MONO, 12, value, -1);
    }
    cui_draw_text(ui, CUI_FONT_MONO, 12, (cui_vec2){ x, top },
                  cui_color_of(ui, CUI_COLOR_FOREGROUND), value, -1);
}

void ds_beam_pill_draw(cui_ctx *ui, const char *id, float height, const ds_beam_pill *pill) {
    cui_canvas(ui, id, CUI_FILL, CUI_PX(height), ds_beam_pill_paint,
               (void *)pill, sizeof *pill);
}
