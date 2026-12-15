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

#include "sky_pose_filter.h"
#include "sky_course.h"

static void syncBetaflightGpsHome(int32_t lat, int32_t lon) {
    if (lat == 0 && lon == 0) {
        return;
    }
    SKY_GPS_SET_HOME_LLH(lat, lon);
    GPS_calc_longitude_scaling(lat);
    ENABLE_STATE(GPS_FIX_HOME);
    GPS_calculateDistanceAndDirectionToHome();
}

void skyPoseLockGpsHomeOrigin(skyRingRuntime_t *rt, int32_t lat, int32_t lon) {
    if (!rt || (lat == 0 && lon == 0)) {
        return;
    }
    rt->homeLat = lat;
    rt->homeLon = lon;
    const float latRad = (float)lat * 1e-7f * (SKY_PI / 180.0f);
    rt->homeCosLat = cosf(latRad);
    if (rt->homeCosLat < 0.1f) {
        rt->homeCosLat = 0.1f;
    }
    rt->homeOriginLocked = true;
    syncBetaflightGpsHome(lat, lon);
}

void skyPoseStepComplementaryFilter(float *estX, float *estY, float *estZ,
                                    float gpsEastM, float gpsNorthM, float baroAltM,
                                    float velEastMs, float velNorthMs,
                                    float dt, float alpha) {
    *estX += velEastMs  * dt + alpha * (gpsEastM  - *estX);
    *estZ += velNorthMs * dt + alpha * (gpsNorthM - *estZ);
    *estY  = baroAltM;
}

