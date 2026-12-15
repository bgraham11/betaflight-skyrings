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

// Reset volatile CCMRAM trace and lap buffers on boot / battery swap
void skySessionClearSavedBuffers(skyRingRuntime_t *rt);

// Initialize per-run telemetry accumulators, split timer, and 4Hz active trace buffer when run starts
void skySessionStartRun(skyRingRuntime_t *rt, const skySensorInput_t *sensors, uint32_t nowMs);

// Sample drone health metrics & append 4Hz (250ms) 3D trajectory breadcrumb during active flight
void skySessionStepTelemetryAndTrace(skyRingRuntime_t *rt, const skySensorInput_t *sensors, uint32_t nowMs);

// Record per-gate split time (ms) when a gate is cleared and compute friend ghost split delta
uint16_t skySessionRecordGateSplit(skyRingRuntime_t *rt, uint8_t clearedGateIdx, uint32_t nowMs);

// Record completed lap time (1..100) and snapshot best-lap gate splits
void skySessionRecordLapComplete(skyRingRuntime_t *rt, uint8_t completedLapOneBased, uint32_t lapDurationMs, bool isNewBestLap);

// Commit completed (or finalized) run into `rt->packRuns[]` and snapshot 4Hz trajectory & 100-lap table
void skySessionCommitRun(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config,
                         const skySensorInput_t *sensors, bool completed);

// Configure or clear a friend ghost challenge (1..20 gates)
void skySessionSetGhostChallenge(skyRingRuntime_t *rt, bool active, uint8_t gateCount,
                                 const char *pilotName, uint32_t trackCrc32,
                                 uint32_t targetRunTimeMs, const uint16_t *targetGateSplitsMs);

// Direct read-only accessors to CCMRAM 4Hz trajectory and 100-lap tables
const skyFlightSample_t *skySessionGetActiveTrace(void);
const skyFlightSample_t *skySessionGetSavedTrace(void);
const uint32_t          *skySessionGetActiveLapTimes(void);
const uint32_t          *skySessionGetSavedLapTimes(void);

#ifdef __cplusplus
}
#endif
