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

#include "sky_course.h"
#include "sky_math3d.h"
#include "sky_session.h"

// Factory Fallback Map ("SW OVAL") — used only on blank EEPROM or explicit unit-test initialization.
// Stored in 1:1 decimeters (0.1m units) relative to [H] launchpad, South-West 225 deg, 51m-59m altitude.
static const int16_t kDefaultFallbackGatesDm[SKY_RING_DEFAULT_GATES][3] = {
    {  -509, 520,  -509 }, // Gate 1: Start / Finish Portal South-West (-50.9m E, 52.0m Alt, -50.9m N)
    { -1358, 550,  -509 }, // Gate 2: Climbing Right Sweeper
    { -1994, 580,  -636 }, // Gate 3: Far-Right High Corner
    { -1655, 590, -1315 }, // Gate 4: Far Apex Cross-Over
    {  -976, 570, -1824 }, // Gate 5: Far-Left High Turn
    {  -255, 540, -1612 }, // Gate 6: Left Mid-Field Descent
    {    42, 510,  -976 }, // Gate 7: Near-Left Low Corner
    {  -106, 510,  -403 }  // Gate 8: Base Turn into Start/Finish
};

void skyCourseInitDefaultMap(skyRaceMap_t *outMap) {
    if (!outMap) {
        return;
    }
    memset(outMap, 0, sizeof(*outMap));
    outMap->trackId      = 0u;
    outMap->gateCount    = SKY_RING_DEFAULT_GATES;
    outMap->gateRadiusDm = 40u;
    outMap->totalLaps    = 2u;
    outMap->headingDeg   = 0;
    strncpy(outMap->trackName, "SW OVAL", SKY_RING_TRACK_NAME_MAX - 1);
    outMap->trackName[SKY_RING_TRACK_NAME_MAX - 1] = '\0';
    for (uint8_t i = 0; i < SKY_RING_DEFAULT_GATES; i++) {
        outMap->gatesDm[i][0] = kDefaultFallbackGatesDm[i][0];
        outMap->gatesDm[i][1] = kDefaultFallbackGatesDm[i][1];
        outMap->gatesDm[i][2] = kDefaultFallbackGatesDm[i][2];
    }
}

bool skyCourseValidateAndSanitizeMap(skyRaceMap_t *map) {
    if (!map) {
        return false;
    }
    if (map->gateCount < 1u || map->gateCount > SKY_RING_MAX_GATES) {
        return false;
    }
    if (map->gateRadiusDm < 15u || map->gateRadiusDm > 100u) {
        return false;
    }
    if (map->totalLaps < 1u || map->totalLaps > SKY_RING_MAX_LAPS) {
        return false;
    }

    int32_t hdg = (int32_t)map->headingDeg % 360;
    if (hdg < 0) {
        hdg += 360;
    }
    map->headingDeg = (int16_t)hdg;

    map->trackName[SKY_RING_TRACK_NAME_MAX - 1] = '\0';
    if (map->trackName[0] == '\0') {
        strncpy(map->trackName, "CUSTOM MAP", SKY_RING_TRACK_NAME_MAX - 1);
        map->trackName[SKY_RING_TRACK_NAME_MAX - 1] = '\0';
    } else {
        for (uint8_t i = 0; i < SKY_RING_TRACK_NAME_MAX && map->trackName[i] != '\0'; i++) {
            char c = map->trackName[i];
            if (c >= 'a' && c <= 'z') {
                c = (char)(c - 'a' + 'A');
            } else if (c < 32 || c > 126) {
                c = ' ';
            }
            map->trackName[i] = c;
        }
    }

    const int16_t minAltDm = (int16_t)(SKY_RING_ALT_MIN_M * 10.0f);
    const int16_t maxAltDm = (int16_t)(SKY_RING_ALT_MAX_M * 10.0f);
    for (uint8_t i = 0; i < map->gateCount; i++) {
        if (map->gatesDm[i][1] < minAltDm) {
            map->gatesDm[i][1] = minAltDm;
        } else if (map->gatesDm[i][1] > maxAltDm) {
            map->gatesDm[i][1] = maxAltDm;
        }
    }
    return true;
}

