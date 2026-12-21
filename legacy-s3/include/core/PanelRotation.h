#pragma once
// Landscape frames are drawn as 480 x 320 and sent to the panel in its native
// 320 x 480. Logical (x,y) lands at physical (y,479-x): the inverse of the
// touch transform. Shared by the display driver and the host checks.
#include <lvgl.h>
#include <algorithm>
#include <cstring>
namespace petey {
inline constexpr int panelNarrow=320,panelTall=480;
// Rotates one area of the logical frame into the physical one. Both frames
// live in PSRAM on the board; small tiles keep reads and writes close together
// in cache, where per-pixel strided writes of the whole screen took ~350 ms.
inline void rotateArea(const lv_color_t *logical,lv_color_t *physical,const lv_area_t &a) {
    constexpr int tileSize=16;
    lv_color_t tile[tileSize*tileSize];
    for(int y0=a.y1;y0<=a.y2;y0+=tileSize) {
        const int rows=std::min<int>(tileSize,a.y2-y0+1);
        for(int x0=a.x1;x0<=a.x2;x0+=tileSize) {
            const int columns=std::min<int>(tileSize,a.x2-x0+1);
            for(int row=0;row<rows;++row) memcpy(tile+row*tileSize,logical+(y0+row)*panelTall+x0,columns*sizeof(lv_color_t));
            for(int column=0;column<columns;++column) {
                lv_color_t *target=physical+(panelTall-1-x0-column)*panelNarrow+y0;
                for(int row=0;row<rows;++row) target[row]=tile[row*tileSize+column];
            }
        }
    }
}
}
