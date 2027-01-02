/* the camera a desk's picture was drawn with (ui.h bigcam_t): where a point of the site's scene is on the glass, the
 * ground's height between its grid's points, and how a plane lies as the camera looks at it. both desks that stand their
 * planes on a picture work with it: the big face's (ui_bigdesk.c) and the small boards' (ui_smalldesk.c). the scene: x
 * east, z south of home, y up, in the scene's units; m: projection times view, column by column as three.js keeps it */
#ifndef DESKCAM_H
#define DESKCAM_H
#include <math.h>
#include "ui_int.h"

/* the site's one scale for all that has a height (site/map/js/map.js shown): km up into the scene's units, twice as
 * high up to 500 m, above that by a root */
static inline float cam_shown_km(float h)
{
    if (h <= 0.0f) {
        return 0.0f;
    }
    return h <= 0.5f ? 2.0f * h : 1.0f + 0.75f * (sqrtf(h) - 0.70710678f);
}

/* the ground under x z, between the points of its grid: n x n heights y in thousandths of a unit, from x0 z0, step apart */
static inline float cam_grid(const int16_t *y, int n, float x0, float z0, float step, float x, float z)
{
    const float hi = (float)(n - 1) - 0.001f;
    const float gx = clampf((x - x0) / step, 0, hi), gz = clampf((z - z0) / step, 0, hi);
    const int i = (int)gx, j = (int)gz;
    const float fx = gx - (float)i, fz = gz - (float)j;
    const int16_t *r0 = y + j * n, *r1 = r0 + n;
    const float a = (float)r0[i] + (float)(r0[i + 1] - r0[i]) * fx, b = (float)r1[i] + (float)(r1[i + 1] - r1[i]) * fx;
    return (a + (b - a) * fz) * 0.001f;
}

/* a point of the scene onto the glass, as three.js put it there; 0 if it is behind the camera */
static inline int cam_put(const float *m, float x, float y, float z, float *sx, float *sy, float *w)
{
    const float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    if (cw < 0.1f) {
        return 0;
    }
    *sx = (cx / cw + 1.0f) * 0.5f * (float)GFX_PW;
    *sy = (1.0f - cy / cw) * 0.5f * (float)GFX_PH;
    *w = cw;
    return 1;
}

/* how much the picture's camera shortens the ground down the glass against across it, round home: 1 from above, some
 * 0.35 from the desk's low view (the site's DESK_VIEW, 20 degrees up). the ways east and north take at the glass's
 * middle, the area they span over the square of their widths across, for a camera that does not lean, whichever way it
 * faces: of the matrix alone, the rest cancels */
static inline float cam_squash(const float *m)
{
    const float l2 = m[0] * m[0] + m[8] * m[8];
    return l2 > 1e-12f ? clampf((float)GFX_PH / (float)GFX_PW * fabsf(m[0] * m[9] - m[1] * m[8]) / l2, 0.1f, 1.0f) : 1.0f;
}

/* a plane's axes on the glass, for silhouette_on: drawn as from above, turned and then shortened down the glass as the
 * picture's camera shortens the ground (k, cam_squash), but to CAM_SQUASH at most, its nose on the way the glass has it
 * head (f: the pixels to 0.3 of the scene's units ahead of it). drawn flat as from above and only turned, a plane heading
 * across the desk's low view had its wings up and down the glass: it flew on its side */
#define CAM_SQUASH 0.55f
static inline void cam_axes(float ax[4], float fx, float fy, float k)
{
    const float q = fmaxf(k, CAM_SQUASH), a = q * fx, b = -fy, h = hypotf(a, b), ih = h > 1e-4f ? 1.0f / h : 0.0f;
    const float s = a * ih, c = h > 1e-4f ? b * ih : 1.0f;   // its heading turned so, that shortened it lies on f
    ax[0] = c;
    ax[1] = q * s;
    ax[2] = -s;
    ax[3] = q * c;
}
#endif
