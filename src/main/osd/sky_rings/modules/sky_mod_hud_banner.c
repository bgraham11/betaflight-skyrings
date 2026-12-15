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

#include "sky_mod_hud_banner.h"
#include "sky_canvas.h"

static void renderPilotCraftHeader(const skyRingRuntime_t *rt, skyCanvas_t *canvas, int row, bool useColor) {
    if (!rt || !canvas) {
        return;
    }
    const char *pilot = (rt->pilotCallsign[0] != '\0') ? rt->pilotCallsign : "NIGHTHAWK";
    const char *craft = (rt->craftName[0] != '\0') ? rt->craftName : "NIGHTHAWK 5\"";
    char buf[44];
    const int len = SKY_SPRINTF(buf, "PILOT: %s | CRAFT: %s", pilot, craft);
    int col = (canvas->cols - len) / 2;
    if (row <= 3 && col < 11) {
        col = 11; // Stay clear of top-left battery safe zone (Cols 0..10, Rows 1..3)
    } else if (col < 1) {
        col = 1;
    }
    skyCanvasWriteString(canvas, col, row, buf, SKY_RING_COLOR_PAGE_CYAN, useColor);
}

static void renderPackHistoryStrip(const skyRingRuntime_t *rt, skyCanvas_t *canvas, int row, bool useColor, skyRingColorPage_e color) {
    if (!rt || rt->packRunCount == 0) {
        return;
    }
    char strip[42];
    int pos = SKY_SPRINTF(strip, "PACK:");
    const uint8_t startIdx = (rt->packRunCount > 4) ? (uint8_t)(rt->packRunCount - 4) : 0;
    for (uint8_t i = startIdx; i < rt->packRunCount; i++) {
        const uint32_t tMs = rt->packRunTimesMs[i];
        char item[14];
        const int n = SKY_SPRINTF(item, " #%u:%u.%uS",
                                  (unsigned)(i + 1),
                                  (unsigned)(tMs / 1000u),
                                  (unsigned)((tMs % 1000u) / 100u));
        if (pos + n < (int)sizeof(strip) - 1) {
            memcpy(&strip[pos], item, (size_t)n);
            pos += n;
            strip[pos] = '\0';
        }
    }
    int col = (canvas->cols - pos) / 2;
    if (row <= 3 && col < 12) {
        col = 12; // Stay clear of top-left battery safe zone (Cols 0..10)
    }
    skyCanvasWriteString(canvas, col, row, strip, color, useColor);
}

static void renderFinishedScoreboard(const osdSkyRingsConfig_t *cfg, const skyRingRuntime_t *rt, skyCanvas_t *canvas) {
    const bool useColor = cfg->useFourPageColor;
    const uint32_t runSec  = rt->runTimeMs / 1000u;
    const uint32_t runDeci = (rt->runTimeMs % 1000u) / 100u;
    const uint32_t bestRunMs   = (rt->bestRunTimeMs > 0u) ? rt->bestRunTimeMs : rt->runTimeMs;
    const uint32_t bestRunSec  = bestRunMs / 1000u;
    const uint32_t bestRunDeci = (bestRunMs % 1000u) / 100u;
    const uint32_t bestLapSec  = rt->bestLapTimeMs / 1000u;
    const uint32_t bestLapDeci = (rt->bestLapTimeMs % 1000u) / 100u;
    const unsigned runNum      = (rt->packRunCount > 0u) ? (unsigned)rt->packRunCount : 1u;

    char lineBuf[40];

    SKY_SPRINTF(lineBuf, "=== RUN #%u COMPLETED ===", runNum);
    skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(lineBuf)) / 2, 3,
                         lineBuf, SKY_RING_COLOR_PAGE_GREEN, useColor);

    renderPilotCraftHeader(rt, canvas, 4, useColor);

    SKY_SPRINTF(lineBuf, "TIME: %u.%uS   GATES: %u",
                (unsigned)runSec, (unsigned)runDeci, (unsigned)rt->gatesCleared);
    skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(lineBuf)) / 2, 5,
                         lineBuf, SKY_RING_COLOR_PAGE_CYAN, useColor);

    SKY_SPRINTF(lineBuf, "BEST RUN: %u.%uS   LAP: %u.%uS",
                (unsigned)bestRunSec, (unsigned)bestRunDeci,
                (unsigned)bestLapSec, (unsigned)bestLapDeci);
    skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(lineBuf)) / 2, 6,
                         lineBuf, SKY_RING_COLOR_PAGE_AMBER, useColor);

    if (rt->packRunCount > 0) {
        const char *hdr = "--- BATTERY PACK TIMES ---";
        skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(hdr)) / 2, 8,
                             hdr, SKY_RING_COLOR_PAGE_WHITE, useColor);

        const uint8_t maxRows = 6;
        const uint8_t startIdx = (rt->packRunCount > maxRows) ? (uint8_t)(rt->packRunCount - maxRows) : 0;
        for (uint8_t i = startIdx; i < rt->packRunCount; i++) {
            const uint32_t tMs = rt->packRunTimesMs[i];
            const uint32_t s   = tMs / 1000u;
            const uint32_t d   = (tMs % 1000u) / 100u;
            const bool isLatest = (i == rt->packRunCount - 1);
            const bool isBest   = (rt->packRunCount > 1 && tMs == rt->bestRunTimeMs);

            if (isLatest && isBest) {
                SKY_SPRINTF(lineBuf, "RUN #%u: %u.%uS (NEW BEST)", (unsigned)(i + 1), (unsigned)s, (unsigned)d);
            } else if (isLatest) {
                SKY_SPRINTF(lineBuf, "RUN #%u: %u.%uS (LAST)", (unsigned)(i + 1), (unsigned)s, (unsigned)d);
            } else if (isBest) {
                SKY_SPRINTF(lineBuf, "RUN #%u: %u.%uS (BEST)", (unsigned)(i + 1), (unsigned)s, (unsigned)d);
            } else {
                SKY_SPRINTF(lineBuf, "RUN #%u: %u.%uS", (unsigned)(i + 1), (unsigned)s, (unsigned)d);
            }

            const skyRingColorPage_e rowColor = isLatest
                ? SKY_RING_COLOR_PAGE_GREEN
                : (isBest ? SKY_RING_COLOR_PAGE_AMBER : SKY_RING_COLOR_PAGE_WHITE);
            const int row = 9 + (int)(i - startIdx);
            skyCanvasWriteString(canvas, (canvas->cols - (int)strlen(lineBuf)) / 2, row,
                                 lineBuf, rowColor, useColor);
        }
    }
}

