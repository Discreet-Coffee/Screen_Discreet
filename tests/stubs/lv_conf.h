// The touchscreen's own graphics settings (lvgl_settings/lv_conf.h), with two changes for the tests: when something is
// wrong the library stops with a message (on the touchscreen it restarts), and where its memory comes from:
//   MEASURE:     its own block of memory, as on the touchscreen (the 32-bit build, which measures how full it gets)
//   not MEASURE: as much as it likes (on a 64-bit PC everything takes more room)
#pragma once
#include_next <lv_conf.h>
#undef LV_MEM_POOL_INCLUDE          // (on the touchscreen: ps_malloc, the big memory)
#undef LV_MEM_POOL_ALLOC
#undef LV_ASSERT_HANDLER_INCLUDE
#define LV_ASSERT_HANDLER_INCLUDE <stdint.h>
#ifdef __cplusplus
extern "C"
#else
extern
#endif
void previewStopped(const char* file, int line);
#undef LV_ASSERT_HANDLER
#define LV_ASSERT_HANDLER previewStopped(__FILE__, __LINE__);
#ifndef MEASURE
#undef LV_MEM_CUSTOM
#define LV_MEM_CUSTOM 1
#define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC   malloc
#define LV_MEM_CUSTOM_FREE    free
#define LV_MEM_CUSTOM_REALLOC realloc
#endif
