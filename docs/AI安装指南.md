# AI 安装指南（A7C · FW 2.03 · SD-Boot 融合版）

> 目标读者：**AI 助手 / 有手脚的执行者**。按本文顺序执行，每一步都有「校验点」，不通过就停下照「故障处理」走，**不要跳步、不要一次改多处**。
>
> 版本：2026-12-18（实机验证：ILCE-7C 一代 · FW 2.03 · `/version.txt` = `39119_08.2026013101`）

---

## 0. 成品是什么

一套「**机身引导 + SD 卡决定加载谁的插件**」的自启动方案：

```
/etc/ld.so.preload ──> /setting/a7c_boot/a7c_preload.so
        (im.elf 加载时) ──> a7c_bootd.elf ──> 挂 SD(FAT32) ──> insmod zvc_fl4.ko
                                                      └──> mlv2 注入 im.elf
                                                      └──> 把 SD:/mods/*.mod 载入
```

* **机身**（持久）：`/setting/a7c_boot/` 6 个文件 + `/etc/ld.so.preload` 一行
* **SD 卡**（FAT32，必须）：`a7c_boot/`4 + `mods/`7 + `ZVC/`2 + `SOUNDS/`5

### 机身上的 6 件（来自社区 v0.5.0 `payloads/boot_shell/`）

| 文件 | 大小 | 权限 |
|---|---|---|
| `a7c_preload.so` | 4876 | 755 |
| `a7c_bootd.elf` | 16528 | 755 |
| `mlv2_guard` | 13412 | 755 |
| `core.bin` | 13816 | 644 |
| `mlv2.req` | 1204 | 644 |
| `zvc_fl4.ko` | 14252 | 644 |

### 卡上的 18 件（`artifacts/sd/`，sha256 见 `artifacts/sd/MANIFEST.sha256`）

| 路径 | 说明 |
|---|---|
| `a7c_boot/{core.bin, mlv2.req, mlv2_guard, zvc_fl4.ko}` | 引导配套（bootd 从 SD 读） |
| `mods/MenuA7C2_sfx4.mod` | 遮罩 v21 **37,360 B** `bbbdd605…`（20261216 完整备份分支 + **删除联动加固**：原图“还在”不再立刻当翻页丢弃，每 250ms 复查最多 6s；每 0.5s 兜底巡检已记录的遮罩照片，DCIM 原图没了而 CROP/ 同名还在就删；文件名前缀不限 DSC） |
| `mods/LookPicker.mod` | **68,796 B** `e7c3de34…`（持久化+触摸修复+off 入口 + **双击 FN 呼出**：拍摄界面双击机身 Fn 键打开滤镜浮层（350ms 判定窗，不弹原生 Fn 菜单）；单击 Fn 仍走原生 Fn 菜单（延迟约 350ms 补发）；浮层可见时按一次 FN/MENU 关闭；左边缘右滑呼出暂留作备用） |
| `mods/AspectCrop.mod` | 24,336 B `aca8bb8d…`（v21 分支，与原一致，重写确保一致） |
| `mods/ScreenCal.mod` | 屏幕校色 **v2.2.3（2.03 适配）** 16516 B `10b4d215…`：预设 原厂默认/标准/柔和/通透自然/户外强光 + 亮度轴 |
| `mods/SfxCore.mod` | **6,160 B** `128ba896…`（probe1 + 32 字节帧对齐修复：`/setting/a7c_boot/sfxdef.bin` 允许 32 字节对齐，修复 1824B 等 32 帧音效冷启动回默认） |
| `mods/ShutterSound.mod` | **13,732 B** `5d1c7eac…`（原版中文面板） |
| `mods/MenuTouchFull.mod` | **MenuTouchPlus v22 + 守卫** 12,004 B `d6477d74…`（名「触控」；覆盖菜单可见时 `/tmp_bt/mlv2/a7c2_vis` 存在 → 触控 mod 不介入） |
| `ZVC/a7c_extra_11.bin` | 社区扩展滤镜 |
| `ZVC/ours18.bin` | 我们的 18 档包（v1 格式，共 18 档：FL/FL2/FL3/IN/PT/富士6/GR2/徕卡M9/柯达3/CineStill） |
| `SOUNDS/ours_shutter.bin` | 用户的快门音（Sony SDS ADPCM，8768 B） |
| `SOUNDS/SHUTTER1.BIN` | 用户给的社区快门音原文件（26560 B，原样放入） |
| `SOUNDS/bingbingbin.bin` | v7 包音效（7488 B） |
| `SOUNDS/zagou.bin` | v7 包音效（21696 B） |
| `SOUNDS/zyjh.bin` | v7 包音效（21120 B） |

> ⚠️ `MenuTouchFull.mod` 只放**我们这版**（12,004 B `d6477d74`，名「触控」，flags `0x0C`）：官方 MenuTouchPlus v22（11,940 `34f2c452`，名 `Menu Touch Full+`）+ 64 B `a7c2_vis` 守卫 cave（45 处 BSS 常量 +0x40，`code_size 0x2BF8`）。**别放**：① 官方 v22 原版（无守卫 → 覆盖菜单可见时触控 mod 仍按原生 49px 行几何算行并补发 ENTER，和覆盖菜单 52+60·row 冲突 → 点一次触发两次/跳下一行）；② 英文名 `Menu Touch Full+` 的版本（行序里插到第 2 位，把屏幕校色挤到第 3 行，`A7C2_SC_ROW=2` 失配 → 单击屏幕校色闪过浮层又回到新菜单）；③ 旧标准 v3.5.4 11,568 `26050e55`（无相册翻页/弹层空白返回补丁）。
> ⚠️ `LookPicker.mod` 的 SMOD 头 **`off` 入口不能是 0**：必须与 `on` 同指 `lp_life`（函数开头就是 `if (!on) …`；67,540 `c649cee7` 版为 `0x6041`，68,796 双击 FN 版为 `0x6315`）。loader 的 toggle 在 off=0 时**直接跳过** off 回调（只摘 EventManager::push 钩子、标 disabled），于是菜单把「滤镜」拨到 OFF 时 `lp_life(0)` 根本不跑（浮层/ticker 不销毁、滤镜槽不回原厂、状态停在半开）→ **死机**。12-16 12:02 的持久化版 `61a59ae8` 就漏了 `--off lp_life`（头里 off=0）；`c649cee7` 只改了头部 4 字节（off 0→0x6041），其余未动。以后重编 LookPicker 时 pack_smod 必须带 `--on lp_life --off lp_life`（源码现在仓库 `fw202_src/mods/look_picker/`，构建脚本 `tools/build_lookpicker.py`）。
> ⚠️ **不要**放 `Hires.mod` / `HiresHD.mod`：超采已并入我们菜单的「超采」页，不再用原生 mod 行。
> 社区原版 mod 集（`MenuTouchFull`+`ShutterSound`+…）备份在 `backups/sd_theirs_20261215/`，可整组换。

