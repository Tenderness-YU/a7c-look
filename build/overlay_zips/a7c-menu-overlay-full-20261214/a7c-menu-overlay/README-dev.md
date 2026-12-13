# a7c-menu-overlay — A7C 一代 2.03 仿 A7C II 菜单叠层（第一批 R1+R2；第二批 R3+R4；第三批 R5+R6+R7）

> 目标：在 A7C 一代 2.03（BIONZ X）固件上以 mlv2 `.mod` 叠层实现 A7C II 式菜单
> （8 分类侧栏 + 数字子页签 + 48px 大条目 + 面包屑/页码 + 底部操作栏）与触控交互
> （整行直选 / 单击即入 / 侧栏点切 / 子页签点切 / 长列表滑动滚动）；
> 第二批新增 **R3 Fn 12 宫格**（标题联动/子页/变更返回条/BFS 命中）与
> **R4 我的菜单强化**（双栏选择器 54 页 / 选择位置排序 / 显示开关 / 双页签）。
> **仅借设计与自绘代码；A7C II 二进制/地址/资源一律不平移。**

## 目录结构

    a7c-menu-overlay/
    ├── src/                        # 叠层核心源（mod 与 QEMU harness 共用）
    │   ├── menu_types.h            # 数据类型 / 布局常量（48px 行等）
    │   ├── menu_data.h/.c          # 仿 A7C II 菜单树（566/567/300 号参照页条目按图转录）
    │   ├── menu_model.c            # 导航/选中状态机 + 触控命中测试（R2 核心）
    │   ├── overlay_render.c/.h     # 自绘渲染核（RGBA4444 出口，配色采样定标）
    │   ├── fn_grid.h/.c            # R3 Fn 12 宫格（标题联动/子页/变更返回条/BFS 逐键派发）
    │   ├── my_menu.h/.c            # R4 我的菜单（双栏选择器/选择位置/开关/双页签，freestanding）
    │   ├── glyph_data.h            # 预渲染位图字形（tools/gen_font.py 生成，勿手改）
    │   ├── host_preview.c          # 主机预览驱动（批1 12 景 + R3/R4 场景同 binary 驱动）
    │   ├── menu_overlay_mod.c      # mlv2 .mod 入口（SMOD v2 ABI + B40 键合成 + ui_mode 路由 R1/R3/R4）
    │   ├── menu_overlay_mod_render.c # .mod 呈现后端
    │   └── mod_support.c           # freestanding memcpy/memset/软除法
    ├── qemu-harness/               # QEMU 虚拟相机叠层 harness
    │   ├── overlay_agent.c         # guest agent（兼 init）：渲染+捕获协议+命令通道（含 fn_*/mm_* R3/R4 命令）
    │   ├── drive_overlay.py        # 主机驱动：QEMU/QMP pmemsave/RGBA4444 解码
    │   ├── run_overlay_qemu.sh     # 一键：构建 agent + 跑命令脚本
    │   ├── qemu_walkthrough.txt    # R1 五景 + R2 走查命令脚本
    │   └── qemu_walkthrough_r34.txt # R3 Fn 宫格 + R4 我的菜单 QEMU 场景脚本
    ├── tools/                      # gen_font.py / ppm2png.py / 采样脚本 / preview_r3.c / preview_r4.c /
    │                               # bench_r4*.c（R4 渲染基准与截断死循环回归探针）
    ├── work/                       # 只读底座引用（collect_refs.sh 收集）+ 断点/量测/辅助脚本
    ├── build.sh                    # 构建：host / agent / mod（三线共用 fn_grid/my_menu）
    ├── build/                      # 构建产物（含 MenuOverlay.mod）
    ├── docs/                       # 钩点-2.03.md / 几何对照说明.md / 几何对照-R3R4.md /
    │                               # 卡点-QEMU启动竞态.md / 报告-第一批-R1R2.md / 报告-第二批-R3R4.md /
    │                               # 走查表-R2.md / 走查表-R3.md / 走查表-R4.md
    └── evidence/                   # 截图、状态记录、冒烟 JSON、诊断日志
        ├── host-preview/           # 批1 宿主 12 景
        ├── host-preview-integ/     # 批2 集成：单 binary 三套 UI（12+6+7 景）
        ├── host-preview-r3/        # R3 宿主走查（12 格 + 场景）
        ├── host-preview-r4/        # R4 宿主走查 + perf.txt 真实测量
        ├── qemu-r1r2/ qemu-r2supp/ # 批1 QEMU 证据
        ├── qemu-r1r2-regression/   # 批2 回归：批1 原版走查重跑（21/21 断言 PASS）
        ├── qemu-r3r4/              # 批2 QEMU 证据（终跑 33 对 r3q-*/r4-w* + 初跑 13 对，全 fingerprint_ok）
        ├── qemu-r3supp/            # R3 补测（B10 冷却拒发 / Fn 关闭拒发 闭环）
        └── host-preview-regression/ # 批1 12 景宿主回归（states.log 逐字节相同）

