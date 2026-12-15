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

// Initialize a skyRaceMap_t with the default 8-gate South-West Oval fallback course
void skyCourseInitDefaultMap(skyRaceMap_t *outMap);

// Validate and clamp a skyRaceMap_t in place (returns false if gateCount < 1 or > SKY_RING_MAX_GATES)
bool skyCourseValidateAndSanitizeMap(skyRaceMap_t *map);

// Compute deterministic IEEE 802.3 CRC-32 verification hash over active gate geometry & race rules
uint32_t skyCourseComputeTrackCrc32(const skyRingRuntime_t *rt);

// Anchor the active 1..20 gate 3D Sky Circuit at (anchorEastM, anchorNorthM) applying rt->map.headingDeg
void skyCourseAnchorCircuitAt(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config,
                              float anchorEastM, float anchorNorthM);

// Reset course state, timers, and anchor to Homepoint (0,0)
void skyCourseReset(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config);

// Reset the current attempt (Gate 1/N, Lap 1/totalLaps, run/lap timers, and track layout) while preserving GPS Home & pack history
void skyCourseResetAttempt(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config, bool armed, uint32_t nowMs);

// Check 3D plane-crossing collision against the active gate (enterable from both sides / any approach angle)
bool skyCourseEvaluateGateCrossing(skyRingRuntime_t *rt,
                                   const osdSkyRingsConfig_t *config,
                                   const skySensorInput_t *sensors,
                                   uint32_t nowMs);

// Advance the race state machine (Standby 5s countdown -> Active race timer -> RTB landing -> Finished)
void skyCourseStepStateMachine(skyRingRuntime_t *rt,
                               const osdSkyRingsConfig_t *config,
                               const skySensorInput_t *sensors,
                               uint32_t nowMs);

#ifdef __cplusplus
}
#endif
