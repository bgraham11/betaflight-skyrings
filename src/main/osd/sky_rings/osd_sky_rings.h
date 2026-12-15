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

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SKY_PI 3.14159265358979323846f

// Default DJI O3 HD OSD Canvas Grid Dimensions (dynamically adapts to displayPort->cols/rows)
#define SKY_RING_OSD_COLS            53
#define SKY_RING_OSD_ROWS            20
#define SKY_RING_MAX_COLS            60
#define SKY_RING_MAX_ROWS            24

// Map-Agnostic Circuit Race & Telemetry Limits
#define SKY_RING_MAX_GATES           20
#define SKY_RING_DEFAULT_GATES       8
#define SKY_RING_MAX_PACK_RUNS       8
#define SKY_RING_MAX_LAPS            100
#define SKY_RING_MAX_TRACE_SAMPLES   2400 // 10 full minutes at 4Hz (250ms) in STM32F405 CCMRAM
#define SKY_RING_TRACK_NAME_MAX      16
#define SKY_RING_GHOST_NAME_MAX      12
#define SKY_RING_CALLSIGN_MAX        16
#define SKY_RING_CRAFT_NAME_MAX      16
#define SKY_RING_MAX_DIRTY_TILES     96
#define SKY_RING_MAX_MODULES         12
#define SKY_RING_ALT_MIN_M           5.0f
#define SKY_RING_ALT_MAX_M           140.0f
#define SKY_RING_COUNTDOWN_MS        5000u
#define SKY_RING_TRACE_INTERVAL_MS   250u
#define SKY_RING_MIN_READY_SATS      6u
#define SKY_RING_HOME_PAD_RADIUS_M   12.0f
#define SKY_RING_HOME_PAD_ALT_M      3.0f
#define SKY_RING_BILLBOARD_LOCK_M    22.0f
#define SKY_RING_REATTACK_TRIGGER_M  22.0f
#define SKY_RING_REATTACK_BOOST      1.35f

// Custom DJI .bin Font Glyph character slots (for V2 custom font pack)
#define SYM_RING_SEG_VERT            0x90
#define SYM_RING_SEG_HORIZ           0x91
#define SYM_RING_SEG_DIAG_R          0x92
#define SYM_RING_SEG_DIAG_L          0x93

typedef enum {
    SKY_RING_MODE_OFF       = 0,
    SKY_RING_MODE_CIRCUIT   = 1, // Unified 3D GPS Sky Circuit Race Engine (1..20 gates, 1..100 laps)
    SKY_RING_MODE_BENCH_SIM = 2  // Dedicated indoor bench test mode
} skyRingMode_e;

typedef enum {
    SKY_RING_STATE_STANDBY = 0, // Pre-arm on launchpad or 5-second post-arm high-power countdown
    SKY_RING_STATE_ACTIVE,      // Racing through 3D sky gates (timer running)
    SKY_RING_STATE_RTB_LAND,    // Circuit complete -> guiding pilot back to [H] launch pad
    SKY_RING_STATE_FINISHED     // Landed & disarmed
} skyRingState_e;

typedef enum {
    SKY_RING_COLOR_PAGE_WHITE = 0, // Page 0 (DISPLAYPORT_ATTR_NORMAL):  Standard white telemetry & ghost gates
    SKY_RING_COLOR_PAGE_GREEN = 1, // Page 1 (DISPLAYPORT_ATTR_INFO):    Gate clear banner, [H] pad, active banner
    SKY_RING_COLOR_PAGE_AMBER = 2, // Page 2 (DISPLAYPORT_ATTR_WARNING): [G1:72m] tag & <<G2 edge radar
    SKY_RING_COLOR_PAGE_CYAN  = 3  // Page 3 (DISPLAYPORT_ATTR_CRITICAL): Active target gate
} skyRingColorPage_e;

// Active Race Map Definition (persisted in Betaflight EEPROM across battery swaps)
typedef struct {
    uint8_t trackId;                              // WebApp catalog ID (0..255)
    uint8_t gateCount;                            // Active gates per lap (1..20)
    uint8_t gateRadiusDm;                         // Uniform gate half-width in decimeters (15..100 -> 1.5m..10.0m)
    uint8_t totalLaps;                            // Laps per race (1..100)
    int16_t headingDeg;                           // Clockwise field rotation around [H] in degrees (0..359)
    char    trackName[SKY_RING_TRACK_NAME_MAX];   // 16-byte uppercase ASCII map label (null-terminated)
    int16_t gatesDm[SKY_RING_MAX_GATES][3];       // [gateIdx][EastDm, AltDm, NorthDm] in 0.1m units (1:1 meters)
} skyRaceMap_t;

