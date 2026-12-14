# 已安装 v0.4.0 / FW 2.03：快速升级到 v0.5.0

**适用对象：** 一代 ILCE-7C、机身屏幕显示原厂 `Ver. 2.03`，且 SD 卡上运行的是本仓库 **SS-001 音效修正版 v0.4.0 底座**。本次实机短测正是这条路径：只新增 `ScreenCal.mod`，**不重装机身引导、不覆盖原九件**。从未安装过插件的机身请使用[完整包安装流程](INSTALLER.md)，该路径尚未实机测试。

## 六步升级

1. 从本仓库 [artifacts](../artifacts/) 下载 `A7C-v0.5.0-FW2.03-ScreenCal-SC001-Short-Tested.zip`，按 [SHA256SUMS.txt](../artifacts/SHA256SUMS.txt) 核对 ZIP 哈希。确认包内 `sd_card_files/mods/ScreenCal.mod` 的 SHA-256 为 `a0ba0775114c5fb183d748015bf546b7361d10b8ea8a3b1d4766e44e003534e6`。首测故障模块哈希 `017788269d421af0e91dad513616179bec7ecabe7169b85162362dda4c423a0b` 不可使用。
2. 相机关机、拔掉 USB、取电池约 30 秒后取出 SD 卡，放入读卡器。确认卡盘符，**先备份卡上原九件和照片**，并保留旧备份。不要格式化 SD 卡。
3. 将卡上原九件逐个与本仓库 `A7C-v0.4.0-FW2.03-Runtime-SS001-Validated.zip` 中的 `sd_card_files/` 对照哈希：`mods/` 四件、`ZVC/a7c_extra_11.bin`、`a7c_boot/` 四件。至少先看 `mods/ShutterSound.mod`，修正版 SHA-256 必须为 `5d1c7eac295e466ef1579fff37f746b9f7e02496a1c033cd2805c94df11d270b`。**任一旧文件不匹配就停止，不要只加新模块**；旧 `Runtime-Experimental` 包的音效曾导致死机，应先按 v0.4.0 修正版流程处理底座。
4. 确认卡上尚无 `mods/ScreenCal.mod`。若已有该文件，先核对来源与哈希，保留备份；不要盲目覆盖。把单模块 ZIP 中的 `sd_card_files/mods/ScreenCal.mod` 复制成 SD 卡的 `mods/ScreenCal.mod`。**只写这一件**，再从卡上读回核对新模块哈希，并确认原九件哈希未变。
5. 安全弹卡、装回相机和电池后冷启动。先检查拍照界面、Mods 和旧插件；再只点击一次「屏幕校色」，确认面板出现、可退出、相机仍响应。之后分开测试再次进入、一个内置预设、背屏/EVF 切换、拍照回放，以及断电冷启动。每一步有异常立刻停下，不连续点击。
6. 若出现闪屏、重启或卡住，关机、断 USB、取电池后再把 SD 卡放入读卡器；**只移走新加的 `mods/ScreenCal.mod`**，复核旧九件与备份一致，再冷启动确认旧功能恢复。保留异常现象和哈希记录。

[本次同机短测记录](V050_HARDWARE_VALIDATION.md)可作为检查清单；它不代表其它机身或长期运行已通过。原作者的 [v0.5.0 功能说明](https://github.com/waisiwei17/sony-a7c-open-plugin/releases/tag/v0.5.0) 面向原项目，FW 2.03 操作以本仓库为准。