## 构建

依赖（均已在开发环境就位）：

* WSL gcc（host 预览）；`~/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1` 交叉工具链（agent/mod）；
* Windows 侧 Python + Pillow（gen_font / ppm2png / 颜色采样）；
* 底座源：`work/collect_refs.sh` 从 a7c-adaptkit/tmp-mining 收集
  （tinthien7918 sony-a7c-lut-and-menu = mlv2/MenuA7C2/MenuTouchFull 源、
  huannanfeng a7c-203-look-kit、waisiwei17 sony-a7c-open-plugin、chanhf v156）。

    bash work/collect_refs.sh                      # 一次性：收集只读底座
    python3 tools/gen_font.py src                  # Windows 侧：字形预渲染（已生成）
    bash build.sh host                             # 主机预览器
    bash build.sh agent                            # QEMU guest agent（ARM 静态）
    bash build.sh mod                              # mlv2 SMOD v2 .mod

`.mod` 产物：`build/mod/MenuOverlay.mod`（SMOD v2，`pack_smod.py` 打包并校验 FNV；
状态/工作缓冲走 `.text.ovdata` 可写段——menu_a7c2 `.text.zdata` 同款范式，loader RWX 映射）。

## 挂载方式（真机口径，实机验收为后续批次）

mlv2 四件套链（mlv2_guard + mlv2.req + core.bin + `MenuOverlay.mod`）承载，2.03 落点：
shim cave `0x0400E800`；菜单钩点 set_root `0x16AA0BC0` / refresh `0x16AA0FF8` /
open_item `0x16AA15BC`。触控派发与键合成地址见 `docs/钩点-2.03.md`。
**本批仅交付可构建 mod 与接线代码；上机安装/实机验收按主代理后续批次派发。**

## 验证步骤

1. **冒烟（环境回归门）**：`wsl -e bash -lc "bash /root/a7c-qemu/devloop/run_via_hub.sh <label>"`
   末行 JSON `ok=true` 且 tests 全过。注意 a7c-qemu 内核存在启动期 proc 初始化
   时序竞态（BogoMIPS/宿主负载敏感），偶发 panic 属环境已知抖动，重试即可
   （详见 docs/卡点-QEMU启动竞态.md）。
2. **QEMU 叠层截图 + 交互走查**：
   `bash qemu-harness/run_overlay_qemu.sh evidence/qemu-r1r2 qemu-harness/qemu_walkthrough.txt`（R1/R2）
   `bash qemu-harness/run_overlay_qemu.sh evidence/qemu-r3r4 qemu-harness/qemu_walkthrough_r34.txt`（R3/R4）
   `bash qemu-harness/run_overlay_qemu.sh evidence/qemu-r567 qemu-harness/qemu_walkthrough_r567.txt 6`（R5/R6/R7）
   产出 PNG（每帧附 OVL_STATE 状态 JSON + FNV 指纹核验）。
3. **主机对照预览**：`./build/host/host_preview <输出目录>`（批1 12 景 + R3 6 景 + R4 7 景 +
   R5 5 景 + R6 5 景 + R7 5 景同 binary；集成证据 evidence/host-preview-integ/）。
4. **全量 tests（批次1 回归 + R3/R4 状态断言 + 补测 + 冒烟聚合）**：
   `python3 work/check_ovl_states.py all evidence/qemu-r1r2-regression evidence/qemu-r3r4` →
   `python3 work/assemble_tests.py evidence/qemu-r1r2-regression evidence/qemu-r3r4 evidence/qemu-r3supp <smoke_diff.json> work/batch2-tests-final.json`
   末行/末字段 `"ok": true`（终局实测 96/96，见 docs/报告-第二批-R3R4.md §5.5）。

## 边界（非目标/留后续批次）

参数值修改画面（ENTER 派发到原厂路径但不验修改态）、对焦类 UI；**R5 观感链 / R7 快门链为
「实机待验」**（档位观感与 write(0x7E5D) 真实切档、快门触发 API 侦察+10s×3 小样）；
R6 格式化框本轮只读观察不动。上机安装/实机验收（R3 偏移现算复核、键码逐键验证、
mm_node 实机地址表、原厂设置存储钩子、R5/R6/R7 实机清单=走查表各 §实机待验 + work/r7-device-verify.md）
留后续批次。未验证语义（页码 n/m、行高口径、R3 键码不确定性、R7 预计时间公式两口径等）
见 `docs/报告-第一批-R1R2.md` §6、`docs/报告-第二批-R3R4.md` §6、`docs/报告-第三批-R5R6R7.md` §6。
