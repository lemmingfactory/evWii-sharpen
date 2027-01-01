/*
 *   This file is part of OpenDMCUFirm
 *   vWii Smart Mode (auto-detected via gVwiiFullRGB / DVOA_ENABLE bit 8):
 *     - gVwiiFullRGB == 1 : True Full RGB 0-255 (DC_LUTA -> D1CSC BT.601 -> DVOA 24-bit -> MN864718 C2=0xAA)
 *     - gVwiiFullRGB == 0 : Stock YCbCr 4:2:2 16-bit (official auto-switch 50p <-> 60p)
 *   DVOB (GamePad) always stays intact in YCbCr 4:2:2.
 */
#include "dvo.h"
#include "dc.h"
#include "crtc.h"
#include "irq.h"
#include "debug.h"

// Latte D1 registers (verified in dc.rpl)
#ifndef D1CRTC_OVERSCAN_COLOR
#define D1CRTC_OVERSCAN_COLOR 0x1825
#endif
#ifndef D1CRTC_BLACK_COLOR_R
#define D1CRTC_BLACK_COLOR_R  0x1826
#endif
#ifndef D1GRPH_CSC_ENABLE
#define D1GRPH_CSC_ENABLE     0x1850
#endif
#ifndef D1CRTC_BG_COLOR_R
#define D1CRTC_BG_COLOR_R     0x1870
#endif

#ifndef D1CSC_MODE
#define D1CSC_MODE 0x18E0
#define D1CSC_C11  0x18E1
#define D1CSC_C12  0x18E2
#define D1CSC_C13  0x18E3
#define D1CSC_C14  0x18E4
#define D1CSC_C21  0x18E5
#define D1CSC_C22  0x18E6
#define D1CSC_C23  0x18E7
#define D1CSC_C24  0x18E8
#define D1CSC_C31  0x18E9
#define D1CSC_C32  0x18EA
#define D1CSC_C33  0x18EB
#define D1CSC_C34  0x18EC
#endif

#ifndef DC_LUT_RW_SELECT
#define DC_LUT_RW_SELECT      0x1920
#endif
#ifndef DC_LUT_RW_MODE
#define DC_LUT_RW_MODE        0x1921
#endif
#ifndef DC_LUT_RW_INDEX
#define DC_LUT_RW_INDEX       0x1922
#endif
#ifndef DC_LUT_30_COLOR
#define DC_LUT_30_COLOR       0x1923
#endif
#ifndef DC_LUT_WRITE_EN_MASK
#define DC_LUT_WRITE_EN_MASK  0x1927
#endif
#ifndef D1LUT_CONTROL
#define D1LUT_CONTROL         0x1930
#endif

#ifndef D1FMT_CONTROL
#define D1FMT_CONTROL         0x19C0
#endif
#ifndef DVOA_CLIP_Y
#define DVOA_CLIP_Y           0x1C27
#endif
#ifndef DVOA_CLIP_C
#define DVOA_CLIP_C           0x1C28
#endif

// 1 = DVO_FORMAT_RGB=1: aligns the 3x 8-bit channels (Row0, Row1, Row2) to (R, G, B)
#define VWII_DVO_FORMAT_RGB   1

extern uint8_t gVwiiFullRGB;
extern uint8_t gDmcuInSetup;
static uint8_t gD1LutLoaded = 0;