void skyPoseUpdateFromSensors(skyRingRuntime_t *rt,
                              skySensorInput_t *sensors,
                              const osdSkyRingsConfig_t *config,
                              uint32_t currentTimeUs) {
    float dt = (rt->lastUpdateUs > 0 && currentTimeUs > rt->lastUpdateUs)
        ? ((float)(currentTimeUs - rt->lastUpdateUs) * 1e-6f)
        : (1.0f / 60.0f);
    if (dt > 0.1f) dt = 0.1f;
    rt->lastUpdateUs = currentTimeUs;
    const uint32_t nowMs = currentTimeUs / 1000u;

    sensors->armed              = ARMING_FLAG(ARMED);
    sensors->gpsFixValid        = STATE(GPS_FIX) && (gpsSol.numSat >= 4) && (gpsSol.llh.lat != 0 || gpsSol.llh.lon != 0);
    sensors->gpsHomeValid       = STATE(GPS_FIX_HOME);
    sensors->numSats            = gpsSol.numSat;
    sensors->groundSpeedCms     = gpsSol.groundSpeed;
    sensors->batteryCentivolts  = getBatteryVoltage();
    const int32_t rawMah        = getMAhDrawn();
    const int32_t rawAmps       = getAmperage();
    sensors->mahDrawn           = (rawMah > 0) ? (uint16_t)rawMah : 0u;
    sensors->centiAmps          = (rawAmps > 0) ? (uint16_t)rawAmps : 0u;
    sensors->resetButtonPressed = SKY_IS_RESET_BUTTON_PRESSED();

    // Use Betaflight's zeroed relative altitude (getAltitude() == zeroedAltitudeCm), NOT getEstimatedAltitudeCm().
    // In Betaflight 4.4+, getEstimatedAltitudeCm() returns GPS ASL (~150m+) while disarmed and jumps to 0m AGL
    // on arming, which would poison baroGroundOffsetM by ~150m if sampled before TASK_ALTITUDE runs.
    const float rawBaroAltM = SKY_GET_ALTITUDE_CM() * 0.01f;
    sensors->rollRad      = DECIDEGREES_TO_RADIANS(attitude.values.roll);
    // In Betaflight, attitude.values.pitch > 0 is nose-down; negate so +pitchRad is nose-up
    sensors->pitchRad     = -DECIDEGREES_TO_RADIANS(attitude.values.pitch);
    sensors->yawRad       = DECIDEGREES_TO_RADIANS(attitude.values.yaw);

    // 1. Pre-Flight on the Launchpad (Disarmed before the first run):
    //    Continuously zero barometer offset and converge [H] Homepoint as GPS satellite count improves,
    //    so an early 4-sat cold-start fix never freezes [H] 40m+ away from the actual takeoff pad.
    const bool preFlightOnPad = !sensors->armed &&
                                (!rt->homeOriginLocked ||
                                 (rt->state == SKY_RING_STATE_STANDBY &&
                                  rt->packRunCount == 0 &&
                                  !rt->attemptAborted));
    if (preFlightOnPad) {
        rt->wasArmed          = false;
        rt->seenDisarmedOnPad = true;
        rt->baroGroundOffsetM = rawBaroAltM;
        sensors->baroAltM     = 0.0f;
        sensors->gpsEastM     = 0.0f;
        sensors->gpsNorthM    = 0.0f;
        sensors->velEastMs    = 0.0f;
        sensors->velNorthMs   = 0.0f;
        rt->estX = 0.0f;
        rt->estY = 0.0f;
        rt->estZ = 0.0f;
        rt->gpsHeadingLocked = true;
        if (sensors->gpsFixValid) {
            skyPoseLockGpsHomeOrigin(rt, gpsSol.llh.lat, gpsSol.llh.lon);
            rt->homeLockSats = sensors->numSats;
        }
        if (!rt->courseAnchoredInSky) {
            const bool prevResetSwitch = rt->prevResetSwitchActive;
            skyCourseReset(rt, config);
            rt->prevResetSwitchActive = prevResetSwitch;
        }
        return;
    }

    // 2. Compute Baro Altitude & GPS ENU relative to locked [H] Home Origin
    sensors->baroAltM = rawBaroAltM - rt->baroGroundOffsetM;
    if (!rt->homeOriginLocked) {
        if (sensors->gpsHomeValid && (SKY_GPS_HOME_LAT != 0 || SKY_GPS_HOME_LON != 0)) {
            skyPoseLockGpsHomeOrigin(rt, SKY_GPS_HOME_LAT, SKY_GPS_HOME_LON);
            rt->homeLockSats = sensors->numSats;
        } else if (sensors->gpsFixValid) {
            if (!sensors->armed) {
                rt->baroGroundOffsetM = rawBaroAltM;
                sensors->baroAltM = 0.0f;
            }
            skyPoseLockGpsHomeOrigin(rt, gpsSol.llh.lat, gpsSol.llh.lon);
            rt->homeLockSats = sensors->numSats;
        }
    } else if (!STATE(GPS_FIX_HOME)) {
        syncBetaflightGpsHome(rt->homeLat, rt->homeLon);
    } else if (sensors->gpsHomeValid &&
               (SKY_GPS_HOME_LAT != 0 || SKY_GPS_HOME_LON != 0) &&
               (rt->homeLat != SKY_GPS_HOME_LAT || rt->homeLon != SKY_GPS_HOME_LON)) {
        // Keep Sky Rings [H] PAD 100% synchronized if Betaflight resets GPS_home
        skyPoseLockGpsHomeOrigin(rt, SKY_GPS_HOME_LAT, SKY_GPS_HOME_LON);
        rt->homeLockSats = sensors->numSats;
    }

    if (rt->homeOriginLocked && (sensors->gpsFixValid || sensors->gpsHomeValid)) {
        const float dLat = (float)(gpsSol.llh.lat - rt->homeLat);
        const float dLon = (float)(gpsSol.llh.lon - rt->homeLon);
        sensors->gpsNorthM = dLat * 0.01113195f;
        sensors->gpsEastM  = dLon * 0.01113195f * rt->homeCosLat;

        const float speedMs   = (float)gpsSol.groundSpeed * 0.01f;
        const float courseRad = DECIDEGREES_TO_RADIANS(gpsSol.groundCourse);
        sensors->velEastMs  = sinf(courseRad) * speedMs;
        sensors->velNorthMs = cosf(courseRad) * speedMs;

        GPS_calculateDistanceAndDirectionToHome();
    }

    if (config->mode == SKY_RING_MODE_BENCH_SIM) {
        rt->estX = 6.0f * sinf(rt->courseHeadingRad);
        rt->estY = (rt->gateCount >= 1u) ? rt->gates[0].y : 52.0f;
        rt->estZ = 6.0f * cosf(rt->courseHeadingRad);
        rt->state = SKY_RING_STATE_ACTIVE;
        return;
    }

    // 60Hz Dead-Reckoning Complementary Filter
    skyPoseStepComplementaryFilter(&rt->estX, &rt->estY, &rt->estZ,
                                   sensors->gpsEastM, sensors->gpsNorthM, sensors->baroAltM,
                                   sensors->velEastMs, sensors->velNorthMs,
                                   dt, 0.25f);

    const float homeDist = sqrtf(rt->estX * rt->estX + rt->estZ * rt->estZ);
    const bool atHomePad = (rt->estY < SKY_RING_HOME_PAD_ALT_M && homeDist < SKY_RING_HOME_PAD_RADIUS_M);

    // 3. Disarmed Handling (either on [H] Launchpad or Mid-Flight Disarm):
    if (!sensors->armed) {
        if (!rt->lastFlightCompleted && rt->gatesCleared > rt->lastFlightGatesCleared) {
            rt->lastFlightGatesCleared = rt->gatesCleared;
        }
        if (rt->wasArmed) {
            rt->wasArmed = false;
            // If disarmed while flying away from [H], stop the current timer & require RTB [H] to reset
            if (!atHomePad && (rt->state == SKY_RING_STATE_ACTIVE || rt->state == SKY_RING_STATE_STANDBY)) {
                skyCourseResetAttempt(rt, config, false, nowMs);
                return;
            }
        }
        if (atHomePad &&
            rt->state != SKY_RING_STATE_FINISHED &&
            (rt->state != SKY_RING_STATE_RTB_LAND || rt->attemptAborted)) {
            rt->seenDisarmedOnPad = true;
            rt->baroGroundOffsetM = rawBaroAltM;
            sensors->baroAltM  = 0.0f;
            rt->estX = 0.0f;
            rt->estY = 0.0f;
            rt->estZ = 0.0f;
            rt->gpsHeadingLocked = true;
            const bool prevResetSwitch = rt->prevResetSwitchActive;
            const uint32_t savedBannerExpireMs = rt->bannerExpireMs;
            char savedBannerText[sizeof(rt->bannerText)];
            if (nowMs < savedBannerExpireMs && rt->bannerText[0] != '\0') {
                memcpy(savedBannerText, rt->bannerText, sizeof(savedBannerText));
            } else {
                savedBannerText[0] = '\0';
            }
            skyCourseReset(rt, config);
            rt->prevResetSwitchActive = prevResetSwitch;
            if (savedBannerText[0] != '\0') {
                rt->bannerExpireMs = savedBannerExpireMs;
                memcpy(rt->bannerText, savedBannerText, sizeof(rt->bannerText));
            }
        }
        return;
    }

    // 4. Transition: Disarmed -> Armed (High-Power Video Mode & 5-Second Countdown Start)
    if (sensors->armed && !rt->wasArmed) {
        rt->wasArmed               = true;
        rt->gpsHeadingLocked       = true;
        rt->prevResetSwitchActive  = sensors->resetButtonPressed;
        rt->lastFlightCompleted    = false;
        rt->lastFlightCourseTimeMs = 0u;
        rt->lastFlightGatesCleared = 0u;

        // If re-arming away from [H] during an aborted attempt, keep RTB_LAND so pilot must still land at [H]
        if (rt->state == SKY_RING_STATE_RTB_LAND && rt->attemptAborted && !atHomePad) {
            osdSkyRingsSetBanner(rt, "RTB [H] & LAND TO RESET ATTEMPT", nowMs, 2200);
            return;
        }

        // Re-lock [H] Home and Baro zero at the exact moment of initial launchpad arming
        if (rt->seenDisarmedOnPad && rt->packRunCount == 0 && !rt->attemptAborted) {
#ifdef BETAFLIGHT_BUILD
            rt->baroGroundOffsetM = 0.0f;
#else
            rt->baroGroundOffsetM = rawBaroAltM;
#endif
            sensors->baroAltM     = 0.0f;
            if (sensors->gpsFixValid) {
                skyPoseLockGpsHomeOrigin(rt, gpsSol.llh.lat, gpsSol.llh.lon);
                rt->homeLockSats = sensors->numSats;
            }
            sensors->gpsEastM  = 0.0f;
            sensors->gpsNorthM = 0.0f;
            rt->estX = 0.0f;
            rt->estY = 0.0f;
            rt->estZ = 0.0f;
        }

        skyCourseReset(rt, config);
        rt->prevResetSwitchActive = sensors->resetButtonPressed;
        rt->countdownStartMs = nowMs;
        rt->countdownBeepSec = 6;
        if (atHomePad || rt->seenDisarmedOnPad) {
            rt->estX = 0.0f;
            rt->estY = 0.0f;
            rt->estZ = 0.0f;
        }
    }
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
