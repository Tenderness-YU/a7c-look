# FL拟合-PP参数草案 — FL/FL2/FL3 观感拟合 PP 参数路线说明（R5，不验观感）

> 工程根 `<根>` = `C:\Users\周珏\Documents\kimi\workspace\a7c-menu-overlay\`
> 机器可读草案：`docs\FL拟合-PP参数草案.conf`（本文件的结构化镜像；两文件必须同步改）。
> 状态：**草案占位 / 未拟合 / 实机待验**。本批只出参数文件草案，不验观感（任务书边界）。
> 出处：`a7c-menu-gap-analysis.md` §四 R5（KB-04 ⑬ 双路线）、`docs\对表-创意外观档位.md` §4
> （机制链与 write(0x7E5D) 语义）、`work\a7c-203-look-kit\`（look-kit 实机链/README/CHANGELOG）。

## 0. 一句话结论

FL 系（FL/FL2/FL3）观感拟合走 **KB-04 ⑬ 双路线**：
**(a) PP 参数拟合**（LiroSeq 参数 326–334 + 1D gamma 341，零新增钩点）——本批出**参数结构与
占位值**；**(b) 405 点 LUT 拟合**（zvc 管线）——依赖 zvc kmod，round14 insmod USB 掉线未定论，
**不阻塞**（只记录）。拟合本身（donor ARW 离线）与观感验收均留实机/后续批次。

## 1. 双路线对照

| 项 | (a) PP 参数拟合（本草案路线） | (b) 405 点 LUT 拟合（记录） |
|---|---|---|
| 参数载体 | LiroSeq 参数 ID 326–334（每档 9 个）+ 1D gamma ID 341 | zvc 槽位包 2048B：3×3 矩阵 + 8 系数 + gamma96 + grid405（5×9×9 残差） |
| 钩点 | **零新增钩点**（KB-04 ⑬ 口径） | zvc 管线（zvc_fl4_203.ko + FD_LOAD/FD_APPLY） |
| 依赖 | PP 参数写入通道（API 细节不确定，见 §4） | **zvc kmod 必需**；round14 insmod USB 掉线未定论（不阻塞，实机待验） |
| 拟合数据 | donor ARW 离线拟合（纯离线，不上机） | 同左（donor ARW 离线） |
| 本批产出 | `docs/FL拟合-PP参数草案.conf`（结构+占位） | 无（仅本表记录） |
| 观感验收 | **实机待验** | **实机待验** |

## 2. 参数结构（路线 a）

* **每档 9 个 LiroSeq 参数**：ID `326,327,328,329,330,331,332,333,334`。
  各 ID 的语义映射（黑电平/对比度/黑伽马/拐点/饱和度/色彩模式/色彩相位/清晰度 等索尼 PP
  惯例推测）**不确定**——KB-04-17项适配资产映射.md 原文不在本工作区，禁止按猜测硬编语义；
  `.conf` 中以 `p326..p334` 中性占位（0）承载，实机/lead 核对 KB-04 原文后补语义列。
* **1D gamma 曲线**：ID `341`。**点数不确定**：候选 96（zvc `gamma96` 10-bit 0..1023 口径，
  edwardvon/a7c_custom_lut 四站点表「10-bit gamma96 与 405 节点网格约定」）或 PP 标准点数；
  `.conf` 记 `gamma_points = UNKNOWN`，占位曲线=`identity`（透传）。点数确定前不生成曲线值。
* **强度/6 轴调整字**（与 LOOK 档 apply 同通道的压缩字）：
  `contrast+9 | (sat+9)<<5 | (hl+9)<<10 | (sh+9)<<15 | fade<<20 | strength10<<24`，
  strength10=1..10（10=100%）——这是 **FD_APPLY 的 r1**，与 LiroSeq 326–334 是不同参数层
  （前者=LOOK 6 轴调整，后者=PP 拟合参数），勿混用。

## 3. 取值方法论（donor ARW 离线拟合流程——方法，不在本批执行）

1. **donor 采集（实机小样，后续批次）**：同一机位/同一场景/同一白平衡下，
   用 A7C II 拍 FL/FL2/FL3 三档 + 用 A7C 1.0（donor）拍中性基准（如 ST/RAW）。
   拔 USB 铁律：插 USB 时相机进服务模式实时取景挂起，看色必须拔线；
   看色冷启动 30–60s 勿按 MENU（部署脚本写盘窗口）。
2. **离线拟合（纯电脑，不碰机）**：以 donor ARW 为输入、A7C II FL 档出图为目标，
   在 PP 参数空间（LiroSeq 326–334 + gamma341）最小化色彩误差（如色卡 ΔE2000 均值
   + 灰阶 gamma L2），输出每档 9 参数 + gamma 曲线；记录 donor 文件哈希/算法/误差。
3. **写入验证（实机待验）**：按 §4 通道写入，逐档对比 donor 目标图；
   **禁止**在拟合完成前把任何占位值写上机（`.conf` `fit_status` 保持
   `DRAFT_PLACEHOLDER_NOT_FITTED` 直到离线拟合输出落盘并复核）。
4. **观感验收（实机待验）**：S-Cinetone 级色彩管线属 XR 代（A7C II）**不硬仿**——
   FL/FL2/FL3 观感只能 **LUT/PP 近似**，验收标准为「接近」而非「一致」（gap-analysis §E7）。

## 4. 参数写入通道语义

### 4.1 已验证（挖掘记录三源互证）：LOOK 档 apply 通道 `write(0x7E5D)`

```
svc/write: r0 = 0x7E5D (FD_APPLY，命令字/控制码，非内存地址)
           r1 = 压缩调整字（值，非指针）= contrast+9 | (sat+9)<<5 | (hl+9)<<10
                | (sh+9)<<15 | fade<<20 | strength10<<24
           r2 = 槽号 1 起始（0 = 关闭）；包内 slot_idx 0 起始——混用=档位整体错位一位