#ifdef CUSTOM
static void __attribute__((noinline, section(".extra_ram"))) D1_LoadPreStretchLUT(void)
#else
static void D1_LoadPreStretchLUT(void)
#endif
{
    uint16_t i;

    // DC_LUTA (0x1920..0x1930) runs BEFORE D1CSC in Latte/DCE3:
    // Direct 256-entry mode (0x1921 = 0, 0x1923, 0x1930 = 0), protected by IRQ_Lock()
    //   - Ch0 (Cr) & Ch2 (Cb) : 16..240 -> 1023..1 (inverted, neutral 128 -> exact 512)
    //   - Ch1 (Y)             : 16..235 -> 0..1023 (full-range stretch)
    if (!gDmcuInSetup) IRQ_Lock();
    DC_Write32(DC_LUT_RW_SELECT,     0x00000000ul);
    DC_Write32(DC_LUT_WRITE_EN_MASK, 0x0000003Ful);
    DC_Write32(DC_LUT_RW_MODE,       0x00000000ul);
    DC_Write32(DC_LUT_RW_INDEX,      0x00000000ul);

    for (i = 0; i < 256; i++) {
        uint16_t y10;
        uint16_t c10;

        if (i <= 16u) {
            y10 = 0u;
        } else if (i >= 235u) {
            y10 = 1023u;
        } else {
            y10 = (uint16_t)((((uint16_t)(i - 16u) * 299u) + 32u) >> 6);
            if (y10 > 1023u) y10 = 1023u;
        }

        if (i <= 16u) {
            c10 = 1023u;
        } else if (i >= 240u) {
            c10 = 1u;
        } else if (i < 128u) {
            uint16_t d = (uint16_t)((((uint16_t)(128u - i) * 292u) + 32u) >> 6);
            c10 = (d >= 511u) ? 1023u : (uint16_t)(512u + d);
        } else {
            uint16_t d = (uint16_t)((((uint16_t)(i - 128u) * 292u) + 32u) >> 6);
            c10 = (d >= 511u) ? 1u : (uint16_t)(512u - d);
        }

        // 0x1923 format verified in dc.rpl (0x020086B4): 10-bit value in bits [15:6]
        DC_Write32(DC_LUT_30_COLOR, (uint32_t)c10 << 6); // Ch0 : Cr_inv
        DC_Write32(DC_LUT_30_COLOR, (uint32_t)y10 << 6); // Ch1 : Y_full
        DC_Write32(DC_LUT_30_COLOR, (uint32_t)c10 << 6); // Ch2 : Cb_inv
    }

    DC_Write32(DC_LUT_RW_INDEX, 0x00000000ul);
    DC_Write32(D1LUT_CONTROL,   0x00000000ul);
    if (!gDmcuInSetup) IRQ_Unlock();
}

#define D1SCL_HORZ_PHASE_0  0x196E // 0xFC2065B8
#define D1SCL_HORZ_PHASE_1  0x196F // 0xFC2065BC
#define D1SCL_VERT_PHASE_0  0x1972 // 0xFC2065C8

#ifdef CUSTOM
static void __attribute__((noinline, section(".extra_ram"))) D1_ApplyCSCAndFormat(void)
#else
static void D1_ApplyCSCAndFormat(void)
#endif
{
    // BT.601 100% Full RGB (0..1023) matrix on (Cr_inv, Y_full, Cb_inv)
    DC_Write32(D1CSC_C11, 0xFFFE98C0ul);
    DC_Write32(D1CSC_C12, 0x0000FFE0ul);
    DC_Write32(D1CSC_C13, 0x00000000ul);
    DC_Write32(D1CSC_C14, 0x039D8000ul);

    DC_Write32(D1CSC_C21, 0x0000B700ul);
    DC_Write32(D1CSC_C22, 0x0000FFE0ul);
    DC_Write32(D1CSC_C23, 0x00005840ul);
    DC_Write32(D1CSC_C24, 0xF9C30000ul);

    DC_Write32(D1CSC_C31, 0x00000000ul);
    DC_Write32(D1CSC_C32, 0x0000FFE0ul);
    DC_Write32(D1CSC_C33, 0xFFFE3A00ul);
    DC_Write32(D1CSC_C34, 0x05188000ul);

    DC_Write32(D1CSC_MODE, 0x00000001ul);
    DC_Write32(D1GRPH_CSC_ENABLE, 0x00000001ul);

    DC_Write32(D1CRTC_OVERSCAN_COLOR, 0x00000000ul);
    DC_Write32(D1CRTC_BLACK_COLOR_R,  0x00000000ul);
    DC_Write32(D1CRTC_BG_COLOR_R,     0x00000000ul);

    // Disable 4:2:2 chroma subsampling on D1FMT_CONTROL (0x19C0 bits 16-17 = 0)
    DC_Write8(D1FMT_CONTROL, 2, 0);

    // Disable DVOA [8..1015] clamping to preserve true 0..1023 full range
    DC_Write32(DVOA_CLIP_Y, 0x00000000ul);
    DC_Write32(DVOA_CLIP_C, 0x00000000ul);

    // DVOA_CONFIG: ensure DVO_FORMAT_RGB is set before enabling output
    if (!gDmcuInSetup) IRQ_Lock();
    DC_PerformRead(DVOA_CONFIG);
#if VWII_DVO_FORMAT_RGB
    DC_Write8(DVOA_CONFIG, 0, (uint8_t)(DC_Get8(0) | DVO_FORMAT_RGB));
#else
    DC_Write8(DVOA_CONFIG, 0, (uint8_t)(DC_Get8(0) & (uint8_t)~DVO_FORMAT_RGB));
#endif
    if (!gDmcuInSetup) IRQ_Unlock();
}

