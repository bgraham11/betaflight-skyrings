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

#define SKY_MSP_PROTOCOL_VERSION    2u

#define MSP_SKY_GET_STATUS          240u
#define MSP_SKY_GET_TRACK           241u
#define MSP_SKY_SET_TRACK           242u
#define MSP_SKY_GET_SESSION         243u
#define MSP_SKY_GET_TRACE           244u
#define MSP_SKY_SET_GHOST           245u
#define MSP_SKY_GET_LAPS            246u

// Handle raw MSP command payload (called by Betaflight `msp.c` and by `skyMspProcessFrame`)
bool skyMspHandleCommand(uint8_t cmdMSP,
                         const uint8_t *src, uint16_t srcLen,
                         uint8_t *dst, uint16_t dstCap,
                         uint16_t *outLen);

// Process a full MSP v1 wire frame (`$M<` + size + cmd + payload + crc -> `$M>` / `$M!` reply frame).
// Returns total bytes written to `frameOut` (0 if malformed input frame).
uint16_t skyMspProcessFrame(const uint8_t *frameIn, uint16_t frameInLen,
                            uint8_t *frameOut, uint16_t frameOutCap);

#ifdef __cplusplus
}
#endif