static uint32_t crc32UpdateByte(uint32_t crc, uint8_t b) {
    crc ^= (uint32_t)b;
    for (int bit = 0; bit < 8; bit++) {
        if (crc & 1u) {
            crc = (crc >> 1) ^ 0xEDB88320u;
        } else {
            crc >>= 1;
        }
    }
    return crc;
}

static uint32_t crc32UpdateInt16(uint32_t crc, int16_t val) {
    const uint16_t u = (uint16_t)val;
    crc = crc32UpdateByte(crc, (uint8_t)(u & 0xFFu));
    crc = crc32UpdateByte(crc, (uint8_t)((u >> 8) & 0xFFu));
    return crc;
}

uint32_t skyCourseComputeTrackCrc32(const skyRingRuntime_t *rt) {
    if (!rt) {
        return 0u;
    }
    const uint8_t gateCount = (rt->gateCount >= 1u && rt->gateCount <= SKY_RING_MAX_GATES)
        ? rt->gateCount
        : SKY_RING_DEFAULT_GATES;

    uint32_t crc = 0xFFFFFFFFu;
    crc = crc32UpdateByte(crc, rt->map.trackId);
    crc = crc32UpdateByte(crc, gateCount);
    crc = crc32UpdateByte(crc, rt->map.totalLaps);
    crc = crc32UpdateByte(crc, rt->map.gateRadiusDm);
    crc = crc32UpdateInt16(crc, rt->map.headingDeg);

    for (uint8_t i = 0; i < gateCount; i++) {
        const int16_t xDm = (int16_t)(rt->gates[i].x * 10.0f + (rt->gates[i].x >= 0.0f ? 0.5f : -0.5f));
        const int16_t yDm = (int16_t)(rt->gates[i].y * 10.0f + (rt->gates[i].y >= 0.0f ? 0.5f : -0.5f));
        const int16_t zDm = (int16_t)(rt->gates[i].z * 10.0f + (rt->gates[i].z >= 0.0f ? 0.5f : -0.5f));
        const int16_t rDm = (int16_t)(rt->gates[i].radius * 10.0f + 0.5f);
        crc = crc32UpdateInt16(crc, xDm);
        crc = crc32UpdateInt16(crc, yDm);
        crc = crc32UpdateInt16(crc, zDm);
        crc = crc32UpdateInt16(crc, rDm);
    }
    return ~crc;
}

