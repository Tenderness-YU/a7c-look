# ZV-E10 屏幕校色实现全解 + 对 A7C 的移植判断（2026-12-12 夜）

来源：`nolan2628/ZVE10-Plugin` · `src/zvp_color_cal.c`（48195 B）+ `include/zvp_color_cal.h`
本地存档：`build/up_color_cal_full.c` / `build/up_color_cal_full.h`

## 1. 它到底怎么改屏幕颜色（一句话）

**不碰硬件寄存器**。它把「3×3 矩阵 + 每通道 33 点 LUT」写进 DRAM 里**指定的槽位**，
再把一个 `dirty` 标志置 1；固件自己的 VPH 主循环发现标志后，把槽位数据搬进显示硬件。

```
写 SLOT0_LUT / SLOT0_MTX  →  写 DIRTY_SLOT=0  →  写 DIRTY_FLAG=1
                                                      ↓
                            固件 VPH: 0x63A5E118 → 0x63DCBECC 搬进硬件
```

这一步是整套方案里**最该照抄**的：绕过硬件寄存器，让固件自己下发。

## 2. ZV-E10 的地址表（全部 PA，物理地址）

| 名称 | PA | 宽度 | 说明 |
|---|---|---|---|
| SLOT0_LUT | `0x044C0EEC` | 256B | 3 通道 × 33 点 u16，通道步进 `0x50` |
| SLOT0_MTX | `0x044BE732` | 112B | MatrixA 在 `+0x2A`，9 × u16 |
| SLOT0_MTXA | `0x044BE75C` | 18B | = SLOT0_MTX + 0x2A |
| DIRTY_FLAG | `0x0441BB68` | u8 | 置 1 触发下发 |
| DIRTY_SLOT | `0x0441BB6C` | u32 | 下发哪一槽（用 0） |
| SRC_SEL | `0x0441FD50` | u32 | 当前 .data 源模板索引 0..15 |
| ACTIVE_SLOT | `0x0441FD54` | u32 | 当前激活槽 0..4 |
| CALIB_EN | `0x04522F80` | u8 | 校准总开关 |
| SUB_EN | `0x0452287C` | u8 | LUT/Matrix 子开关 |
| MTXA_OVR | `0x04522BC2` | u8 | MatrixA 覆盖开关 |
| 16 组源模板 | 见 `s_vph_src_pairs[]` | 16 对 | 每对 (mtx_pa, lut_pa)，mtx 步进 `0x70` |

## 3. 数据格式

**LUT**：每通道 33 个 `u16`，值域 `0..2047`（11 bit）；通道 0/1/2 依次位于 `+0x00 / +0x50 / +0xA0`。
**矩阵**：9 个 `u16`，11 bit **有符号**，单位 1.0 = `512`（Q2.9）。
按硬件转置布局写入：`mtx_hw[c * 3 + r]`。

## 4. 算法（可直接照搬）

参数 8 个，范围 ±30：`GAMMA / CONTRAST / SAT / TEMP / TINT / GAIN_R / GAIN_G / GAIN_B`

**LUT**
```
gamma_exp  = 2 ^ (-gamma * 0.015)
contrast_k = contrast * 0.035

for i in 0..32:
    u = i / 32
    x = sample(base_lut[ch], u)                 # 线性插值取原厂曲线
    y = x ^ gamma_exp
    y += contrast_k * 4*y*(1-y)*(y-0.5)         # 围绕 0.5 的平滑 S 曲线
    out = clamp(round(y * 2047), 0, 2047)
```

**矩阵**
```
w_r = gainR*(1 + temp*0.011 + tint*0.004)
w_g = gainG*(1          - tint*0.010)
w_b = gainB*(1 - temp*0.011 + tint*0.004)       # 下限 0.25
按 Rec.601 亮度归一（0.299/0.587/0.114）压住整体亮度漂移

sat_term = (1-sat)*Y_w[c] + (r==c ? sat : 0)     # sat = 1 + SAT*0.025
user[r][c] = w[r] * sat_term

out = user × monitor_gamut × orig(base 矩阵)     # 三级相乘
量化到 Q2.9 后按 [c*3+r] 写入
```

**预设（6 组，参数向量）**

| 名称 | gamma | contrast | sat | temp | tint |
|---|---|---|---|---|---|
| 自定义 | 0 | 0 | 0 | 0 | 0 |
| D65 标准中性 | 6 | 2 | 0 | 2 | 0 |
| 苹果 P3 倾向 | 10 | 3 | 5 | 4 | 4 |
| 清晰冷白监看 | -8 | 0 | 4 | 6 | 2 |
| 户外高反差 | 2 | 0 | 6 | 12 | 5 |
| 低饱和灰度向 | 0 | 0 | -14 | 2 | 0 |