static void modHudBannerRender(skyOsdContext_t *ctx) {
    const osdSkyRingsConfig_t *cfg = ctx->config;
    const skyRingRuntime_t *rt     = ctx->rt;
    const skySensorInput_t *sens   = ctx->sensors;
    skyCanvas_t *canvas            = ctx->canvas;
    const uint32_t nowMs           = ctx->nowMs;

    const bool flashActive = (nowMs < rt->bannerExpireMs && rt->bannerText[0] != '\0');

    // Top-Center Status Banner (Row 1) — strictly uppercase 'M' and 'S' so Betaflight font renders letters, not symbols
    char topStatus[48];
    skyRingColorPage_e bannerColor = SKY_RING_COLOR_PAGE_WHITE;
    const int altInt = (rt->estY >= 0.0f) ? (int)(rt->estY + 0.5f) : 0;
    const uint32_t runElapsedSec  = rt->runTimeMs / 1000u;
    const uint32_t runElapsedDeci = (rt->runTimeMs % 1000u) / 100u;

    if (flashActive) {
        SKY_SPRINTF(topStatus, "*** %s ***", rt->bannerText);
        bannerColor = SKY_RING_COLOR_PAGE_GREEN;
    } else if (!sens->armed && rt->state == SKY_RING_STATE_STANDBY) {
        if (sens->gpsFixValid && sens->numSats >= SKY_RING_MIN_READY_SATS) {
            if (sens->resetButtonPressed) {
                SKY_SPRINTF(topStatus, "PREARM HELD (%u SAT) | PRESS ARM FOR 5S", (unsigned)sens->numSats);
            } else {
                SKY_SPRINTF(topStatus, "GPS READY (%u SAT) | PREARM+ARM FOR 5S", (unsigned)sens->numSats);
            }
            bannerColor = SKY_RING_COLOR_PAGE_GREEN;
        } else {
            const char *mapLabel = (rt->activeTrackName[0] != '\0') ? rt->activeTrackName : "SW OVAL";
            SKY_SPRINTF(topStatus, "WAIT GPS (%u/%u SAT) | %s",
                        (unsigned)sens->numSats, (unsigned)SKY_RING_MIN_READY_SATS, mapLabel);
            bannerColor = SKY_RING_COLOR_PAGE_AMBER;
        }
    } else if (rt->state == SKY_RING_STATE_STANDBY) {
        if (rt->waitingForPrearmCountdown) {
            SKY_SPRINTF(topStatus, "AT [H] PAD | PREARM FOR 5S COUNTDOWN");
            bannerColor = SKY_RING_COLOR_PAGE_GREEN;
        } else {
            const uint32_t armedElapsedMs = (nowMs >= rt->countdownStartMs)
                ? (nowMs - rt->countdownStartMs)
                : 0u;
            const uint32_t remSec = (armedElapsedMs < SKY_RING_COUNTDOWN_MS)
                ? ((SKY_RING_COUNTDOWN_MS - armedElapsedMs + 999u) / 1000u)
                : 0u;
            SKY_SPRINTF(topStatus, "*** HI-PWR ARMED! START IN %uS ***", (unsigned)remSec);
            bannerColor = SKY_RING_COLOR_PAGE_AMBER;
        }
    } else if (rt->state == SKY_RING_STATE_ACTIVE) {
        const uint8_t gateCount = (rt->gateCount >= 1u && rt->gateCount <= SKY_RING_MAX_GATES)
            ? rt->gateCount
            : SKY_RING_DEFAULT_GATES;
        const uint8_t totalLaps = (rt->map.totalLaps >= 1u) ? rt->map.totalLaps : cfg->totalLaps;
        const skyRingGate_t *ag = &rt->gates[rt->activeGateIdx < gateCount ? rt->activeGateIdx : 0u];
        const float gdx = ag->x - rt->estX;
        const float gdy = ag->y - rt->estY;
        const float gdz = ag->z - rt->estZ;
        const unsigned gateDistM = (unsigned)(sqrtf(gdx * gdx + gdy * gdy + gdz * gdz) + 0.5f);
        SKY_SPRINTF(topStatus, "L%u/%u G%u/%u:%uM ALT:%uM %u.%uS",
                    (unsigned)rt->currentLap, (unsigned)totalLaps,
                    (unsigned)(rt->activeGateIdx + 1u), (unsigned)gateCount,
                    gateDistM,
                    (unsigned)altInt,
                    (unsigned)runElapsedSec, (unsigned)runElapsedDeci);
    } else if (rt->state == SKY_RING_STATE_RTB_LAND) {
        if (rt->attemptAborted) {
            SKY_SPRINTF(topStatus, "STOP %u.%uS | RTB [H] & LAND TO RESET",
                        (unsigned)runElapsedSec, (unsigned)runElapsedDeci);
        } else {
            SKY_SPRINTF(topStatus, "DONE:%u.%uS | LAND AT [H] PAD (%uM)",
                        (unsigned)runElapsedSec, (unsigned)runElapsedDeci, (unsigned)altInt);
        }
        bannerColor = SKY_RING_COLOR_PAGE_AMBER;
    } else {
        const uint32_t bestRunMs = (rt->bestRunTimeMs > 0u) ? rt->bestRunTimeMs : rt->runTimeMs;
        SKY_SPRINTF(topStatus, "RUN COMPLETE:%u.%uS | BEST:%u.%uS GATES:%u",
                    (unsigned)runElapsedSec, (unsigned)runElapsedDeci,
                    (unsigned)(bestRunMs / 1000u), (unsigned)((bestRunMs % 1000u) / 100u),
                    (unsigned)rt->gatesCleared);
        bannerColor = SKY_RING_COLOR_PAGE_GREEN;
    }

    const int bannerCol = (canvas->cols - (int)strlen(topStatus)) / 2;
    skyCanvasWriteString(canvas, (bannerCol > 1) ? bannerCol : 1, 1, topStatus, bannerColor, cfg->useFourPageColor);

    if (rt->state == SKY_RING_STATE_FINISHED) {
        renderFinishedScoreboard(cfg, rt, canvas);
    } else if (rt->state == SKY_RING_STATE_RTB_LAND) {
        renderPilotCraftHeader(rt, canvas, 2, cfg->useFourPageColor);
        renderPackHistoryStrip(rt, canvas, 3, cfg->useFourPageColor, SKY_RING_COLOR_PAGE_GREEN);
    } else if (rt->state == SKY_RING_STATE_STANDBY) {
        renderPilotCraftHeader(rt, canvas, 2, cfg->useFourPageColor);
        if (rt->packRunCount > 0) {
            renderPackHistoryStrip(rt, canvas, 3, cfg->useFourPageColor, SKY_RING_COLOR_PAGE_AMBER);
        }
    }
}

const skyOsdModule_t SKY_MOD_HUD_BANNER = {
    .name   = "hud_top_banner",
    .init   = NULL,
    .reset  = NULL,
    .update = NULL,
    .render = modHudBannerRender
};

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