void skyCourseAnchorCircuitAt(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config,
                              float anchorEastM, float anchorNorthM) {
    if (!rt) {
        return;
    }
    if (!skyCourseValidateAndSanitizeMap(&rt->map)) {
        skyCourseInitDefaultMap(&rt->map);
    }

    const uint8_t gateCount = rt->map.gateCount;
    rt->gateCount      = gateCount;
    rt->activeTrackId  = rt->map.trackId;
    strncpy(rt->activeTrackName, rt->map.trackName, SKY_RING_TRACK_NAME_MAX - 1);
    rt->activeTrackName[SKY_RING_TRACK_NAME_MAX - 1] = '\0';

    const uint8_t radiusDm = (config && config->gateRadiusDm >= 15u && config->gateRadiusDm <= 100u)
        ? config->gateRadiusDm
        : rt->map.gateRadiusDm;
    rt->map.gateRadiusDm = radiusDm;
    const float gateRadius = (float)radiusDm * 0.1f;

    if (config && config->totalLaps >= 1u && config->totalLaps <= SKY_RING_MAX_LAPS) {
        rt->map.totalLaps = config->totalLaps;
    }

    const float hdgRad = (float)rt->map.headingDeg * (SKY_PI / 180.0f);
    const float ch = (rt->map.headingDeg == 0) ? 1.0f : cosf(hdgRad);
    const float sh = (rt->map.headingDeg == 0) ? 0.0f : sinf(hdgRad);

    rt->courseAnchorX = anchorEastM;
    rt->courseAnchorZ = anchorNorthM;

    for (uint8_t i = 0; i < gateCount; i++) {
        const float bx = (float)rt->map.gatesDm[i][0] * 0.1f;
        const float by = (float)rt->map.gatesDm[i][1] * 0.1f;
        const float bz = (float)rt->map.gatesDm[i][2] * 0.1f;

        rt->gates[i].id     = (uint8_t)(i + 1u);
        rt->gates[i].x      = anchorEastM  + (bx * ch + bz * sh);
        rt->gates[i].y      = by;
        rt->gates[i].z      = anchorNorthM + (-bx * sh + bz * ch);
        rt->gates[i].radius = gateRadius;
    }

    for (uint8_t i = 0; i < gateCount; i++) {
        if (gateCount == 1u) {
            skyMathOrientGate(&rt->gates[i],
                              rt->gates[i].x - anchorEastM,
                              rt->gates[i].z - anchorNorthM);
        } else if (gateCount == 2u) {
            const uint8_t other = (uint8_t)(1u - i);
            skyMathOrientGate(&rt->gates[i],
                              rt->gates[other].x - rt->gates[i].x,
                              rt->gates[other].z - rt->gates[i].z);
        } else {
            const uint8_t prev = (uint8_t)((i + gateCount - 1u) % gateCount);
            const uint8_t next = (uint8_t)((i + 1u) % gateCount);
            skyMathOrientGate(&rt->gates[i],
                              rt->gates[next].x - rt->gates[prev].x,
                              rt->gates[next].z - rt->gates[prev].z);
        }
    }

    const float g0dx = rt->gates[0].x - anchorEastM;
    const float g0dz = rt->gates[0].z - anchorNorthM;
    if ((g0dx * g0dx + g0dz * g0dz) > 0.25f) {
        rt->courseHeadingRad = atan2f(g0dx, g0dz);
        if (rt->courseHeadingRad < 0.0f) {
            rt->courseHeadingRad += 2.0f * SKY_PI;
        }
    } else {
        rt->courseHeadingRad = hdgRad;
    }

    rt->trackCrc32 = skyCourseComputeTrackCrc32(rt);
}

void skyCourseReset(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config) {
    if (!rt) {
        return;
    }
    skyCourseAnchorCircuitAt(rt, config, 0.0f, 0.0f);
    rt->activeGateIdx       = 0;
    rt->currentLap          = 1;
    rt->lapsCompleted       = 0;
    rt->gatesCleared        = 0;
    rt->runStartTimeMs      = 0;
    rt->runTimeMs           = 0;
    rt->currentRunRecorded  = false;
    rt->lapStartTimeMs      = 0;
    rt->lastGateClearMs     = 0;
    rt->gateSplitStartMs    = 0;
    rt->countdownStartMs    = 0;
    rt->countdownBeepSec    = 0;
    rt->bannerExpireMs      = 0;
    rt->bannerText[0]       = '\0';
    rt->approachNormalValid       = false;
    rt->prevGateDistValid         = false;
    rt->prevEvalPosValid          = false;
    rt->gateReattackAssist        = false;
    rt->enteredGateBoxThisPass    = false;
    rt->gateMinDist2D             = 9999.0f;
    rt->prevGateDist2D            = 9999.0f;
    rt->courseAnchoredInSky       = true;
    rt->lastSplitDeltaValid       = false;
    rt->attemptAborted            = false;
    rt->waitingForPrearmCountdown = false;
    rt->state                     = (config && config->mode == SKY_RING_MODE_BENCH_SIM)
                                    ? SKY_RING_STATE_ACTIVE
                                    : SKY_RING_STATE_STANDBY;
}

