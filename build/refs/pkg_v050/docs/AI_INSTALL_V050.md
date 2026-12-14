# 给 Codex 的 v0.5.0 / FW 2.03 安装协助指令

本仓库发布了基于 [waisiwei17 主项目 v0.5.0](https://github.com/waisiwei17/sony-a7c-open-plugin/releases/tag/v0.5.0) 的 FW 2.03 移植包。**实机短测只覆盖一台此前已安装本仓库 v0.4.0 底座的相机：本次只新增修正版 `ScreenCal.mod`。完整 v0.5.0 包在从未安装过插件的机身上首次安装，尚未实测。** 已有底座的手动步骤见[快速升级指南](V050_UPGRADE_FROM_V040.md)。

先从 [SHA256SUMS.txt](../artifacts/SHA256SUMS.txt) 校验下载包。修正版 `ScreenCal.mod` 的 SHA-256 必须是 `a0ba0775114c5fb183d748015bf546b7361d10b8ea8a3b1d4766e44e003534e6`。首测故障模块 SHA-256 `017788269d421af0e91dad513616179bec7ecabe7169b85162362dda4c423a0b` 不可使用。

把下面的指令复制给有本地文件和读卡器操作能力的 Codex。操作相机时，机主应在场，逐步核对设备和结果。

```text
请协助我分阶段安装或验证 https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter 的 v0.5.0 / FW2.03 SC-001 修正版。
若已有本仓库 v0.4.0 底座，先读 docs/V050_UPGRADE_FROM_V040.md 六步升级指南，再决定操作。

先读取仓库最新 README.md、docs/AI_INSTALL_V050.md、docs/V050_ADAPTATION.md、docs/V050_HARDWARE_VALIDATION.md、docs/INSTALLER.md、KNOWN_ISSUES.md、SOURCES.json、artifacts/SHA256SUMS.txt 和实际 profile，记录 Git 提交号。确认相机是一代 ILCE-7C、屏幕显示原厂 Ver. 2.03；不要仅凭内部版本号推断。先询问机主相机是否已安装本仓库 v0.4.0 FW2.03 底座，按实际状态选择对应包。

从 artifacts/ 下载对应 ZIP，按 SHA256SUMS.txt 核对 ZIP 实收 SHA-256，再核对包内 ScreenCal.mod SHA-256 必须为 a0ba0775114c5fb183d748015bf546b7361d10b8ea8a3b1d4766e44e003534e6。如果看到故障模块 SHA 017788269d421af0e91dad513616179bec7ecabe7169b85162362dda4c423a0b，或任一哈希不符，立即停止。不得修改 profile、跳过版本锁或直接使用原作者面向 FW2.00 的安装器、new-mods-only.zip。

路径 A：已安装本仓库 v0.4.0 FW2.03 底座。使用 A7C-v0.5.0-FW2.03-ScreenCal-SC001-Short-Tested.zip。相机关机、断 USB、取电池约 30 秒；把 SD 卡插入读卡器，确认盘符。先只读核对原有九件及照片目录，再备份原九件。只新增 sd_card_files/mods/ScreenCal.mod 对应的卡上 mods/ScreenCal.mod，不覆盖旧九件或照片。写后读回新模块与旧九件哈希，安全弹卡、冷启动。先验旧插件，再依次单击进入/退出 ScreenCal、第二次进入并切换一个内置预设、背屏与 EVF 切换、拍照及回放、取电池冷启动。任一步闪屏、重启、卡住或异常即停，不连续点击；断电后从读卡器仅移走新增模块并复核原九件。

路径 B：从未安装本仓库底座。使用 A7C-v0.5.0-FW2.03-Runtime-SC001-Candidate.zip；这条首次整包安装路径尚未实机测试。解压至 output/v0.5.0-fw203-sc001-validated/。先运行 python install_fw203.py --mode verify-local --package output/v0.5.0-fw203-sc001-validated --profile profiles/v0.5.0-fw203.json，确认 12 件目标组件和 SD 10 件布局通过。后续参考 docs/INSTALLER.md，但每条 verify-local、prepare-sd、check-only、install 命令都显式传入同一 --package 和 --profile；不要照抄其中 v0.4.0 默认包命令。安装前核对两种 USB 模式的设备与驱动、机型和双版本、备份位置、SD 布局；写入后逐件回读，最后激活 preload。每个会话使用新 session 目录。USB 超时或状态不明时停止，不自动重试。完成后分阶段进行相机验收，不能把路径 A 的单模块结果当作路径 B 已通过。

记录包和模块的完整 SHA-256、机型版本、卡上旧文件核验、备份位置、每一步的实际现象以及必要时的回退结果。照片在相机回放可见只证明已保存；JPG/RAW 输出色彩需要单独比对。单机短测不等于长期稳定或所有机身通过。严格非商业用途；严禁收费代装、淘宝/闲鱼/付费群倒卖、软硬件捆绑或去署名再分发，保留原作者署名和随包版权文件。
```
