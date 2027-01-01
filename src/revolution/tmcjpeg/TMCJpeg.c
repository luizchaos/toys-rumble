#include "revolution/tmcjpeg_internal.h"
#include "revolution/os.h"

const char* __TMCJPEGVersion = "<< RVL_MWM - TMC_JPEG090323 \trelease build: Mar 23 2009 16:43:33 (0x4302_145) >>";

// After the context. TMCJPEGEncode() writes the file there, and throws it away.
#define STREAM_OFFSET 0x164C
#define STREAM_SIZE 0x400
#define MAX_STREAM_SIZE (TMCJPEG_WORK_SIZE - STREAM_OFFSET)

// The tables of the start of the file use it
#define MIN_BUFFER_SIZE 607

static inline s32 CheckImage(u16 width, u16 height, s32 format) {
    if (width == 0 || height == 0) {
        return JPEG_ERROR_ARGUMENT;
    }
    if (format != GX_TF_RGB565 && format != GX_TF_RGBA8) {
        return JPEG_ERROR_FORMAT;
    }
    return 0;
}

s32 TMCJPEGEncode(void* work, const void* image, u16 width, u16 height, s32 format, u32* size, u32 quality) {
    JpegParam param;
    JpegEncoder encoder;
    s32 result;
    s32 count;

    *size = 0;
    result = CheckImage(width, height, format);
    if (result < 0) {
        return result;
    }

    param.width = width;
    param.height = height;
    param.sampling = JPEG_SAMPLING_2x2;
    param.quantMode = 1;
    param.restartInterval = 0;
    param.format = format;
    param._14 = 0;
    param.quality = quality;
    param.work = work;
    param.streamSize = STREAM_SIZE;
    if (param.streamSize >= MAX_STREAM_SIZE) {
        return JPEG_ERROR_WORK;
    }
    count = JpegInitEncoder(&encoder, (u8*)work + STREAM_OFFSET, image, &param);
    if (count < 0) {
        return count;
    }

    do {
        result = JpegEncodeMcus(&encoder, count, image);
        if (result < 0) {
            if (result == JPEG_ERROR_BUFFER) { // Only the size matters
                break;
            }
            return result;
        }
    } while (result > 0);
    *size = encoder.size;
    return 0;
}

static inline s32 CheckImageAndBuffer(u16 width, u16 height, s32 format, u32 bufferSize) {
    if (width == 0 || height == 0) {
        return JPEG_ERROR_ARGUMENT;
    }
    if (bufferSize < MIN_BUFFER_SIZE) {
        return JPEG_ERROR_BUFFER;
    }
    if (format != GX_TF_RGB565 && format != GX_TF_RGBA8) {
        return JPEG_ERROR_FORMAT;
    }
    return 0;
}

s32 TMCJPEGEncodeToBuffer(void* work, const void* image, u16 width, u16 height, s32 format, u32 quality,
                          void* buffer, u32 bufferSize, u32* size) {
    JpegParam param;
    JpegEncoder encoder;
    s32 result;
    s32 count;

    OSRegisterVersion(__TMCJPEGVersion);
    *size = 0;
    param.quantMode = 1;
    result = CheckImageAndBuffer(width, height, format, bufferSize);
    if (result < 0) {
        return result;
    }

    param.width = width;
    param.height = height;
    param.sampling = JPEG_SAMPLING_2x2;
    param.quantMode = 1;
    param.quality = quality;
    param.restartInterval = 0;
    param.format = format;
    param.work = work;
    param.streamSize = bufferSize;
    count = JpegInitEncoder(&encoder, buffer, image, &param);
    if (count < 0) {
        return count;
    }

    do {
        result = JpegEncodeMcus(&encoder, count, image);
        if (result < 0) {
            *size = encoder.size;
            return result;
        }
    } while (result > 0);
    *size = encoder.size;
    return 0;
}