## 5. 平台抽象：移植只需换 4 个地址

源码把物理读写抽成 `zvp_color_cal_platform_ops_t { phys_read, phys_write }`。
所以**换机型只需要**：

1. 提供 `phys_read/phys_write`（ZV-E10 上是 `/dev/mem` 直读直写）
2. 替换 §2 里的 SLOT0_LUT / SLOT0_MTX / DIRTY_FLAG / DIRTY_SLOT 四个 PA
3. 可选：替换「源模板读取」（读原厂 base 曲线用，`read_hw_payload_at`）

算法、预设、量化、触发全都不用改。

## 6. 我们这边的进展（A7C / FW 2.03）

### 6.1 好消息：本地 dump 就是本机固件

```
a7c-port/dump/libObj.so  (21285392 B)  == /usr/lib/libObj.so
映射关系：VA = 文件偏移 + 0x05D00000
验证：MenuTouchFull 钩子原始字节 2de9f04788b04ff0 在文件 0x618040
      0x618040 + 0x5D00000 = 0x06318040  ← 正好是它的钩子地址
```

（此前我判断"dump 不是同版本"是错的：运行时该处已被 mlv2 打补丁，所以和文件字节不同。）

### 6.2 坏消息：A7C 的结构特征和 ZV-E10 不同

离线扫过（全部只读文件，零风险）：

| 特征 | 结果 |
|---|---|
| 3 通道 × 33 点 LUT（通道步进 0x50） | **0 命中** |
| 16 组模板表（mtx 步进 0x70，stride 8） | **0 命中** |
| Q2.9 单位矩阵（512,0,0,0,512,0,0,0,512） | 仅 1 处且落在代码段（巧合） |
| 硬件寄存器 0xF3445300 / 0xF3445400 | **不在 libObj 里** |
| 单调斜坡（放宽条件） | 68 处，但周边结构不是 LUT |

结论：**A7C 的显示管线结构与 ZV-E10 不同**（或至少 `libObj.so` 里没有那套槽位表；
硬件寄存器地址不在 libObj，说明真正的下发在**别的库或内核模块**里）。

### 6.3 下一步该查哪里（按收益排序）

1. **找 0xF3445300 的持有者**：`libObj` 没有 → 大概率在 `libvph*.so` / `libdisplay*.so` / 内核模块。
   在相机上 `grep -l` 一遍 `/usr/lib/*.so` 的字符串/常量即可定位（只读文件，零风险）。
2. **找同款结构**：拿到那个库后，用同一套特征（33 点斜坡 + 0x50 步进、Q2.9 九宫格）再扫，
   命中率会高得多——因为槽位一定在**下发者**附近。
3. **受控上机验证**：地址有了以后，只读 66 字节确认斜坡 → 再做"原样回写 + 置 dirty"，
   屏幕无变化即通路正确 → 最后才写真正参数。

### 6.4 事故教训（务必遵守）

```
/dev/mem 盲扫          → 复位
/proc/<pid>/maps       → 挂住
/proc/<pid>/mem 连续读 → 主进程挂死复位
进程内（payload）读自己 → 安全，但一次重启只能做一个只读探针
```

## 7. 现在能不能做

- **能**：继续离线查"谁持有 0xF3445300"，这步不碰相机
- **不能**：在没有 A7C 槽位地址之前，别上机写任何显示内存
- 上游 `waisiwei17` 的 `ScreenCal.mod` 是 **ILCE-7C FW 2.00** 的二进制，与本机 FW 2.03 钩子字节不符，
  **并装/重定位这条路已判死**，不要再投入

## 8. 关键转折：A7C 有原生的「面板色彩」API（不用物理地址）

在固件里（`a7c-port/dump/*.so`，已确认与本机一致）查到：

### 8.1 导出符号（libBizFw.so，有符号表）

```
OBJAVBBCBASECLASS::VdfCh::setPanelColor(const VDF::VDF_PRM_DISP_SET_PANEL_COLOR&)   @ 0x379ED  228B
OBJAVBBCBASECLASS::VdfCh::getPanelColor(VDF::VDF_PRM_DISP_GET_PANEL_COLOR_COMP&)   @ 0x37AD1  236B
OBJAVBBCBASECLASS::VdfCh::setPanelBrightness(...)                                  @ 0x37819  232B
（同族还有 setPanelZoom / setPeaking / setGridLine / setLineOut / setYUVLayout ...）
```

