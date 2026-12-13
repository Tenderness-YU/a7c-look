# a7c-menu-overlay — A7C 一代 2.03 仿 A7C II 菜单叠层（社区发布包）

> **一句话**：在 Sony A7C 一代 2.03 固件（BIONZ X）上，以 mlv2 `.mod` 叠层自绘复刻 A7C II 菜单体系
> 与触控交互——用 BIONZ X 模拟 BIONZ XR 的菜单形态（8 分类侧栏 + 数字子页签 + 48px 大条目 +
> 面包屑/页码 + 底部操作栏 + Fn 宫格 + 我的菜单 + 创意外观 + 确认框触控 + 间隔拍摄）。
>
> **One-liner (EN)**: A community mlv2 `.mod` overlay that recreates the Sony A7C II menu system
> on A7C (1st gen) firmware 2.03 (BIONZ X) — self-drawn UI, no A7C II binaries/addresses/assets copied.

**阅读对象**：具备 BIONZ/mlv2 基础知识、未参与本项目的社区开发者。
**红线**：只借设计与自绘代码；A7C II 二进制/地址/图形资源一律不平移。

## 1. 功能清单（R1–R7）

| 项 | 内容 | 状态 |
|---|---|---|
| **R1 骨架** | 8 分类侧栏 + 数字子页签 + 48px 大条目列表 + 面包屑/页码 + 底部操作栏 | QEMU 已验（r1-1..r1-5 五景，逐帧 FNV 指纹）；实机待验 |
| **R2 触控交互** | 整行直选 / 单击即入 / 侧栏点切 / 子页签点切 / 长列表滑动滚动 | QEMU 已验（r2-1..r2-7 全 ✅ + 下钻补测闭环）；实机触感待验 |
| **R3 Fn 宫格** | 2×6 大格 + 标题联动 + Fn 子页 + 变更/返回条 + 真实槽位 BFS 逐键派发 | QEMU 已验（12/12 逐格命中 + B10 冷却/Fn 关闭拒发守卫闭环）；实机键码待验 |
| **R4 我的菜单** | 双栏选择器 54 页 + 选择位置排序 + 显示开关 + 双页签 | QEMU 已验（12 帧全流程 + 54 页性能实测 min/avg/max=13/19/25ms）；实机地址表待验 |
| **R5 创意外观入口** | 菜单 / Fn 宫格双入口 → LOOK 档位浮层（18 槽对表）+ FL 拟合参数草案 | QEMU 已验（5 帧 + 18/18 槽宿主走查）；档位观感实机待验 |
| **R6 确认框触控** | 确认弹窗自绘 + 点确定→ENTER / 点取消→MENU（确认语义零改写） | QEMU 已验（5 帧）；按钮走原厂分发实机待验；格式化框只读观察不动 |
| **R7 间隔拍摄** | 功能页 + 选项弹层 + 调度状态机桩 + 预计时间联动 | QEMU 已验（6 帧 + 调度单测 33/33）；快门链实机待验 |

> **EN summary**: All seven feature sets (R1–R7) are verified in the chocotan/a7c-qemu 2.03
> environment with per-frame FNV fingerprints. Hardware-dependent parts — tactile feel, real
> look grading via `write(0x7E5D)`, the R7 shutter chain, and device address tables — remain
> **device-pending** and are listed in the walkthrough docs.

## 2. 构建与验证

**环境依赖**：

* WSL gcc（host 线）；`armv7-eabihf--glibc--stable-2020.08-1` 交叉工具链（agent/mod 线，
  build.sh 默认路径 `~/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1`，可改脚本内变量）；
* Python 3（mod 线 SMOD 打包 `pack_smod.py`）；
* QEMU 验证环境：**chocotan/a7c-qemu**（QEMU 11.1 TCG + Sony 3.0.27 内核，`-M a7c`，2.03）。

```bash
bash build.sh host    # 主机预览器 → build/host/host_preview
bash build.sh agent   # QEMU guest 叠层 agent（ARM 静态，兼 init）
bash build.sh mod     # mlv2 SMOD v2 → build/mod/MenuOverlay.mod
```

