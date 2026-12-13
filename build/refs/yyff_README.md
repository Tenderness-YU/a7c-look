# Sony α7C 一代 · FW 2.03 插件适配版

> - **连接 USB**　装好驱动后，相机提示「请检查所连接的设备」属正常现象。电脑端识别正常即可继续安装。
> - **冷启动**　安装成功后，冷启动请等 **20–30 秒** 再按 `MENU`。若过早进入看不到 `Mods`，请退回拍摄界面，稍等后再进。

## 原作者 v0.5.0 功能亮点

以下按 [waisiwei17 原项目的完整功能对照表](https://github.com/waisiwei17/sony-a7c-open-plugin/blob/v0.5.0/README.md)整理。版本号沿用原项目标识，文件大小按本仓库的 FW 2.03 成品重新核对；柔肤菜单是独立可选模块。

| 插件 | 版本 / 本版大小 | 原项目功能亮点 | 本仓库分发 |
| --- | --- | --- | --- |
| `MenuTouchFull.mod` | v3.2 / 5.0 KiB | 原生菜单触控，包括二级弹窗与 Fn 十二宫格。 | 默认包含 |
| `LookPicker.mod` | v2.2.3 / 61.6 KiB | 机内创意外观、胶片模拟、六轴微调及 SD 卡扩展滤镜。 | 默认包含 |
| `AspectCrop.mod` | v1.0 / 23.8 KiB | 九种构图比例、遮幅与可选 JPEG 裁切，输出到 `SD:/CROP/`。 | 默认包含 |
| `ShutterSound.mod` | v2.1 / 13.4 KiB | 三种内置音色、音量调节及 SD 卡自定义快门音效。 | 默认包含 |
| `ScreenCal.mod` | v2.1 / 13.7 KiB | 背屏预设、四轴微调及 LCD / EVF 分离；调整显示，不改变照片色彩。 | 默认包含 |
| `SoftSkinMenu.mod` | 社区 PR #5 / 304 B | 显示原厂「柔肤效果」菜单，主要用于静态 JPEG。 | [独立可选候选](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/SOFTSKIN_FW203_OPTIONAL.md)，不在默认包中 |

功能说明来自原项目；本仓库的运行文件针对 FW 2.03 重新适配，实机验证范围见下文。[查看原作者的详细功能介绍与更多预览](https://github.com/waisiwei17/sony-a7c-open-plugin)。

将 [waisiwei17 的 sony-a7c-open-plugin v0.5.0](https://github.com/waisiwei17/sony-a7c-open-plugin) 适配到一代 α7C 的原厂 **Ver. 2.03**。默认包含与原项目对应的五个插件；柔肤菜单另有独立可选候选包。

**适用：`ILCE-7C` 一代 + 机身显示 `Ver. 2.03`。** 原项目发行包适用于 `Ver. 2.00`，两版文件不能混用。

新用户可按本仓库 v0.5.0 完整包从零安装；已有另一位用户反馈首次安装成功。安装过程仍应按下方指南逐阶段核对。

[让 AI 协助安装](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/AI_INSTALL_V050.md) · [手动安装](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/INSTALLER.md) · [查看原项目](https://github.com/waisiwei17/sony-a7c-open-plugin)

## 这与原项目是什么关系

| | 原项目 | 本仓库 |
| --- | --- | --- |
| 适用固件 | 一代 α7C，`Ver. 2.00` | 一代 α7C，`Ver. 2.03` |
| 默认功能 | v0.5.0 的五个插件 | 对应的五个插件，运行文件已针对 2.03 适配 |
| 柔肤菜单 | 单独可选的社区实验模块 | 单独可选的 2.03 候选模块 |
| 安装入口 | 原项目的安装器和文档 | 本仓库的成品包、校验文件与安装文档 |

**功能清单对应，固件地址和安装文件不同。** 本仓库移植的是原作者及贡献者的插件与功能设计；具体功能以[原项目 v0.5.0 说明](https://github.com/waisiwei17/sony-a7c-open-plugin/releases/tag/v0.5.0)为来源。移植版目前只有下文列出的实机短测范围，尚不能把“功能清单对应”理解为每项效果都已逐一验证。

## 从这里开始

先在相机菜单确认机型与固件版本，再按当前状态选择一条路径。

| 你的相机现在是 | 先看这份指南 | 使用的文件 |
| --- | --- | --- |
| **从未安装过本仓库插件** | [首次安装与安全检查](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/INSTALLER.md) | [v0.5.0 完整包](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/raw/refs/heads/main/artifacts/A7C-v0.5.0-FW2.03-Runtime-SC001-Candidate.zip)；已有另一位用户反馈从零安装可用 |
| **已安装本仓库 v0.4.0** | [六步升级到 v0.5.0](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/V050_UPGRADE_FROM_V040.md) | [ScreenCal 单模块包](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/raw/refs/heads/main/artifacts/A7C-v0.5.0-FW2.03-ScreenCal-SC001-Short-Tested.zip)；先核对现有底座与模块哈希 |
| **已安装本仓库 v0.5.0** | 五个默认插件已经齐备 | 无需重新安装默认包 |
| **想额外试用柔肤菜单** | [独立候选与回退步骤](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/SOFTSKIN_FW203_OPTIONAL.md) | [SoftSkinMenu 独立包](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/raw/refs/heads/main/artifacts/A7C-v0.5.0-FW2.03-Optional-SoftSkinMenu-Candidate.zip)；仅建议在已有 v0.5.0 底座上试用 |

所有 ZIP 的 SHA-256 在 [`artifacts/SHA256SUMS.txt`](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/artifacts/SHA256SUMS.txt)。安装前先核对哈希；不要用原项目 FW 2.00 的包安装 2.03。

### 直接复制给有本地文件访问能力的 AI

```text
请帮我按 https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter 的最新文档，分阶段安装或升级一代 Sony α7C（ILCE-7C）FW 2.03 插件。

先读取仓库 README.md、docs/AI_INSTALL_V050.md、KNOWN_ISSUES.md 和 artifacts/SHA256SUMS.txt。请先问我机身屏幕显示的型号与固件版本，以及当前是从未安装、已装本仓库 v0.4.0，还是已装 v0.5.0；据此选择对应流程。下载后核对 ZIP 和模块哈希，先备份再写入。相机和 USB 操作分阶段进行，每一步等我反馈；如出现版本不符、哈希不符、闪屏、重启或 USB 状态不明，立即停止。不要使用原项目 FW 2.00 的安装包，也不要把可选柔肤模块当成默认安装内容。
```

这段指令适合能读取本地文件、读卡器和 USB 状态的 Codex 或同类 AI。你仍需亲自确认相机屏幕、插拔电池和每一阶段的实际结果。[完整 AI 安装指令](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/AI_INSTALL_V050.md)提供具体校验与回退步骤；试用柔肤请改用[柔肤专用指令](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/AI_SOFTSKIN_FW203.md)。

## 柔肤菜单：独立可选

**柔肤菜单单独下载。** `SoftSkinMenu.mod` 来自 [@reproducepark 的社区 PR #5](https://github.com/waisiwei17/sony-a7c-open-plugin/pull/5)。本仓库只提供适配 2.03 的独立候选，不把它装入默认五模块包。它显示相机原有的「柔肤效果」菜单；移除前必须先在菜单中设回「关」。[查看风险与步骤](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/SOFTSKIN_FW203_OPTIONAL.md)。

## 实机画面与验证范围

<img src="https://raw.githubusercontent.com/yyffqq261020-yu/sony-a7c-fw203-adapter/main/docs/images/v050-fw203-screen-cal-real-test.jpg" alt="一代 ILCE-7C FW 2.03 上打开屏幕校色面板的实机照片" width="620">

*本仓库 FW 2.03 机身实拍：修正后的屏幕校色面板。完整操作结果来自现场逐阶段反馈。*

- **v0.4.0 / FW 2.03：** 两台机身有成功运行反馈；[第二台的三图记录](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/V040_SECOND_CAMERA.md)。
- **v0.5.0 / FW 2.03：** 一台原先运行 v0.4.0 的机身，只新增修正版屏幕校色后，菜单、预设、LCD / EVF、照片回放、旧模块共存和冷启动短测通过；[分步记录](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/V050_HARDWARE_VALIDATION.md)。
- **从零安装 v0.5.0：** 另有一位用户反馈，在一代 ILCE-7C、Ver. 2.03 上使用本仓库完整包首次安装后可以正常使用；见[首次安装反馈](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/V050_FRESH_INSTALL_FEEDBACK.md)。
- **可选柔肤候选：** 同一台机身的菜单重复进入、柔肤开/关后的 JPEG 保存回放和冷启动短测正常；[记录](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/SOFTSKIN_FW203_TEST_RECORD.md)。没有模特，尚无同场景人脸 JPEG 效果对照。

**验证范围：** 以上是实际安装与短程使用反馈；长期稳定性和全部效果仍需持续使用验证。

<details>
<summary>更多预览：原项目 Look Picker 效果图</summary>

![原项目 v0.5.0 Look Picker 索尼创意外观对比](https://raw.githubusercontent.com/yyffqq261020-yu/sony-a7c-fw203-adapter/main/docs/images/upstream-lookpicker-01-08-sony.jpg)

图片来自[waisiwei17 原项目](https://github.com/waisiwei17/sony-a7c-open-plugin/blob/v0.5.0/docs/assets/color_compare_01_08_sony.jpg)，展示原项目效果；更多功能与预览请查看[主项目](https://github.com/waisiwei17/sony-a7c-open-plugin)。

</details>

## 想自己研究或重新适配

当前完整包已纳入快门音效和屏幕校色的修正版；曾出现问题的旧包只作历史追溯，不在上方推荐入口。修复过程与旧包哈希见[历史问题记录](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/KNOWN_ISSUES.md)。

本仓库同时提供固定上游输入的一键适配工具 `ONE_CLICK_ADAPT.cmd`、版本化 profile、来源哈希和回归测试。上游二进制变化时工具会停止，需要重新审核规则。[来源与固定哈希](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/SOURCES.json) · [v0.5.0 适配说明](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/V050_ADAPTATION.md)。

## 非商业使用、致谢与反馈

**严格非商业用途。严禁任何收费代装、淘宝/闲鱼/付费群倒卖、软硬件捆绑或去署名再分发。** 保留随包 [`LICENSE`](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/LICENSE)、[`NOTICE`](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/NOTICE) 和[第三方声明](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/THIRD_PARTY_NOTICES.md)。

转载、制作教程或再分发时，请注明原插件及功能设计：[waisiwei17/sony-a7c-open-plugin](https://github.com/waisiwei17/sony-a7c-open-plugin)；FW 2.03 研究参考：[tinthien7918/sony-a7c-lut-and-menu](https://github.com/tinthien7918/sony-a7c-lut-and-menu)；本版移植与维护：[yyffqq261020-yu/sony-a7c-fw203-adapter](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter)。可选柔肤模块另感谢 [@reproducepark](https://github.com/waisiwei17/sony-a7c-open-plugin/pull/5)。也感谢 [dino2048/zv-e10-toolkit](https://github.com/dino2048/zv-e10-toolkit) 及其他上游贡献者和实机测试者；完整名单见第三方声明。

Sony / α7C / ILCE-7C 为 Sony Corporation 的商标或注册商标；本项目与索尼公司无关。操作前请严格核对机身固件 `Ver. 2.03`，遵循[安全安装说明](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/blob/main/docs/INSTALLER.md)。

FW 2.03 适配问题请在[本仓库 Issues](https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter/issues/new)反馈，写明机型固件、使用的包、安装阶段与实际现象。原项目问题请到[主项目 Issues](https://github.com/waisiwei17/sony-a7c-open-plugin/issues)。

<details>
<summary>原项目作者联系方式与讨论群</summary>

原作者 waisiwei17 微信号：`wxid_otx86wdj4kxe22`（备注 `a7c`）。这不是本移植版维护者的微信号。讨论群：`a7c-open-plugin`，移植维护者也在群中；FW 2.03 问题仍建议在本仓库 Issues 留档。

<img src="https://raw.githubusercontent.com/yyffqq261020-yu/sony-a7c-fw203-adapter/main/docs/images/a7c-open-plugin-group-qr-2026-12-19.jpg" alt="a7c-open-plugin 微信讨论群二维码，图片注明 2026 年 12 月 19 日前有效" width="300">

图片注明二维码在 2026 年 12 月 19 日前有效；过期请查看[主项目最新入群方式](https://github.com/waisiwei17/sony-a7c-open-plugin)，或在本仓库 Issues 询问。

</details>
