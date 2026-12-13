/* overlay_render.h — 叠层自绘渲染接口 */
#ifndef OVERLAY_RENDER_H
#define OVERLAY_RENDER_H

#include "menu_types.h"

/* 将当前状态渲染到 RGB888 缓冲（640*480*3，行优先）。
 * 目标格式：QEMU 捕获链为 RGBA4444，预览 PPM 为 RGB888；两者在出口转换。 */
void ov_render(unsigned char *rgb, const menu_state_t *s);

/* RGB888 -> RGBA4444 小端字（捕获协议用） */
void ov_rgb888_to_rgba4444(const unsigned char *rgb, unsigned char *out4444);

#endif
