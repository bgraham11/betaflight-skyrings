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

// Lock GPS Home coordinates into runtime state and sync with Betaflight GPS_home
void skyPoseLockGpsHomeOrigin(skyRingRuntime_t *rt, int32_t lat, int32_t lon);

// Pure 1-step 60Hz complementary dead-reckoning filter update (unit-testable without globals)
void skyPoseStepComplementaryFilter(float *estX, float *estY, float *estZ,
                                    float gpsEastM, float gpsNorthM, float baroAltM,
                                    float velEastMs, float velNorthMs,
                                    float dt, float alpha);

// Read live Betaflight/Shim sensor globals, manage pre-arm/arm origin transitions, and update 60Hz pose
void skyPoseUpdateFromSensors(skyRingRuntime_t *rt,
                              skySensorInput_t *sensors,
                              const osdSkyRingsConfig_t *config,
                              uint32_t currentTimeUs);

#ifdef __cplusplus
}
#endif