typedef struct {
    uint8_t mode;                  // skyRingMode_e
    int8_t  camUptiltDeg;          // Physical FPV camera uptilt angle in flight (default: 15 deg)
    uint8_t gateRadiusDm;          // Gate half-width/radius in decimeters (default: 40 -> 4.0m half-width / 8m span)
    uint8_t totalLaps;             // Number of laps for circuit mode (default: 2, 1..100)
    bool    useSquareGates;        // true = 3D Square Box Gates (ideal for Stock DJI Integra/O3 ASCII), false = Circular Rings
    bool    useCustomGlyphs;       // false = Stock ASCII (| = / \), true = Custom RGBA font slots
    bool    useFourPageColor;      // false = Stock DJI White (Integra), true = 4-Page MSP DisplayPort Color
    uint8_t perspectiveBoostCenti; // Soft-perspective distance boost exponent * 100 (0 = default 52 -> 0.52f)
} osdSkyRingsConfig_t;

typedef struct {
    float x;                    // East offset from arming point (meters)
    float y;                    // Altitude above arming point (meters)
    float z;                    // North offset from arming point (meters)
    float normalX;              // Forward gate normal X (unit vector in horizontal plane)
    float normalZ;              // Forward gate normal Z (unit vector in horizontal plane)
    float perpX;                // Gate horizontal span axis X (-normalZ)
    float perpZ;                // Gate horizontal span axis Z (+normalX)
    float radius;               // Gate half-width / radius in meters
    uint8_t id;                 // 1-based gate number
} skyRingGate_t;

typedef struct {
    uint8_t col;
    uint8_t row;
} osdTileCoord_t;

// Detailed per-run session record (downloaded via Bluetooth before powering down)
typedef struct {
    uint32_t runTimeMs;                        // Total run duration (ms)
    uint32_t bestLapTimeMs;                    // Fastest lap in this run (ms)
    uint16_t gateSplitsMs[SKY_RING_MAX_GATES]; // Per-gate split durations on best/last lap (ms)
    uint32_t trackCrc32;                       // Deterministic CRC-32 hash of track layout & rules
    uint8_t  trackId;                          // WebApp catalog ID (0..255)
    uint8_t  gateCount;                        // Gates per lap on this map (1..20)
    uint8_t  totalLaps;                        // Configured total laps (1..100)
    uint8_t  lapsCompleted;                    // Laps completed in this run (0..100)
    uint16_t gatesCleared;                     // Total gates cleared in run (0..2000)
    uint8_t  completed;                        // 1 = full race completed, 0 = partial/aborted
    uint8_t  reserved;
    uint16_t startCentivolts;                  // Battery voltage at run start (0.01V)
    uint16_t endCentivolts;                    // Battery voltage at run finish (0.01V)
    uint16_t mahConsumed;                      // mAh drawn during this run
    uint16_t peakCentiAmps;                    // Peak current draw during run (0.01A)
    uint16_t maxGroundSpeedCms;                // Max ground speed during run (cm/s)
    int16_t  maxAltDm;                         // Max altitude during run (0.1m)
    uint8_t  minSats;                          // Minimum GPS satellites observed
    uint8_t  maxSats;                          // Maximum GPS satellites observed
} skyRunRecord_t;

// Compressed 4Hz 3D flight trajectory sample (8 bytes per sample)
typedef struct {
    int16_t eastDm;   // East offset in decimeters (0.1m)
    int16_t altDm;    // Altitude in decimeters (0.1m)
    int16_t northDm;  // North offset in decimeters (0.1m)
    int16_t yawDeg;   // Heading in degrees (0..359)
} skyFlightSample_t;

// Friend challenge / ghost target splits (uploaded via Bluetooth)
typedef struct {
    bool     active;
    uint8_t  gateCount;
    char     pilotName[SKY_RING_GHOST_NAME_MAX];
    uint32_t trackCrc32;
    uint32_t targetRunTimeMs;
    uint16_t targetGateSplitsMs[SKY_RING_MAX_GATES];
} skyGhostChallenge_t;

