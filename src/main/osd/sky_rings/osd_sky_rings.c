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

#include "osd_sky_rings.h"
#include "bf_osd_shim.h"
#include "modules/sky_math3d.h"
#include "modules/sky_pose_filter.h"
#include "modules/sky_canvas.h"
#include "modules/sky_course.h"
#include "modules/sky_session.h"
#include "modules/sky_msp_ble.h"
#include "modules/sky_mod_gates.h"
#include "modules/sky_mod_rtb.h"
#include "modules/sky_mod_hud_banner.h"

// ============================================================================
// Non-Volatile EEPROM / Flash Persistence (Betaflight Parameter Group 650)
// ============================================================================
typedef struct skyRingsPgConfig_s {
    skyRaceMap_t map;
    int8_t       camUptiltDeg;
    uint8_t      useSquareGates;
    char         pilotCallsign[SKY_RING_CALLSIGN_MAX];
    char         craftName[SKY_RING_CRAFT_NAME_MAX];
} skyRingsPgConfig_t;

static void initDefaultPgConfig(skyRingsPgConfig_t *pg) {
    if (!pg) {
        return;
    }
    memset(pg, 0, sizeof(*pg));
    skyCourseInitDefaultMap(&pg->map);
    pg->camUptiltDeg   = 15;
    pg->useSquareGates = 1u;
    strncpy(pg->pilotCallsign, "BINLAGIN", SKY_RING_CALLSIGN_MAX - 1);
    pg->pilotCallsign[SKY_RING_CALLSIGN_MAX - 1] = '\0';
    strncpy(pg->craftName, "NIGHTHAWK 5\"", SKY_RING_CRAFT_NAME_MAX - 1);
    pg->craftName[SKY_RING_CRAFT_NAME_MAX - 1] = '\0';
}

#ifdef BETAFLIGHT_BUILD
PG_DECLARE(skyRingsPgConfig_t, skyRingsPgConfig);
PG_REGISTER_WITH_RESET_FN(skyRingsPgConfig_t, skyRingsPgConfig, PG_OSD_SKY_RINGS_CONFIG, 1);

void pgResetFn_skyRingsPgConfig(skyRingsPgConfig_t *cfg) {
    initDefaultPgConfig(cfg);
}
#else
static skyRingsPgConfig_t s_mockEepromConfig;
static bool               s_mockEepromInitialized = false;
#endif

static osdSkyRingsConfig_t activeConfig;
static skyRingRuntime_t    rt;
static skySensorInput_t    sensorInput;
static skyCanvas_t         frameCanvas;
static uint32_t            prngState = 0xA53C9E17u;

static const skyOsdModule_t *registeredModules[SKY_RING_MAX_MODULES];
static uint8_t               registeredModuleCount = 0;

static skyOsdContext_t makeContext(struct displayPort_s *displayPort, uint32_t currentTimeUs) {
    skyOsdContext_t ctx;
    ctx.displayPort   = displayPort;
    ctx.config        = &activeConfig;
    ctx.rt            = &rt;
    ctx.sensors       = &sensorInput;
    ctx.canvas        = &frameCanvas;
    ctx.prngState     = &prngState;
    ctx.currentTimeUs = currentTimeUs;
    ctx.nowMs         = currentTimeUs / 1000u;
    return ctx;
}

static void copyUppercaseAscii(char *dst, size_t dstCap, const char *src, const char *fallback) {
    if (!dst || dstCap == 0) {
        return;
    }
    const char *s = (src && src[0] != '\0') ? src : fallback;
    size_t i = 0;
    if (s) {
        for (; s[i] != '\0' && i + 1 < dstCap; i++) {
            char c = s[i];
            if (c >= 'a' && c <= 'z') {
                c = (char)(c - 'a' + 'A');
            } else if (c < 32 || c > 126) {
                c = ' ';
            }
            dst[i] = c;
        }
    }
    dst[i] = '\0';
}

