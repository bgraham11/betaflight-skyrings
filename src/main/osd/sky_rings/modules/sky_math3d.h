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

#pragma once

#include "../osd_sky_rings.h"
#include "../bf_osd_shim.h"

#ifdef __cplusplus
extern "C" {
#endif

// Fast Xorshift32 PRNG returning symmetric float in [-1.0f, +1.0f]
float skyMathRandomSymmetric(uint32_t *prngState);

// Compute unit forward normal and horizontal perpendicular axis for a gate
void skyMathOrientGate(skyRingGate_t *g, float dirEast, float dirNorth);

// Transform 3D world ENU point (wx, wy, wz) into Camera Space (xc, yc, zc)
void skyMathWorldToCamera(float wx, float wy, float wz,
                          float estX, float estY, float estZ,
                          float rollRad, float pitchRad, float yawRad,
                          int8_t camUptiltDeg,
                          float *xc, float *yc, float *zc);

// Project Camera Space point onto active OSD grid (53x20 HD 16:9 or 30x16 SD 4:3)
bool skyMathProjectToGrid(float xc, float yc, float zc,
                          int gridCols, int gridRows,
                          float *outCol, float *outRow);

// Compute soft-perspective visual radius boost factor for gates beyond 16m
float skyMathSoftPerspectiveBoost(float distM, uint8_t perspectiveBoostCenti);

// Convert 2D screen/body angle (0 deg = Up/Forward, +90 deg = Right) into Betaflight 16-way arrow symbol (0x60..0x6F)
uint8_t skyMathAngleDegToBfArrowSym(int angleDeg);

#ifdef __cplusplus
}
#endif
