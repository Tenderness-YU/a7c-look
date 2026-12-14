# SD-Boot 使用与切换（FW 2.03 · 已实机验证 2026-12-15）

> 机身引导：`/setting/a7c_boot/` 六件 + `/etc/ld.so.preload`（一行）
> 开机链：`im.elf` 加载 preload → `a7c_bootd.elf` 挂 SD → 把 `SD:/mods/*.mod` 拷进 `/tmp_bt/mods` → mlv2 注入

## 1. 当前两套配置（都在 SD 卡上，靠 `/mods/` 里放什么决定）

| 配置 | `/mods/` 内容 | 说明 |
|---|---|---|
| **我们的（融合版）** | `MenuA7C2_sfx4.mod`、`Hires.mod`、`HiresHD.mod`、`LookPicker.mod`、`ScreenCal.mod`、`ShutterSound.mod`、`AspectCrop.mod` | 菜单是我们的，里面带他们的功能 |
| **他们的（原版）** | `MenuTouchFull.mod`、`LookPicker.mod`、`ScreenCal.mod`、`ShutterSound.mod`、`AspectCrop.mod` | 备份在 `backups/sd_theirs_20261215/` |

切换 = 关机取卡 → 读卡器换 `/mods/` 内容 → 插回 → 冷启动（取电池 30 秒）。

> **不要**同时放 `MenuTouchFull.mod` 和 `MenuA7C2_sfx4.mod`：两个都在挂原生菜单，会抢。

## 2. 卡上其它必需内容（别删）

```
SD:/a7c_boot/{core.bin, mlv2.req, mlv2_guard, zvc_fl4.ko}   ← 引导配套
SD:/ZVC/a7c_extra_11.bin                                     ← 扩展滤镜
```

## 3. 关键坑（踩过）

1. **SD 卡必须是 FAT32**。exFAT 内核挂不上 → `NO_SD_CARD` → 写 `boot.guard` 三振停用。
   59.6GB 卡用 Python 直写 `\\.\H:` 格成 FAT32（32KB 簇）成功，Windows 识别正常。
2. 相机运行时自己挂不上卡（`mount -t vfat /dev/mmca1` 报 I/O error）——只有 bootd
   在开机阶段能挂。改卡内容只能走读卡器。
3. `boot.guard` 三振后不会重试：删 `/setting/a7c_boot/boot.guard` 才重新武装。
4. 蓝牙保持开（官方口径）；实测重启后确实保持。
5. 冷启动后等 20–30 秒再按 MENU。

## 4. 回退

| 想要 | 做法 |
|---|---|
| 本次纯原厂 | SD 根建空文件 `A7C_OFF` |
| 永久停自启 | `: > /etc/ld.so.preload` |
| 彻底移除引导 | `bash build/rollback_sdboot.sh`（备份到 `/tmp/jiritsu/a7c_boot.bak`） |
| 切回他们的菜单 | `/mods/` 换回 `backups/sd_theirs_20261215/` 五个文件（去掉我们的三个） |

## 5. 开机验证（每次都可用）

连 USB 后：
- `/tmp_bt/mods/*.mod` —— 本次加载的 mod
- `/tmp_bt/mods/mod_loader.log` —— `mod_on` 行数即成功加载个数
- `/tmp_bt/mlv2/a7c_boot.log` —— `A7C_BOOT_OK mode=plan_a_plus staged=...`
- `/proc/modules | grep zvc` —— 1