void skyCourseResetAttempt(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config, bool armed, uint32_t nowMs) {
    if (!rt) {
        return;
    }
    const float homeDist = sqrtf(rt->estX * rt->estX + rt->estZ * rt->estZ);
    const bool isFlying  = armed && (rt->state == SKY_RING_STATE_ACTIVE ||
                                     rt->estY >= SKY_RING_HOME_PAD_ALT_M ||
                                     homeDist >= SKY_RING_HOME_PAD_RADIUS_M);

    if (isFlying && rt->state != SKY_RING_STATE_RTB_LAND && rt->state != SKY_RING_STATE_FINISHED) {
        // Toggled while flying: freeze current run timer and require returning to [H] and landing to reset attempt
        if (rt->state == SKY_RING_STATE_ACTIVE) {
            rt->runTimeMs = (nowMs >= rt->runStartTimeMs) ? (nowMs - rt->runStartTimeMs) : 0u;
        } else {
            rt->runTimeMs = 0u;
        }
        rt->state          = SKY_RING_STATE_RTB_LAND;
        rt->attemptAborted = true;
        beeperConfirmationBeeps(2);
        osdSkyRingsSetBanner(rt, "TIME STOPPED! RTB [H] LAND TO RESET", nowMs, 2000);
        return;
    }

    if (rt->state == SKY_RING_STATE_RTB_LAND && rt->attemptAborted &&
        (rt->estY >= SKY_RING_HOME_PAD_ALT_M || homeDist >= SKY_RING_HOME_PAD_RADIUS_M)) {
        // Still airborne while returning to [H]: remind pilot to return to [H] and land to reset
        beeperConfirmationBeeps(1);
        osdSkyRingsSetBanner(rt, "RTB [H] & LAND TO RESET ATTEMPT", nowMs, 1800);
        return;
    }

    // On the [H] launchpad: reset attempt (Gate 1/N, Lap 1, 0.0S) and trigger the 5-second countdown
    const bool prevResetSwitch = rt->prevResetSwitchActive;
    skyCourseReset(rt, config);
    rt->prevResetSwitchActive     = prevResetSwitch;
    rt->waitingForPrearmCountdown = false;
    rt->countdownStartMs          = nowMs;
    rt->countdownBeepSec          = 6;
    beeperConfirmationBeeps(1);
    osdSkyRingsSetBanner(rt, "5S COUNTDOWN! GET READY!", nowMs, 1200);
}

