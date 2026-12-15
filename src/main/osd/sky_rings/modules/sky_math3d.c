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

#include "sky_math3d.h"

float skyMathRandomSymmetric(uint32_t *prngState) {
    uint32_t s = (prngState && *prngState != 0u) ? *prngState : 0xA53C9E17u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    if (prngState) {
        *prngState = s;
    }
    return ((float)(s & 0xFFFFu) / 32768.0f) - 1.0f;
}

void skyMathOrientGate(skyRingGate_t *g, float dirEast, float dirNorth) {
    float len = sqrtf(dirEast * dirEast + dirNorth * dirNorth);
    if (len < 1e-4f) {
        dirEast = 0.0f;
        dirNorth = 1.0f;
        len = 1.0f;
    }
    g->normalX = dirEast / len;
    g->normalZ = dirNorth / len;
    g->perpX = -g->normalZ;
    g->perpZ =  g->normalX;
}

void skyMathWorldToCamera(float wx, float wy, float wz,
                          float estX, float estY, float estZ,
                          float rollRad, float pitchRad, float yawRad,
                          int8_t camUptiltDeg,
                          float *xc, float *yc, float *zc) {
    const float dx = wx - estX;
    const float dy = wy - estY;
    const float dz = wz - estZ;

    // 1. World-to-Body Yaw (clockwise heading around Y up axis)
    const float cy = cosf(yawRad);
    const float sy = sinf(yawRad);
    const float x1 = dx * cy - dz * sy;
    const float y1 = dy;
    const float z1 = dx * sy + dz * cy;

    // 2. Body Pitch + Physical FPV Camera Uptilt (around X right axis)
    const float camRad = (float)camUptiltDeg * (SKY_PI / 180.0f);
    const float effPitchRad = pitchRad + camRad;
    const float cp = cosf(effPitchRad);
    const float sp = sinf(effPitchRad);
    const float x2 = x1;
    const float y2 = y1 * cp - z1 * sp;
    const float z2 = y1 * sp + z1 * cp;

    // 3. Body Roll (around Z optical axis)
    const float cr = cosf(rollRad);
    const float sr = sinf(rollRad);
    *xc = x2 * cr - y2 * sr;
    *yc = x2 * sr + y2 * cr;
    *zc = z2;
}

bool skyMathProjectToGrid(float xc, float yc, float zc,
                          int gridCols, int gridRows,
                          float *outCol, float *outRow) {
    if (zc <= 0.4f) {
        return false;
    }
    const float fovH = 1.35f;
    // Use physical video aspect ratio (16:9 on HD 53x20 canvas, 4:3 on SD canvas) rather than character cell ratio
    const float aspect = (gridCols >= 40) ? (9.0f / 16.0f) : (3.0f / 4.0f);
    const float fovV = fovH * aspect;
    const float ndcX = xc / (zc * fovH);
    const float ndcY = yc / (zc * fovV);

    *outCol = (ndcX * 0.5f + 0.5f) * (float)gridCols;
    *outRow = (0.5f - ndcY * 0.5f) * (float)gridRows;
    return true;
}

float skyMathSoftPerspectiveBoost(float distM, uint8_t perspectiveBoostCenti) {
    if (distM <= 16.0f) {
        return 1.0f;
    }
    const float boostExp = (perspectiveBoostCenti > 0)
        ? ((float)perspectiveBoostCenti * 0.01f)
        : 0.52f;
    return powf(distM / 16.0f, boostExp);
}

uint8_t skyMathAngleDegToBfArrowSym(int angleDeg) {
    while (angleDeg < 0) {
        angleDeg += 360;
    }
    angleDeg %= 360;
    int sector = (angleDeg * 16 + 180) / 360;
    sector %= 16;
    int symIdx = (16 - sector + 8) % 16;
    return (uint8_t)(SYM_ARROW_SOUTH + symIdx);
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