// D1SCL coefficient & phase registers (not in dc_registers.h)
#define D1SCL_COEF_INDEX    0x195E // 0xFC206578
#define D1SCL_COEF_DATA     0x195F // 0xFC20657C

#ifdef CUSTOM
#include "custom.h"

// Sharp-Bilinear 4H/4V (480p->1080p, 0x20-aligned, zero-ringing, sum=4096)
static const uint32_t kMitchell_4Tap[9][2] = {
    { 0x10000000ul, 0x00000000ul }, // p=0: [ 0, 4096,    0, 0] sum=4096
    { 0x10000000ul, 0x00000000ul }, // p=1: [ 0, 4096,    0, 0] sum=4096
    { 0x10000000ul, 0x00000000ul }, // p=2: [ 0, 4096,    0, 0] sum=4096
    { 0x10000000ul, 0x00000000ul }, // p=3: [ 0, 4096,    0, 0] sum=4096
    { 0x0FA00000ul, 0x00000060ul }, // p=4: [ 0, 4000,   96, 0] sum=4096
    { 0x0E000000ul, 0x00000200ul }, // p=5: [ 0, 3584,  512, 0] sum=4096
    { 0x0C000000ul, 0x00000400ul }, // p=6: [ 0, 3072, 1024, 0] sum=4096
    { 0x0A000000ul, 0x00000600ul }, // p=7: [ 0, 2560, 1536, 0] sum=4096
    { 0x08000000ul, 0x00000800ul }, // p=8: [ 0, 2048, 2048, 0] sum=4096
};

// Balanced 4H/4V (0.60*kLanczos2 + 0.40*Bilinear, 0x20-aligned, sum=4096)
static const uint32_t kKeysSharp_4Tap[9][2] = {
    { 0x10000000ul, 0x00000000ul }, // p=0: [   0, 4096,    0,    0] sum=4096
    { 0x0F603FC0ul, 0x000000E0ul }, // p=1: [ -64, 3936,  224,    0] sum=4096
    { 0x0EA03FA0ul, 0x000001C0ul }, // p=2: [ -96, 3744,  448,    0] sum=4096
    { 0x0DE03F80ul, 0x3FE002C0ul }, // p=3: [-128, 3552,  704,  -32] sum=4096
    { 0x0D003F60ul, 0x3FE003C0ul }, // p=4: [-160, 3328,  960,  -32] sum=4096
    { 0x0C003F60ul, 0x3FC004E0ul }, // p=5: [-160, 3072, 1248,  -64] sum=4096
    { 0x0AC03F60ul, 0x3FC00620ul }, // p=6: [-160, 2752, 1568,  -64] sum=4096
    { 0x09A03F60ul, 0x3FA00760ul }, // p=7: [-160, 2464, 1888,  -96] sum=4096
    { 0x08803F80ul, 0x3F800880ul }, // p=8: [-128, 2176, 2176, -128] sum=4096
};

// Reduced-Ringing 4H/4V Lanczos-2 (0.70*Lanczos2 + 0.30*Linear, p=0..8, sum=4096)
static const uint32_t kLanczos2_4Tap[9][2] = {
    { 0x10000000ul, 0x00000000ul },
    { 0x0FA03FA0ul, 0x000000C0ul },
    { 0x0F003F50ul, 0x3FF001C0ul },
    { 0x0E403F20ul, 0x3FE002C0ul },
    { 0x0D603F10ul, 0x3FD003C0ul },
    { 0x0C403F10ul, 0x3FB00500ul },
    { 0x0B203F10ul, 0x3F900640ul },
    { 0x0A003F10ul, 0x3F700780ul },
    { 0x08C03F40ul, 0x3F4008C0ul },
};