* **host_preview 宿主机预览**：`mkdir -p <输出目录> && ./build/host/host_preview <输出目录>`
  （输出目录需预先存在），输出批1 12 景 +
  R3/R4/R5/R6/R7 场景帧（PPM + PNG），同一 binary 驱动六套 UI。
* **QEMU 验证口径（两层）**：
  1. 冒烟环境门：`wsl -e bash -lc "bash /root/a7c-qemu/devloop/run_via_hub.sh <label>"`，
     末行 JSON **`ok=true`**（main/menu/back/menu-reopened 四帧对照基线）；
  2. 叠层截图 + 交互走查：`bash qemu-harness/run_overlay_qemu.sh <输出目录> <走查脚本>`，
     走查脚本 = `qemu_walkthrough.txt`（R1/R2）、`qemu_walkthrough_r34.txt`（R3/R4）、
     `qemu_walkthrough_r567.txt 6`（R5/R6/R7）；每帧附 OVL_STATE 状态 JSON + FNV 指纹核验。
* **QEMU 启动竞态卡点（必读）**：Sony 3.0.27 内核 `kernel_init` 阶段 proc 初始化存在时序竞态
  （BogoMIPS>1550 高概率 panic，proc_register NULL 解引用）——**处置 = 6 个占核 burners 限速 +
  重试**，重试口径可持续通过。详见 `docs/卡点-QEMU启动竞态.md`。
* **mod 线依赖底座打包器**：`work/sony-a7c-lut-and-menu/fw202_src/mlv2/pack_smod.py` 与
  `mod_v2.ld`。发布包不含 `work/`，请自行从 tinthien7918/sony-a7c-lut-and-menu 仓取
  `fw202_src/mlv2/` 放回该路径（或改 build.sh 的 PACK/MODLD 变量指向）。

> **EN summary**: `bash build.sh host|agent|mod` (WSL gcc + armv7-eabihf cross toolchain);
> `host_preview` for offline renders; QEMU verification = `devloop/run_via_hub.sh` smoke gate
> (`ok=true`) + `qemu-harness/` walkthroughs with per-frame OVL_STATE/FNV. The boot race is
> environmental: throttle with burners and retry.

## 3. 上机安装（RAM 优先阶梯）与实机安全

铁律（与 `deploy/task-a7c-camera-acceptance-brief.md` 同口径）：

1. **测试期只走 RAM 注入**：deploy203 USB 现场注入（loader + .mod 进相机 RAM），断电即还原，
   零固件风险；
2. **稳定后才上 SD 卡**：同一 `.mod` + loader 拷 SD 卡，开机自动加载；拔卡即还原；
3. **禁止刷固件**：菜单叠层不需要写机身 flash；任何「刷机/固件写入」提案一律拒绝。

实机安全须知：

* **拔 USB 铁律**：注入/验证完成后先拔 USB 再操作相机；
* **看色冷启动 30–60 秒勿按 MENU**：冷启动看色阶段按 MENU 有异常风险；
* 任何阶段失败 → 拔 USB、断电重启；RAM 注入态下相机与原厂完全一致（断电还原）。
  SD 卡阶段失败 → 拔卡重启。

> **EN summary**: RAM-first install ladder — deploy203 USB RAM injection for testing, SD-card
> loading once stable, **never flash firmware**. Safety: unplug USB after injection; do not
> press MENU during the 30–60 s cold-start colour phase; on any failure, power-cycle.

## 4. 当前状态与边界

**状态**：三批 QEMU 全绿——冒烟 `ok=true`（run_via_hub 末行 JSON）、逐帧 FNV 指纹
`fingerprint_ok=true`；批1 回归 21/21 断言 PASS、全量 tests 96/96、R7 调度单测 33/33。
**未连实机**：实机安装/验收为后续批次。

**实机验收清单**：各 `docs/走查表-R*.md` 的「实机待验」节（R5 §7 拔 USB 铁律/冷启动口径、
R6 确认框可见性判据现算、R7 快门小样 10s×3 张与观察点）。

**已知口径差（如实列出，勿重复排查）**：