---

## 1. 前置条件（缺一不可）

| 条件 | 怎么确认 |
|---|---|
| 相机 **ILCE-7C 一代**、屏幕 Ver **2.03** | `cat /version.txt` == `39119_08.2026013101`（**不要**只看内部版本号推断） |
| Windows + Python 3 | 工具里用 `ctypes`/`msvcrt`（`fmt_fat32.py` 要管理员） |
| 读卡器 | 只在电脑上动卡；相机运行中**禁止拔卡** |
| USB 数据线 | 需能连上 `tools/a7c_compat.py` 的 jiritsu 通道（见 §2.1） |
| **SD 卡是 FAT32** | 相机自己格式化是 exFAT ≠ 可用（见 §3） |

### 1.1 校验社区原始包（装之前）

我们**原样使用**社区 v0.5.0 FW2.03 的引导件（`payloads/boot_shell/`）与 `core.bin/mlv2.*`、ScreenCal、ShutterSound——校验身份：

* ZIP `A7C-v0.5.0-FW2.03-Runtime-SC001-Candidate.zip` sha256 = `c8ba804939e3f3f129a6076841d3126a780c734020ee249b747ee8a17f12ab42`
* 包内 `MANIFEST.sha256` 16/16 通过
* `ScreenCal.mod` sha256 = `10b4d215dedf90362465209c235ea340232414af098925ae5339d4c0e4b2c3a1`（v2.2.3/2.03 适配，hook `0x065A18B2` 与旧版一致；旧 SC-001 版 `a0ba0775…` 在 `backups/sd_before_screencal_v223/`）
* `LookPicker.mod` 现用 sha256 = `e7c3de3405c85737…`（68,796；持久化+触摸修复 + **双击 FN 呼出**，SMOD 头 on=off=`0x6315`=lp_life；旧 67,540 `c649cee7` 在 `backups/sd_before_lp_fndbl/`；旧的 67,540 `61a59ae8` 缺 off 入口，在 `backups/sd_before_lp_off_fix/`；旧的 66,884 `2ac742db` 在 `backups/sd_before_lp_persist_touchfix/`；改前源码在 `backups/lp_src_before_fndbl_20261217/look_picker.c`）
* `MenuTouchFull.mod` 现用 sha256 = `d6477d74bc3cca79…`（12,004；MenuTouchPlus v22 + `a7c2_vis` 守卫，名「触控」；官方 v22 原版 11,940 `34f2c452`，旧标准 v3.5.4 11,568 `26050e55`）
* `MenuA7C2_sfx4.mod` 现用 sha256 = `bbbdd605f2712c74…`（37,360；`out/menu_v21_source.c` 编译，v21 + 删除联动加固；旧 36,704 `ae2c12b9` 在 `backups/sd_before_menu_delretry/`，对应源码 `out/menu_v21_source_ae2c12b9.c`）
* 引导件内版本串 = `39119_08.2026013101`（与机身一致）

> 来源：https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter （`artifacts/SHA256SUMS.txt`）

### 1.2 USB 工具链（a7c_compat，位于 `deps/`）

`a7c_compat` 是**模块**不是脚本：`deps/a7c_compat.py`（依赖 `deps/Sony-PMCA-RE-master/`、`deps/cam.py`、`deps/jiritsu_lib.py`、`deps/payload/libJit_exec.so`，都在库里）。

冒烟测试：

    python -c "import sys; sys.path.insert(0,'deps'); import a7c_compat; cam=a7c_compat.install(); print(cam.sh('cat /version.txt'))"

应输出 `(0, '39119_08.2026013101')`（可能带尾部换行）。

* 我们的脚本（`tools/install_sd_boot.py` / `tools/prepare_sd.py`）内部已把 `deps/` 加进 `sys.path`，直接 `python tools/install_sd_boot.py status` 即可。
* `cam.sh(cmd)` 跑相机 shell；`cam.C().read_file(path)` 读文件：**只限 `/tmp/jiritsu` 前缀、单次 ≤32KB（正好 32768 会失败，用 16384 分片）**。
* 写入方式：`cam.C().write_file('/tmp/jiritsu/xx', data)` → `sh('cp /tmp/jiritsu/xx <目标>; chmod ...')`。

### 1.3 若通道连不上（新机器从零准备）

1. `pip install pyusb libusb-package`（Python 3）
2. 相机开机到拍摄界面，USB 连接模式设为 **大容量存储 (MSC)**（不是「电脑遥控」）
3. Windows 用 **Zadig** 给相机的批量接口装 libusb/WinUSB 驱动（换 USB 口 / 重装系统后要重做）
4. 再跑 §1.2 的冒烟测试；连不上时先拔插 USB 线，等 30 秒重试，**不要反复刷**
5. 连续两次脚本调用之间等几秒；若报 `连接失败: … USB 模式不对：0x0D29 = 未知模式` —— 这是上一会话刚释放 USB 的瞬时状态（**不是**驱动错），等 5 秒重试或拔插一次 USB 线即可（实测可恢复）

---

## 2. 机身安装（6 件 + preload）

```bash
python tools/install_sd_boot.py status     # 先看：version / 现有 bootdir / preload / zvc 模块数
python tools/install_sd_boot.py install    # 校验版本 → 写 6 件 → 逐件回读 → 写 preload → 清 boot.guard
```

**校验点**：输出里 6 个文件都 `OK`、`preload` 回读等于 `/setting/a7c_boot/a7c_preload.so`，末尾打印 "done"。

手工等价（不想用脚本时）：
```
mkdir -p /setting/a7c_boot
# 逐个上传到 /tmp/jiritsu/xx 后：cp xx /setting/a7c_boot/<name>; chmod 755|644 <name>
# /etc/ld.so.preload 内容为一行： /setting/a7c_boot/a7c_preload.so
# 最后 rm -f /setting/a7c_boot/boot.guard /setting/a7c_boot/disable
```

---

## 3. SD 卡准备（**必须是 FAT32**）

### 3.1 先把卡格成 FAT32（>32GB 卡 Windows 图形界面格不了）

```bash
python tools/fmt_fat32.py H:        # 清理生成 BPB/FSInfo/双 FAT（32KB 簇）。会清空卡！
python tools/prepare_sd.py H: --verify   # 可选：写前查看
```

> 实测 59.6 GB 卡可格成 FAT32 并工作（`TOT=124977152 FATSz=15253 clusters=1952290`）。
> **不要**用 `Format-Volume`（本环境被安全策略拦；且系统不支持 >32GB FAT32）。

### 3.2 写文件（18 件）

```bash
python tools/prepare_sd.py H:              # 复制 artifacts/sd/* → H:，逐件 sha256 对比
```

