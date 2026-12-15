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

#include "sky_msp_ble.h"
#include "sky_course.h"
#include "sky_session.h"

static void putU8(uint8_t *buf, uint16_t *pos, uint8_t v) {
    buf[(*pos)++] = v;
}

static void putU16(uint8_t *buf, uint16_t *pos, uint16_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
}

static void putU32(uint8_t *buf, uint16_t *pos, uint32_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 16) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 24) & 0xFFu);
}

static void putFixedStr(uint8_t *buf, uint16_t *pos, const char *str, uint16_t fieldLen) {
    uint16_t i = 0u;
    if (str) {
        for (; i + 1u < fieldLen && str[i] != '\0'; i++) {
            buf[*pos + i] = (uint8_t)str[i];
        }
    }
    for (; i < fieldLen; i++) {
        buf[*pos + i] = 0u;
    }
    *pos = (uint16_t)(*pos + fieldLen);
}

static uint16_t getU16(const uint8_t *buf, uint16_t offset) {
    return (uint16_t)buf[offset] | ((uint16_t)buf[offset + 1u] << 8);
}

static int16_t getI16(const uint8_t *buf, uint16_t offset) {
    return (int16_t)getU16(buf, offset);
}

static uint32_t getU32(const uint8_t *buf, uint16_t offset) {
    return (uint32_t)buf[offset]
         | ((uint32_t)buf[offset + 1u] << 8)
         | ((uint32_t)buf[offset + 2u] << 16)
         | ((uint32_t)buf[offset + 3u] << 24);
}

