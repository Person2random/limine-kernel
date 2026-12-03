#include <stdint.h>
#include <stdint.h>
#ifndef GRAPHICS_H
#define GRAPHICS_H
#include <stdbool.h>
void graphics_init(void);
bool graphics_virtio_gpu_init(void);
void put_pixel(uint32_t x, uint32_t y, uint32_t color);
void graphics_fill_rect(uint32_t x, uint32_t y, uint32_t rect_width,
                        uint32_t rect_height, uint32_t color);
void graphics_blit(const uint32_t *pixels, uint32_t source_width,
                   uint32_t source_height);
void graphics_fpscounter_set_enabled(bool enabled);
bool graphics_fpscounter_is_enabled(void);
void graphics_fpscounter_present(void);
uint32_t graphics_get_pixel(uint32_t x, uint32_t y);
void graphics_cursor_show(uint32_t x, uint32_t y);
void graphics_cursor_hide(void);
void terminal_scroll(void);
extern uint64_t width;
extern uint64_t height;
#endif