void osdSkyRingsSetBanner(skyRingRuntime_t *runtime, const char *msg, uint32_t nowMs, uint32_t durationMs) {
    if (!runtime || !msg) {
        return;
    }
    strncpy(runtime->bannerText, msg, sizeof(runtime->bannerText) - 1);
    runtime->bannerText[sizeof(runtime->bannerText) - 1] = '\0';
    runtime->bannerExpireMs = nowMs + durationMs;
}

bool osdSkyRingsRegisterModule(const skyOsdModule_t *module) {
    if (!module || registeredModuleCount >= SKY_RING_MAX_MODULES) {
        return false;
    }
    for (uint8_t i = 0; i < registeredModuleCount; i++) {
        if (registeredModules[i] == module) {
            return true; // Already registered
        }
    }
    registeredModules[registeredModuleCount++] = module;
    if (module->init) {
        skyOsdContext_t ctx = makeContext(NULL, rt.lastUpdateUs);
        module->init(&ctx);
    }
    return true;
}

void osdSkyRingsResetModulesToDefault(void) {
    registeredModuleCount = 0;
    osdSkyRingsRegisterModule(&SKY_MOD_GATES);
    osdSkyRingsRegisterModule(&SKY_MOD_RTB);
    osdSkyRingsRegisterModule(&SKY_MOD_HUD_BANNER);
}

uint8_t osdSkyRingsGetModuleCount(void) {
    return registeredModuleCount;
}

const skyOsdModule_t *osdSkyRingsGetModule(uint8_t index) {
    if (index >= registeredModuleCount) {
        return NULL;
    }
    return registeredModules[index];
}

void osdSkyRingsResetCourse(void) {
    skyCourseReset(&rt, &activeConfig);
    rt.estX           = 0.0f;
    rt.estY           = 0.0f;
    rt.estZ           = 0.0f;
    rt.wasArmed       = false;
    rt.lastUpdateUs   = 0;
    sensorInput.armed = false;
    skyOsdContext_t ctx = makeContext(NULL, 0);
    for (uint8_t i = 0; i < registeredModuleCount; i++) {
        if (registeredModules[i] && registeredModules[i]->reset) {
            registeredModules[i]->reset(&ctx);
        }
    }
}

void osdSkyRingsResetAttempt(uint32_t nowMs) {
    skyCourseResetAttempt(&rt, &activeConfig, sensorInput.armed, nowMs);
    skyOsdContext_t ctx = makeContext(NULL, nowMs * 1000u);
    for (uint8_t i = 0; i < registeredModuleCount; i++) {
        if (registeredModules[i] && registeredModules[i]->reset) {
            registeredModules[i]->reset(&ctx);
        }
    }
}

void osdSkyRingsSaveConfigToEeprom(void) {
    // Safety guard: strictly forbid STM32 Flash writes while armed
    if (sensorInput.armed || ARMING_FLAG(ARMED)) {
        return;
    }
#ifdef BETAFLIGHT_BUILD
    skyRingsPgConfig_t *pg = skyRingsPgConfigMutable();
    pg->map            = rt.map;
    pg->camUptiltDeg   = activeConfig.camUptiltDeg;
    pg->useSquareGates = activeConfig.useSquareGates ? 1u : 0u;
    memcpy(pg->pilotCallsign, rt.pilotCallsign, SKY_RING_CALLSIGN_MAX);
    pg->pilotCallsign[SKY_RING_CALLSIGN_MAX - 1] = '\0';
    memcpy(pg->craftName, rt.craftName, SKY_RING_CRAFT_NAME_MAX);
    pg->craftName[SKY_RING_CRAFT_NAME_MAX - 1] = '\0';

    schedulerIgnoreTaskStateTime();
    writeEEPROM();
    readEEPROM();
#else
    s_mockEepromConfig.map            = rt.map;
    s_mockEepromConfig.camUptiltDeg   = activeConfig.camUptiltDeg;
    s_mockEepromConfig.useSquareGates = activeConfig.useSquareGates ? 1u : 0u;
    memcpy(s_mockEepromConfig.pilotCallsign, rt.pilotCallsign, SKY_RING_CALLSIGN_MAX);
    s_mockEepromConfig.pilotCallsign[SKY_RING_CALLSIGN_MAX - 1] = '\0';
    memcpy(s_mockEepromConfig.craftName, rt.craftName, SKY_RING_CRAFT_NAME_MAX);
    s_mockEepromConfig.craftName[SKY_RING_CRAFT_NAME_MAX - 1] = '\0';
    s_mockEepromInitialized = true;
#endif
}

