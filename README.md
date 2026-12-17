> # 最新（2026-12-15）：SD-Boot 融合版安装 → 见 **`docs/AI安装指南.md`**
>
> 现在的成品方案是「**机身引导（社区 v0.5.0 FW2.03 boot_shell 6 件 + preload）+ SD 卡 FAT32 上放 mod 决定加载谁**」，
> 冷启动自动生效（取电池重启也在）。菜单是我们的 `MenuA7C2_sfx4.mod`（「A7C II 菜单」，含 插件/对焦包围/超采 三页），
> 滤镜用 `LookPicker.mod`（68,796 `e7c3de34…`，双击机身 FN 呼出浮层，自带 18 档 + 我们的浮层位置），快门音用社区 `ShutterSound.mod` + 隐藏的 `SfxCore.mod`（同步内核），屏幕校色用 v2.2.3（2.03 适配，16516 `10b4d215`）。
> 交付集当前 **18 件**（mods 7 / SOUNDS 5 / ZVC 2 / a7c_boot 4），详见 `artifacts/sd/MANIFEST.sha256`。
>
> **AI 安装请直接按 `docs/AI安装指南.md` 执行**（含校验点、故障表、给 AI 的硬规矩）。
> 本文以下内容为 2026-12-09 的旧方案（九宫格 + payload + RAM 注入），已被 SD-Boot 取代，仅留作参考。

## （旧）当前版本（2026-12-09）

| 功能 | 状态 |
|---|---|
| 九宫格菜单（3×3，长按 MENU 呼出） | 可用 |
| 　└ 底行「上一页/下一页/关闭」扁条、九格统一配色 | 可用 |
| 对焦包围（15 张起，参数可调、改完同步主菜单、重启保留） | 可用 |
| 18 档内置 LUT + 滤镜名左对齐 | 可用 |
| 浮层微调（对比度/饱和度/高光/阴影/褪色/强度，每档独立保存） | 可用 |
| SD 卡热导入 LUT（`/A7Cmod/A7CLUT/*.bin`） | 可用 |
| 自定义快门声（最多 8 个 `.BIN`） | 可用 |

### 安装

```bash
python tools/install.py            # 三步：菜单 → LUT → 浮层
python tools/install.py --step lut # 只重装某一步
```

安装后：**长按 MENU 约 1 秒**呼出九宫格；再点「LOOK」格进入滤镜浮层。
浮层是纯内存的，**每次开机都要重新注入**（点一次「LOOK」格即可）。

### 已知限制

- **每次开机后要用工具重新部署一次菜单**：开机自启（`kpath`）创建的那个实例能跑心跳，
  但长按 MENU 呼不出（`toggle` 后立即死）。用 `tools/a7c_menu_deploy.py` 装一次即正常。
- 一个进程最多注册 2 个菜单图层 → **改菜单后必须拔电池重启**，不能连续装多版
- 重启后浮层消失（纯 RAM），需重新运行 `--step overlay` 并点一次「LOOK」
- 安装时若卡住超过 30 秒：**拔插一次 USB 线**再重跑，不要反复重试
- 相机需处于 **USB 大容量存储 (MSC)** 模式，不是「电脑遥控」

### 开发硬约束（踩过的坑，改代码前必读）

1. **menusfx 里不能用变量除法/取模**（`/` `%`）
   载荷是 `-nostdlib` 静态链接，编译器会调 `__aeabi_uidivmod`，而该助手没被链接进来
   → 调用即整机复位。菜单「音效 → 下一页」曾必崩，根因就是 `% cur_pages()`。改加减法即可。
2. **不能对已存在的 Panel/Label 调 `setSize`**
   引擎不支持后期改尺寸，调用就崩。需要不同尺寸就**预建多个**，按需切换（子菜单 4 行/5 行背景板即如此）。
3. **ADF 帧头只能用 `mode=0`**（`0x00~0x08`）
   `mode=1` 的 `0x10` 会让相机音频通道崩（选完声音翻页就重启）。`tools/wav2adf.py` 已强制。
