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

#include "sky_session.h"

// Placed in CCMRAM on F4 targets (SKY_FASTRAM) and BSS on larger-SRAM targets:
// 2400 samples * 8B * 2 = 38.4 KB + 800 B lap tables = 39.2 KB CCMRAM (zero main SRAM consumed)
static SKY_FASTRAM skyFlightSample_t s_activeTrace[SKY_RING_MAX_TRACE_SAMPLES];
static SKY_FASTRAM skyFlightSample_t s_savedTrace[SKY_RING_MAX_TRACE_SAMPLES];
static SKY_FASTRAM uint32_t          s_activeLapTimesMs[SKY_RING_MAX_LAPS];
static SKY_FASTRAM uint32_t          s_savedLapTimesMs[SKY_RING_MAX_LAPS];

static int16_t clampToInt16(float val) {
    if (val > 32767.0f) return 32767;
    if (val < -32768.0f) return -32768;
    return (int16_t)(val >= 0.0f ? (val + 0.5f) : (val - 0.5f));
}

void skySessionClearSavedBuffers(skyRingRuntime_t *rt) {
    memset(s_activeTrace, 0, sizeof(s_activeTrace));
    memset(s_savedTrace, 0, sizeof(s_savedTrace));
    memset(s_activeLapTimesMs, 0, sizeof(s_activeLapTimesMs));
    memset(s_savedLapTimesMs, 0, sizeof(s_savedLapTimesMs));
    if (rt) {
        rt->activeTraceCount     = 0u;
        rt->savedTraceCount      = 0u;
        rt->savedTraceRunTimeMs  = 0u;
        rt->savedTraceTrackCrc32 = 0u;
        rt->activeLapCount       = 0u;
        rt->savedLapCount        = 0u;
        rt->savedLapTrackCrc32   = 0u;
    }
}

void skySessionStartRun(skyRingRuntime_t *rt, const skySensorInput_t *sensors, uint32_t nowMs) {
    if (!rt) {
        return;
    }
    rt->gateSplitStartMs    = nowMs;
    rt->lastTraceSampleMs   = 0u;
    rt->activeTraceCount    = 0u;
    rt->activeLapCount      = 0u;
    rt->lapsCompleted       = 0u;
    rt->lastSplitDeltaMs    = 0;
    rt->lastSplitDeltaValid = false;

    for (uint8_t i = 0; i < SKY_RING_MAX_GATES; i++) {
        rt->currentLapGateSplitsMs[i] = 0u;
        rt->bestLapGateSplitsMs[i]    = 0u;
    }
    for (uint8_t i = 0; i < SKY_RING_MAX_LAPS; i++) {
        s_activeLapTimesMs[i] = 0u;
    }

    rt->runStartCentivolts = (sensors && sensors->batteryCentivolts > 0u) ? sensors->batteryCentivolts : getBatteryVoltage();
    rt->runStartMah        = sensors ? sensors->mahDrawn : (uint16_t)(getMAhDrawn() > 0 ? getMAhDrawn() : 0);
    rt->runPeakCentiAmps   = sensors ? sensors->centiAmps : 0u;
    rt->runMaxSpeedCms     = sensors ? sensors->groundSpeedCms : gpsSol.groundSpeed;
    rt->runMaxAltDm        = clampToInt16(rt->estY * 10.0f);
    rt->runMinSats         = sensors ? sensors->numSats : gpsSol.numSat;
    rt->runMaxSats         = rt->runMinSats;
}

void skySessionStepTelemetryAndTrace(skyRingRuntime_t *rt, const skySensorInput_t *sensors, uint32_t nowMs) {
    if (!rt) {
        return;
    }

    const uint16_t speedCms  = sensors ? sensors->groundSpeedCms : gpsSol.groundSpeed;
    const uint16_t centiAmps = sensors ? sensors->centiAmps : (uint16_t)(getAmperage() > 0 ? getAmperage() : 0);
    const uint8_t  sats      = sensors ? sensors->numSats : gpsSol.numSat;
    const int16_t  altDm     = clampToInt16(rt->estY * 10.0f);

    if (speedCms > rt->runMaxSpeedCms) {
        rt->runMaxSpeedCms = speedCms;
    }
    if (centiAmps > rt->runPeakCentiAmps) {
        rt->runPeakCentiAmps = centiAmps;
    }
    if (altDm > rt->runMaxAltDm) {
        rt->runMaxAltDm = altDm;
    }
    if (sats > 0u) {
        if (rt->runMinSats == 0u || sats < rt->runMinSats) {
            rt->runMinSats = sats;
        }
        if (sats > rt->runMaxSats) {
            rt->runMaxSats = sats;
        }
    }

    // Record 4Hz (every 250ms) 3D flight trajectory sample up to 2400 samples (10 full minutes)
    if (rt->activeTraceCount == 0u || (nowMs >= rt->lastTraceSampleMs && (nowMs - rt->lastTraceSampleMs) >= SKY_RING_TRACE_INTERVAL_MS)) {
        if (rt->activeTraceCount < SKY_RING_MAX_TRACE_SAMPLES) {
            skyFlightSample_t *s = &s_activeTrace[rt->activeTraceCount++];
            s->eastDm  = clampToInt16(rt->estX * 10.0f);
            s->altDm   = altDm;
            s->northDm = clampToInt16(rt->estZ * 10.0f);

            float yawDeg = (sensors ? sensors->yawRad : 0.0f) * (180.0f / SKY_PI);
            while (yawDeg < 0.0f) yawDeg += 360.0f;
            while (yawDeg >= 360.0f) yawDeg -= 360.0f;
            s->yawDeg = (int16_t)(yawDeg + 0.5f);
        }
        rt->lastTraceSampleMs = nowMs;
    }
}