写后**务必**：`Write-VolumeCache`/安全弹出（Windows 资源管理器"弹出"），**不要在写完立刻热拔**。

### 3.3 （可选）换回社区原版 mod 集

把 `backups/sd_theirs_20261215/` 的 5 个文件（`MenuTouchFull/LookPicker(社区版)/ScreenCal/ShutterSound/AspectCrop`）拷到卡 `mods/`，删掉我们的 `MenuA7C2_sfx4.mod/LookPicker.mod`（我们的）即可。

---

## 4. 冷启动（顺序不能错）

1. **关机**（用电源开关；等关机完成）
2. **拔掉 USB 线**
3. **取电池，等 30 秒**（清 RAM 残余）
4. **SD 卡插回相机**
5. 装电池开机 → **等 20–30 秒** 再按 MENU（早了看不到 Mods）

> 蓝牙：setup 由 `im.elf` 触发，**不强制**开蓝牙；但官方口径是“开机前确认蓝牙开着”，保险起见开着也行。

---

## 5. 验收清单（能连 USB 时逐项跑）

连上后检查（用 `cam.sh`）：

```bash
cat /proc/uptime                       # 应 20s+（确认是冷启动后）
grep -c '^zvc' /proc/modules           # = 1
ls /tmp_bt/mods/*.mod                  # 7 个：AspectCrop LookPicker MenuA7C2 MenuTouchFull ScreenCal SfxCore ShutterSound
ls /tmp_bt/mods/*.log                  # 至少有 look_picker.log / mod_loader.log
cp /tmp_bt/mlv2/a7c_boot.log /tmp/jiritsu/_bl && cat /tmp/jiritsu/_bl | tail
```

**`/tmp_bt/mlv2/a7c_boot.log` 必须看到**：
```
GUARD_ARMED strike=1
ZVC_INSMOD rc=0
MLV2_RESULT=0 changed=1
A7C_BOOT_OK mode=plan_a_plus staged=28432
```

`/tmp_bt/mods/mod_loader.log` 应有 `mod_on …`（≥5 行）——**如果只有 1-2 个 mod_on，说明加载中途出事，记档继续查**。

**屏幕验收（按顺序，任一步异常即停）**：

| 步骤 | 预期 |
|---|---|
| 第 7 页页签 | `[1] 插件` `[2] 对焦包围` `[3] 超采`（**没有**快门音页） |
| `[1] 插件` 行序 | 显示 6 行：`1 A7C II 菜单 / 2 屏幕校色 / 3 快门音效 / 4 滤镜 / 5 触控 / 6 遮罩选项`；第 7 个 `SfxCore.mod`（～快门音效）被 rows 夹 6 隐藏、不可点 |
| 点 `屏幕校色` | 直接进面板、**不闪回**；退出正常 |
| 点 `遮罩选项`、`滤镜` | 进面板正常；滤镜 18 档为我们那套（FL/FL2/FL3/IN/PT/富士/GR/徕卡/柯达/CineStill） |
| `[2] 对焦包围` | `张数/步进/间隔/倒计时/开始/返回` 6 行可调 |
| `[3] 超采` | `超采 4K (ON/OFF)` `1080 超采 (ON/OFF)` `返回`；可选中可切 |
| 快门音效（社区页） | 能选 `ours_shutter` / `SHUTTER1`，按快门有声 |

---

## 6. 已知限制 / 设计说明（不要当成 bug 乱改）

1. **插件行序 = 按“名称字节序”排序**（不是加载序！）。
   - 例：现在 6 个：`A7C II 菜单`(0x41) → `屏幕校色`(0xE5…) → `快门音效`(0xE5…) → `滤镜`(0xE6…) → `触控`(0xE8…) → `遮罩选项`(0xE9…)。
   - 我们的菜单里 `A7C2_SC_ROW` 是「屏幕校色」的行号（当前=2）。**任何 mod 改名都会改变行序**，改名后必须重算并重编菜单。
2. **快门音效冷启动恢复**：`ShutterSound.mod` 只把档位放内存，真正持久化靠 `SfxCore` 在 `sync_sha()` 把 SHA 内容写到机内 `/setting/a7c_boot/sfxdef.bin`；开机 `apply_default()` 再填回未屏蔽的电子快门行（机械 SHA 仍保持原厂，原版面板才能扫描）。注意 `sfxdef.bin` 长度只需 **32 字节帧对齐**（例如 1824B=57×32），不能按 64 字节校验，否则会被拒并回退原厂默认（已修，见 `128ba896…`）。
3. **`/tmp_bt` 是 tmpfs**；`/tmp`、`/setting`、`/etc` 是 vfat 持久分区（重启不清）。
4. （已修正）最初曾误把 `MenuTouchFull` 移走（“抢菜单”的担心是错的）→ 导致原生菜单触控/FN 触控丢失。已补回 `MenuTouchFull_auto`（名「触控」），它与 `MenuA7C2` 在旧可用版里共存过，实测正常。
5. **`/tmp/jiritsu` 是我们的 USB 命令通道**（`cam.sh` 靠它）。**不要整体删它**；清理只管里面我们的暂存文件。
6. **超采补丁直接写 `/dev/mem`**（数据从老 `hires.c/hireshd.c` 搬来）：`超采 4K` 只改码率位点；`1080 超采` 改 4:2:2/10bit 位点（更激进）。**不确定别乱点**。
7. 固件自带 `静音拍摄` 等设置是**存在相机设置里**的（`/setting/Backup.bin`）。如果冷启动后设置回退：先查 SD 是否脏（§7），信过“重建卡后即恢复”的经验。

---

## 7. 故障处理（按现象查）

