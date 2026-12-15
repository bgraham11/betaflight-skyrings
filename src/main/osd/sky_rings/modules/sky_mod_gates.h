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

extern const skyOsdModule_t SKY_MOD_GATES;

// Direct gate rasterizer entry point (for unit testing individual gate projections)
bool skyModGatesRenderSingle(skyOsdContext_t *ctx, const skyRingGate_t *gate, uint8_t rank);

#ifdef __cplusplus
}
#endif
