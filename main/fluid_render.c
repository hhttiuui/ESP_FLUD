#include "fluid_render.h"

#include "fluid.h"
#include "led_matrix.h"

/* The G3507 default gray mapping uses 60% of rest density for full brightness. */
unsigned fluid_render_frame(void)
{
    const _iq *density = Fluid_GetParticleDensity();
    _iq full = Fluid_GetRestDensity();
    if (full <= 0) {
        full = _IQ(2.2f);
    }
    const int64_t scale = ((int64_t)LED_MATRIX_MAX_LEVEL * IQ_ONE * 100) / (60 * (int64_t)full);

    LedMatrix_Clear();
    unsigned lit = 0;
    for (uint8_t x = 1; x <= LED_APP_COLS; ++x) {
        for (uint8_t y = 1; y <= LED_APP_ROWS; ++y) {
            const _iq density_here = density[CELL_INDEX(x, y)];
            if (density_here <= 0) {
                continue;
            }
            const int64_t level = ((int64_t)density_here * scale) >> IQ_SHIFT;
            const uint8_t pixel = level > LED_MATRIX_MAX_LEVEL ? LED_MATRIX_MAX_LEVEL : (uint8_t)level;
            LedMatrix_SetCellLevel(x, y, pixel);
            lit += pixel >= 8u;
        }
    }
    return lit;
}