uint16_t skySessionRecordGateSplit(skyRingRuntime_t *rt, uint8_t clearedGateIdx, uint32_t nowMs) {
    if (!rt || clearedGateIdx >= SKY_RING_MAX_GATES) {
        return 0u;
    }
    const uint32_t refMs = (rt->gateSplitStartMs > 0u) ? rt->gateSplitStartMs : rt->runStartTimeMs;
    const uint32_t splitElapsed = (nowMs >= refMs) ? (nowMs - refMs) : 0u;
    const uint16_t splitMs = (splitElapsed > 65535u) ? 65535u : (uint16_t)splitElapsed;

    rt->currentLapGateSplitsMs[clearedGateIdx] = splitMs;
    if (rt->bestLapGateSplitsMs[clearedGateIdx] == 0u) {
        rt->bestLapGateSplitsMs[clearedGateIdx] = splitMs;
    }
    rt->gateSplitStartMs = nowMs;

    // Evaluate Friend Ghost Split Delta if a matching challenge is active
    const uint8_t ghostGates = (rt->ghost.gateCount >= 1u && rt->ghost.gateCount <= SKY_RING_MAX_GATES)
        ? rt->ghost.gateCount
        : rt->gateCount;
    if (rt->ghost.active &&
        clearedGateIdx < ghostGates &&
        (rt->ghost.trackCrc32 == 0u || rt->ghost.trackCrc32 == rt->trackCrc32)) {
        uint32_t myLapCumMs = 0u;
        uint32_t ghostLapCumMs = 0u;
        for (uint8_t i = 0; i <= clearedGateIdx; i++) {
            myLapCumMs    += (uint32_t)rt->currentLapGateSplitsMs[i];
            ghostLapCumMs += (uint32_t)rt->ghost.targetGateSplitsMs[i];
        }
        if (ghostLapCumMs > 0u) {
            rt->lastSplitDeltaMs    = (int32_t)myLapCumMs - (int32_t)ghostLapCumMs;
            rt->lastSplitDeltaValid = true;
        }
    }

    return splitMs;
}

void skySessionRecordLapComplete(skyRingRuntime_t *rt, uint8_t completedLapOneBased, uint32_t lapDurationMs, bool isNewBestLap) {
    if (!rt) {
        return;
    }
    if (completedLapOneBased >= 1u && completedLapOneBased <= SKY_RING_MAX_LAPS) {
        s_activeLapTimesMs[completedLapOneBased - 1u] = lapDurationMs;
        if (completedLapOneBased > rt->activeLapCount) {
            rt->activeLapCount = completedLapOneBased;
        }
    }
    if (isNewBestLap) {
        for (uint8_t i = 0; i < SKY_RING_MAX_GATES; i++) {
            rt->bestLapGateSplitsMs[i] = rt->currentLapGateSplitsMs[i];
        }
    }
}