4. **注入音频时只写文件本身长度**，不要补零到 `w[7]`——`w[7]` 不是真实缓冲容量，多写会踩坏相邻内存。
5. **同一开机周期内**：菜单 1 次、LUT 1 次、浮层 1 次。反复注入会把图层/hot bank 预算耗尽并导致整机复位。
6. **清场 shell 脚本绝不能删 `out.txt`**——那是命令自己写返回值的地方，删掉会导致 90 秒超时（部署曾因此 196 秒）。

# A7C LOOK — 索尼 ILCE-7C 自定义滤镜与快门声

本项目为试验项目 最终成果如何不做保证 因精力时间有限 后续更新无法保证 安装后果自行承担

SD滤镜存放位置  路径为/A7Cmod/A7CLUT/
快门声存放位置  路径为/A7Cmod/A7Csound/

### SD 卡文件要求（重要）

**快门声** `A7Cmod/A7Csound/`

| 项 | 要求 |
|---|---|
| 扩展名 | `.BIN`（大小写不敏感） |
| 文件名 | 纯英文数字，**≤ 27 字符**（中文可能识别不到） |
| 数量 | **最多 8 个**，多的直接忽略、不提示 |
| 单个大小 | **≤ 32768 字节**（超了会被静默截断，声音变噪音） |
| 内容格式 | **ADF**（相机音频引擎格式，**不是 WAV/MP3**） |
| 顺序 | 按目录遍历顺序，**不是文件名排序** |

> ADF 转 BIN **不需要转换**——扩展名只是外壳，内容就是 ADF 原始字节。
> 把手上的 `.adf` 直接改名为 `.BIN` 即可。

**自制快门声**（WAV → ADF）：

```bash
python tools/wav2adf.py 输入.wav out/NAME.BIN --max-ms 1050
```

输出 24000 Hz 单声道、32 字节帧、64 字节对齐、≤32768 字节，可直接放进 SD 卡。
`--max-ms` 默认 1050（约 26560 字节），可调到 1300 左右但别超 32768。

**LUT** `A7Cmod/A7CLUT/`

| 项 | 要求 |
|---|---|
| 扩展名 | `.bin` |
| 数量 | **最多 18 档**（`LUT_MAX`） |
| 内容格式 | `ZVLOOK01` 包（每档 2204 字节，尾部 CRC32） |

> 两个目录的**盘符都会自适应**（B/A/C/D 逐个试），插卡顺序不同也能找到。

在索尼 A7C（ILCE-7C，固件 2.03）上实现的**自定义 LUT 滤镜**与**快门声音效**，全部运行在内存中，不修改固件、不写入持久化分区。

## 组成

| 模块 | 作用 |
|---|---|
| LOOK 滤镜浮层 | 18 档内置 + SD 导入、六项微调（每档独立保存） 路径为/A7Cmod/A7CLUT/|
| 音效菜单 | 第 2 行「LOOK滤镜」入口，同时接管快门声 路径为/A7Cmod/A7Csound/|
| LUT 灌入器 | 独立 ELF，走内核模块的 FD 接口 |
| 原生菜单触控（实验性） | 点行选中并进入、点页签切换、左右滑翻页、二级菜单点行选中确认 |

| 模块            | 产物           | 作用                                     |
| ------------- | ------------ | -------------------------------------- |
| **LOOK 滤镜浮层** | `look.so`    | 三页签界面：滤镜选择（18 档内置 + SD 导入）、六项微调、SD 卡导入 |
| **音效菜单**      | `menusfx.so` | 音效菜单第 2 行「LOOK滤镜」入口，同时提供自定义快门声         |
| **LUT 灌入器**   | `lut_load`   | 独立静态 ELF，把 `.bin` 滤镜包写入内核模块            |

## 编译

