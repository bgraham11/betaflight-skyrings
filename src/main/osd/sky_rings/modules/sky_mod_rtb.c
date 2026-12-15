/*
 * This file is part of Betaflight (Sky Rings 3D OSD fork).
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef SKY_RINGS_STANDALONE
#include "platform.h"
#endif

#if defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS

#include "sky_mod_rtb.h"
#include "sky_math3d.h"
#include "sky_canvas.h"

static void modRtbRender(skyOsdContext_t *ctx) {
    if (ctx->rt->state != SKY_RING_STATE_RTB_LAND) {
        return;
    }

    const osdSkyRingsConfig_t *cfg = ctx->config;
    const skyRingRuntime_t *rt     = ctx->rt;
    const skySensorInput_t *sens   = ctx->sensors;
    skyCanvas_t *canvas            = ctx->canvas;
    const bool useColor            = cfg->useFourPageColor;

    float hxc, hyc, hzc, col = 0.0f, row = 0.0f;
    skyMathWorldToCamera(0.0f, 0.0f, 0.0f,
                         rt->estX, rt->estY, rt->estZ,
                         sens->rollRad, sens->pitchRad, sens->yawRad,
                         cfg->camUptiltDeg,
                         &hxc, &hyc, &hzc);
    const float dist = sqrtf(hxc * hxc + hyc * hyc + hzc * hzc);
    if (skyMathProjectToGrid(hxc, hyc, hzc, canvas->cols, canvas->rows, &col, &row) &&
        col >= 3.0f && col <= (float)(canvas->cols - 4) &&
        row >= 3.0f && row <= (float)(canvas->rows - 4)) {
        const int c = (int)(col + 0.5f);
        const int r = (int)(row + 0.5f);
        int boxCol = c - 2;
        if (r + 1 >= 11 && boxCol < 13) boxCol = 13;
        if (r - 1 <= 3  && boxCol < 11) boxCol = 11;
        skyCanvasWriteString(canvas, boxCol, r - 1, "[---]", SKY_RING_COLOR_PAGE_GREEN, useColor);
        skyCanvasWriteString(canvas, boxCol, r,     "| H |", SKY_RING_COLOR_PAGE_GREEN, useColor);
        skyCanvasWriteString(canvas, boxCol, r + 1, "[---]", SKY_RING_COLOR_PAGE_GREEN, useColor);
        char landTag[16];
        SKY_SPRINTF(landTag, "PAD %uM", (unsigned)(dist + 0.5f));
        const int tagLen = (int)strlen(landTag);
        const int tagRow = r + 2;
        int tagCol = (boxCol + 2) - (tagLen / 2);
        const int minSafeCol = (tagRow >= 11) ? 13 : ((tagRow <= 3) ? 11 : 2);
        if (tagCol < minSafeCol) tagCol = minSafeCol;
        if (tagCol > canvas->cols - tagLen - 2) tagCol = canvas->cols - tagLen - 2;
        skyCanvasWriteString(canvas, tagCol, tagRow, landTag, SKY_RING_COLOR_PAGE_AMBER, useColor);
    } else {
        char radarTag[20];
        SKY_SPRINTF(radarTag, "%s [H] PAD %uM", (hxc >= 0.0f) ? ">>" : "<<", (unsigned)(dist + 0.5f));
        skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(radarTag)) / 2, canvas->rows - 4,
                             radarTag, SKY_RING_COLOR_PAGE_GREEN, useColor);
    }
}

const skyOsdModule_t SKY_MOD_RTB = {
    .name   = "rtb_landing_pad",
    .init   = NULL,
    .reset  = NULL,
    .update = NULL,
    .render = modRtbRender
};

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
