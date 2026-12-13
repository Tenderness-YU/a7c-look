/* menu_overlay_mod_render.c — .mod 侧呈现后端（R1 骨架渲染接入 mlv2 载荷）
 *
 * 与 QEMU harness 共用渲染核 overlay_render.c（自绘，几何/配色同一口径）。
 * 呈现目标：真机为 UI surface（libObj Layer 位图或 RGBA4444 帧缓冲）；
 * 本批为构建期产物，surface 基址在实机接线阶段经 RLC1/扫描获得后传入。
 */
#include <stdint.h>
#include "menu_types.h"

void ov_render(unsigned char *rgb, const menu_state_t *s);

/* 将当前叠层状态绘制到给定 surface（RGBA4444 640x480 目标先经 RGB888 中转）。
 * 说明：RGB888 工作缓冲在 .text.ovdata（SMOD 可写数据段，loader RWX 映射）；
 * 呈现/翻页由部署层负责（silverrrr 20ms present 金丝雀口径，关闭交还原厂）。 */
void ov_mod_present(void *surface, const menu_state_t *s)
{
    if (!surface || !s) return;
    ov_render((unsigned char *)surface, s);
}
