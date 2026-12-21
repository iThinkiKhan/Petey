// LVGL heap in PSRAM (CONFIG_LV_USE_CUSTOM_MALLOC).
//
// 2026-11-15: the wasteland UI and Bunker Arcade create several hundred LVGL
// objects. With the C library allocator every one of them (< 16 KB each) landed
// in internal SRAM, which left no DMA-capable memory for the I2S audio buffers
// and the board aborted at boot. LVGL objects, styles and draw tasks live in the
// 32 MB PSRAM instead; internal SRAM stays free for DMA, Wi-Fi and task stacks.
//
// 2026-11-16: PSRAM is slow for the objects LVGL walks on every frame. Two
// narrow exceptions keep those in internal SRAM, and only while at least
// 128 KB of it stays free:
//   - "hot": everything allocated while Petey's rig is being built;
//   - "small": after startup, short-lived blocks up to 320 bytes (draw tasks
//     and their descriptors, which are created and freed on every redraw).
// A block that is resized stays in the kind of memory it already lives in.
#include "lvgl.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"

#if LV_USE_STDLIB_MALLOC == LV_STDLIB_CUSTOM
#define PETEY_LV_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

#define PETEY_INTERNAL_FLOOR (128 * 1024)
static bool s_hot, s_small;
void petey_lv_hot_alloc(bool on) {s_hot = on;}
void petey_lv_small_alloc(bool on) {s_small = on;}
static bool internal_has_room(void) {return heap_caps_get_free_size(MALLOC_CAP_INTERNAL) > PETEY_INTERNAL_FLOOR;}

void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes) {(void)mem;(void)bytes;return NULL;}
void lv_mem_remove_pool(lv_mem_pool_t pool) {(void)pool;}

void *lv_malloc_core(size_t size) {
    if (((s_hot && size <= 2048) || (s_small && size <= 320)) && internal_has_room()) {
        void *fast = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (fast) return fast;
    }
    void *p = heap_caps_malloc(size, PETEY_LV_CAPS);
    return p ? p : heap_caps_malloc(size, MALLOC_CAP_8BIT);
}
void *lv_realloc_core(void *p, size_t new_size) {
    if (p && esp_ptr_internal(p) && new_size <= 4096 && internal_has_room()) {
        void *fast = heap_caps_realloc(p, new_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (fast) return fast;
    }
    void *q = heap_caps_realloc(p, new_size, PETEY_LV_CAPS);
    return q ? q : heap_caps_realloc(p, new_size, MALLOC_CAP_8BIT);
}
void lv_free_core(void *p) {heap_caps_free(p);}
void lv_mem_monitor_core(lv_mem_monitor_t *mon) {
    multi_heap_info_t info;
    heap_caps_get_info(&info, PETEY_LV_CAPS);
    mon->total_size = info.total_free_bytes + info.total_allocated_bytes;
    mon->free_size = info.total_free_bytes;
    mon->free_biggest_size = info.largest_free_block;
    mon->used_cnt = info.allocated_blocks;
    mon->free_cnt = info.free_blocks;
    mon->used_pct = mon->total_size ? (uint8_t)(100 - (100ULL * info.total_free_bytes) / mon->total_size) : 0;
    mon->frag_pct = 0;
}
lv_result_t lv_mem_test_core(void) {return heap_caps_check_integrity(PETEY_LV_CAPS, false) ? LV_RESULT_OK : LV_RESULT_INVALID;}
#endif
