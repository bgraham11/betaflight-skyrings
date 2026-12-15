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

#include "sky_mod_gates.h"
#include "sky_math3d.h"
#include "sky_canvas.h"

bool skyModGatesRenderSingle(skyOsdContext_t *ctx, const skyRingGate_t *gate, uint8_t rank) {
    const osdSkyRingsConfig_t *cfg = ctx->config;
    const skyRingRuntime_t *rt     = ctx->rt;
    const skySensorInput_t *sens   = ctx->sensors;
    skyCanvas_t *canvas            = ctx->canvas;
    const bool useColor            = cfg->useFourPageColor;

    const bool isPrimary = (rank == 0);
    float cxc, cyc, czc, centerCol = 0.0f, centerRow = 0.0f;
    skyMathWorldToCamera(gate->x, gate->y, gate->z,
                         rt->estX, rt->estY, rt->estZ,
                         sens->rollRad, sens->pitchRad, sens->yawRad,
                         cfg->camUptiltDeg,
                         &cxc, &cyc, &czc);
    const float dist = sqrtf(cxc * cxc + cyc * cyc + czc * czc);
    const bool inFront = skyMathProjectToGrid(cxc, cyc, czc, canvas->cols, canvas->rows, &centerCol, &centerRow);
    const bool onScreen = inFront &&
                          centerCol >= 2.0f && centerCol <= (float)(canvas->cols - 3) &&
                          centerRow >= 2.0f && centerRow <= (float)(canvas->rows - 3);

    // Off-Screen Edge Radar Indicator + Directional Arrow ONLY when Primary Gate is NOT visible on screen
    if (isPrimary && !onScreen) {
        char radarBuf[20];
        const float dirAngleDeg = atan2f(cxc, cyc) * (180.0f / SKY_PI);
        const char dirArrow = (char)skyMathAngleDegToBfArrowSym((int)dirAngleDeg);
        if (cxc >= 0.0f) {
            SKY_SPRINTF(radarBuf, "[G%u:%uM %c]>>", (unsigned)gate->id, (unsigned)(dist + 0.5f), dirArrow);
        } else {
            SKY_SPRINTF(radarBuf, "<<[%c G%u:%uM]", dirArrow, (unsigned)gate->id, (unsigned)(dist + 0.5f));
        }

        const int tagLen = (int)strlen(radarBuf);
        const int edgeCol = (cxc >= 0.0f) ? (canvas->cols - tagLen - 2) : 2;
        int edgeRow = inFront ? (int)(centerRow + 0.5f) : (canvas->rows / 2);

        // Keep left-side radar strictly between Row 4 and Row 9 so it never overlaps Top-Left Battery (Rows 1-3)
        // or Bottom-Left Telemetry / Home Arrow (Rows 11-16)
        if (cxc < 0.0f) {
            if (edgeRow < 4) edgeRow = 4;
            if (edgeRow > 9) edgeRow = 9;
        } else {
            if (edgeRow < 4) edgeRow = 4;
            if (edgeRow == 5) edgeRow = 6; // Avoid DJI DVR timer at Row 5 right
            if (edgeRow > 15) edgeRow = 15;
        }
        skyCanvasWriteString(canvas, edgeCol, edgeRow, radarBuf, SKY_RING_COLOR_PAGE_AMBER, useColor);
        return false;
    }

    if (!inFront) {
        return false;
    }

    const skyRingColorPage_e ringColor = isPrimary
        ? SKY_RING_COLOR_PAGE_CYAN
        : SKY_RING_COLOR_PAGE_WHITE;

    // Upcoming Gates (rank >= 1):
    // - Rank 1 (Immediate Next Gate): draws SYM_BBLOG (0x10) in AMBER
    // - Rank 2..7 (Other Course Gates): draws SYM_AH_CENTER (0x73) in WHITE
    if (!isPrimary) {
        if (onScreen) {
            const bool isNextGate = (rank == 1);
            const uint8_t gateSym = isNextGate ? SYM_BBLOG : SYM_AH_CENTER;
            const skyRingColorPage_e symColor = isNextGate
                ? SKY_RING_COLOR_PAGE_AMBER
                : SKY_RING_COLOR_PAGE_WHITE;
            const int symCol = (int)(centerCol + 0.5f);
            const int symRow = (int)(centerRow + 0.5f);
            if (symRow >= 2) {
                skyCanvasWriteTile(canvas, symCol, symRow, gateSym, symColor, useColor);
            }
        }
        return onScreen;
    }

    // Soft-perspective distance boost: prevents 1/Z hyperbolic pop-in beyond 16m while staying 1:1 inside 16m
    const float distBoost = skyMathSoftPerspectiveBoost(dist, cfg->perspectiveBoostCenti);
    const float visRadius = gate->radius * distBoost;

    // Billboarding with 22m Close-Range Lock:
    // Smoothly billboards toward the pilot outside 22m, then locks to rt->approachNormal inside 22m
    // so the gate stays anchored in 3D space instead of spinning as the pilot passes through or beside it.
    const float toGateX = gate->x - rt->estX;
    const float toGateZ = gate->z - rt->estZ;
    const float toGateLen = sqrtf(toGateX * toGateX + toGateZ * toGateZ);
    float px, pz;
    if (rt->approachNormalValid) {
        px = -rt->approachNormalZ;
        pz =  rt->approachNormalX;
    } else if (toGateLen > 0.5f) {
        px = -toGateZ / toGateLen;
        pz =  toGateX / toGateLen;
    } else {
        px =  cosf(sens->yawRad);
        pz = -sinf(sens->yawRad);
    }

    int maxGateRow = (int)(centerRow + 0.5f);
    int minGateRow = (int)(centerRow + 0.5f);

    if (cfg->useSquareGates) {
        // 3D Perspective Square Gate Box (4 corners in gate plane: TL, TR, BR, BL)
        const float cornersX[4] = {
            gate->x - px * visRadius,
            gate->x + px * visRadius,
            gate->x + px * visRadius,
            gate->x - px * visRadius
        };
        const float cornersY[4] = {
            gate->y + visRadius,
            gate->y + visRadius,
            gate->y - visRadius,
            gate->y - visRadius
        };
        const float cornersZ[4] = {
            gate->z - pz * visRadius,
            gate->z + pz * visRadius,
            gate->z + pz * visRadius,
            gate->z - pz * visRadius
        };

        int cornerCols[4];
        int cornerRows[4];
        bool cornerValid[4] = { false, false, false, false };

        for (int e = 0; e < 4; e++) {
            const int nextE = (e + 1) & 3;
            float axc, ayc, azc, aCol = 0.0f, aRow = 0.0f;
            float bxc, byc, bzc, bCol = 0.0f, bRow = 0.0f;
            skyMathWorldToCamera(cornersX[e], cornersY[e], cornersZ[e],
                                 rt->estX, rt->estY, rt->estZ,
                                 sens->rollRad, sens->pitchRad, sens->yawRad,
                                 cfg->camUptiltDeg, &axc, &ayc, &azc);
            skyMathWorldToCamera(cornersX[nextE], cornersY[nextE], cornersZ[nextE],
                                 rt->estX, rt->estY, rt->estZ,
                                 sens->rollRad, sens->pitchRad, sens->yawRad,
                                 cfg->camUptiltDeg, &bxc, &byc, &bzc);
            const bool okA = skyMathProjectToGrid(axc, ayc, azc, canvas->cols, canvas->rows, &aCol, &aRow);
            const bool okB = skyMathProjectToGrid(bxc, byc, bzc, canvas->cols, canvas->rows, &bCol, &bRow);

            if (okA) {
                cornerCols[e]  = (int)(aCol + 0.5f);
                cornerRows[e]  = (int)(aRow + 0.5f);
                cornerValid[e] = true;
                if (cornerRows[e] > maxGateRow) maxGateRow = cornerRows[e];
                if (cornerRows[e] < minGateRow) minGateRow = cornerRows[e];
            }

            const float dCol = (okA && okB) ? (bCol - aCol) : ((e % 2 == 0) ? 1.0f : 0.0f);
            const float dRow = (okA && okB) ? (bRow - aRow) : ((e % 2 == 0) ? 0.0f : 1.0f);
            const float edgeLen = sqrtf(dCol * dCol + dRow * dRow);
            const float absCos = (edgeLen > 1e-4f) ? (fabsf(dCol) / edgeLen) : 1.0f;
            const float absSin = (edgeLen > 1e-4f) ? (fabsf(dRow) / edgeLen) : 0.0f;

            int edgeSteps = (int)(edgeLen + 0.5f);
            if (edgeSteps < 8)  edgeSteps = 8;
            if (edgeSteps > 16) edgeSteps = 16;

            for (int s = 1; s < edgeSteps; s++) {
                const float frac = (float)s / (float)edgeSteps;
                const float wx = cornersX[e] + (cornersX[nextE] - cornersX[e]) * frac;
                const float wy = cornersY[e] + (cornersY[nextE] - cornersY[e]) * frac;
                const float wz = cornersZ[e] + (cornersZ[nextE] - cornersZ[e]) * frac;

                float pxc, pyc, pzc, cCol, cRow;
                skyMathWorldToCamera(wx, wy, wz,
                                     rt->estX, rt->estY, rt->estZ,
                                     sens->rollRad, sens->pitchRad, sens->yawRad,
                                     cfg->camUptiltDeg, &pxc, &pyc, &pzc);
                if (!skyMathProjectToGrid(pxc, pyc, pzc, canvas->cols, canvas->rows, &cCol, &cRow)) {
                    continue;
                }

                const int ic = (int)(cCol + 0.5f);
                const int ir = (int)(cRow + 0.5f);
                if (ir < 2) {
                    continue; // Reserve Row 1 strictly for top status banner
                }

                uint8_t ch = '=';
                if (absSin < 0.38f) {
                    ch = cfg->useCustomGlyphs ? SYM_RING_SEG_HORIZ : '=';
                } else if (absCos < 0.38f) {
                    ch = cfg->useCustomGlyphs ? SYM_RING_SEG_VERT : '|';
                } else if (dCol * dRow > 0.0f) {
                    ch = cfg->useCustomGlyphs ? SYM_RING_SEG_DIAG_L : '\\';
                } else {
                    ch = cfg->useCustomGlyphs ? SYM_RING_SEG_DIAG_R : '/';
                }
                skyCanvasWriteTile(canvas, ic, ir, ch, ringColor, useColor);
            }
        }

        // Draw the 4 '+' gate corners last so edge segments never overwrite corner vertices
        for (int e = 0; e < 4; e++) {
            if (cornerValid[e] && cornerRows[e] >= 2) {
                skyCanvasWriteTile(canvas, cornerCols[e], cornerRows[e], '+', ringColor, useColor);
            }
        }
    } else {
        const int safeSamples = 28;
        for (int i = 0; i < safeSamples; i++) {
            const float theta = ((float)i / (float)safeSamples) * (2.0f * SKY_PI);
            const float ct = cosf(theta);
            const float st = sinf(theta);

            const float rx = gate->x + ct * px * visRadius;
            const float ry = gate->y + st * visRadius;
            const float rz = gate->z + ct * pz * visRadius;

            float pxc, pyc, pzc, cCol, cRow;
            skyMathWorldToCamera(rx, ry, rz,
                                 rt->estX, rt->estY, rt->estZ,
                                 sens->rollRad, sens->pitchRad, sens->yawRad,
                                 cfg->camUptiltDeg, &pxc, &pyc, &pzc);
            if (!skyMathProjectToGrid(pxc, pyc, pzc, canvas->cols, canvas->rows, &cCol, &cRow)) {
                continue;
            }

            const int ic = (int)(cCol + 0.5f);
            const int ir = (int)(cRow + 0.5f);
            if (ir < 2) {
                continue;
            }
            if (ir > maxGateRow) maxGateRow = ir;
            if (ir < minGateRow) minGateRow = ir;

            float screenTheta = fmodf(theta - sens->rollRad + 2.0f * SKY_PI, 2.0f * SKY_PI);
            uint8_t ch = '|';
            if (screenTheta < 0.40f || screenTheta > 5.88f || (screenTheta > 2.74f && screenTheta < 3.54f)) {
                ch = cfg->useCustomGlyphs ? SYM_RING_SEG_VERT : '|';
            } else if ((screenTheta > 1.17f && screenTheta < 1.96f) || (screenTheta > 4.31f && screenTheta < 5.10f)) {
                ch = cfg->useCustomGlyphs ? SYM_RING_SEG_HORIZ : '=';
            } else if ((screenTheta >= 0.40f && screenTheta <= 1.17f) || (screenTheta >= 3.54f && screenTheta <= 4.31f)) {
                ch = cfg->useCustomGlyphs ? SYM_RING_SEG_DIAG_L : '\\';
            } else {
                ch = cfg->useCustomGlyphs ? SYM_RING_SEG_DIAG_R : '/';
            }
            skyCanvasWriteTile(canvas, ic, ir, ch, ringColor, useColor);
        }
    }

    // Active Gate On-Screen Distance & Altitude Guidance Tag (ONLY for active gate, rank == 0)
    if (onScreen) {
        char gateTag[20];
        const float altDiff = gate->y - rt->estY;
        const unsigned distInt = (unsigned)(dist + 0.5f);
        if (altDiff > 3.0f) {
            const char upArrow = (char)skyMathAngleDegToBfArrowSym(0);
            SKY_SPRINTF(gateTag, "[G%u:%uM %c%uM]", (unsigned)gate->id, distInt, upArrow, (unsigned)(altDiff + 0.5f));
        } else if (altDiff < -3.0f) {
            const char dnArrow = (char)skyMathAngleDegToBfArrowSym(180);
            SKY_SPRINTF(gateTag, "[G%u:%uM %c%uM]", (unsigned)gate->id, distInt, dnArrow, (unsigned)(-altDiff + 0.5f));
        } else {
            SKY_SPRINTF(gateTag, "[G%u:%uM OK]", (unsigned)gate->id, distInt);
        }

        const int tagLen = (int)strlen(gateTag);
        int tagCol = (int)(centerCol + 0.5f) - (tagLen / 2);

        int tagRow = maxGateRow + 1;
        if (tagRow > canvas->rows - 3) {
            tagRow = (minGateRow >= 4) ? (minGateRow - 1) : (int)(centerRow + 0.5f);
        }
        if (tagRow < 2) tagRow = 2;
        if (tagRow > canvas->rows - 3) tagRow = canvas->rows - 3;

        const int minSafeCol = (tagRow >= 11) ? 13 : ((tagRow <= 3) ? 11 : 2);
        if (tagCol < minSafeCol) tagCol = minSafeCol;
        if (tagCol > canvas->cols - tagLen - 2) tagCol = canvas->cols - tagLen - 2;

        skyCanvasWriteString(canvas, tagCol, tagRow, gateTag, SKY_RING_COLOR_PAGE_AMBER, useColor);
    }

    return onScreen;
}

static void modGatesRender(skyOsdContext_t *ctx) {
    if (ctx->rt->state != SKY_RING_STATE_STANDBY && ctx->rt->state != SKY_RING_STATE_ACTIVE) {
        return;
    }
    const uint8_t gateCount = (ctx->rt->gateCount >= 1u && ctx->rt->gateCount <= SKY_RING_MAX_GATES)
        ? ctx->rt->gateCount
        : SKY_RING_DEFAULT_GATES;
    const uint8_t g0 = (ctx->rt->activeGateIdx < gateCount) ? ctx->rt->activeGateIdx : 0u;
    for (uint8_t step = (uint8_t)(gateCount - 1u); step >= 1u; step--) {
        const uint8_t gIdx = (uint8_t)((g0 + step) % gateCount);
        skyModGatesRenderSingle(ctx, &ctx->rt->gates[gIdx], step);
    }
    skyModGatesRenderSingle(ctx, &ctx->rt->gates[g0], 0);
}

const skyOsdModule_t SKY_MOD_GATES = {
    .name   = "gates_3d",
    .init   = NULL,
    .reset  = NULL,
    .update = NULL,
    .render = modGatesRender
};

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