// Normalized live sensor snapshot populated at 60Hz from Betaflight or Simulator
typedef struct {
    float    gpsEastM;
    float    gpsNorthM;
    float    baroAltM;
    float    velEastMs;
    float    velNorthMs;
    float    velUpMs;
    float    rollRad;
    float    pitchRad;
    float    yawRad;
    uint16_t batteryCentivolts;
    uint16_t mahDrawn;
    uint16_t centiAmps;
    uint16_t groundSpeedCms;
    uint8_t  numSats;
    bool     armed;
    bool     gpsFixValid;
    bool     gpsHomeValid;
    bool     resetButtonPressed;
    bool     toggleButtonPressed;
} skySensorInput_t;

// Per-frame virtual OSD compositing canvas (deduplicates overlapping tiles & coalesces horizontal MSP strings)
typedef struct {
    int     cols;
    int     rows;
    char    grid[SKY_RING_MAX_ROWS][SKY_RING_MAX_COLS];
    uint8_t attr[SKY_RING_MAX_ROWS][SKY_RING_MAX_COLS];
} skyCanvas_t;

typedef struct {
    skyRingState_e state;
    skyRaceMap_t   map;
    skyRingGate_t  gates[SKY_RING_MAX_GATES];
    uint8_t        gateCount;
    uint8_t        activeTrackId;
    char           activeTrackName[SKY_RING_TRACK_NAME_MAX];
    char           pilotCallsign[SKY_RING_CALLSIGN_MAX];
    char           craftName[SKY_RING_CRAFT_NAME_MAX];
    uint32_t       trackCrc32;
    uint8_t        activeGateIdx;
    uint8_t        currentLap;
    uint8_t        lapsCompleted;
    uint16_t       gatesCleared;
    uint32_t       runStartTimeMs;
    uint32_t       runTimeMs;
    uint32_t       lastRunTimeMs;
    uint32_t       bestRunTimeMs;
    uint32_t       packRunTimesMs[SKY_RING_MAX_PACK_RUNS];
    skyRunRecord_t packRuns[SKY_RING_MAX_PACK_RUNS];
    uint8_t        packRunCount;
    bool           currentRunRecorded;
    uint32_t       lapStartTimeMs;
    uint32_t       lastLapTimeMs;
    uint32_t       bestLapTimeMs;
    uint32_t       lastGateClearMs;
    uint32_t       gateSplitStartMs;
    uint16_t       currentLapGateSplitsMs[SKY_RING_MAX_GATES];
    uint16_t       bestLapGateSplitsMs[SKY_RING_MAX_GATES];
    uint8_t        activeLapCount;
    uint8_t        savedLapCount;
    uint32_t       savedLapTrackCrc32;
    uint32_t       countdownStartMs;
    uint8_t        countdownBeepSec;
    uint32_t       bannerExpireMs;
    char           bannerText[40];
    bool           attemptAborted;
    bool           waitingForPrearmCountdown;

    // Post-Flight Summary State (displayed on Betaflight --- STATS --- screen upon landing)
    bool           lastFlightCompleted;
    uint32_t       lastFlightCourseTimeMs;
    uint16_t       lastFlightGatesCleared;

    // Active Run Drone Health Accumulators
    uint16_t       runStartCentivolts;
    uint16_t       runStartMah;
    uint16_t       runPeakCentiAmps;
    uint16_t       runMaxSpeedCms;
    int16_t        runMaxAltDm;
    uint8_t        runMinSats;
    uint8_t        runMaxSats;

    // 4Hz 3D Trajectory Recording Metadata (actual 2400-sample arrays reside in CCMRAM in sky_session.c)
    uint32_t       lastTraceSampleMs;
    uint16_t       activeTraceCount;
    uint16_t       savedTraceCount;
    uint32_t       savedTraceRunTimeMs;
    uint32_t       savedTraceTrackCrc32;

    // Friend Ghost Challenge State
    skyGhostChallenge_t ghost;
    int32_t             lastSplitDeltaMs;
    bool                lastSplitDeltaValid;

    // 60Hz Dead-Reckoning Position State (meters in ENU relative to Launch Pad)
    float          estX;
    float          estY;
    float          estZ;
    float          baroGroundOffsetM;
    float          courseAnchorX;
    float          courseAnchorZ;
    float          courseHeadingRad;
    int32_t        homeLat;
    int32_t        homeLon;
    float          homeCosLat;
    bool           homeOriginLocked;
    bool           gpsHeadingLocked;
    bool           courseAnchoredInSky;
    bool           wasArmed;
    bool           prevResetSwitchActive;
    bool           uiHidden;
    bool           prevToggleSwitchActive;
    bool           toggleSwitchInitialized;
    float          approachNormalX;
    float          approachNormalZ;
    bool           approachNormalValid;
    float          prevGateLongDist;
    bool           prevGateDistValid;
    float          prevGateDist2D;
    float          gateMinDist2D;
    float          prevEvalX;
    float          prevEvalY;
    float          prevEvalZ;
    bool           prevEvalPosValid;
    bool           gateReattackAssist;
    bool           enteredGateBoxThisPass;
    bool           seenDisarmedOnPad;
    uint8_t        homeLockSats;
    uint32_t       lastUpdateUs;

    // Differential OSD Tile Buffer (used in standalone test harness & simulator diagnostics)
    osdTileCoord_t dirtyTiles[SKY_RING_MAX_DIRTY_TILES];
    uint8_t        dirtyTileCount;
} skyRingRuntime_t;