需要 [zig](https://ziglang.org/)（或任何能产 `arm-linux-gnueabihf` 的交叉编译器）：

```sh
# 默认用 PATH 里的 zig；不在 PATH 就指定
export CC="/path/to/zig cc"

sh build/build_look.sh        # → build/look.so
sh build/build_menusfx.sh     # → build/menusfx.so
sh build/build_lut_load.sh    # → build/lut_load
```

**浮点 ABI 不能混**：

- `look.so` 和 `lut_load` 是 **hard-float**（`0x5000400`）
- `menusfx.so` 是 **soft-float**（`0x5000200`）

两个 `.so` 是独立加载的，所以可以不同；但各自编译参数不能改，改了会得到 ABI 不匹配的产物，加载即崩。

## 安装

**最简单的方式：把 [`INSTALL.md`](INSTALL.md) 整段交给 AI Agent**，它会检查环境、执行安装、验证结果。

手动安装（三步）：

```sh
pip install pyusb libusb-package

python tools/verify.py            # 先确认固件是 2.03
python tools/install.py           # 一键装完三步
python tools/verify.py            # 验证
```

装完：长按 MENU 约 1 秒 → 音效菜单 → 第 2 行「LOOK滤镜」。「微调」页面中的六项数值可点击整行的左右位置进行加减 

卸载：`python tools/rollback.py --hard`（彻底恢复要拔电池，因为内核模块是 `[permanent]` 的）。

### 原生菜单触控（实验性，默认不装）

> ⚠️ **这一项不在默认安装里，属于实验功能。** 已知限制：**LOOK 浮层打开时，
> 触摸会透到背后仍然开着的原生菜单**（原生菜单没法在浮层打开时自动关闭，
> 必须手动再按一次 MENU）。日常拍摄建议不装；要用请自己承担风险。

```sh
python tools/touch.py --check    # 看状态
python tools/touch.py            # 安装（每次开机都要重做）
python tools/touch.py --remove   # 还原
```

装完按 MENU 打开原生菜单：点某一行 → 高亮跳过去**并自动进入**；
点顶部页签 → 切换；行区左右滑 → 本页签内翻页。

原理：载荷写进 `im.elf` 代码段空白区，挂两个钩点（`postMouseMove` 入口用
`b.w`，释放路径内部用 `bl`）。「进入」和「选选项」都是往 OSAL 输入队列投递
键码（ENTER `0x1AC` / UP `0x003` / DOWN `0x030`），不是构造 C++ Event ——
后者内部要 `operator new`，而触摸钩子处在输入泵的持锁路径上，malloc 等锁
会触发看门狗重启。

完整实现细节、关键偏移、以及踩过的坑见 [`docs/触控实现.md`](docs/触控实现.md)。

## 仓库结构

```
payloads/     预编译产物（不用自己编）
  look.so           滤镜浮层
  menusfx.so        音效菜单 + 快门声
  lut_load          LUT 灌入器
  long.adf          内置快门音
  m7c_stub_k.so     注入用的 stub
  payload_kit.bin   注入载荷模板
  hook203.bin       hook 原始字节
kmod/         zvc_fl4_203.ko（已打 127 补丁）
luts/         builtin18.bin（18 档滤镜包）
deps/         USB 通信依赖（含 Sony-PMCA-RE，MIT）
tools/        安装/验证/卸载脚本
src/          全部源码
```

## LUT 包格式

（`ZVLOOK01`，每档 2204 字节，尾部 CRC32）：

```
magic[8] = "ZVLOOK01"
ver      = 2
count    = 档数
stride   = 2204
每档: name[32] id[32] flags grid_enabled matrix[9] coef[8] gamma96[96] grid1620[405]
```

## 技术要点

### 色彩管线

内核模块（`zvc_fl4`）的 `build_color()` 把滤镜参数与「原厂 ST」做插值：

```c
matrix[i] = eye[i] + ((look->matrix[i] - eye[i]) * blend + 512) >> 10;
neutral = i < 4 ? 0 : 128;          /* coef[0..3] 中性 0，coef[4..7] 中性 128 */
value = neutral + ((look->coef[i] - neutral) * blend + 512) >> 10;
```

**`coef[4..7]` 的中性值是 128，不是 0。** 填 0 会让色度整体归零，画面变灰度 —— 这是最容易踩的坑。

### 网格

`grid1620[405]` 是 405 个 `uint32`，每个打包 3 个 signed-7（掩码 `0x7F7F7F`），对应原生 `[3][5][9][9]` 共 1215 项，取值 −64～63。

内核侧每个网格 bank 只在 COMMIT 时分配一次（整包一次 `vmalloc`），**一个滤镜包消耗 1 次配额**，不是一档一次。

### SD 目录扫描

A7C 的 SD 卡只能通过 `Fsys_*` API 访问（没有 POSIX 挂载点）。签名由反汇编确认：

```c
int Fsys_FindFirst(const char *path, u32 attr_mask, void *findinfo);  /* findinfo 0x828 字节 */
int Fsys_FindNext(void *findinfo);
```

**三个必须记住的点**：

1. 第二参数是 `attr_mask`（**值**），不是输出句柄指针。传 `&dh` 会得到 `0x80003F02`。
2. `FindFirst` 内部已经 `memset(findinfo, 0, 0x828)`，所以循环里**绝不能再清零 findinfo** —— 清了会抹掉遍历状态，永远只列得出第一个文件。
3. 盘符不固定（`B:` 可能变成 `D:`），且拔插 SD 后 Fsys 有缓存，要再插拔一次才能看到新文件。

## 已知限制

- **catalog 只有 18 个槽位、只有一份**：内置 18 档和 SD 包不能并存，导入 SD 包会整体替换。
- **网格 bank 配额**：内核模块 `hot_grid_banks` 是累计计数器，用满后所有带网格的包都会被拒绝（`-28` → 浮层报 `-8`）。上电重新加载模块才会归零。
- **微调只有 6 项**：内核的 32 位调整字段（5/5/5/5/4/8）已排满，加不进锐度/清晰度。
- 所有改动都在内存中，**断电即恢复原状**。

## 什么时候会失效（重要）

全部改动都在内存里，而且菜单模块靠 `/tmp/jiritsu/libJit.so` 里的**桩**在 `dlopen` 时拉起来。
所以下面这些情况**都会让「长按 MENU 打不开菜单」**，这是设计边界，不是坏了：

| 情况 | 会不会失效 |
|---|---|
| **拔出电池 / 彻底断电** | ❌ 一定失效，内存全清 |
| **相机自己重启**（崩溃、低电量关机、看门狗） | ❌ 等于重新开机，内存全清 |
| **拨电源开关关机**（不拔电池） | ✅ 不失效。这是挂起到内存，`im.elf` 不重启 |
| **插 USB 跑工具**（`verify.py` / `report.py` 等） | ✅ 不影响已加载的菜单；浮层钩点也实测过、跑完仍在 |

**注意：拨电源开关关机 ≠ 断电。** 相机是挂起到内存（`/sys/power/state = mem warm`），
DRAM 一直带电，所以**拨开关关机、隔很久再开，注入的东西仍然在**（实机验证过）。
只有拔电池、或者相机自己重启过，才会丢 —— 判断方法：`cat /proc/uptime`，
真重启过这个数会归零（挂起不计时）。

### 换浮层库的铁律（今晚踩了三次）

图层 ID 是 `"A7C_LOOK_PICK_V2_" + LOOK_BUILD_TAG`。**每次重新编译都必须换 tag**，
否则新实例建图层时和还没退干净的旧实例撞同一个 ID，**注入完立刻崩**。

`build/build_look.sh` 现在默认用时间戳生成 tag（`TAG=$(date +%m%d%H%M)`），
所以正常编译就唯一了。手动指定：`TAG=abc123 CC="zig cc" sh build/build_look.sh`。

**恢复**：重跑一次安装即可，不用管相机状态：

```sh
python tools/install.py
```

想先确认是哪一环掉了：

```sh
python tools/verify.py     # 逐项体检
python tools/report.py     # 出问题时报这个，整段贴出来就能定位
```

它会单独报 `libJit 桩` 和 `菜单模块映射` 两项 —— 这两项任一为 ❌，长按 MENU 都不会出菜单。

## 许可

GPL-3.0-only。第三方组件与参考来源见 `docs/`。