| 现象 | 原因 | 解法 |
|---|---|---|
| 没有 Mods / 日志 `NO_SD_CARD` 或 `ABORT_SD_A7C_OFF` | 卡不是 FAT32、没插好、或有 `A7C_OFF` 文件 | 确认 FAT32（§3）、重插、删卡根 `A7C_OFF`（若存在） |
| 日志 `TRIPPED_BOOT_GUARD` / `GUARD_ARMED` 后不再尝试 | 失败过 3 次，guard 锁死 | `rm /setting/a7c_boot/boot.guard`（install 脚本会清） |
| **插卡开机卡死/任何操作无效**，只能拔电池；再开日志 `NO_SD_CARD` | **SD FAT 被弄脏**（相机运行中拔卡/断电导致） | 卡插读卡器 → 备份 → `python tools/prepare_sd.py H: --format` → 弹卡再试 |
| 冷启动后某个设置“自己变回去” | 多半还是卡脏导致设置没写盘 | 同上：重建卡；再不行先卸载引导壳（§8）排除 |
| 冷启动后偶发重启/`mod_loader.log` 只有 1-2 个 `mod_on` | 加载中途异常/卡不稳 | 重建卡；仍复现就逐个移走 mod（二分） |
| 屏幕校色/遮罩单击闪回 | `A7C2_SC_ROW` 与当前行序不符 | 按 §6.1 改常量、重编 `build/build_menu_a7c2_sfx.sh` → `artifacts/MenuA7C2_sfx4.mod` 写卡 |
| 4K/1080 超采行“点了没反应/不见了” | 老问题：原生 mod 行超出 6 行上限 | 已改：超采进我们菜单页；**不要**再放 `Hires/HiresHD.mod` |
| 插件页**第 6 行触摸点不开、按键可以** | 菜单触摸处理里残留 `if (r == 5u) { vpg=1; return; }` 把第 6 行当“返回”吃掉 | **已修**（`a4059e13`→现 `efc5e73a`）：删掉该分支 |
| 按键切到第 7 页**闪一下原菜单** | 按键路径对 tab7 还留着旧的 `set_visible(0)` | **已修**（`efc5e73a`）：与触摸同路（隐藏旧菜单 + last_tab=0 触发重画） |
| 插件页多出第 7 行「～快门音效」 | SfxCore 名字排最后仍会显示（菜单行上限 7） | **已修**（`efc5e73a`）：插件页第 1 页 rows 夹到 6，绘制/触摸/按键一起夹 |
| 2 秒机械快门响**两声** | 8 个电子行全同步了 SHA 样本，关帘行也响 | **已修**（SfxCore probe1，mask 0x3C）：静音 0xB/0xC/0xD/0xE 四行，长曝光只剩开帘一声 |
| 相机连电脑**读不到卡/无盘符** | Zadig 把 `054C:0D29`/`0336` 从 Windows 原生 USBSTOR 换成 libusb-win32（类显示 `libusb-win32 devices`） | 管理员执行 `pnputil /delete-driver oemXX.inf /uninstall /force`（删所有 `libwdi`/`VID_054C` 包；或 `a7c_fix_usb.bat`）→ 拔插 USB 即恢复盘符；以后要 USB 调机时再用 Zadig 绑回 `libusb-win32` |
| 面板报「**未找到缓冲**」/ 调不了音效 | SfxCore 开机把 `sfxdef` 写进 SHA 行（v7b/v7d 的“默认记住”尝试）→ 原版 `ShutterSound` 扫不到缓冲（`ss_scan_hits 0`） | **已修**：回退 SfxCore 为 `probe1`（不写 SHA）。重启后电子=上次选、机械=原厂；面板选一次两边跟随 |
| 冷启动后快门音回默认（电子/静音拍摄也不行） | `sfxdef.bin` 长度只按 32 字节帧对齐（如 1824B），旧 SfxCore 按 64 字节校验直接拒绝，日志无 `def` 后落入 `mute` | **已修**：SfxCore 校验改为 `n & 31 == 0`，产物 6,160 B `128ba896…`；详见 `sfx_plus/shutter_probe.c` 与 `sfx_plus/SfxCore_align32.mod` |
| 相机不响应 usb / 通道超时 | 可能崩溃重启中 | 等 30 秒重连；**不要**让相机跑重 IO（见 §9） |
| `USB 模式不对：0x0D29 = 未知模式` | 上一会话刚释放 USB（瞬时） | 等 5 秒重试 / 拔插 USB 线 |

---

## 8. 回退 / 卸载

| 目的 | 做法 |
|---|---|
| 临时停用（保留安装） | SD 根目录建 0 字节 `A7C_OFF`，重启 |
| 卸掉机身引导（回原厂） | `python tools/install_sd_boot.py uninstall`（备份 `a7c_boot`→`/tmp/jiritsu/a7c_boot.bak`，preload 清空）或 `bash build/rollback_sdboot.sh` |
| 切回社区原版插件 | 卡 `/mods/` 换 `backups/sd_theirs_20261215/` 那 5 个，去掉我们两个（+名字不同的） |
| 只清残留 | 删 `/etc/ld.so.preload`（或确认其无内容）、`/tmp/jiritsu` 临时文件；别动 `/setting/Backup.bin` |

---

## 9. 给 AI 的硬规矩（血泪教训，必须遵守）

1. **SD 卡必须 FAT32**；exFAT 时 `mount -t vfat` 会 I/O error，bootd 必定 `NO_SD_CARD`。文档没写这条（社区反而写“不要格式化 SD 卡”）——这是实测结论。
2. **禁止在相机运行中拔卡/拔电池**：会弄脏 FAT → 下次**带卡开机直接卡死**。改完卡一定「安全弹出」；相机里拔卡前先关机。
3. **卡出问题别修细节，直接重建**：`backup → fmt_fat32 → prepare_sd → verify`（今晚已两次证明有效）。
4. **不要让相机跑重 IO**：`cmp`/`md5sum` 两个 1.2 MB 文件会把相机弄挂（看门狗重启）。读大文件用 `dd bs=32768` 分片 + 读 `/tmp/jiritsu`。
5. **别用无法确认签名的内部符号**：曾用 `GEN_Label::getText()` 做动态行识别 → 一进第 7 页直接崩溃重启。行序改用常量（`A7C2_SC_ROW`），已回滚。
5b. **`mods/` 不要随意增删**：现在 7 个文件正好（SfxCore 第 7 隐藏）；删/加/改名会改变行序 → 需重算 `A7C2_SC_ROW`（=2）并确认第 7 隐藏逻辑仍是 SfxCore。
6. **菜单绘制的分支要同步改**：新增/删除虚拟页时，`ui_page` 入口 `if (pg == …)`、`/n` 页码、`vpg_cycle` 列表、触摸/按键两路都要一起改（曾漏改 `pg>3→1` 的钳制导致第 4 页被夹回第 1 页）。
7. **每次只验证一个变量**：改 mod 一次 → 写卡 → 冷启动 → 看日志 → 屏幕手测；不通过就回滚再试。
8. **`/tmp/jiritsu` 是工具命脉**，清理时别连根删（我们曾 `rm -rf` 到一半通道自己没了）。
9. 用户设置（`/setting/Backup.bin`、`Backup.bak`）**只读别碰**。
10. 文档没写的**以实测日志为准**（`/tmp_bt/mlv2/a7c_boot.log`、`/tmp_bt/mods/mod_loader.log`）。

---

## 10. 变更日志（2026-12-15 夜）