// Forward declaration for Betaflight displayPort_t
struct displayPort_s;

// ============================================================================
// Pluggable Unit-Level Module Contract (`skyOsdModule_t`)
// ============================================================================
typedef struct skyOsdContext_s {
    struct displayPort_s      *displayPort;
    const osdSkyRingsConfig_t *config;
    skyRingRuntime_t          *rt;
    skySensorInput_t          *sensors;
    skyCanvas_t               *canvas;
    uint32_t                  *prngState;
    uint32_t                   currentTimeUs;
    uint32_t                   nowMs;
} skyOsdContext_t;

typedef struct skyOsdModule_s {
    const char *name;
    void (*init)(skyOsdContext_t *ctx);
    void (*reset)(skyOsdContext_t *ctx);
    void (*update)(skyOsdContext_t *ctx);
    void (*render)(skyOsdContext_t *ctx);
} skyOsdModule_t;

// Core Lifecycle & Loop API
void osdSkyRingsInit(const osdSkyRingsConfig_t *config);
void osdSkyRingsReconfigure(const osdSkyRingsConfig_t *config);
void osdSkyRingsResetCourse(void);
void osdSkyRingsResetAttempt(uint32_t nowMs);
void osdSkyRingsStepState(uint32_t currentTimeUs);
void osdSkyRingsUpdate(struct displayPort_s *displayPort, uint32_t currentTimeUs);
bool osdSkyRingsFormatCourseTimeStat(char *buff, uint32_t buffCap);
bool osdSkyRingsIsUiVisible(void);
void osdSkyRingsSetUiVisible(bool visible);
bool osdSkyRingsToggleUi(uint32_t nowMs);

// Map Loading & Betaflight EEPROM Persistence API
bool osdSkyRingsLoadMap(const skyRaceMap_t *map, bool persistToEeprom);
void osdSkyRingsSaveConfigToEeprom(void);
void osdSkyRingsResetEepromToDefaults(void);
void osdSkyRingsSetPilotAndCraft(const char *pilotCallsign, const char *craftName);

// State Accessors
const skyRingRuntime_t    *osdSkyRingsGetRuntime(void);
skyRingRuntime_t          *osdSkyRingsGetRuntimeMut(void);
const osdSkyRingsConfig_t *osdSkyRingsGetConfig(void);
osdSkyRingsConfig_t       *osdSkyRingsGetConfigMut(void);
const skySensorInput_t    *osdSkyRingsGetSensors(void);
const skyCanvas_t         *osdSkyRingsGetCanvas(void);

// Banner Helper
void osdSkyRingsSetBanner(skyRingRuntime_t *rt, const char *msg, uint32_t nowMs, uint32_t durationMs);

// Pluggable Module Registry API
bool osdSkyRingsRegisterModule(const skyOsdModule_t *module);
void osdSkyRingsResetModulesToDefault(void);
uint8_t osdSkyRingsGetModuleCount(void);
const skyOsdModule_t *osdSkyRingsGetModule(uint8_t index);

#ifdef __cplusplus
}
#endif