void osdSkyRingsResetEepromToDefaults(void) {
    if (sensorInput.armed || ARMING_FLAG(ARMED)) {
        return;
    }
#ifdef BETAFLIGHT_BUILD
    pgResetFn_skyRingsPgConfig(skyRingsPgConfigMutable());
    schedulerIgnoreTaskStateTime();
    writeEEPROM();
    readEEPROM();
#else
    initDefaultPgConfig(&s_mockEepromConfig);
    s_mockEepromInitialized = true;
#endif
}

bool osdSkyRingsLoadMap(const skyRaceMap_t *map, bool persistToEeprom) {
    if (!map || sensorInput.armed || ARMING_FLAG(ARMED)) {
        return false;
    }
    skyRaceMap_t sanitized = *map;
    if (!skyCourseValidateAndSanitizeMap(&sanitized)) {
        return false;
    }

    rt.map                    = sanitized;
    activeConfig.gateRadiusDm = sanitized.gateRadiusDm;
    activeConfig.totalLaps    = sanitized.totalLaps;
    if (activeConfig.mode == SKY_RING_MODE_OFF) {
        activeConfig.mode = SKY_RING_MODE_CIRCUIT;
    }

    skyCourseReset(&rt, &activeConfig);

    if (persistToEeprom) {
        osdSkyRingsSaveConfigToEeprom();
    }

    beeperConfirmationBeeps(1);
    const uint32_t nowMs = rt.lastUpdateUs / 1000u;
    char msg[38];
    SKY_SPRINTF(msg, "MAP %uG/%uL: %s",
                (unsigned)rt.gateCount,
                (unsigned)rt.map.totalLaps,
                rt.activeTrackName);
    osdSkyRingsSetBanner(&rt, msg, nowMs, 2200u);
    return true;
}

void osdSkyRingsSetPilotAndCraft(const char *pilotCallsign, const char *craftName) {
    if (pilotCallsign && pilotCallsign[0] != '\0') {
        copyUppercaseAscii(rt.pilotCallsign, sizeof(rt.pilotCallsign), pilotCallsign, "NIGHTHAWK");
    } else if (rt.pilotCallsign[0] == '\0') {
        copyUppercaseAscii(rt.pilotCallsign, sizeof(rt.pilotCallsign), NULL, "NIGHTHAWK");
    }
    if (craftName && craftName[0] != '\0') {
        copyUppercaseAscii(rt.craftName, sizeof(rt.craftName), craftName, "NIGHTHAWK 5\"");
    } else if (rt.craftName[0] == '\0') {
        copyUppercaseAscii(rt.craftName, sizeof(rt.craftName), NULL, "NIGHTHAWK 5\"");
    }
}