// Non-negative 4-tap Chroma kernel (Bank 1: prevents chroma undershoot seams)
static const uint32_t kChroma_4Tap[9][2] = {
    { 0x10000000ul, 0x00000000ul },
    { 0x0E000100ul, 0x00000100ul },
    { 0x0C4001A0ul, 0x00200200ul },
    { 0x0AA00220ul, 0x00400300ul },
    { 0x09200280ul, 0x00600400ul },
    { 0x07C002C0ul, 0x00A004E0ul },
    { 0x068002E0ul, 0x00E005C0ul },
    { 0x056002E0ul, 0x01400680ul },
    { 0x046002C0ul, 0x01C00720ul },
};

void __attribute__((noinline, section(".extra_ram"))) D1_LoadCustomScaler(void)
{
    uint8_t b, p, k;
    const uint32_t (*lumaTbl)[2];

    if (_custom.tvScaler.nearest == 1u) {
        lumaTbl = kMitchell_4Tap;
    } else if (_custom.tvScaler.nearest == 2u) {
        lumaTbl = kKeysSharp_4Tap;
    } else if (_custom.tvScaler.nearest == 3u) {
        lumaTbl = kLanczos2_4Tap;
    } else {
        return;
    }

    if (!gDmcuInSetup) IRQ_Lock();

    DC_Write8(D1SCL_SCALER_ENABLE, 0, 0);
    DC_Write32(D1SCL_HORZ_FILTER_CONTROL, 0x00000000ul);
    DC_Write32(D1SCL_VERT_FILTER_CONTROL, 0x01000000ul);

    DC_Write32(D1SCL_TAP_CONTROL,  0x00000303ul);
    DC_Write32(D1SCL_HORZ_PHASE_0, 0x0002AEEFul);
    DC_Write32(D1SCL_HORZ_PHASE_1, 0x0002AEEFul);
    DC_Write32(D1SCL_VERT_PHASE_0, 0x0002B8E4ul);

    for (b = 0; b < 3; b++) {
        const uint32_t (*tbl)[2] = (b == 1) ? kChroma_4Tap : lumaTbl;
        for (p = 0; p < 9; p++) {
            for (k = 0; k < 2; k++) {
                DC_Write32(D1SCL_COEF_INDEX, ((uint32_t)b << 16) | ((uint32_t)p << 8) | k);
                DC_Write32(D1SCL_COEF_DATA,  tbl[p][k] | 0x80008000ul);
            }
        }
    }

    DC_Write32(D1SCL_COEF_INDEX, 0x00000000ul);
    DC_Write8(D1SCL_SCALER_ENABLE, 0, SCL_SCALE_EN);

    if (!gDmcuInSetup) IRQ_Unlock();
}
#endif

void DVO_SetEnable(uint16_t enable)
{
    // IMPORTANT: Full RGB setup (especially the 768 LUT writes) must complete BEFORE
    // waiting for VBLANK line 2 (CRTC_GetVertCount() == 2) so DVOA_ENABLE latches on
    // the exact line-2 timing, matching stock behavior.
    if (gVwiiFullRGB) {
        if (!gD1LutLoaded) {
            D1_LoadPreStretchLUT();
            gD1LutLoaded = 1;
        }
        D1_ApplyCSCAndFormat();
    }

    if (enable) {
        while (CRTC_GetVertCount() != 2)
            ;
    }

    if (gVwiiFullRGB) {
        // DVOA (TV): 24-bit 4:4:4 output (bit 8 = 0)
        DC_Write32(DVOA_ENABLE, (uint32_t)enable | (0ul << 8));
    } else {
        // Stock YCbCr 4:2:2 (16-bit): identical to upstream OpenDMCUFirm
        DC_Write32(DVOA_ENABLE, (uint32_t)enable | (1ul << 8));
    }

    // DVOB (GamePad): always stays intact in YCbCr 4:2:2
    DC_Write32(DVOB_ENABLE, (uint32_t)enable | (1ul << 8));
}