bool skyCourseEvaluateGateCrossing(skyRingRuntime_t *rt,
                                   const osdSkyRingsConfig_t *config,
                                   const skySensorInput_t *sensors,
                                   uint32_t nowMs) {
    const uint8_t gateCount = (rt->gateCount >= 1u && rt->gateCount <= SKY_RING_MAX_GATES)
        ? rt->gateCount
        : SKY_RING_DEFAULT_GATES;
    if (rt->activeGateIdx >= gateCount) {
        rt->activeGateIdx = 0u;
    }

    const skyRingGate_t *g = &rt->gates[rt->activeGateIdx];
    const float dx = rt->estX - g->x;
    const float dy = rt->estY - g->y;
    const float dz = rt->estZ - g->z;
    const float dist2D = sqrtf(dx * dx + dz * dz);

    // Track closest horizontal approach to detect a narrow fly-by and enable Re-Attack Assist (1.35x capture boost)
    if (!rt->prevGateDistValid || dist2D < rt->gateMinDist2D) {
        rt->gateMinDist2D = dist2D;
    }

    const float assistMult    = rt->gateReattackAssist ? SKY_RING_REATTACK_BOOST : 1.0f;
    const float hitBoundHoriz = g->radius * 1.75f * assistMult; // 7.0m primary horiz radius (9.45m on re-attack)
    const float hitBoundVert  = g->radius * 2.25f * assistMult; // 9.0m primary vert window  (12.15m on re-attack)

    // Lock approach normal & visual billboard plane inside 22m so:
    //   1. Off-center passes (e.g. 4m..6.8m from center) never reset approachNormal before crossing dLong >= 0
    //   2. The 3D gate stays anchored in space inside 22m instead of spinning on a swivel as the pilot flies past
    if (dist2D > SKY_RING_BILLBOARD_LOCK_M) {
        rt->approachNormalX = -dx / dist2D;
        rt->approachNormalZ = -dz / dist2D;
        rt->approachNormalValid = true;
    } else if (!rt->approachNormalValid) {
        if (dist2D > 0.1f) {
            rt->approachNormalX = -dx / dist2D;
            rt->approachNormalZ = -dz / dist2D;
        } else {
            const float yawRad = sensors ? sensors->yawRad : 0.0f;
            rt->approachNormalX = sinf(yawRad);
            rt->approachNormalZ = cosf(yawRad);
        }
        rt->approachNormalValid = true;
    }

    // Longitudinal signed distance along locked approach normal (< 0 on approach, >= 0 on crossing gate plane)
    float dLong = dx * rt->approachNormalX + dz * rt->approachNormalZ;

    // Interpolate exact sub-frame crossing coordinates if crossing the locked gate plane on this step
    float evalDx = dx;
    float evalDy = dy;
    float evalDz = dz;
    float evalDLong = dLong;
    if (rt->prevGateDistValid && rt->prevEvalPosValid && rt->prevGateLongDist < 0.0f && dLong >= 0.0f) {
        const float denom = dLong - rt->prevGateLongDist;
        const float frac  = (denom > 1e-4f) ? (-rt->prevGateLongDist / denom) : 1.0f;
        const float clampedFrac = (frac < 0.0f) ? 0.0f : ((frac > 1.0f) ? 1.0f : frac);
        const float crossX = rt->prevEvalX + (rt->estX - rt->prevEvalX) * clampedFrac;
        const float crossY = rt->prevEvalY + (rt->estY - rt->prevEvalY) * clampedFrac;
        const float crossZ = rt->prevEvalZ + (rt->estZ - rt->prevEvalZ) * clampedFrac;
        evalDx    = crossX - g->x;
        evalDy    = crossY - g->y;
        evalDz    = crossZ - g->z;
        evalDLong = evalDx * rt->approachNormalX + evalDz * rt->approachNormalZ;
    }

    // Horizontal and vertical offsets in the locked gate plane
    const float rx = evalDx - evalDLong * rt->approachNormalX;
    const float rz = evalDz - evalDLong * rt->approachNormalZ;
    const float dHoriz = sqrtf(rx * rx + rz * rz);
    const float dVert  = fabsf(evalDy);
    const float normEllip = (dHoriz * dHoriz) / (hitBoundHoriz * hitBoundHoriz) +
                            (dVert * dVert)   / (hitBoundVert * hitBoundVert);
    bool insideGate = (config && config->useSquareGates)
        ? (dHoriz <= hitBoundHoriz && dVert <= hitBoundVert)
        : (normEllip <= 1.0f);

    // Also evaluate true closest 3D segment approach (eliminates 1/cos(theta) inflation on tight turnarounds)
    if (rt->prevEvalPosValid) {
        const float ux = rt->estX - rt->prevEvalX;
        const float uz = rt->estZ - rt->prevEvalZ;
        const float uLenSq = ux * ux + uz * uz;
        float s = 1.0f;
        if (uLenSq > 1e-5f) {
            s = ((g->x - rt->prevEvalX) * ux + (g->z - rt->prevEvalZ) * uz) / uLenSq;
            if (s < 0.0f) s = 0.0f;
            if (s > 1.0f) s = 1.0f;
        }
        const float qx = (rt->prevEvalX + ux * s) - g->x;
        const float qy = (rt->prevEvalY + (rt->estY - rt->prevEvalY) * s) - g->y;
        const float qz = (rt->prevEvalZ + uz * s) - g->z;
        const float segHoriz = sqrtf(qx * qx + qz * qz);
        const float segVert  = fabsf(qy);
        const float segEllip = (segHoriz * segHoriz) / (hitBoundHoriz * hitBoundHoriz) +
                               (segVert * segVert)   / (hitBoundVert * hitBoundVert);
        const bool segInside = (config && config->useSquareGates)
            ? (segHoriz <= hitBoundHoriz && segVert <= hitBoundVert)
            : (segEllip <= 1.0f);
        if (segInside) {
            rt->enteredGateBoxThisPass = true;
        }
    } else {
        const float initEllip = (dist2D * dist2D) / (hitBoundHoriz * hitBoundHoriz) +
                                (dVert * dVert)   / (hitBoundVert * hitBoundVert);
        const bool initInside = (config && config->useSquareGates)
            ? (dist2D <= hitBoundHoriz && dVert <= hitBoundVert)
            : (initEllip <= 1.0f);
        if (initInside) {
            rt->enteredGateBoxThisPass = true;
        }
    }

    if (rt->prevGateDistValid && rt->prevGateLongDist < 0.0f && dLong >= 0.0f) {
        if (insideGate || rt->enteredGateBoxThisPass) {
            if (rt->state == SKY_RING_STATE_STANDBY) {
                rt->state = SKY_RING_STATE_ACTIVE;
                rt->runStartTimeMs = nowMs;
                rt->lapStartTimeMs = nowMs;
                rt->runTimeMs = 0u;
                skySessionStartRun(rt, sensors, nowMs);
            }
            // Gate Hit!
            const uint8_t clearedIdx = rt->activeGateIdx;
            rt->gatesCleared++;
            if (!rt->lastFlightCompleted && rt->gatesCleared > rt->lastFlightGatesCleared) {
                rt->lastFlightGatesCleared = rt->gatesCleared;
            }
            rt->lastGateClearMs = nowMs;
            skySessionRecordGateSplit(rt, clearedIdx, nowMs);
            beeperConfirmationBeeps(1);

            rt->activeGateIdx          = (uint8_t)((rt->activeGateIdx + 1u) % gateCount);
            rt->approachNormalValid    = false;
            rt->prevGateDistValid      = false;
            rt->prevEvalPosValid       = false;
            rt->gateReattackAssist     = false;
            rt->enteredGateBoxThisPass = false;
            rt->gateMinDist2D          = 9999.0f;
            rt->prevGateDist2D         = 9999.0f;

            // Unified Circuit Mode: Check lap completion when wrapping around to Gate 1 after clearing all N gates
            if (rt->activeGateIdx == 0u && rt->gatesCleared >= gateCount) {
                rt->lastLapTimeMs    = nowMs - rt->lapStartTimeMs;
                rt->lapStartTimeMs   = nowMs;
                rt->gateSplitStartMs = nowMs;
                rt->lapsCompleted    = rt->currentLap;
                const bool isNewBestLap = (rt->bestLapTimeMs == 0u || rt->lastLapTimeMs < rt->bestLapTimeMs);
                if (isNewBestLap) {
                    rt->bestLapTimeMs = rt->lastLapTimeMs;
                }
                skySessionRecordLapComplete(rt, rt->currentLap, rt->lastLapTimeMs, isNewBestLap);

                const uint8_t totalLaps = (rt->map.totalLaps >= 1u)
                    ? rt->map.totalLaps
                    : ((config && config->totalLaps >= 1u) ? config->totalLaps : 2u);
                if (rt->currentLap >= totalLaps) {
                    rt->runTimeMs              = (nowMs >= rt->runStartTimeMs) ? (nowMs - rt->runStartTimeMs) : 0u;
                    rt->lastFlightCompleted    = true;
                    rt->lastFlightCourseTimeMs = rt->runTimeMs;
                    rt->lastFlightGatesCleared = rt->gatesCleared;
                    rt->state                  = SKY_RING_STATE_RTB_LAND;
                    skySessionCommitRun(rt, config, sensors, true);
                    beeperConfirmationBeeps(2);
                    char doneMsg[36];
                    SKY_SPRINTF(doneMsg, "DONE %u.%uS! RTB [H] PAD",
                                (unsigned)(rt->runTimeMs / 1000u),
                                (unsigned)((rt->runTimeMs % 1000u) / 100u));
                    osdSkyRingsSetBanner(rt, doneMsg, nowMs, 3000);
                } else {
                    rt->currentLap++;
                    char lapMsg[36];
                    SKY_SPRINTF(lapMsg, "LAP %u.%uS! LAP %u GO!",
                                (unsigned)(rt->lastLapTimeMs / 1000u),
                                (unsigned)((rt->lastLapTimeMs % 1000u) / 100u),
                                (unsigned)rt->currentLap);
                    osdSkyRingsSetBanner(rt, lapMsg, nowMs, 1800);
                }
            } else {
                char gateMsg[36];
                if (rt->lastSplitDeltaValid) {
                    const int32_t dMs = rt->lastSplitDeltaMs;
                    const uint32_t absMs = (uint32_t)(dMs < 0 ? -dMs : dMs);
                    const char signChar = (dMs <= 0) ? '-' : '+';
                    SKY_SPRINTF(gateMsg, "G%u/%u %c%u.%uS VS %s",
                                (unsigned)(clearedIdx + 1u), (unsigned)gateCount,
                                signChar,
                                (unsigned)(absMs / 1000u),
                                (unsigned)((absMs % 1000u) / 100u),
                                rt->ghost.pilotName);
                } else {
                    SKY_SPRINTF(gateMsg, "GATE %u/%u CLEAR!",
                                (unsigned)(clearedIdx + 1u), (unsigned)gateCount);
                }
                osdSkyRingsSetBanner(rt, gateMsg, nowMs, 1200);
            }
            return true;
        }
    }

    // Missed-Gate Re-Attack Assist:
    // If pilot flew within 22m of the gate and has now passed the gate plane (dLong > 2.5m) while receding,
    // enable 1.35x capture boost and re-orient the gate toward the pilot's turnaround position.
    if (rt->prevGateDistValid &&
        rt->gateMinDist2D <= SKY_RING_REATTACK_TRIGGER_M &&
        dLong > 2.5f &&
        dist2D > rt->prevGateDist2D &&
        dist2D > 0.1f) {
        rt->gateReattackAssist     = true;
        rt->enteredGateBoxThisPass = false;
        rt->approachNormalX = -dx / dist2D;
        rt->approachNormalZ = -dz / dist2D;
        dLong = -dist2D;
    }

    rt->prevGateLongDist  = dLong;
    rt->prevGateDist2D    = dist2D;
    rt->prevGateDistValid = true;
    rt->prevEvalX         = rt->estX;
    rt->prevEvalY         = rt->estY;
    rt->prevEvalZ         = rt->estZ;
    rt->prevEvalPosValid  = true;
    return false;
}