void osdSkyRingsInit(const osdSkyRingsConfig_t *config) {
    char savedPilot[SKY_RING_CALLSIGN_MAX];
    char savedCraft[SKY_RING_CRAFT_NAME_MAX];
    memcpy(savedPilot, rt.pilotCallsign, sizeof(savedPilot));
    memcpy(savedCraft, rt.craftName, sizeof(savedCraft));
    savedPilot[SKY_RING_CALLSIGN_MAX - 1] = '\0';
    savedCraft[SKY_RING_CRAFT_NAME_MAX - 1] = '\0';

    memset(&rt, 0, sizeof(rt));
    memset(&sensorInput, 0, sizeof(sensorInput));
    memset(&frameCanvas, 0, sizeof(frameCanvas));
    skySessionClearSavedBuffers(&rt);
    frameCanvas.cols = SKY_RING_OSD_COLS;
    frameCanvas.rows = SKY_RING_OSD_ROWS;

#ifdef BETAFLIGHT_BUILD
    const char *bfPilot = (pilotConfig() && pilotConfig()->pilotName[0] != '\0')
        ? pilotConfig()->pilotName
        : "BINLAGIN";
    const char *bfCraft = (pilotConfig() && pilotConfig()->craftName[0] != '\0')
        ? pilotConfig()->craftName
        : "NIGHTHAWK 5\"";
#else
    const char *bfPilot = "BINLAGIN";
    const char *bfCraft = "NIGHTHAWK 5\"";
    if (!s_mockEepromInitialized) {
        initDefaultPgConfig(&s_mockEepromConfig);
        s_mockEepromInitialized = true;
    }
#endif

    if (config) {
        activeConfig = *config;
        activeConfig.useFourPageColor = true;
        if (activeConfig.perspectiveBoostCenti == 0) {
            activeConfig.perspectiveBoostCenti = 52;
        }
        skyCourseInitDefaultMap(&rt.map);
        if (activeConfig.gateRadiusDm >= 15u && activeConfig.gateRadiusDm <= 100u) {
            rt.map.gateRadiusDm = activeConfig.gateRadiusDm;
        } else {
            activeConfig.gateRadiusDm = rt.map.gateRadiusDm;
        }
        if (activeConfig.totalLaps >= 1u && activeConfig.totalLaps <= SKY_RING_MAX_LAPS) {
            rt.map.totalLaps = activeConfig.totalLaps;
        } else {
            activeConfig.totalLaps = rt.map.totalLaps;
        }
        osdSkyRingsSetPilotAndCraft(
            savedPilot[0] != '\0' ? savedPilot : bfPilot,
            savedCraft[0] != '\0' ? savedCraft : bfCraft
        );
    } else {
        // Cold boot / power-up (Betaflight `osdCompleteInitialization` passes NULL):
        // Restore persisted BLE map, camera uptilt, gate shape, and pilot/craft from EEPROM!
#ifdef BETAFLIGHT_BUILD
        const skyRingsPgConfig_t *pg = skyRingsPgConfig();
#else
        const skyRingsPgConfig_t *pg = &s_mockEepromConfig;
#endif
        rt.map = pg->map;
        if (!skyCourseValidateAndSanitizeMap(&rt.map)) {
            skyCourseInitDefaultMap(&rt.map);
        }
        activeConfig.mode                  = SKY_RING_MODE_CIRCUIT;
        activeConfig.camUptiltDeg          = (pg->camUptiltDeg >= 0 && pg->camUptiltDeg <= 60) ? pg->camUptiltDeg : 15;
        activeConfig.gateRadiusDm          = rt.map.gateRadiusDm;
        activeConfig.totalLaps             = rt.map.totalLaps;
        activeConfig.useSquareGates        = (pg->useSquareGates != 0u);
        activeConfig.useCustomGlyphs       = false;
        activeConfig.useFourPageColor      = true;
        activeConfig.perspectiveBoostCenti = 52;

        osdSkyRingsSetPilotAndCraft(
            pg->pilotCallsign[0] != '\0' ? pg->pilotCallsign : bfPilot,
            pg->craftName[0] != '\0'     ? pg->craftName     : bfCraft
        );
    }

    rt.homeCosLat = 0.7f;
#ifdef BETAFLIGHT_BUILD
    // Default Sky Rings game interface OFF on FC boot (press AUX 6 / SD button to toggle ON)
    rt.uiHidden = true;
#endif
    osdSkyRingsResetModulesToDefault();
    osdSkyRingsResetCourse();
}

