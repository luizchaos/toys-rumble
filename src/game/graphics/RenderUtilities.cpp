#include "game/core/Compression.h"
#include "game/core/Math.h"
#include "game/core/Memory.h"
#include "game/graphics/Screen.h"
#include "nw4r/g3d.h"
#include "revolution/cx.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSAddress.h"
#include "revolution/sc.h"
#include "revolution/vi.h"
#include <math.h>

#define TV_FORMAT(tvMode) ((tvMode) >> 2)

// On 4:3 TVs, columns without image at each side of the picture
#define SIDE_BORDER 25

namespace Screen {

float GetPixelAspectRatio() {
    u8 aspectRatio = SCGetAspectRatio();
    u32 format = VIGetTvFormat();
    switch (format) {
        default:
            return aspectRatio == SC_ASPECT_RATIO_16_9 ? 1.2f : 0.9f;
        case VI_PAL:
        case VI_DEBUG_PAL:
            return aspectRatio == SC_ASPECT_RATIO_16_9 ? 1.45f : 1.09f;
    }
}

float GetPixelAspectRatio(u32 tvMode, u32 aspectRatio) {
    switch (TV_FORMAT(tvMode)) {
        default:
            return aspectRatio == SC_ASPECT_RATIO_16_9 ? 1.2f : 0.9f;
        case VI_PAL:
        case VI_DEBUG_PAL:
            return aspectRatio == SC_ASPECT_RATIO_16_9 ? 1.45f : 1.09f;
    }
}

float GetAspectRatio() {
    u8 aspectRatio = SCGetAspectRatio();
    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    float pixel = GetPixelAspectRatio(mode->viTVmode, aspectRatio);
    return mode->viWidth * pixel / mode->viHeight;
}

GXRenderModeObj ChooseRenderMode() {
    GXRenderModeObj mode;
    if (VIGetScanMode() == VI_PROGRESSIVE) {
        u32 format = VIGetTvFormat();
        if (format == VI_PAL || format == VI_EURGB60) {
            mode = GXEurgb60Hz480Prog;
        } else {
            mode = GXNtsc480Prog;
        }
    } else {
        u32 format = VIGetTvFormat();
        if (format == VI_PAL || format == VI_EURGB60) {
            if (SCGetEuRgb60Mode() == 1) {
                mode = GXEurgb60Hz480IntDf;
            } else {
                mode = GXPal528IntDf;
            }
        } else {
            mode = GXNtsc480IntDf;
        }
    }

    // Use the whole width of the TV
    u16 width;
    GetSize(&width, NULL, mode.viTVmode);
    if (SCGetAspectRatio() == SC_ASPECT_RATIO_16_9) {
        mode.viWidth = width;
    } else {
        mode.viWidth = width - 2 * SIDE_BORDER;
    }
    mode.viXOrigin = (width - mode.viWidth) / 2;
    return mode;
}

void GetSize(u16* width, u16* height, u32 tvMode) {
    u16 unused;
    if (width == NULL) {
        width = &unused;
    }
    if (height == NULL) {
        height = &unused;
    }

    switch (tvMode) {
        default:
            *width = 720;
            *height = 480;
            break;
        case VI_TVMODE(VI_PAL, VI_INTERLACE):
        case VI_TVMODE(VI_PAL, VI_NON_INTERLACE):
            *width = 720;
            *height = 574;
            break;
        case VI_TVMODE(VI_EURGB60, VI_INTERLACE):
        case VI_TVMODE(VI_EURGB60, VI_NON_INTERLACE):
        case VI_TVMODE(VI_EURGB60, VI_PROGRESSIVE):
            *width = 720;
            *height = 480;
            break;
        case VI_TVMODE(VI_MPAL, VI_INTERLACE):
        case VI_TVMODE(VI_MPAL, VI_NON_INTERLACE):
        case VI_TVMODE(VI_MPAL, VI_PROGRESSIVE):
            *width = 720;
            *height = 480;
            break;
    }
}

void GetSafeSize(u16* width, u16* height, u32 tvMode, u32 aspectRatio) {
    u16 unused;
    if (width == NULL) {
        width = &unused;
    }
    if (height == NULL) {
        height = &unused;
    }

    switch (tvMode) {
        default:
            if (aspectRatio == SC_ASPECT_RATIO_16_9) {
                *width = 626;
                *height = 418;
            } else {
                *width = 608;
                *height = 388;
            }
            break;
        case VI_TVMODE(VI_PAL, VI_INTERLACE):
        case VI_TVMODE(VI_PAL, VI_NON_INTERLACE):
            if (aspectRatio == SC_ASPECT_RATIO_16_9) {
                *width = 626;
                *height = 500;
            } else {
                *width = 608;
                *height = 464;
            }
            break;
    }
}

} // namespace Screen

// The cache of the processor works in blocks of 32 bytes, so the buffer uses whole blocks
static inline u8* AllocDecompressed(u32 size) {
    return static_cast<u8*>(Memory::AllocFromMEM2(OSRoundUp32B(size), 32));
}

std::tr1::shared_ptr<u8> DecompressLZ(const void* source) {
    u32 size = CXGetUncompressedSize(source);
    std::tr1::shared_ptr<u8> result(AllocDecompressed(size), Memory::Free);
    CXUncompressLZ(source, result.get());
    DCFlushRange(result.get(), size);
    return result;
}

std::tr1::shared_ptr<u8> DecompressHuffman(const void* source) {
    u32 size = CXGetUncompressedSize(source);
    std::tr1::shared_ptr<u8> result(AllocDecompressed(size), Memory::Free);
    CXUncompressHuffman(source, result.get());
    DCFlushRange(result.get(), size);
    return result;
}

// `exponent` is at least 1
float PowPositive(float base, int exponent) {
    if (exponent == 1) {
        return base;
    }
    float root = PowPositive(base, exponent / 2);
    if (exponent % 2 == 0) {
        return root * root;
    }
    return base * (root * root);
}

float Pow(float base, int exponent) {
    if (exponent == 0) {
        return 1.0f;
    }
    float result = 0.0f;
    if (exponent < 0) {
        return PowPositive(1.0f / base, -exponent);
    }
    result = PowPositive(base, exponent);
    return result;
}

float WrapSignedAngle(float angle) {
    float turn = fmod(angle, 360.0);
    float wrapped = turn;
    if (turn < -180.0f) {
        wrapped += 360.0f;
        return 180.0f <= wrapped ? -180.0f : wrapped; // Rounding can reach the other end
    } else if (180.0f <= turn) {
        wrapped -= 360.0f;
        return wrapped < -180.0f ? -180.0f : wrapped;
    }
    return turn;
}

float WrapAngle(float angle) {
    angle = fmod(angle, 360.0);
    if (angle < 0.0f) {
        angle += 360.0f;
        bool outside = angle <= 0.0f || 360.0f <= angle;
        if (outside) {
            return 0.0f;
        }
    }
    return angle;
}