bool skyMspHandleCommand(uint8_t cmdMSP,
                         const uint8_t *src, uint16_t srcLen,
                         uint8_t *dst, uint16_t dstCap,
                         uint16_t *outLen) {
    if (!outLen) {
        return false;
    }
    *outLen = 0u;

    skyRingRuntime_t       *rt  = osdSkyRingsGetRuntimeMut();
    osdSkyRingsConfig_t    *cfg = osdSkyRingsGetConfigMut();
    const skySensorInput_t *s   = osdSkyRingsGetSensors();
    if (!rt || !cfg) {
        return false;
    }

    const uint8_t activeGateCount = (rt->gateCount >= 1u && rt->gateCount <= SKY_RING_MAX_GATES)
        ? rt->gateCount
        : SKY_RING_DEFAULT_GATES;

    switch (cmdMSP) {
    case MSP_SKY_GET_STATUS: {
        // 60-byte status & session overview packet (Protocol v2)
        if (dstCap < 60u) {
            return false;
        }
        const bool isArmed = (s && s->armed) || ARMING_FLAG(ARMED);
        uint16_t p = 0u;
        putU8(dst, &p, SKY_MSP_PROTOCOL_VERSION);
        putU8(dst, &p, rt->map.trackId);
        putU8(dst, &p, activeGateCount);
        putU8(dst, &p, (uint8_t)rt->state);
        putU8(dst, &p, rt->map.totalLaps);
        putU8(dst, &p, rt->map.gateRadiusDm);
        putU8(dst, &p, (uint8_t)cfg->camUptiltDeg);
        putU8(dst, &p, cfg->useSquareGates ? 1u : 0u);
        putU32(dst, &p, rt->trackCrc32);
        putU8(dst, &p, rt->packRunCount);
        putU8(dst, &p, isArmed ? 1u : 0u);
        putU16(dst, &p, rt->savedTraceCount > 0u ? rt->savedTraceCount : rt->activeTraceCount);
        putU32(dst, &p, rt->bestRunTimeMs);
        putU32(dst, &p, rt->bestLapTimeMs);
        putU32(dst, &p, rt->lastRunTimeMs);
        putU16(dst, &p, (s && s->batteryCentivolts > 0u) ? s->batteryCentivolts : getBatteryVoltage());
        putU16(dst, &p, s ? s->mahDrawn : (uint16_t)(getMAhDrawn() > 0 ? getMAhDrawn() : 0));
        putU8(dst, &p, s ? s->numSats : gpsSol.numSat);
        putU8(dst, &p, rt->ghost.active ? 1u : 0u);
        putU16(dst, &p, (uint16_t)rt->map.headingDeg);
        putU32(dst, &p, (uint32_t)rt->homeLat);
        putU32(dst, &p, (uint32_t)rt->homeLon);
        putFixedStr(dst, &p, rt->map.trackName, SKY_RING_TRACK_NAME_MAX);
        *outLen = p;
        return true;
    }

    case MSP_SKY_GET_TRACK: {
        // Returns active map header + 1..20 gate coordinates (26 + 6*N bytes)
        const uint16_t needed = (uint16_t)(26u + (uint16_t)activeGateCount * 6u);
        if (dstCap < needed) {
            return false;
        }
        uint16_t p = 0u;
        putU8(dst, &p, rt->map.trackId);
        putU8(dst, &p, activeGateCount);
        putU8(dst, &p, rt->map.gateRadiusDm);
        putU8(dst, &p, rt->map.totalLaps);
        putU16(dst, &p, (uint16_t)rt->map.headingDeg);
        putU32(dst, &p, rt->trackCrc32);
        putFixedStr(dst, &p, rt->map.trackName, SKY_RING_TRACK_NAME_MAX);

        for (uint8_t i = 0; i < activeGateCount; i++) {
            putU16(dst, &p, (uint16_t)rt->map.gatesDm[i][0]);
            putU16(dst, &p, (uint16_t)rt->map.gatesDm[i][1]);
            putU16(dst, &p, (uint16_t)rt->map.gatesDm[i][2]);
        }
        *outLen = p;
        return true;
    }

    case MSP_SKY_SET_TRACK: {
        // Safety interlock: strictly reject map mutation & flash writes while armed
        if ((s && s->armed) || ARMING_FLAG(ARMED)) {
            return false;
        }
        if (!src || srcLen < 62u) {
            return false;
        }

        const uint8_t trackId        = src[0];
        const uint8_t gateCount      = src[1];
        const uint8_t gateRadiusDm   = src[2];
        const uint8_t totalLaps      = src[3];
        const int8_t  camUptiltDeg   = (int8_t)src[4];
        const bool    useSquareGates = (src[5] != 0u);
        const int16_t headingDeg     = getI16(src, 6u);

        if (gateCount < 1u || gateCount > SKY_RING_MAX_GATES) {
            return false;
        }
        const uint16_t expectedLen = (uint16_t)(56u + (uint16_t)gateCount * 6u);
        if (srcLen < expectedLen) {
            return false;
        }
        if (gateRadiusDm < 15u || gateRadiusDm > 100u) {
            return false;
        }
        if (totalLaps < 1u || totalLaps > SKY_RING_MAX_LAPS) {
            return false;
        }
        if (camUptiltDeg < 0 || camUptiltDeg > 60) {
            return false;
        }

        skyRaceMap_t newMap;
        memset(&newMap, 0, sizeof(newMap));
        newMap.trackId      = trackId;
        newMap.gateCount    = gateCount;
        newMap.gateRadiusDm = gateRadiusDm;
        newMap.totalLaps    = totalLaps;
        newMap.headingDeg   = headingDeg;

        memcpy(newMap.trackName, &src[8], SKY_RING_TRACK_NAME_MAX);
        newMap.trackName[SKY_RING_TRACK_NAME_MAX - 1] = '\0';

        char pilotBuf[SKY_RING_CALLSIGN_MAX];
        char craftBuf[SKY_RING_CRAFT_NAME_MAX];
        memcpy(pilotBuf, &src[24], SKY_RING_CALLSIGN_MAX);
        pilotBuf[SKY_RING_CALLSIGN_MAX - 1] = '\0';
        memcpy(craftBuf, &src[40], SKY_RING_CRAFT_NAME_MAX);
        craftBuf[SKY_RING_CRAFT_NAME_MAX - 1] = '\0';

        uint16_t off = 56u;
        for (uint8_t i = 0; i < gateCount; i++) {
            newMap.gatesDm[i][0] = getI16(src, off);
            newMap.gatesDm[i][1] = getI16(src, (uint16_t)(off + 2u));
            newMap.gatesDm[i][2] = getI16(src, (uint16_t)(off + 4u));
            off = (uint16_t)(off + 6u);
        }

        cfg->camUptiltDeg   = camUptiltDeg;
        cfg->useSquareGates = useSquareGates;
        cfg->gateRadiusDm   = gateRadiusDm;
        cfg->totalLaps      = totalLaps;
        osdSkyRingsSetPilotAndCraft(pilotBuf, craftBuf);

        if (!osdSkyRingsLoadMap(&newMap, true)) {
            return false;
        }

        if (dstCap >= 5u) {
            uint16_t p = 0u;
            putU8(dst, &p, rt->map.trackId);
            putU32(dst, &p, rt->trackCrc32);
            *outLen = p;
        }
        return true;
    }

    case MSP_SKY_GET_SESSION: {
        // Returns packRunCount, runIndex, summary telemetry, and 1..20 best-lap gate splits (36 + 2*N bytes)
        uint8_t reqIdx = (src && srcLen >= 1u) ? src[0] : 0xFFu;
        if (reqIdx >= rt->packRunCount) {
            reqIdx = (rt->packRunCount > 0u) ? (uint8_t)(rt->packRunCount - 1u) : 0u;
        }
        const skyRunRecord_t *rec = &rt->packRuns[reqIdx];
        const uint8_t recGates = (rec->gateCount >= 1u && rec->gateCount <= SKY_RING_MAX_GATES)
            ? rec->gateCount
            : activeGateCount;

        const uint16_t needed = (uint16_t)(36u + (uint16_t)recGates * 2u);
        if (dstCap < needed) {
            return false;
        }

        uint16_t p = 0u;
        putU8(dst, &p, rt->packRunCount);
        putU8(dst, &p, reqIdx);
        putU32(dst, &p, rec->runTimeMs);
        putU32(dst, &p, rec->bestLapTimeMs);
        putU32(dst, &p, rec->trackCrc32);
        putU8(dst, &p, rec->trackId);
        putU8(dst, &p, recGates);
        putU8(dst, &p, rec->totalLaps > 0u ? rec->totalLaps : rt->map.totalLaps);
        putU8(dst, &p, rec->lapsCompleted);
        putU16(dst, &p, rec->gatesCleared);
        putU8(dst, &p, rec->completed);
        putU8(dst, &p, 0u); // reserved

        putU16(dst, &p, rec->startCentivolts);
        putU16(dst, &p, rec->endCentivolts);
        putU16(dst, &p, rec->mahConsumed);
        putU16(dst, &p, rec->peakCentiAmps);
        putU16(dst, &p, rec->maxGroundSpeedCms);
        putU16(dst, &p, (uint16_t)rec->maxAltDm);
        putU8(dst, &p, rec->minSats);
        putU8(dst, &p, rec->maxSats);

        for (uint8_t i = 0; i < recGates; i++) {
            putU16(dst, &p, rec->gateSplitsMs[i]);
        }

        *outLen = p;
        return true;
    }

    case MSP_SKY_GET_TRACE: {
        // Request: uint16_t startIdx, uint8_t maxCount (defaults to start=0, maxCount=20; up to 2400 samples in CCMRAM)
        const uint16_t startIdx = (src && srcLen >= 2u) ? getU16(src, 0u) : 0u;
        uint8_t maxCount = (src && srcLen >= 3u) ? src[2] : 20u;
        if (maxCount > 24u) {
            maxCount = 24u;
        }

        const bool useSaved = (rt->savedTraceCount > 0u);
        const uint16_t totalSamples = useSaved ? rt->savedTraceCount : rt->activeTraceCount;
        const skyFlightSample_t *traceBuf = useSaved ? skySessionGetSavedTrace() : skySessionGetActiveTrace();
        const uint32_t traceRunMs = useSaved ? rt->savedTraceRunTimeMs : rt->runTimeMs;
        const uint32_t traceCrc   = useSaved ? rt->savedTraceTrackCrc32 : rt->trackCrc32;

        uint8_t count = 0u;
        if (startIdx < totalSamples) {
            const uint16_t rem = (uint16_t)(totalSamples - startIdx);
            count = (rem < (uint16_t)maxCount) ? (uint8_t)rem : maxCount;
        }

        const uint16_t neededBytes = (uint16_t)(13u + (uint16_t)count * 8u);
        if (dstCap < neededBytes) {
            return false;
        }

        uint16_t p = 0u;
        putU16(dst, &p, totalSamples);
        putU16(dst, &p, startIdx);
        putU8(dst, &p, count);
        putU32(dst, &p, traceRunMs);
        putU32(dst, &p, traceCrc);

        for (uint8_t i = 0; i < count; i++) {
            const skyFlightSample_t *smp = &traceBuf[startIdx + i];
            putU16(dst, &p, (uint16_t)smp->eastDm);
            putU16(dst, &p, (uint16_t)smp->altDm);
            putU16(dst, &p, (uint16_t)smp->northDm);
            putU16(dst, &p, (uint16_t)smp->yawDeg);
        }

        *outLen = p;
        return true;
    }

    case MSP_SKY_SET_GHOST: {
        // Payload: uint8_t active, uint8_t gateCount, uint32_t trackCrc32, uint32_t targetRunTimeMs, char pilotName[12], uint16_t splits[N] (22 + 2*N bytes)
        if (!src || srcLen < 1u) {
            return false;
        }
        const bool active = (src[0] != 0u);
        if (!active) {
            skySessionSetGhostChallenge(rt, false, activeGateCount, "RIVAL", 0u, 0u, NULL);
            osdSkyRingsSetBanner(rt, "GHOST CHALLENGE CLEARED", rt->lastUpdateUs / 1000u, 1800u);
        } else {
            if (srcLen < 24u) {
                return false;
            }
            const uint8_t gCount = src[1];
            if (gCount < 1u || gCount > SKY_RING_MAX_GATES || srcLen < (uint16_t)(22u + (uint16_t)gCount * 2u)) {
                return false;
            }
            const uint32_t trackCrc = getU32(src, 2u);
            const uint32_t targetMs = getU32(src, 6u);
            char pilotName[SKY_RING_GHOST_NAME_MAX];
            memcpy(pilotName, &src[10], SKY_RING_GHOST_NAME_MAX);
            pilotName[SKY_RING_GHOST_NAME_MAX - 1] = '\0';

            uint16_t splits[SKY_RING_MAX_GATES];
            memset(splits, 0, sizeof(splits));
            for (uint8_t i = 0; i < gCount; i++) {
                splits[i] = getU16(src, (uint16_t)(22u + (uint16_t)i * 2u));
            }
            skySessionSetGhostChallenge(rt, true, gCount, pilotName, trackCrc, targetMs, splits);
            beeperConfirmationBeeps(2);
            char msg[36];
            SKY_SPRINTF(msg, "CHALLENGE VS %s (%u.%uS)",
                        rt->ghost.pilotName,
                        (unsigned)(targetMs / 1000u),
                        (unsigned)((targetMs % 1000u) / 100u));
            osdSkyRingsSetBanner(rt, msg, rt->lastUpdateUs / 1000u, 2500u);
        }

        if (dstCap >= 1u) {
            dst[0] = rt->ghost.active ? 1u : 0u;
            *outLen = 1u;
        }
        return true;
    }

    case MSP_SKY_GET_LAPS: {
        // Request: uint8_t startLap, uint8_t maxCount (defaults to startLap=0, maxCount=50)
        // Reply:   uint8_t totalLapsRecorded, uint8_t startLap, uint8_t count, uint8_t configuredTotalLaps, uint32_t trackCrc32, uint32_t lapTimesMs[count]
        const uint8_t startLap = (src && srcLen >= 1u) ? src[0] : 0u;
        uint8_t maxCount = (src && srcLen >= 2u) ? src[1] : 50u;
        if (maxCount > 50u) {
            maxCount = 50u;
        }

        const bool useSaved = (rt->savedLapCount > 0u);
        const uint8_t totalRecorded = useSaved ? rt->savedLapCount : rt->activeLapCount;
        const uint32_t *lapBuf = useSaved ? skySessionGetSavedLapTimes() : skySessionGetActiveLapTimes();
        const uint32_t lapCrc  = useSaved ? rt->savedLapTrackCrc32 : rt->trackCrc32;

        uint8_t count = 0u;
        if (startLap < totalRecorded) {
            const uint8_t rem = (uint8_t)(totalRecorded - startLap);
            count = (rem < maxCount) ? rem : maxCount;
        }

        const uint16_t neededBytes = (uint16_t)(8u + (uint16_t)count * 4u);
        if (dstCap < neededBytes) {
            return false;
        }

        uint16_t p = 0u;
        putU8(dst, &p, totalRecorded);
        putU8(dst, &p, startLap);
        putU8(dst, &p, count);
        putU8(dst, &p, rt->map.totalLaps);
        putU32(dst, &p, lapCrc);

        for (uint8_t i = 0; i < count; i++) {
            putU32(dst, &p, lapBuf[startLap + i]);
        }

        *outLen = p;
        return true;
    }

    default:
        return false;
    }
}