void osdSkyRingsReconfigure(const osdSkyRingsConfig_t *config) {
    if (!config) {
        return;
    }
    const bool modeChanged = (config->mode != activeConfig.mode);
    activeConfig = *config;
    activeConfig.useFourPageColor = true;
    if (activeConfig.perspectiveBoostCenti == 0) {
        activeConfig.perspectiveBoostCenti = 52;
    }
    if (activeConfig.gateRadiusDm >= 15u && activeConfig.gateRadiusDm <= 100u) {
        rt.map.gateRadiusDm = activeConfig.gateRadiusDm;
    }
    if (activeConfig.totalLaps >= 1u && activeConfig.totalLaps <= SKY_RING_MAX_LAPS) {
        rt.map.totalLaps = activeConfig.totalLaps;
    }
    const float gateRadius = (float)rt.map.gateRadiusDm * 0.1f;
    for (uint8_t i = 0; i < rt.gateCount; i++) {
        rt.gates[i].radius = gateRadius;
    }
    if (modeChanged) {
        osdSkyRingsResetCourse();
    } else {
        rt.trackCrc32 = skyCourseComputeTrackCrc32(&rt);
    }
}

static void stepUiToggleSwitch(uint32_t nowMs) {
    const bool toggleBtn = SKY_IS_TOGGLE_BUTTON_PRESSED();
    sensorInput.toggleButtonPressed = toggleBtn;
    if (!rt.toggleSwitchInitialized) {
        rt.toggleSwitchInitialized = true;
        rt.prevToggleSwitchActive  = toggleBtn;
        return;
    }
    const bool risingEdge = (toggleBtn && !rt.prevToggleSwitchActive);
    rt.prevToggleSwitchActive = toggleBtn;
    if (risingEdge) {
        osdSkyRingsToggleUi(nowMs);
    }
}

bool osdSkyRingsIsUiVisible(void) {
    return (activeConfig.mode != SKY_RING_MODE_OFF) && !rt.uiHidden;
}

void osdSkyRingsSetUiVisible(bool visible) {
    rt.uiHidden = !visible;
}

bool osdSkyRingsToggleUi(uint32_t nowMs) {
    rt.uiHidden = !rt.uiHidden;
    if (rt.uiHidden) {
        beeperConfirmationBeeps(2);
    } else {
        rt.prevResetSwitchActive = SKY_IS_RESET_BUTTON_PRESSED();
        if (rt.state == SKY_RING_STATE_STANDBY && ARMING_FLAG(ARMED)) {
            rt.countdownStartMs = nowMs;
            rt.countdownBeepSec = 6;
        }
        beeperConfirmationBeeps(1);
        osdSkyRingsSetBanner(&rt, "SKY RINGS UI ON", nowMs, 1200u);
    }
    return !rt.uiHidden;
}

void osdSkyRingsStepState(uint32_t currentTimeUs) {
    if (activeConfig.mode == SKY_RING_MODE_OFF) {
        return;
    }
    if (rt.lastUpdateUs != 0u && currentTimeUs == rt.lastUpdateUs) {
        return;
    }

    const uint32_t nowMs = currentTimeUs / 1000u;

    // 0. Always poll RC Game UI Toggle Button (BOXUSER2 / AUX 6 / SD button) even while hidden
    stepUiToggleSwitch(nowMs);
    if (rt.uiHidden) {
        rt.lastUpdateUs   = currentTimeUs;
        sensorInput.armed = ARMING_FLAG(ARMED);
        if (!sensorInput.armed && (!rt.homeOriginLocked || (rt.packRunCount == 0 && !rt.attemptAborted))) {
            #ifdef BETAFLIGHT_BUILD
            rt.baroGroundOffsetM = 0.0f;
#else
            rt.baroGroundOffsetM = SKY_GET_ALTITUDE_CM() * 0.01f;
#endif
            if (STATE(GPS_FIX) && (gpsSol.numSat >= 4) && (gpsSol.llh.lat != 0 || gpsSol.llh.lon != 0)) {
                skyPoseLockGpsHomeOrigin(&rt, gpsSol.llh.lat, gpsSol.llh.lon);
                rt.homeLockSats = gpsSol.numSat;
            }
        }
        rt.wasArmed = sensorInput.armed;
        return;
    }

    // 1. Update 60Hz Sensor Pose & Dead-Reckoning Filter
    skyPoseUpdateFromSensors(&rt, &sensorInput, &activeConfig, currentTimeUs);

    // 2. Step Core Race State Machine & 3D Gate Plane Collision Engine
    skyCourseStepStateMachine(&rt, &activeConfig, &sensorInput, nowMs);

    // 3. Execute Registered Pluggable Modules (`update` phase)
    skyOsdContext_t ctx = makeContext(NULL, currentTimeUs);
    for (uint8_t i = 0; i < registeredModuleCount; i++) {
        if (registeredModules[i] && registeredModules[i]->update) {
            registeredModules[i]->update(&ctx);
        }
    }
}