void DVO_SetVideoFormat(FVIVideoMode videoMode)
{
    switch (videoMode) {
    case FVI_VIDEO_MODE_480I:
    case FVI_VIDEO_MODE_240P_262:
    case FVI_VIDEO_MODE_240P_263:
    case FVI_VIDEO_MODE_480P:
        if (!gDmcuInSetup) IRQ_Lock();
        DC_PerformRead(DVOA_CONFIG);
        DC_Write8(DVOA_CONFIG, 0, DC_Get8(0) & ~DVO_VIDEO_FORMAT(DVO_VIDEO_FORMAT_MASK));
        DC_PerformRead(DVOB_CONFIG);
        DC_Write8(DVOB_CONFIG, 0, DC_Get8(0) & ~DVO_VIDEO_FORMAT(DVO_VIDEO_FORMAT_MASK));
        if (!gDmcuInSetup) IRQ_Unlock();
        break;

    case FVI_VIDEO_MODE_576I:
    case FVI_VIDEO_MODE_288P_312:
    case FVI_VIDEO_MODE_288P_313:
    case FVI_VIDEO_MODE_576P:
        if (!gDmcuInSetup) IRQ_Lock();
        DC_PerformRead(DVOA_CONFIG);
        DC_Write8(DVOA_CONFIG, 0, (DC_Get8(0) & 0xcf) | DVO_VIDEO_FORMAT(1));
        DC_PerformRead(DVOB_CONFIG);
        DC_Write8(DVOB_CONFIG, 0, (DC_Get8(0) & 0xdf) | DVO_VIDEO_FORMAT(1));
        if (!gDmcuInSetup) IRQ_Unlock();
        break;

    default:
        DEBUG_SetLowMarker(0x2000);
        DEBUG_SetHighMarker(videoMode);
        break;
    }
}

void DVO_SetRefreshRate(uint16_t param_1, FVIVideoMode videoMode)
{
    uint16_t val = 0;

    switch (videoMode) {
    case FVI_VIDEO_MODE_480I:
    case FVI_VIDEO_MODE_240P_262:
    case FVI_VIDEO_MODE_240P_263:
    case FVI_VIDEO_MODE_480P:
        if (param_1 == TRUE) {
            val = 4 | 1;
        }
        break;

    case FVI_VIDEO_MODE_576I:
    case FVI_VIDEO_MODE_288P_312:
    case FVI_VIDEO_MODE_288P_313:
    case FVI_VIDEO_MODE_576P:
        if (param_1 == TRUE) {
            val = 2 | 1;
        }
        break;

    default:
        DEBUG_SetLowMarker(0x1000);
        DEBUG_SetHighMarker(0x1);
        break;
    }

    DC_Write8(DVOA_CONFIG, 1, val);
    DC_Write8(DVOB_CONFIG, 1, val);
}

void DVO_StopVIClock(DisplayType clock)
{
    uint16_t reg;
    if (clock == DISPLAY_TV) {
        reg = DC_GPIO_DVOADATA_MASK;
    } else if (clock == DISPLAY_DRC) {
        reg = DC_GPIO_DVOBDATA_MASK;
    } else {
        return;
    }

    DC_Write32(reg, DC_GPIO_DVOCLK_MASK);
}

void DVO_RunVIClock(DisplayType clock)
{
    uint16_t reg;
    if (clock == DISPLAY_TV) {
        reg = DC_GPIO_DVOADATA_MASK;
    } else if (clock == DISPLAY_DRC) {
        reg = DC_GPIO_DVOBDATA_MASK;
    } else {
        return;
    }

    DC_Write32(reg, 0);
}

void DVO_StopVIClockAll(void)
{
    DC_Write32(DC_GPIO_DVOADATA_MASK, DC_GPIO_DVOCLK_MASK);
    DC_Write32(DC_GPIO_DVOBDATA_MASK, DC_GPIO_DVOCLK_MASK);
}

void DVO_RunVIClockAll(void)
{
    DC_Write32(DC_GPIO_DVOADATA_MASK, 0);
    DC_Write32(DC_GPIO_DVOBDATA_MASK, 0);
}
