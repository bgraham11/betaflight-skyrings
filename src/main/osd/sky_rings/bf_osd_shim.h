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
#include <stddef.h>
#include <stdarg.h>
#include "osd_sky_rings.h"

#ifndef SKY_RINGS_STANDALONE
#ifndef BETAFLIGHT_BUILD
#define BETAFLIGHT_BUILD
#endif
#endif

#ifdef BETAFLIGHT_BUILD
// ============================================================================
// Real Betaflight Target Headers (Betaflight 2026.12+)
// ============================================================================
#include <math.h>
#include <string.h>
#include "platform.h"
#include "common/maths.h"
#include "common/printf.h"
#include "config/config.h"
#include "drivers/display.h"
#include "drivers/osd_symbols.h"
#include "fc/rc_modes.h"
#include "fc/runtime_config.h"
#include "flight/imu.h"
#include "flight/position.h"
#include "io/beeper.h"
#include "io/gps.h"
#include "pg/pg.h"
#include "pg/pg_ids.h"
#include "pg/pilot.h"
#include "scheduler/scheduler.h"
#include "sensors/battery.h"

// On STM32F4 targets (64 KB CCMRAM), place the 39 KB trace/lap buffers in CCMRAM
// so main SRAM stays free; on larger SRAM targets (F7/H7/G4/AT32), use normal BSS
// so DTCM stack/hot-path RAM stays uncluttered.
#if defined(STM32F4)
#define SKY_FASTRAM FAST_DATA_ZERO_INIT
#else
#define SKY_FASTRAM
#endif

#define SKY_SPRINTF(buf, fmt, ...) tfp_sprintf((buf), (fmt), ##__VA_ARGS__)
#define SKY_IS_RESET_BUTTON_PRESSED() (IS_RC_MODE_ACTIVE(BOXUSER1) || IS_RC_MODE_ACTIVE(BOXPREARM))
#define SKY_IS_TOGGLE_BUTTON_PRESSED() (IS_RC_MODE_ACTIVE(BOXUSER2))
#define SKY_GET_ALTITUDE_CM() getAltitudeCm()
#define SKY_GPS_HOME_LAT (GPS_home_llh.lat)
#define SKY_GPS_HOME_LON (GPS_home_llh.lon)
#define SKY_GPS_SET_HOME_LLH(latVal, lonVal) do { GPS_home_llh.lat = (latVal); GPS_home_llh.lon = (lonVal); } while (0)
extern void GPS_calculateDistanceAndDirectionToHome(void);

#else
// ============================================================================
// Simulator (Wasm) & Standalone Unit Test Hardware Abstraction Shim
// ============================================================================
#define SKY_FASTRAM
#ifdef __wasm__
// Freestanding Wasm math & memory declarations (imported from JS Math / clang builtins)
extern float sinf(float x);
extern float cosf(float x);
extern float atan2f(float y, float x);
extern float sqrtf(float x);
extern float powf(float x, float y);
extern float fmodf(float x, float y);
extern float fabsf(float x);

extern void *memset(void *s, int c, size_t n);
extern void *memcpy(void *dst, const void *src, size_t n);
extern size_t strlen(const char *s);
extern char *strncpy(char *dst, const char *src, size_t n);
#else
#include <math.h>
#include <string.h>
#endif

// 1. Betaflight MAX7456 / MSP DisplayPort OSD Symbol Table (drivers/osd_symbols.h)
#define SYM_NONE                    0x00
#define SYM_RSSI                    0x01
#define SYM_AH_RIGHT                0x02
#define SYM_AH_LEFT                 0x03
#define SYM_THR                     0x04
#define SYM_OVER_HOME               0x05
#define SYM_VOLT                    0x06
#define SYM_MAH                     0x07
#define SYM_M                       0x0C
#define SYM_C                       0x0E
#define SYM_FT                      0x0F
#define SYM_BBLOG                   0x10
#define SYM_HOMEFLAG                0x11
#define SYM_AH_DECORATION           0x13
#define SYM_ROLL                    0x14
#define SYM_PITCH                   0x15
#define SYM_HEADING_N               0x18
#define SYM_HEADING_S               0x19
#define SYM_HEADING_E               0x1A
#define SYM_HEADING_W               0x1B
#define SYM_SAT_L                   0x1E
#define SYM_SAT_R                   0x1F
#define SYM_BLANK                   0x20
#define SYM_HYPHEN                  0x2D

// 16-Direction Arrows (0x60 = South .. 0x68 = North .. 0x6F)
#define SYM_ARROW_SOUTH             0x60
#define SYM_ARROW_2                 0x61
#define SYM_ARROW_3                 0x62
#define SYM_ARROW_4                 0x63
#define SYM_ARROW_EAST              0x64
#define SYM_ARROW_6                 0x65
#define SYM_ARROW_7                 0x66
#define SYM_ARROW_8                 0x67
#define SYM_ARROW_NORTH             0x68
#define SYM_ARROW_10                0x69
#define SYM_ARROW_11                0x6A
#define SYM_ARROW_12                0x6B
#define SYM_ARROW_WEST              0x6C
#define SYM_ARROW_14                0x6D
#define SYM_ARROW_15                0x6E
#define SYM_ARROW_16                0x6F

