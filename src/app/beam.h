// beam.h - an animated beam running along a rounded-rect border.
//
// Ported from the idea in ismnoiet/border-beam-ios (MIT): a comet with a soft
// glow that travels the border, measured as distance ALONG the edge rather than
// the angle around the centre, so its ends stay perpendicular to the border and
// corners come out round.
//
// CUI has no z-order, and it only renders custom draw calls from a paint
// callback, so the beam lives inside a `cui_canvas` we place in the layout (a
// capsule track under the action row) rather than floating over the window.
#ifndef DS_BEAM_H
#define DS_BEAM_H

#include <stdbool.h>

#include <cui/cui.h>

typedef struct ds_beam {
    double phase;        /* 0..1 lap progress */
    double last_t;       /* last frame time, seconds */
    float alpha;         /* faded opacity, 0..1 */
    bool active;         /* set every frame by the view: is a job running */
    bool reduce_motion;
} ds_beam;

void ds_beam_init(ds_beam *b);

/* Advances the comet and the fade. Call once per frame while active. */
void ds_beam_frame(ds_beam *b, bool active, double now);

/* Draws the beam inside `rect`, clipped by the canvas that owns it. */
void ds_beam_draw(cui_ctx *ui, const ds_beam *b, cui_rect rect, cui_color accent);

/* The canvas copies its user data into frame memory, so hand it a pointer to the
 * real state rather than the state itself. */
typedef struct ds_beam_host { ds_beam *beam; } ds_beam_host;

/* `cui_canvas` paint callback: advances and draws. */
void ds_beam_paint(cui_ctx *ui, cui_rect rect, void *user);

/* A pill that carries the beam on its own border: the endpoint row (Speech,
   Transcribe) and the effective base URL (Settings). `label` may be NULL. */
typedef struct ds_beam_pill {
    const char *label;
    const char *value;
    ds_beam *beam;
} ds_beam_pill;

void ds_beam_pill_draw(cui_ctx *ui, const char *id, float height, const ds_beam_pill *pill);

#endif