void skyCourseStepStateMachine(skyRingRuntime_t *rt,
                               const osdSkyRingsConfig_t *config,
                               const skySensorInput_t *sensors,
                               uint32_t nowMs) {
    // Rising-edge detection on RC Reset Button (BOXUSER1 / "SKY RESET" or in-flight BOXPREARM)
    const bool resetBtn = (sensors != NULL && sensors->resetButtonPressed);
    const bool resetRisingEdge = (resetBtn && !rt->prevResetSwitchActive);
    rt->prevResetSwitchActive = resetBtn;

    if (resetRisingEdge) {
        if ((sensors && sensors->armed) ||
            rt->state == SKY_RING_STATE_RTB_LAND ||
            rt->state == SKY_RING_STATE_FINISHED) {
            skyCourseResetAttempt(rt, config, sensors && sensors->armed, nowMs);
            return;
        }
    }

    if (rt->state == SKY_RING_STATE_STANDBY) {
        if (sensors && sensors->armed) {
            if (rt->waitingForPrearmCountdown) {
                return;
            }
            const uint32_t armedElapsedMs = (nowMs >= rt->countdownStartMs)
                ? (nowMs - rt->countdownStartMs)
                : 0u;
            if (armedElapsedMs >= SKY_RING_COUNTDOWN_MS) {
                rt->state = SKY_RING_STATE_ACTIVE;
                rt->runStartTimeMs = nowMs;
                rt->lapStartTimeMs = nowMs;
                rt->runTimeMs = 0u;
                skySessionStartRun(rt, sensors, nowMs);
                beeperConfirmationBeeps(2);
                osdSkyRingsSetBanner(rt, "GO! GO! GO! TIMER STARTED!", nowMs, 1500);
            } else {
                const uint8_t remSec = (uint8_t)((SKY_RING_COUNTDOWN_MS - armedElapsedMs + 999u) / 1000u);
                if (remSec <= 3u && remSec != rt->countdownBeepSec) {
                    rt->countdownBeepSec = remSec;
                    beeperConfirmationBeeps(1);
                }
            }
            skyCourseEvaluateGateCrossing(rt, config, sensors, nowMs);
        }
    } else if (rt->state == SKY_RING_STATE_ACTIVE) {
        rt->runTimeMs = (nowMs >= rt->runStartTimeMs) ? (nowMs - rt->runStartTimeMs) : 0u;
        skySessionStepTelemetryAndTrace(rt, sensors, nowMs);
        skyCourseEvaluateGateCrossing(rt, config, sensors, nowMs);
    } else if (rt->state == SKY_RING_STATE_RTB_LAND) {
        const float homeDist = sqrtf(rt->estX * rt->estX + rt->estZ * rt->estZ);
        if (rt->attemptAborted) {
            // Current time remains stopped (`rt->runTimeMs` frozen) until drone returns to [H] and lands
            if (rt->estY < SKY_RING_HOME_PAD_ALT_M && homeDist < SKY_RING_HOME_PAD_RADIUS_M) {
                const bool prevResetSwitch = rt->prevResetSwitchActive;
                skyCourseReset(rt, config);
                rt->prevResetSwitchActive     = prevResetSwitch;
                rt->waitingForPrearmCountdown = (sensors != NULL && sensors->armed);
                beeperConfirmationBeeps(1);
                osdSkyRingsSetBanner(rt, "ATTEMPT RESET! PREARM FOR 5S COUNT", nowMs, 2000);
            }
        } else {
            rt->runTimeMs              = (nowMs >= rt->runStartTimeMs) ? (nowMs - rt->runStartTimeMs) : 0u;
            rt->lastFlightCompleted    = true;
            rt->lastFlightCourseTimeMs = rt->runTimeMs;
            skySessionCommitRun(rt, config, sensors, true);
            const bool isDisarmed  = (sensors != NULL && !sensors->armed);
            const bool landedAtPad = (rt->estY < SKY_RING_HOME_PAD_ALT_M && homeDist < SKY_RING_HOME_PAD_RADIUS_M);
            if (isDisarmed || (sensors == NULL && landedAtPad)) {
                rt->state = SKY_RING_STATE_FINISHED;
                skySessionCommitRun(rt, config, sensors, true);
                char finMsg[36];
                SKY_SPRINTF(finMsg, "RUN #%u DONE IN %u.%uS!",
                            (unsigned)rt->packRunCount,
                            (unsigned)(rt->runTimeMs / 1000u),
                            (unsigned)((rt->runTimeMs % 1000u) / 100u));
                osdSkyRingsSetBanner(rt, finMsg, nowMs, 3500);
            }
        }
    }
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
