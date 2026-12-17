#ifndef TRACKER_PLUGIN_H_
#define TRACKER_PLUGIN_H_

#include <stdint.h>
#include <stddef.h>

#ifdef _MSC_VER
#define PTFX_ALIGN4 __declspec(align(4))
#pragma pack(push, 1)
#else
#define PTFX_ALIGN4 __attribute__((packed, aligned(4)))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PTFX_MAGIC 0x58465450

typedef enum {
    PTFX_FLAG_EFFECT = 0x0000,
    PTFX_FLAG_GENERATOR = 0x0001,
    PTFX_FLAG_STEREO = 0x0002,
    PTFX_FLAG_WAVETABLE = 0x0004,
    PTFX_FLAG_CONVERT_TO_MONO = 0x0008,
    PTFX_FLAG_IMX_ONLY = 0x0010
} PtfxFlags;

typedef enum {
    PARAM_FLOAT = 'f',
    PARAM_INT = 'd',
    PARAM_LIST = 'l'
} PtfxParamDisplayType;

typedef struct PTFX_ALIGN4 {
    char label[8];
    float min_val;
    float max_val;
    float default_val;
    float step;
    char unit[6];
    uint8_t display_type;
    uint8_t padding;
} PtfxParamDef;

typedef struct PTFX_ALIGN4 {
    uint32_t magic;
    uint16_t format_version;
    uint16_t flags;
    char display_name[32];
    char author[16];
    uint8_t num_params;
    uint8_t reserved[3];
    uint32_t scratch_size;
    uint32_t code_offset;
    uint32_t code_size;
    uint32_t bss_size;
    uint32_t init_offset;
    uint32_t set_param_offset;
    uint32_t process_block_offset;
    PtfxParamDef params[12];
} PtfxHeader;

#ifdef _MSC_VER
#pragma pack(pop)
#endif
#undef PTFX_ALIGN4

#ifdef __cplusplus
static_assert(sizeof(PtfxParamDef) == 32, "PtfxParamDef must be 32 bytes for FPU alignment");
static_assert(sizeof(PtfxHeader) == 472, "PtfxHeader must be 472 bytes");
#endif

typedef struct {
    uint32_t sample_rate;
    float (*sinf)(float);
    float (*cosf)(float);
    float (*tanf)(float);
    float (*tanhf)(float);
    float (*powf)(float, float);
    float (*expf)(float);
    float (*sqrtf)(float);
    float (*logf)(float);
    float (*log10f)(float);
    float (*fminf)(float, float);
    float (*fmaxf)(float, float);
    float (*fabsf)(float);
    void* (*memcpy)(void*, const void*, size_t);
    void* (*memset)(void*, int, size_t);
    int (*rand)(void);
    void (*set_extra_samples)(uint32_t prepend_samples, uint32_t append_samples);
} PtfxHostApi;

typedef void (*PtfxInitFunc)(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host);
typedef void (*PtfxSetParamFunc)(uint8_t index, float value);
typedef int32_t (*PtfxProcessBlockFunc)(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels);

#ifdef __cplusplus
}
#endif

#endif /* TRACKER_PLUGIN_H_ */