void osdSkyRingsUpdate(struct displayPort_s *displayPort, uint32_t currentTimeUs) {
    if (!displayPort || activeConfig.mode == SKY_RING_MODE_OFF) {
        return;
    }

    // 1. Step 60Hz Sensor Pose, Course State Machine & Module `update` Phase
    osdSkyRingsStepState(currentTimeUs);

    // 2. Initialize Per-Frame Virtual OSD Canvas (clears any previous dirty tiles when hidden)
    skyCanvasBeginFrame(&frameCanvas, displayPort, &rt);
    if (rt.uiHidden) {
        return;
    }

    // 3. Execute Registered Pluggable Modules (`render` phase)
    skyOsdContext_t ctx = makeContext(displayPort, currentTimeUs);
    for (uint8_t i = 0; i < registeredModuleCount; i++) {
        if (registeredModules[i] && registeredModules[i]->render) {
            registeredModules[i]->render(&ctx);
        }
    }

    // 4. Coalesce Horizontal Scanline Runs & Flush to MSP DisplayPort
    skyCanvasFlushToDisplayPort(&frameCanvas, displayPort, &rt);
}

bool osdSkyRingsFormatCourseTimeStat(char *buff, uint32_t buffCap) {
    if (!buff || buffCap < 8u) {
        return false;
    }
    if (rt.lastFlightCompleted && rt.lastFlightCourseTimeMs > 0u) {
        const uint32_t totalTenths = rt.lastFlightCourseTimeMs / 100u;
        const uint32_t tenths      = totalTenths % 10u;
        const uint32_t totalSec    = totalTenths / 10u;
        const uint32_t seconds     = totalSec % 60u;
        const uint32_t minutes     = totalSec / 60u;
        SKY_SPRINTF(buff, "%02u:%02u.%01u",
                    (unsigned)minutes,
                    (unsigned)seconds,
                    (unsigned)tenths);
        return true;
    }
    if (rt.lastFlightGatesCleared > 0u && buffCap >= 14u) {
        SKY_SPRINTF(buff, "DNF (%uG)", (unsigned)rt.lastFlightGatesCleared);
        return false;
    }
    SKY_SPRINTF(buff, "--:--.-");
    return false;
}

const skyRingRuntime_t *osdSkyRingsGetRuntime(void) {
    return &rt;
}

skyRingRuntime_t *osdSkyRingsGetRuntimeMut(void) {
    return &rt;
}

const osdSkyRingsConfig_t *osdSkyRingsGetConfig(void) {
    return &activeConfig;
}

osdSkyRingsConfig_t *osdSkyRingsGetConfigMut(void) {
    return &activeConfig;
}

const skySensorInput_t *osdSkyRingsGetSensors(void) {
    return &sensorInput;
}

const skyCanvas_t *osdSkyRingsGetCanvas(void) {
    return &frameCanvas;
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