反汇编可见其模式：**组装一条 VDF 消息（msg id 形态如 `movw r3,#0x109`）+ 字段 + 调
`DataflowInfraCh::sndRcvAsyncDataflowMsg`**，即标准的「发命令给显示管线」通道。

### 8.2 参数与日志（libObj.so）

```
[ObjDisplay]L_PRM_VDF_PANEL_COLOR          （面板色参数，带 old/new 打印）
[ObjDisplay]PARAMID_PANEL_COLOR Err!! / Over Range!!   （有范围校验）
[ObjDisplay]PRM_APP_PANEL_COLOR
[ObjRenderer]State_StartMonitorLut[T] / SequenceAppSetMonitorLutCmd BeginExecCommand
[ObjRenderer]MSGID_...  （另有 MSGID_SET_COLOR_CORRECT_CMD / SET_COLOR_MODE_CMD 等）
```

即 A7C 内部本来就有「设监看 LUT」的序列命令（`SequenceAppSetMonitorLutCmd`）
和「面板色」参数（`L_PRM_VDF_PANEL_COLOR`）。

### 8.3 为什么这是正路

| | 物理地址路线（ZV-E10 式） | 原生 API 路线（本机） |
|---|---|---|
| 需要 | 找到 4 个未知 PA | 只需函数地址 + 结构体布局 |
| 找地址 | 要扫内存 → **已两次把机器干崩** | 不需要碰内存 |
| 结构 | 与 ZV-E10 不同（已证） | 由符号+反汇编可直接读 |
| 风险 | 写错地址 = 花屏/复位 | 参数越界会被固件自己拒绝（有范围校验） |

## 9. 下一步（不需要上机冒险）

1. **反汇编 `setPanelColor` @0x379ED**：看它校验哪些字段、范围常量是多少 → 反推
   `VDF_PRM_DISP_SET_PANEL_COLOR` 的字段语义（色温？RGB 增益？gamma？）
2. **找 `setPanelColor` 的调用者**（原生菜单里改「显示屏色彩」的地方）→ 看结构体怎么填、
   值域怎么映射（这一步能直接抄出可用参数）
3. **在 payload 里用 dlsym 解析该符号**（payload 的 dlsym 已验证可用：
   它成功解析过 `CmnPanelCommonPattern`）→ 菜单第 4 页写参数文件，payload 调用 API
4. 全程不碰物理地址、不扫内存

> 注：`VdfCh` 实例的获取方式待查（大概率经 `GlobalAccessor` 或 `ObjAvbbcCmn`，
> 与 `getPrintLevel` 同族用法）。

## 10. setPanelColor 拆解结果（libBizFw 0x379ED，228 B）

```c
int VdfCh::setPanelColor(this, const VDF_PRM_DISP_SET_PANEL_COLOR &in)
{
    VDF_PRM_DISP_SET_PANEL_COLOR msg;      // 本地构造
    msg.hdr = { 0x2001, 0x104, 12, 1 };    // +0,+2,+4,+6（第四字段 12 = 消息体长度）
    msg.u8_8 = in.u8_8;                    // 只读结构体这两个字节
    msg.u8_9 = in.u8_9;
    allocOsalId(...);
    DataflowInfraCh::sndAsyncDataflowMsg(this+4, &msg, 12, ...);
}
```

**结论**：
- 消息只有 **12 字节**，载荷就是两个 u8 —— 所以这是「面板色（色温/色调一类的枚举）」，**不是** 3×3 矩阵 + 33 点 LUT 那套。
- `libBizFw.so` 里**没有** LUT / Gamma 相关的显示 API（只有 setPanelColor / getPanelColor / setEffectColorbar）。
- libObj 里的两个调用点（`ObjDisplay` 命令处理内，0xDE0020 / 0xDE681C）传的是**硬编码 `(3, 7)`**；
  `viewUnified2.so`（菜单库）**没有**调用者 → 原生菜单不是走这条设色。

### 10.1 这意味着什么

| 想要的能力 | 现有 API 能否做到 |
|---|---|
| 中和屏幕偏黄/偏绿（轻微白平衡） | **可能可以**（如果那两个字节是色温/色调枚举） |
| 5 档风格化预设（苹果通透、人像微暖…） | **做不到**（那需要矩阵+LUT；A7C 没暴露这类 API） |
| 监看 LUT（Log→709） | 只找到内部 `SequenceAppSetMonitorLutCmd`（消息序列），未暴露成简单函数 |

### 10.2 下一步（要做"能调"的版本，需要一次上机试验）