void skySessionCommitRun(skyRingRuntime_t *rt, const osdSkyRingsConfig_t *config,
                         const skySensorInput_t *sensors, bool completed) {
    if (!rt) {
        return;
    }

    rt->lastRunTimeMs = rt->runTimeMs;
    uint8_t slotIdx = 0u;

    if (!rt->currentRunRecorded) {
        if (rt->packRunCount < SKY_RING_MAX_PACK_RUNS) {
            slotIdx = rt->packRunCount++;
        } else {
            for (uint8_t i = 0; i < SKY_RING_MAX_PACK_RUNS - 1; i++) {
                rt->packRunTimesMs[i] = rt->packRunTimesMs[i + 1];
                rt->packRuns[i]       = rt->packRuns[i + 1];
            }
            slotIdx = SKY_RING_MAX_PACK_RUNS - 1;
        }
        rt->currentRunRecorded = true;
    } else if (rt->packRunCount > 0u) {
        slotIdx = rt->packRunCount - 1u;
    }

    rt->packRunTimesMs[slotIdx] = rt->runTimeMs;

    const uint8_t gateCount = (rt->gateCount >= 1u && rt->gateCount <= SKY_RING_MAX_GATES)
        ? rt->gateCount
        : SKY_RING_DEFAULT_GATES;
    const uint8_t totalLaps = (rt->map.totalLaps >= 1u)
        ? rt->map.totalLaps
        : ((config && config->totalLaps >= 1u) ? config->totalLaps : 2u);

    skyRunRecord_t *rec = &rt->packRuns[slotIdx];
    rec->runTimeMs      = rt->runTimeMs;
    rec->bestLapTimeMs  = (rt->bestLapTimeMs > 0u) ? rt->bestLapTimeMs : rt->runTimeMs;
    rec->trackCrc32     = rt->trackCrc32;
    rec->trackId        = rt->map.trackId;
    rec->gateCount      = gateCount;
    rec->totalLaps      = totalLaps;
    rec->lapsCompleted  = rt->lapsCompleted;
    rec->gatesCleared   = rt->gatesCleared;
    rec->completed      = completed ? 1u : 0u;
    rec->reserved       = 0u;

    for (uint8_t i = 0; i < SKY_RING_MAX_GATES; i++) {
        rec->gateSplitsMs[i] = (rt->bestLapGateSplitsMs[i] > 0u)
            ? rt->bestLapGateSplitsMs[i]
            : rt->currentLapGateSplitsMs[i];
    }

    const uint16_t endVolt = (sensors && sensors->batteryCentivolts > 0u)
        ? sensors->batteryCentivolts
        : getBatteryVoltage();
    const uint16_t endMah  = sensors
        ? sensors->mahDrawn
        : (uint16_t)(getMAhDrawn() > 0 ? getMAhDrawn() : 0);

    rec->startCentivolts   = (rt->runStartCentivolts > 0u) ? rt->runStartCentivolts : endVolt;
    rec->endCentivolts     = endVolt;
    rec->mahConsumed       = (endMah >= rt->runStartMah) ? (endMah - rt->runStartMah) : endMah;
    rec->peakCentiAmps     = rt->runPeakCentiAmps;
    rec->maxGroundSpeedCms = rt->runMaxSpeedCms;
    rec->maxAltDm          = rt->runMaxAltDm;
    rec->minSats           = rt->runMinSats;
    rec->maxSats           = rt->runMaxSats;

    uint32_t bestMs = 0u;
    for (uint8_t i = 0; i < rt->packRunCount; i++) {
        const uint32_t t = rt->packRunTimesMs[i];
        if (t > 0u && (bestMs == 0u || t < bestMs)) {
            bestMs = t;
        }
    }
    rt->bestRunTimeMs = bestMs;

    // Preserve the 4Hz 3D trajectory of this completed run in CCMRAM `s_savedTrace`
    if (rt->activeTraceCount > 0u) {
        rt->savedTraceCount      = rt->activeTraceCount;
        rt->savedTraceRunTimeMs  = rt->runTimeMs;
        rt->savedTraceTrackCrc32 = rt->trackCrc32;
        memcpy(s_savedTrace, s_activeTrace, sizeof(skyFlightSample_t) * rt->activeTraceCount);
    }

    // Preserve up to 100 individual lap times in CCMRAM `s_savedLapTimesMs`
    if (rt->activeLapCount > 0u) {
        rt->savedLapCount      = rt->activeLapCount;
        rt->savedLapTrackCrc32 = rt->trackCrc32;
        memcpy(s_savedLapTimesMs, s_activeLapTimesMs, sizeof(uint32_t) * rt->activeLapCount);
    }
}

void skySessionSetGhostChallenge(skyRingRuntime_t *rt, bool active, uint8_t gateCount,
                                 const char *pilotName, uint32_t trackCrc32,
                                 uint32_t targetRunTimeMs, const uint16_t *targetGateSplitsMs) {
    if (!rt) {
        return;
    }
    if (gateCount < 1u) {
        gateCount = rt->gateCount >= 1u ? rt->gateCount : SKY_RING_DEFAULT_GATES;
    } else if (gateCount > SKY_RING_MAX_GATES) {
        gateCount = SKY_RING_MAX_GATES;
    }
    rt->ghost.active          = active;
    rt->ghost.gateCount       = gateCount;
    rt->ghost.trackCrc32      = trackCrc32;
    rt->ghost.targetRunTimeMs = targetRunTimeMs;
    rt->lastSplitDeltaValid   = false;
    rt->lastSplitDeltaMs      = 0;

    if (pilotName && pilotName[0] != '\0') {
        strncpy(rt->ghost.pilotName, pilotName, SKY_RING_GHOST_NAME_MAX - 1);
        rt->ghost.pilotName[SKY_RING_GHOST_NAME_MAX - 1] = '\0';
    } else {
        strncpy(rt->ghost.pilotName, "RIVAL", SKY_RING_GHOST_NAME_MAX - 1);
        rt->ghost.pilotName[SKY_RING_GHOST_NAME_MAX - 1] = '\0';
    }

    for (uint8_t i = 0; i < SKY_RING_MAX_GATES; i++) {
        rt->ghost.targetGateSplitsMs[i] = (targetGateSplitsMs && i < gateCount) ? targetGateSplitsMs[i] : 0u;
    }
}

const skyFlightSample_t *skySessionGetActiveTrace(void) {
    return s_activeTrace;
}

const skyFlightSample_t *skySessionGetSavedTrace(void) {
    return s_savedTrace;
}

const uint32_t *skySessionGetActiveLapTimes(void) {
    return s_activeLapTimesMs;
}

const uint32_t *skySessionGetSavedLapTimes(void) {
    return s_savedLapTimesMs;
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