1. **页码 n/m 语义**：叠层取「光标屏 n / 本分类总屏 m」，参照页 OCR 无法定谳，留实机核对；
2. **行高**：任务书 48px vs 参照实测 53–55px（R3 按实测 58/56px、R4 按实测 53px 定标）；
3. **ENTER 修改态**：ENTER 派发原厂值修改路径但不验参数修改态（QEMU 环境未交付该画面）；
4. **R5 观感链**：档位观感 / 强度画面差 / `write(0x7E5D)` 真实切档 = 实机待验；
5. **R7 快门链**：快门触发 API 2.03 未定位（侦察不过即砍），只交设计 + 桩 + 实机验证脚本；
6. 其余：Sony 字体缺失个别全角字形；R3 键码 LEFT/UP/DOWN 仅命名表验证；QEMU 为叠层状态机
   直驱（tap=坐标命中），物理键节奏属实机。

**风险**：变砖风险自负——详见 `LICENSE-NOTES.md`。

> **EN summary**: Three QEMU batches all green (smoke `ok=true`, per-frame fingerprints);
> no camera hardware touched yet. Device acceptance checklists live in the walkthrough docs;
> known deltas (page-number semantics, row height, ENTER edit state, R5 look chain, R7 shutter
> chain) are documented openly. Brick risk is yours — see LICENSE-NOTES.md.

## 5. 目录说明

```
a7c-menu-overlay/
├── src/            叠层核心源（R1–R7 模块 + host_preview + mlv2 .mod 入口，全部 .h/.c）
├── qemu-harness/   QEMU 虚拟相机 harness（guest agent、主机驱动、走查脚本）
├── tools/          字形生成 gen_font.py / ppm2png.py / 采样脚本 / 预览与基准工具
├── docs/           18 份文档（19 个文件，FL拟合含 .md/.conf 双文件，见下）
├── build.sh        构建入口：host / agent / mod
├── build/          构建产物（发布包不含，可自行构建）
├── evidence/       过程证据截图（发布包不含；代表性截图见文档包 samples/）
└── work/           只读底座引用与中间脚本（发布包不含）
```

**docs/ 文档索引**：

* 批次报告：`docs/报告-第一批-R1R2.md`、`docs/报告-第二批-R3R4.md`、`docs/报告-第三批-R5R6R7.md`
* 走查表：`docs/走查表-R2.md`、`docs/走查表-R3.md`、`docs/走查表-R4.md`、`docs/走查表-R5.md`、
  `docs/走查表-R6.md`、`docs/走查表-R7.md`
* 几何对照：`docs/几何对照说明.md`、`docs/几何对照-R3R4.md`、`docs/几何对照-R5R6R7.md`
* 钩点 / 卡点：`docs/钩点-2.03.md`、`docs/卡点-QEMU启动竞态.md`
* R5 专项：`docs/对表-创意外观档位.md`、`docs/FL拟合-PP参数草案.md`、`docs/FL拟合-PP参数草案.conf`
* R6 专项：`docs/观察-格式化确认框.md`
* R7 专项：`docs/设计-R7间隔拍摄机制.md`

文档包另含 `samples/`（8 张代表性 QEMU/宿主截图，640×480）与 `LICENSE-NOTES.md`。

**挂载口径（2.03 落点）**：mlv2 四件套（mlv2_guard + mlv2.req + core.bin + `MenuOverlay.mod`）；
shim cave `0x0400E800`，set_root `0x16AA0BC0` / refresh `0x16AA0FF8` / open_item `0x16AA15BC`，
触控派发与键合成地址见 `docs/钩点-2.03.md`。

## 6. 致谢（底座社区项目）

设计/思路**只读引用**（无代码平移）：

* **chanhf/sony-a7c-menu-touch-2.03** — 2.03 触控/钩点基础
* **huannanfeng/a7c-203-look-kit** — 创意外观档位数据
* **tinthien7918 MenuA7C2** — mlv2 叠层与菜单思路
* **waisiwei17 MenuTouchFull** — 触控菜单交互思路
* **bionz-x-research** — BIONZ 平台研究

QEMU 验证环境：**chocotan/a7c-qemu**（MIT）。一并感谢 A7C 社区所有逆向与研究者。
各项目版权归原作者所有，使用请遵循其各自许可证（见 `LICENSE-NOTES.md`）。