1. `VdfCh` 构造器在 0x37321（40 B，参数是通道号 `ushort`，调用点用 `0x2A=42`）
2. 试验路径：payload 里 `dlsym` 拿 `VdfCh::VdfCh(ushort)` 与 `VdfCh::setPanelColor(...)` →
   自建实例（`this` 用 `--bss` 里一块 64B），传 `{u8_8, u8_9}` → 扫描 (0..15)×(0..15)
   看屏幕有没有变化。**固件自带 Over Range 校验，越界最多不生效**
3. 若有效 → 菜单第 4 页只做「色温/色调微调」这一件事（诚实：做不了 5 档风格预设）
4. 若无效 → 说明这两个字节不是颜色值，得回到 `ObjDisplay` 命令侧找真正的设置入口

### 10.3 已排除

- 物理地址路线（ZV-E10 式）：A7C 结构不同，且两次盲读把机器干崩
- 并装上游 `ScreenCal.mod`：ILCE-7C FW 2.00 二进制，与本机 FW 2.03 钩子字节不符

## 11. 结论：A7C FW 2.03 上「屏幕校色」不可达（2026-12-12 23:40 定案）

### 11.1 已经打通的（这部分是实打实的成果）

在 payload 里用 `dlsym` 拿到了 A7C 的两个原生接口，并且**调用成功**：

```
VdfCh::VdfCh(unsigned short ch)                                 @ libBizFw 0x37321
VdfCh::setPanelColor(const VDF_PRM_DISP_SET_PANEL_COLOR&)        @ libBizFw 0x379ED
VdfCh::getPanelColor(VDF_PRM_DISP_GET_PANEL_COLOR_COMP&)         @ libBizFw 0x37AD1
```

- 自建 `VdfCh` 实例可行（ctor 填 vtable + 构造 `DataflowInfraCh(this+4, ch)`；ch 用 `0x29/0x2A`，固件只用这两个）
- `set` 返回 `rc=0`；`get` 也能同步读回

### 11.2 关键机制（闭环实测）

`set → get` 对照表（两个通道结果一致）：

```
写入 (0,0) → 读回 07,07      忽略
写入 (0,3) → 读回 07,07      忽略
写入 (3,0) → 读回 00,00      ✅ 接受
写入 (3,3) → 读回 03,03      ✅ 接受
写入 (3,7) → 读回 07,07      ✅ 接受
写入 (7,x) → 读回 07,07      忽略
```

**参数结构：`+8` = 参数类型（必须 = 3），`+9` = 值（0..7 有效，≥15 被丢）。**

### 11.3 但显示层没有反应

- 取景画面：值 0→7 扫描、0↔7 交替 4 轮（每档 5s）——**无任何色调/亮度变化**
- 回放画面：同样交替 12 次（60s）——**无变化**
- 菜单界面：未单独验证（意义不大）

即：**配置被接受了，但没有驱动显示面板的实际输出。**

### 11.4 三条路线全部走尽

| 路线 | 结果 |
|---|---|
| ZV-E10 物理地址（LUT 槽位 + dirty 标志） | A7C 的 DRAM 布局不同；`/dev/mem` 盲扫两次把机器干崩；三个 12-10 候选地址实测未映射 |
| 上游 α7C 二进制 `ScreenCal.mod` | 是 ILCE-7C **FW 2.00** 的产物；本机 FW 2.03 钩子字节不符（`tgl_err 2`）；重定位到 0x5A4C 仍失败 |
| 原生 `setPanelColor` API | **调用成功、配置被接受，但显示层无响应** |

### 11.5 结论与建议

**FW 2.03 上没有可用的屏幕校色接口。** 若将来还想做，只剩一条：

> 找到真正驱动显示面板的那条消息（候选：`0x1102 / 0x1103 / 0x1106` 这一族
> —— 在我们固件 `0x60E2F80` 附近能看到连发），用它需要的结构体布局（需继续反汇编）

属"还要一整轮以上"的工作量，且每一步都有崩机风险。建议优先级低于：
连拍每帧一声 → 静音拍摄刷新 → 对焦包围实拍验证。

### 11.6 本次留下的可复用能力

- `payload` 里 `dlsym` + 自建固件对象 + 调 `VdfCh` 方法 的完整样板（`sc_try` / `sc_sweep`）
- 文件驱动的参数通道（`/tmp/jiritsu/sc_set` = `a,b,ch`），改参数不用重编
- 反读校验（`/tmp/jiritsu/sc_table`），可用来判断任何固件写入是否被接受