uint16_t skyMspProcessFrame(const uint8_t *frameIn, uint16_t frameInLen,
                            uint8_t *frameOut, uint16_t frameOutCap) {
    // MSP v1 request header: '$' 'M' '<' <size> <cmd> <payload...> <crc>
    if (!frameIn || !frameOut || frameInLen < 6u || frameOutCap < 6u) {
        return 0u;
    }
    if (frameIn[0] != '$' || frameIn[1] != 'M' || frameIn[2] != '<') {
        return 0u;
    }
    const uint8_t payloadLen = frameIn[3];
    const uint8_t cmdMSP     = frameIn[4];
    if (frameInLen < (uint16_t)(6u + payloadLen)) {
        return 0u;
    }

    uint8_t calcCrc = payloadLen ^ cmdMSP;
    for (uint8_t i = 0; i < payloadLen; i++) {
        calcCrc ^= frameIn[5u + i];
    }
    if (calcCrc != frameIn[5u + payloadLen]) {
        return 0u; // Checksum mismatch
    }

    uint16_t replyLen = 0u;
    const uint16_t maxPayloadCap = (uint16_t)(frameOutCap - 6u);
    const bool ok = skyMspHandleCommand(cmdMSP,
                                        &frameIn[5], payloadLen,
                                        &frameOut[5], maxPayloadCap,
                                        &replyLen);

    frameOut[0] = '$';
    frameOut[1] = 'M';
    frameOut[2] = ok ? '>' : '!';
    frameOut[3] = ok ? (uint8_t)replyLen : 0u;
    frameOut[4] = cmdMSP;

    uint8_t outCrc = frameOut[3] ^ frameOut[4];
    if (ok) {
        for (uint16_t i = 0; i < replyLen; i++) {
            outCrc ^= frameOut[5u + i];
        }
        frameOut[5u + replyLen] = outCrc;
        return (uint16_t)(6u + replyLen);
    } else {
        frameOut[5] = outCrc;
        return 6u;
    }
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
