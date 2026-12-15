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

// Check if a grid cell belongs to a reserved Betaflight / DJI HUD telemetry zone
bool skyCanvasIsHudProtectedCell(int col, int row);

// Initialize per-frame virtual canvas dimensions and clear staging buffers
void skyCanvasBeginFrame(skyCanvas_t *canvas, struct displayPort_s *displayPort, skyRingRuntime_t *rt);

// Stage a single glyph into the per-frame compositing buffer (respecting HUD telemetry safe zones)
void skyCanvasWriteTile(skyCanvas_t *canvas, int col, int row, uint8_t ch,
                        skyRingColorPage_e colorPage, bool useFourPageColor);

// Stage a string into the per-frame compositing buffer (skipping spaces so underlying glyphs show through)
void skyCanvasWriteString(skyCanvas_t *canvas, int col, int row, const char *str,
                          skyRingColorPage_e colorPage, bool useFourPageColor);

// Flush staged frame buffer to displayPort using scanline string coalescing for minimal MSP bandwidth
void skyCanvasFlushToDisplayPort(const skyCanvas_t *canvas, struct displayPort_s *displayPort, skyRingRuntime_t *rt);

#ifdef __cplusplus
}
#endif