#define SYM_SPEED                   0x70
#define SYM_TOTAL_DISTANCE          0x71
#define SYM_AH_CENTER_LINE          0x72
#define SYM_AH_CENTER               0x73
#define SYM_AH_CENTER_LINE_RIGHT    0x74
#define SYM_ARROW_SMALL_UP          0x75
#define SYM_ARROW_SMALL_DOWN        0x76
#define SYM_TEMPERATURE             0x7A
#define SYM_LINK_QUALITY            0x7B
#define SYM_KM                      0x7D
#define SYM_MILES                   0x7E
#define SYM_ALTITUDE                0x7F
#define SYM_LAT                     0x89
#define SYM_BATT_FULL               0x90
#define SYM_MAIN_BATT               0x97
#define SYM_LON                     0x98
#define SYM_AMP                     0x9A
#define SYM_ON_M                    0x9B
#define SYM_FLY_M                   0x9C
#define SYM_MPH                     0x9D
#define SYM_KPH                     0x9E
#define SYM_MPS                     0x9F

// 2. Betaflight Math & Runtime Config Macros (common/maths.h, fc/runtime_config.h)
#define DECIDEGREES_TO_RADIANS(angle) ((float)(angle) * 0.1f * (3.14159265358979323846f / 180.0f))

#define ARMED                       (1u << 0)
#define GPS_FIX                     (1u << 1)
#define GPS_FIX_HOME                (1u << 2)

extern uint32_t bf_armingFlags;
extern uint32_t bf_stateFlags;
extern bool     bf_resetButtonPressed;
extern bool     bf_toggleButtonPressed;

#define ARMING_FLAG(mask)           ((bf_armingFlags & (mask)) != 0u)
#define STATE(mask)                 ((bf_stateFlags & (mask)) != 0u)
#define ENABLE_STATE(mask)          (bf_stateFlags |= (mask))
#define DISABLE_STATE(mask)         (bf_stateFlags &= ~(mask))
#define SKY_IS_RESET_BUTTON_PRESSED() (bf_resetButtonPressed)
#define SKY_IS_TOGGLE_BUTTON_PRESSED() (bf_toggleButtonPressed)

// 3. Betaflight Attitude, Baro, Battery & GPS State (flight/imu.h, flight/position.h, io/gps.h, sensors/battery.h)
typedef struct {
    struct {
        int16_t roll;   // decidegrees (+ve = right roll)
        int16_t pitch;  // decidegrees (in Betaflight +ve = nose down)
        int16_t yaw;    // decidegrees (0..3600, clockwise from North)
    } values;
} bf_attitudeEulerAngles_t;

typedef struct {
    struct {
        int32_t lat;    // degrees * 1e7
        int32_t lon;    // degrees * 1e7
        int32_t altCm;  // cm
    } llh;
    uint16_t groundSpeed;   // cm/s
    uint16_t groundCourse;  // decidegrees (0..3600)
    uint8_t  numSat;
} bf_gpsSolutionData_t;

#define GPS_LATITUDE                0
#define GPS_LONGITUDE               1

extern bf_attitudeEulerAngles_t attitude;
extern bf_gpsSolutionData_t     gpsSol;
extern int32_t                  GPS_home[2];
extern uint16_t                 GPS_distanceToHome;
extern int16_t                  GPS_directionToHome;
extern int32_t                  bf_estimatedAltitudeCm;

int32_t  getEstimatedAltitudeCm(void);
float    getAltitude(void);
uint16_t getBatteryVoltage(void);
int32_t  getAmperage(void);
int32_t  getMAhDrawn(void);
void     GPS_calc_longitude_scaling(int32_t lat);
void     GPS_calculateDistanceAndDirectionToHome(void);

// 4. Betaflight DisplayPort & Beeper Interface (drivers/display.h, io/beeper.h)
typedef struct displayPort_s {
    uint8_t  rows;
    uint8_t  cols;
    char     grid[SKY_RING_OSD_ROWS][SKY_RING_OSD_COLS];
    uint8_t  attrGrid[SKY_RING_OSD_ROWS][SKY_RING_OSD_COLS];
    uint32_t charsWrittenThisFrame;
    uint32_t mspWritesThisFrame;
    uint32_t txBytesUsedThisFrame;
} displayPort_t;

void displayWriteChar(displayPort_t *instance, uint8_t col, uint8_t row, uint8_t attr, uint8_t c);
void displayWrite(displayPort_t *instance, uint8_t col, uint8_t row, uint8_t attr, const char *text);
uint16_t displayTxBytesFree(const displayPort_t *instance);
void beeperConfirmationBeeps(uint8_t beepCount);

uint32_t bf_getBeepSeq(void);
uint8_t  bf_getLastBeepCount(void);
void skyRingsSetMockSensors(float eastM, float northM, float altM,
                            float vEast, float vNorth, float vUp,
                            float rollDeg, float pitchDeg, float yawDeg,
                            bool armed, bool gpsValid);
void skyRingsSetMockBattery(uint16_t centivolts, uint16_t mahDrawn, uint16_t centiAmps);
void skyRingsSetResetButton(bool pressed);
void skyRingsSetToggleButton(bool pressed);

// Lightweight Betaflight tfp_sprintf equivalent (supports %s, %c, %u, %d)
int bf_tfp_sprintf(char *buf, const char *fmt, ...);
#define SKY_SPRINTF(buf, fmt, ...) bf_tfp_sprintf((buf), (fmt), ##__VA_ARGS__)
#define SKY_GET_ALTITUDE_CM() getAltitude()
#define SKY_GPS_HOME_LAT (GPS_home[GPS_LATITUDE])
#define SKY_GPS_HOME_LON (GPS_home[GPS_LONGITUDE])
#define SKY_GPS_SET_HOME_LLH(latVal, lonVal) do { GPS_home[GPS_LATITUDE] = (latVal); GPS_home[GPS_LONGITUDE] = (lonVal); } while (0)

#endif /* !BETAFLIGHT_BUILD */