* 机身 SD-Boot 安装（社区 v0.5.0 boot_shell 6 件 + preload）✓
* SD 卡：59.6 GB exFAT → FAT32（`fmt_fat32.py`），写 13 件 ✓
* 融合：`MenuA7C2` 挂到社区 mlv2 core 上工作（菜单是我们的、能力是他们的）✓
* 菜单：行上限 6→7；删快门音虚拟页；加 `[3] 超采` 页（4K/1080 直写 /dev/mem）；页签 3 页 ✓
* 汉化：`A7C II 菜单` / `遮罩选项`；行序按名称字节序 → `A7C2_SC_ROW=2` ✓（屏幕校色不闪回）
* 发现并处理：卡被弄脏导致带卡卡死 → 重建卡；`/etc/ld.so.preload` 是 vfat 持久（重启不清）
* 补回 `MenuTouchFull_auto`（名「触控」5104 B `e107e418`）：原生菜单触控 + FN 触控（此前误漏）
* 菜单触摸修复（`a4059e13`，23400 B）：删 tab7 第 1 页残留的 `r==5 → 返回第1页` 分支（曾让 4K超采/遮罩选项 第 6 行触摸失灵、按键正常）
* SfxCore 定稿 = **probe1**（6160 `faf99a43`）：同步内核（SHA→4 行；probe mask 0x3C 静音 0xB–0xE → 长曝光一声）；不写 SHA；开机只恢复 8 行=sfxdef。**弃用 v7b/v7d**：开机写 SHA 会让原版扫不到缓冲、面板报「未找到缓冲」（`ss_scan_hits 0`）；v7c 在 sync 里嵌套调 apply_default 曾崩（供参考保留在 sfx_plus/）
* 菜单再修（`efc5e73a`，23448）：按键切第 7 页不闪 + 插件页夹 6 行隐藏第 7 行「～快门音效」
* ScreenCal 升级 v2.2.3（2.03 适配，16516 `10b4d215`）；SOUNDS 调整：+bingbingbin/zagou/zyjh（删 yyzbs/mb/dagoujiao/nailongbin），保留 ours_shutter/SHUTTER1
* 遗留：`ShutterSound` 选择不持久（重启后 SHA 回原厂→机械=原厂、8 行由 sfxdef 恢复=电子上次选；面板选一次后两边跟随）；`1080 超采` 未充分实机验证

