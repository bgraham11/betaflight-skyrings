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

#include "sky_canvas.h"

bool skyCanvasIsHudProtectedCell(int col, int row) {
    // Top-left Battery Voltage & mAh zone (Cols 0..10, Rows 1..3)
    if (row <= 3 && col <= 10) {
        return true;
    }
    // Bottom-left Telemetry & Home Arrow zone: RSNR, ALT, (H) Home Arrow/Dist, SATS (Cols 0..12, Rows 11..16)
    if (row >= 11 && col <= 12) {
        return true;
    }
    // Right-side DJI Recording Timer (Cols 43..52, Row 5) & Bottom-Right DJI System Bar (Cols 33..52, Rows 17..19)
    if ((row == 5 && col >= 43) || (row >= 17 && col >= 33)) {
        return true;
    }
    return false;
}

void skyCanvasBeginFrame(skyCanvas_t *canvas, struct displayPort_s *displayPort, skyRingRuntime_t *rt) {
    if (displayPort && displayPort->cols >= 20 && displayPort->cols <= SKY_RING_MAX_COLS) {
        canvas->cols = displayPort->cols;
    } else {
        canvas->cols = SKY_RING_OSD_COLS;
    }
    if (displayPort && displayPort->rows >= 12 && displayPort->rows <= SKY_RING_MAX_ROWS) {
        canvas->rows = displayPort->rows;
    } else {
        canvas->rows = SKY_RING_OSD_ROWS;
    }

#if !defined(BETAFLIGHT_BUILD) && !defined(__wasm__)
    if (displayPort && rt) {
        for (uint8_t i = 0; i < rt->dirtyTileCount; i++) {
            displayWriteChar(displayPort, rt->dirtyTiles[i].col, rt->dirtyTiles[i].row, SKY_RING_COLOR_PAGE_WHITE, ' ');
        }
    }
#endif
#ifndef BETAFLIGHT_BUILD
    if (displayPort) {
        displayPort->charsWrittenThisFrame = 0;
        displayPort->mspWritesThisFrame    = 0;
        displayPort->txBytesUsedThisFrame  = 0;
    }
#endif
    if (rt) {
        rt->dirtyTileCount = 0;
    }
    memset(canvas->grid, 0, sizeof(canvas->grid));
    memset(canvas->attr, 0, sizeof(canvas->attr));
}

void skyCanvasWriteTile(skyCanvas_t *canvas, int col, int row, uint8_t ch,
                        skyRingColorPage_e colorPage, bool useFourPageColor) {
    if (!canvas || col < 1 || col >= canvas->cols - 1 || row < 1 || row >= canvas->rows - 1) {
        return;
    }
    if (row > 1 && skyCanvasIsHudProtectedCell(col, row)) {
        return;
    }
    const uint8_t attr = useFourPageColor ? (uint8_t)colorPage : (uint8_t)SKY_RING_COLOR_PAGE_WHITE;
    canvas->grid[row][col] = (char)ch;
    canvas->attr[row][col] = attr;
}

void skyCanvasWriteString(skyCanvas_t *canvas, int col, int row, const char *str,
                          skyRingColorPage_e colorPage, bool useFourPageColor) {
    if (!canvas || !str) {
        return;
    }
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] != ' ') {
            skyCanvasWriteTile(canvas, col + i, row, (uint8_t)str[i], colorPage, useFourPageColor);
        }
    }
}

void skyCanvasFlushToDisplayPort(const skyCanvas_t *canvas, struct displayPort_s *displayPort, skyRingRuntime_t *rt) {
    if (!canvas || !displayPort) {
        return;
    }
    for (int r = 1; r < canvas->rows - 1; r++) {
        int c = 1;
        while (c < canvas->cols - 1) {
            if (canvas->grid[r][c] == 0) {
                c++;
                continue;
            }
            const int startCol = c;
            const uint8_t attr = canvas->attr[r][c];
            char runBuf[32];
            int runLen = 0;

            while (c < canvas->cols - 1 &&
                   canvas->grid[r][c] != 0 &&
                   canvas->attr[r][c] == attr &&
                   runLen < 28) {
                runBuf[runLen++] = canvas->grid[r][c];
                if (rt && rt->dirtyTileCount < SKY_RING_MAX_DIRTY_TILES) {
                    rt->dirtyTiles[rt->dirtyTileCount].col = (uint8_t)c;
                    rt->dirtyTiles[rt->dirtyTileCount].row = (uint8_t)r;
                    rt->dirtyTileCount++;
                }
                c++;
            }
            runBuf[runLen] = '\0';

            // Leave headroom in UART TX buffer so MSP_DP_DRAW_SCREEN at frame commit is never dropped
            if (displayTxBytesFree(displayPort) > (uint16_t)(runLen + 24)) {
                if (runLen == 1) {
                    displayWriteChar(displayPort, (uint8_t)startCol, (uint8_t)r, attr, (uint8_t)runBuf[0]);
                } else {
                    displayWrite(displayPort, (uint8_t)startCol, (uint8_t)r, attr, runBuf);
                }
            }
        }
    }
}

#endif // defined(SKY_RINGS_STANDALONE) || ENABLE_OSD_SKY_RINGS