返回:      成功 0；越界/非法 -EINVAL；缺 zvc kmod 时 EBADF（fail-closed 不改档）
通道族:    FD_SEL 0x7E57 / FD_MASK 0x7E58 / FD_STAT 0x7E59 / FD_ADJ 0x7E5A /
           FD_TONE 0x7E5B / FD_LOAD 0x7E5C（每槽 2048B 装载）/ FD_APPLY 0x7E5D /
           FD_CATALOG 0x7E5E（0x100 COMMIT / 0x101 ABORT / 0x102 MATCH）
出处:      a7c-look-picker docs/01-architecture.md、AI-BRIEF.md；a7c-look src/lut_load.c；
           a7c_custom_lut src/fl4_kmod/dyn_look.h；look-kit README（「通过 write(0x7E5D) 调模块」）
```

### 4.2 不确定（显式标注）：LiroSeq 326–334 / gamma 341 的写入 API

路线 (a) 的「零新增钩点」主张出自 KB-04 ⑬（gap-analysis 转述）；**KB-04 原文不在本工作区**，
参数 ID→写入函数/地址的映射**不确定**，实机接线前必须核对 KB-04-17项适配资产映射.md §⑬。
`.conf` 的 `write_channel` 字段已双记（LiroSeq-PP-write=uncertain / look-apply=write(0x7E5D)）。

## 5. 机制链与缺口（文档化；与 docs/对表-创意外观档位.md §4 同源）

* 2.03 实机已跑通方案（look-kit）：postMouseRelease 钩子 `0x69D551C`（4B `fff742ff`→
  `79f35a da`）+ cave `0x754E9D4`（688B 载荷）+ `write(0x7E5D)` 切 LOOK。
  本工程集成缝= `look_entry_apply_slot()` 桩（一次一发 + B10 300ms 冷却 + fail-closed，
  QEMU/宿主只记账）。
* **zvc kmod 缺口（不阻塞）**：`zvc_fl4_203.ko`（14,252 B）insmod 链 round14 曾 USB 掉线
  **未定论**；look-kit 四道闸/熔断兜底。路线 (b) 因此不展开；路线 (a) 不依赖 kmod。
* **S-Cinetone**：XR 代色彩管线不硬仿；观感仅 LUT/PP 近似（§3.4）。

## 6. 不确定项清单（本文件）

| # | 项 | 状态 |
|---|---|---|
| 1 | LiroSeq ID 326–334 各参数语义映射 | **不确定**（KB-04 原文不在工作区）；不硬编 |
| 2 | gamma341 点数（96 或标准点数） | **不确定**；`.conf` 记 UNKNOWN，占位=identity |
| 3 | LiroSeq/gamma341 写入 API | **不确定**（见 §4.2） |
| 4 | 全部参数值 | **草案占位/未拟合/实机待验**（0/identity），非拟合结果 |
| 5 | 路线 (b) 405 点 LUT | 未启动；zvc kmod 缺口未定论——不阻塞 |
| 6 | FL/FL2/FL3 观感 | **实机待验**（LUT/PP 近似；S-Cinetone 不硬仿） |

## 7. 红线自查

* 未验观感、未伪造拟合结果（全部占位显式标注）；未连真机；未跑 QEMU/devloop；
* 未改共享文件/底座四仓；A7C II 二进制/地址/图形资源零平移；
* 每个数字/常量均有出处（gap-analysis/18档对照/挖掘记录/KB-04 转述），无出处者标注不确定。