## 11. 2026-12-16 00:00 更新（yyffqq v0.5.1 2.03 适配 + 滤镜手势）
* 上游 yyffqq 发布 v0.5.1（FW2.03，11 项实机检查通过）：`ScreenCal v2.2.3`（已在用）+ `MenuTouchFull v3.5.4`
* `MenuTouchFull.mod` → v3.5.4 2.03 适配 11568 `26050e55`：名称字段「Menu Touch Full」→「触控」（保持行序 5、A7C2_SC_ROW=2 不变）；flags 0x4→0xC 补 AUTO_ON（否则触控默认 OFF）
* `LookPicker.mod` → 我们源码重编 66884 `2ac742db`：呼出从“全屏任意右滑 dx≥14”改回“左边缘起手 x≤120 + dx≥90 + |dy|≤60 + ≤600ms”；`lp_show(active)` 改 `touch_ready=1`（原来呼出后第一下点击被吞）
* 备份：`backups/sd_before_mtf354/`（旧 MTF 5104）、`backups/sd_before_lp_gesture/`（旧 LookPicker 66132）；源码备份 `look_picker.c.bak_20261215`
* 验证：用户实机通过（滤镜左边缘呼出/取景外不误触/呼出即触摸；触控默认 ON）
* 2026-12-16 11:53 安装 MenuTouchPlus v2.2（11940 `1630d8b0`，名字段「触控」保持行序）；恢复 07:01 定稿后的唯一变化，MANIFEST `287fd2ba…`
* 2026-12-16 11:58 修 LookPicker 触摸残留：呼出时 `touch_ready=0`，抬手帧再置 1，避免自动选下一档（CC→NC 根因）；MANIFEST `ab16e981…`
* 2026-12-16 12:02 合入持久化+触摸修复：LookPicker 67540 `61a59ae8`（不再呼出误选、拔电池恢复上次档位/强度），MANIFEST `7999686e…`
* 2026-12-16 12:15 替换原版 ShutterSound.mod 为自写同名 mod（7280 `1c72b075`）：开机恢复 SHA+8 行解决机械声不持久；点击菜单行循环切音代替原版面板；MANIFEST `ae82c9ee…`
* 2026-12-16 12:18 快门 mod 改原生子菜单版（7400 `258a7e46`，SMNU）：点击弹选项，不再直接退取景；MANIFEST `5ea78980…`
* 2026-12-16 12:29 撤销自替换快门 mod，恢复社区原版 13732 `5d1c7eac`（中文面板）；MANIFEST `7999686e…`。继续只在原版基础上找持久化方案。
* 2026-12-16 12:36 原版面板 4 字节补丁试验：ShutterSound `ae0be6fd` + SfxCore v7f `e9a684ca`；MANIFEST `27616651…`
* 2026-12-16 12:39 回退 4 字节补丁试验（面板 err）：恢复原版 ShutterSound 13732 5d1c7eac + SfxCore probe1 6160 faf99a43，MANIFEST 7999686e。
* 2026-12-16 12:43 SfxCore v7k `a5b72ae4`：同步 SHA 行 w[-1] 长度，尝试让原版面板命中；MANIFEST `0d9e6f03…`
* 2026-12-16 12:48 修菜单冷启动首次点按错行（pending_ok 延迟确认）：MenuA7C2 23472 `e592d92f`；MANIFEST `442c1a66…`
* 2026-12-16 12:47 回退两个失败试验：菜单 pending_ok 延迟确认（仍点错行）、SfxCore v7k 同步 w[-1]（面板仍 err/未命中）。恢复 MenuA7C2 23448 dbcffa85 + SfxCore 6160 faf99a43 + 原版 ShutterSound 13732 5d1c7eac，MANIFEST 7999686e。
* 2026-12-16 12:55 v7m 协同试验：菜单发面板标志 + SfxCore 临时恢复原厂 SHA；原版 ShutterSound 13732 5d1c7eac 不变；MANIFEST `7cb7a5d9…`
* 2026-12-16 13:00 v7n：改用菜单可见标志 `/tmp_bt/mlv2/a7c2_vis` 触发 SHA 切换，点错行也不影响；MANIFEST `75034a10…`
* 2026-12-16 13:03 v7o：切换音效后立刻 resync 原厂 SHA，修复面板再扫描未命中；MANIFEST `6919692f…`
* 2026-12-16 13:05 回退全部快门协同试验：恢复 SfxCore probe1 6160 faf99a43 + 原版 ShutterSound 13732 5d1c7eac；MANIFEST 7999686e。结论：原版面板校验 SHA 内容，机械持久化与原面板不可兼得（除非重写二进制扫描）。
* 2026-12-16 13:08 用 SfxCore 之前的 v5 ShutterSoundPlus(preempt18) 重做机械快门声：隐藏行名 14344 `37b4c96e`；MANIFEST `a5427c61…`
* 2026-12-16 13:12 回退 v5 preempt18 抢占播放试验（机械声仍无法改）：恢复 SfxCore/probe1 6160 faf99a43 + 原版面板，MANIFEST 7999686e。
* 2026-12-16 13:16 v7p：SHA 保持 1216B 合法结构只换内容，测试面板是否仍命中；MANIFEST `ebcabf54…`
* 2026-12-16 13:22 机内原厂默认音效替换试验：`/usr/share/avsystemsound/Dslr_Emnt_Shutter_Sha.bin` 由 1216B `957ae893` 临时改为固件 `Sha3.bin` 1856B `e932f708`（/usr 已 remount 回 ro）；原文件备份 `out/Sha_factory_original.bin` + 机内 `/setting/a7c_boot/Sha_factory_orig.bin`；卡上 SfxCore 恢复 probe1 `faf99a43`，MANIFEST 7999686e。待用户确认“01机械咔嚓”是否为 Sha3，不对则改 Sha4 `0ef38673` 或恢复原文件。
* 2026-12-16 13:29 交换机内两个内置音色（先做声音，不改标签）：`/usr/share/avsystemsound/Dslr_Emnt_Shutter_Sha.bin` = 原 `20fps_KaSha.bin` 前 1216B（sha 670fbf29，00=机械咔嚓）；`/usr/share/avsystemsound/20fps_KaSha.bin` = 原厂 Sha 1216B `957ae893`（01=原厂默认）。备份 `out/20fps_KaSha_original.bin`、`out/Sha_before_swap.bin`、`out/Sha_factory_original.bin`。
* 2026-12-16 13:33 音效文件交换试验失败（面板仍不命中），已恢复机内原厂文件：Sha.bin 1216 957ae893 / 20fps_KaSha.bin 5568 300e3558，/usr 恢复只读。结论：原版面板把原厂内容特征写死，换文件不可行。SD 卡未动（probe1 + MANIFEST 7999686e）。
* 2026-12-16 14:13 从备份包写入遮罩 v21：MenuA7C2 36704 `ae2c12b9` + AspectCrop 24336 `aca8bb8d`；其余 5 件未动（LookPicker 67540 / MTF Plus 11940 / ScreenCal 16516 / SfxCore 6160 / ShutterSound 13732）；MANIFEST `c8ab9520…`
* 2026-12-16 14:15 机内 Sha.bin 换为“原厂头(前224B)+机械音体(KaSha 224B起)”1216B `29f3e450`（备份 `out/Sha_before_splice.bin`）；验证 FNV 常量来自 /proc/self/maps 非音效哈希；待测面板是否仍命中。
* 2026-12-16 14:24 **整体替换为用户 20261216 完整备份**：7 个 mod 全部按 `sd_restore/` 覆盖（SHA256SUMS 7/7 校验通过），MANIFEST `a220c2db…`（18 件）。替换前当前 SD 18 件已备份 `backups/sd_before_full_v21_restore/`。注意：LookPicker 回退到 66884（无持久化/触摸修复）、MTF 回退到标准 11568。机内 Sha.bin 已恢复原厂 957ae893。
* 2026-12-16 14:28 从 `backups/sd_before_full_v21_restore/` 回退到整体替换前的版本：Menu v21 36704 ae2c12b9 + LookPicker 67540 61a59ae8（持久化/触摸修复）+ MTF Plus 11940 1630d8b0；MANIFEST c8ab9520。
* 2026-12-16 21:36 用户指出触摸错行由 MenuTouchPlus 引起：临时换回标准触控 11568 `26050e55` 验证，MANIFEST `9268c772…`；其它 mod 不动。
* 2026-12-16 21:42 修 v21 菜单冷启动首次点错行：触摸确认改为 pending_v(目标行-当前行)+pending_ok，下一帧先由原生方向键移动选中行再 ENTER；MenuA7C2 36,604 `7cdf75d4`（v21 源码逐字节复现 ae2c12b9 后打补丁），MANIFEST `e81959d0…`。触控仍为标准 11568（测试隔离）。
* 2026-12-16 21:47 验证触摸错行根因：移除 MenuTouchFull（备份 backups/sd_before_touch_removed/），MANIFEST 315435ce（17 件，6 个 mod）。原因：触控 mod 用原生几何 row=(y-122)/49 算行并自己补 ENTER，与覆盖菜单几何 52+60*row 冲突；我们的菜单自带触摸处理。
* 2026-12-16 21:50 **实机确认**：移除 MenuTouchFull 后，冷启动第一次点「快门音效」不再跳屏幕校色，滤镜/遮罩行也正常。根因确定为触控 mod 原生几何 row=(y-122)/49 与覆盖菜单 52+60*row 冲突。当前定稿：不装 MenuTouchFull，保留 v21 菜单 36,604 `7cdf75d4`；MANIFEST 315435ce。
* 2026-12-16 21:53 按用户要求把 MenuTouchPlus v2.2（11940 `1630d8b0`，名字改「触控」）装回，配合 v21 触摸修复菜单 36604 `7cdf75d4` 再测；若首个点击仍错行则再次移除。MANIFEST `6aa1a0e8…`（18 件）。
* 2026-12-16 21:58 保留用户 MenuTouchPlus 11940 `1630d8b0`，修错行：v21 菜单触摸后 250ms 内锁定原生选中行为我们点中的行（触控 mod 按 49px 几何 setItemSelected 会改回上一行）。MenuA7C2 36,796 `a21bc77f`，MANIFEST `551ced1c…`。
* 2026-12-16 21:59 装埋点版 MenuA7C2 37,468 `ae68d748`（TRACE=1，保留 Plus 11940）定位触摸错行：冷启动点一次快门音效后读 /tmp/jiritsu/pb.log 事件顺序；备份 backups/sd_before_v21_trace/，MANIFEST `4b2002e3…`。
* 2026-12-16 22:12 Plus 二进制补丁（用户选 2）：在 0x25F6 把立即 push ENTER 改为 `bl cave`（cave 代码尾 0x2BB8：约 60ms 总线延时后 push ENTER），让 set_selected_index 落定再 ENTER；MenuTouchFull 11,972 `1b0f59b6`（原 Plus 11940 备份 backups/sd_before_mtp_delay/）；菜单恢复非埋点 36,796 `a21bc77f`；MANIFEST `2ebd6368…`。待测。
* 2026-12-16 22:10 二进制忙等延时补丁导致相机卡死，已全部回退：MenuTouchFull 恢复原版 Plus 11,940 `1630d8b0`，MenuA7C2 恢复原版 v21 36,704 `ae2c12b9`，MANIFEST `c8ab9520…`。放弃在输入钩子里忙等的方案。
* 2026-12-16 22:15 构建“覆盖菜单可见时不介入”触控版（源码已含 mt_a7c2_overlay_active 检查 /tmp_bt/mlv2/a7c2_vis）：MenuTouchFull 5,104 B `ecf5c528…`（名称改「触控」保持行序）；原版 v21 菜单 36,704 `ae2c12b9`；Plus 11940 备份 backups/sd_before_mtp_guard/；MANIFEST `7caf8e1c…`。
* 2026-12-16 22:22 按用户要求“保留 Plus + 菜单可见时不介入”：在原版 Plus 11940 `1630d8b0` 的松手路径 0xF84 注入 `bl 0x2BB8` 守卫 cave（access `/tmp_bt/mlv2/a7c2_vis`：存在→直接跳 0x14F6 返回；不存在→原逻辑 0xF8A 继续），代码尾追加 64B 并更新 clen/cks；MenuTouchFull 12,004 `e3ff91c7`；原版 v21 菜单 36,704 `ae2c12b9`；MANIFEST `1b9ea13a…`；备份 backups/sd_before_plus_guard/。
* 2026-12-16 22:23 Plus+守卫 12,004 `e3ff91c7` 实测崩溃，已回退到已确认可用的守卫版 MenuTouchFull 5,104 `ecf5c528`（MANIFEST `7caf8e1c…`）；放弃在该二进制上盲加 cave。
* 2026-12-16 22:45 **找到上次崩溃真因：SMOD BSS 基址=code_base+code_size，追加 cave 后未把 45 处 BSS 引用常量 +0x40**。按官方 v22 构建（逐字节复现 34f2c452）后用 build_touchplus_guard_v22.py 追加 64B 守卫 cave，45 处 BSS 常量 +0x40，`smod.validate_payload` 通过；产物 12,004 `d6477d74`（名称「触控」）；原版菜单 36,704 `ae2c12b9`；MANIFEST `df421c12…`；备份 backups/sd_before_plus_guard_v22/。待实测。
* 2026-12-16 22:43 **实机确认通过**：Plus v22 + 守卫（12,004 `d6477d74`，BSS 常量 +0x40）正常开机、覆盖菜单与原生触发均正常。当前定稿：MenuTouchFull 12,004 d6477d74（Plus v22 + a7c2_vis 守卫）/ MenuA7C2 36,704 ae2c12b9 / LookPicker 67,540 61a59ae8 / MTF 已并入触控 Plus / SfxCore 6,160 faf99a43 / ShutterSound 13,732 5d1c7eac；MANIFEST df421c12（18 件）。仓库含 tools/build_touchplus_guard_v22.py 复现脚本。
* 2026-12-17 02:12 排查「静音拍摄冷启动回退」：提出假设——v21 触摸确认只发 ENTER_PRESS、关闭只发 MENU_PRESS，菜单可见时 REL 被吞，原生设置无释放键不提交落盘。新增延迟释放键（35/45ms，`rel_key/rel_due_ms`）测试版 MenuA7C2 37,392 `ba826634`；备份 backups/sd_before_v21_relkey/，MANIFEST `e209814b…`。待实测。
* 2026-12-17 02:24 **静音拍摄不保存根因=SD 卡 FAT 脏**：隔离到 0 mod 仍不保存，纯原厂 A7C_OFF 也不保存；整卡备份 backups/sd_full_backup_20261217_pre_reformat/（30 文件/202MB）→ tools/fmt_fat32.py H: 重格 FAT32 32KB 簇 → 原样拷回 + 7 mod（正式版 MenuA7C2 36704 ae2c12b9）+ 删 A7C_OFF，MANIFEST df421c12 恢复，刷缓存。待实测保存。
* 2026-12-17 上午 用户发来官方 `MenuTouchPlus_v22.zip`（`MenuTouchPlus.mod` 11,940 `34f2c452`，名 `Menu Touch Full+`）要求“把这个替换进去”：删 `MenuTouchFull.mod`（12,004 `d6477d74` 守卫版）、写 `MenuTouchPlus.mod` → 两个问题：① 英文名排到第 2 位，屏幕校色被挤到第 3 行（`A7C2_SC_ROW=2` 失配）→ 单击屏幕校色闪过浮层又回新菜单；② `a7c2_vis` 守卫丢失。
* 2026-12-17 上午 修闪回：用 `backups/sd_before_mtp_guard/MenuTouchFull.mod`（11,940 `1630d8b0`，= 官方 v22 仅改名字「触控」）写到 `H:\mods\MenuTouchPlus.mod` → 闪回修好；但守卫仍缺 → 覆盖菜单里点一次触发两次、切完开关直接进下一项（无镜头释放快门）/ 触控全乱。
* 2026-12-17 上午 `mref` 试验（菜单源码 `/tmp/jiritsu/mref` 开关：1=行选择抖动、2=600ms 补投 ENTER_REL）均为负结果，已 `rm`；`/tmp/jiritsu/mref` 不存在=默认逻辑。此试验不写卡。
* 2026-12-17 上午 用官方 v22（`34f2c452`）重做守卫版：`tools/build_touch_guard_from_plus.py --plus <官方 MenuTouchPlus.mod>`（等价于 `build_touchplus_guard_v22.py` 的 0xF84 `bl 0x2BB8`；cave `access("/tmp_bt/mlv2/a7c2_vis",0)` 存在→0x14F6 返回、不存在→0xF8A 原路；45 处 BSS 常量 +0x40；`code_size` 0x2BB8→0x2BF8；FNV 重算；改名「触控」）→ 12,004 `d6477d74`，与 `artifacts/sd/mods/MenuTouchFull.mod` 逐字节一致；卡上删 `MenuTouchPlus.mod`、写回 `MenuTouchFull.mod`（7 mod 与 artifacts 全一致）。**用户冷启动实机确认“都可以了”**（覆盖菜单 / 原生触控 / 屏幕校色均正常）。
* 2026-12-17 上午 终态 SD（`artifacts/sd/`，MANIFEST 18/18 校验通过）：MenuA7C2 36,704 `ae2c12b9` / LookPicker 67,540 `61a59ae8` / MenuTouchFull 12,004 `d6477d74` / AspectCrop 24,336 `aca8bb8d` / ScreenCal 16,516 `10b4d215` / SfxCore 6,160 `faf99a43` / ShutterSound 13,732 `5d1c7eac`。静音拍摄冷启动保存：重格卡后实机确认恢复正常。
* 2026-12-17 上午 遗留（未修）：新菜单里切换设置后菜单显示不即时刷新（重开菜单才更新）；`mref` 两条思路（行选择抖动 / 补投 ENTER_REL）均已实测不可用，已撤回。若要再试需在菜单源码重新编译（需 arm-none-eabi-gcc）。
* 2026-12-17 下午 **修「菜单里滤钮拨 OFF 死机」**：查各版 SMOD 头发现 66884 起的持久化版 on=`0x6041`、off=`0x0`（12-16 构建脚本 pack 只带 `--on lp_life --off 0`），对照 `core.bin` toggle 逻辑（off_off=0 → 不调 off 回调，只 `hooks_revert`+标 disabled）→ 菜单拨 OFF 时 `lp_life(0)`（teardown_ui/reset/strength10=10/zvc_apply_slot(0)/sel=0/magic=0/`lp_off`）完全没执行，浮层与滤镜槽停在半开 → 死机（触控开关同路）。修复：只改 SMOD 头文件偏移 0x3C 的 off 字段 0→`0x6041`（与 on 同，thumb 奇地址），产物 67,540 `c649cee7`（`out/LookPicker_off_life.mod`，`smod.validate_payload` 通过：名「滤镜」flags 0xc on=off=0x6041 hooks=1 bss=49152），写卡 `H:\mods\LookPicker.mod` 并回读校验，旧版备份 `backups/sd_before_lp_off_fix/`。**用户冷启动实测“可以了”**（OFF 回原厂、浮层关闭、不卡；再拨 ON 恢复）。SD 7 mod：MenuA7C2 36,704 `ae2c12b9` / LookPicker 67,540 `c649cee7` / MenuTouchFull 12,004 `d6477d74` / AspectCrop 24,336 `aca8bb8d` / ScreenCal 16,516 `10b4d215` / SfxCore 6,160 `faf99a43` / ShutterSound 13,732 `5d1c7eac`；MANIFEST 18/18 校验通过。
* 2026-12-17 晚 **修「构图遮罩的裁切图不随相册删原图一起删」**（v21 联动删除加固，MenuA7C2 37,360 `bbbdd605`）：查 12-16 备份 `pb5.log` 确认联动逻辑当天实机能通（`V`=盘符/目录探测成功，`K`=CROP 删除成功）；今天卡被重格后原图是 100MSDCF/DSC0000x.JPG（昨晚还是日期文件夹/LDY 前缀），且卡上 CROP 里只留过一张裁切图；旧逻辑两处短板：① 文件名变化后 150ms 查原图，若相机还没删完 `fstat==0` 就直接当“普通翻页”丢弃队列项、之后不再复查；② 只有“换名/退出回放/静止 6s”才入队，批量删、连删、漏判都删不到。改法（全在 `out/menu_v21_source.c` = `fw202_src/mods/menu_a7c2/menu_a7c2_sfx.c`）：`pb_del_work` 原图还在时不丢，每 250ms 复查最多 24 次（约 6s）；队列空时 `pb_reconcile` 每 500ms 巡检一条 `pb_db` 记录，DCIM 原图不在而 `CROP/` 同名在 → 入队删（新日志 `Z`=巡检入队、`D`=原图裁切图都没了只清记录、`R`=原图还在重试）；`PB_DQ_MAX` 8→16；`pb_name_ok_any` 前缀泛化为任意 3 个大写字母（兼容 LDY 等自定义前缀；文件夹仍探 100..109 的 `NNNMSDCF`）。旧 mod 备份 `backups/sd_before_menu_delretry/`，旧源码 `out/menu_v21_source_ae2c12b9.c`、`backups/menu_src_before_delretry_20261217/`；写卡 `H:\mods\MenuA7C2_sfx4.mod`（回读 `bbbdd605…`，已刷缓存并弹出）；MANIFEST 18/18 通过。**待实机验证**：冷启动 → 遮罩拍一张（确认 CROP 出现裁切图）→ 回放删原图 → 看 CROP 里那张是否跟着消失；若还不行，连相机 USB 读 `/tmp_bt/mods/pb5.log`（看有没有 `V` / `Z` / `K` / `R` / `X`）。
* 2026-12-17 晚 **滤镜浮层新增「双击 FN 呼出」**（LookPicker 68,796 `e7c3de34`）：FW2.03 `viewUnified2.so` 键表确认 `KEY_TACT_FN`（local `0x7095`）→ base `0x15010100`，press=`0x15010102`、rel=`0x15010101`（原源码常量里叫 `KEY_MENU_SYNTH` 的同一个事件）。hook 在浮层隐藏时：第一次 FN 按下先扣住并吞掉抬起；350ms（`LP_FN_DBL_MS`）内再来一次 FN 按下 → `fn_open_req=1`，由 UI 线程 `lp_tick` 执行 `lp_show(s,1)` 打开滤镜浮层（并置 `touch_ready=1`、`skip_first_menu=0`，不清空浮层状态可直接触摸，浮层里再按 FN/MENU 关闭）；350ms 超时无第二次 → `lp_tick` 用 `op_new(16)+Event(ev,0x15010102,4,1)+lp_orig_event_push`（再补一个 release）把原厂 Fn 事件补发，原厂 Fn 菜单/原功能照常（单击延迟约 350ms）。左边缘右滑呼出**暂时保留**作备用（验证双击可靠后再决定是否去掉）。源码入库 `fw202_src/mods/look_picker/`（`look_picker.c` 等 5 个文件），构建 `python tools/build_lookpicker.py` → 68,796 `e7c3de3405c857374d802653b54e500724533c940f643a586a06717cbba82394`（SMOD 头 on=off=0x6315，flags 0xc，hook `0x065a1894` 原字节 `2de9f04184b0044602af0846`；`smod.validate_payload` 通过，RLC 46 项全在 libObj 区间，新常量 `0x5e08c41`/`0x65a02e9` 已自动入 RLC）；旧版备份 `backups/sd_before_lp_fndbl/LookPicker.mod`、旧源码 `backups/lp_src_before_fndbl_20261217/`；写卡 `H:\mods\LookPicker.mod`（回读 `e7c3de34…`、刷缓存、已弹出）。**用户冷启动实机确认「可用」**（取景界面双击 Fn 直接弹滤镜浮层、不弹原厂 Fn 菜单；单按 Fn 仍出原厂 Fn 菜单；浮层内按 FN/MENU 关闭；左边缘右滑仍可呼出）。这版为当前定稿，左滑备用暂留。
* 2026-12-18 **修「冷启动后快门音回默认」**：机内 `/setting/a7c_boot/sfxdef.bin` 为 1824B（32 字节帧对齐，57×32），旧 `SfxCore probe1` 的 `apply_default()` 校验 `(n & 63)==0` 直接拒绝（日志无 `def`，随后 `sync_sha` 落 `mute`），所以电子/静音拍摄音效也回原厂；此前 7488B/21120B 恰好 64 对齐所以正常。修复：二进制 0x646 处 `ands.w r0,r6,#63` 改为 `#31`（`n<32` 才拒绝），重算 SMOD FNV，产物 6,160 B `128ba8961dc82aaec43ece41e02b701e1abad60b99eb148d3b6494cac7a60475`；`sfx_plus/shutter_probe.c` 同步改为 `n < 32u || (n & 31u)`，新增 `sfx_plus/SfxCore_align32.mod`，`artifacts/sd/mods/SfxCore.mod` 与 MANIFEST 更新；卡上写回并**用户冷启动实测“可以了”**。
