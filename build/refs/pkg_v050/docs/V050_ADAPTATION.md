# v0.5.0 → ILCE-7C 原厂 FW 2.03 移植记录

**状态：SC-001 修正模块已在一台相机上完成单模块短程复测；新机首次整包安装和长期使用未实测。** 详细现场结果见[修正后实机记录](V050_HARDWARE_VALIDATION.md)。

本移植取自 [waisiwei17 主项目 v0.5.0](https://github.com/waisiwei17/sony-a7c-open-plugin/releases/tag/v0.5.0)，借鉴 [tinthien7918 的 FW 2.03 项目](https://github.com/tinthien7918/sony-a7c-lut-and-menu)。感谢两位作者及贡献者；连接层另参考 [dino2048/zv-e10-toolkit](https://github.com/dino2048/zv-e10-toolkit)。保留原项目 LICENSE、NOTICE 和第三方声明。本包是闭源二进制组件的地址移植，不是 Sony 固件升级，也没有从原始插件源码重新编译。

## 固定输入与版本差异

| 项目 | 已核对事实 |
| --- | --- |
| 上游 tag commit | `f67871da6ef40f407da8bd3b906baab14d508aa5` |
| 上游完整 ZIP SHA-256 | `b7db2661487cbbc8dd762c192546bdae7268bc690041a7d4fbdff1fa210db0f3` |
| 旧 11 件运行组件 | 相对于 v0.4.0 完整发行 ZIP 逐字节相同；沿用已审核 FW2.03 规则，包括音效 SS-001 的 14 处修正 |
| 新增运行组件 | `ScreenCal.mod`；上游原件 SHA-256 `72f8e76f7c2dd22dd0010fc0dacf57a9e75255971ee1d2bad5a7629201fc4258` |
| 首测故障模块 | SHA-256 `017788269d421af0e91dad513616179bec7ecabe7169b85162362dda4c423a0b`；不可使用，历史 ZIP 已隔离 |
| 修正后短测模块 | SHA-256 `a0ba0775114c5fb183d748015bf546b7361d10b8ea8a3b1d4766e44e003534e6`；一台已安装底座机身短测通过 |

## 首次故障与根因

首版移植处理了 ScreenCal 的 47 条 RLC1 重定位（40 个唯一库地址）和 1 个钩子，却漏掉首次打开路径中的**由两个外部函数地址的旧相对距离计算第三个地址**。原版代码从 2.03 的 `Layer::setActive` RVA `0x615423` 减去 2.00 的固定差值 `0x1e4e76`，得到错误 RVA `0x4305ad`；2.03 的 `GEN_Panel` 构造函数实际在 RVA `0x164271`。首次创建面板时 `blx sl` 会使用错误目标。

修正代码改从已有 RLC1 表中加载 `GEN_Panel` 析构函数地址，再加两版原厂 ELF 中都保持的 `0x90`，得到真正的构造函数；没有新增无法重定位的绝对地址。三种库加载基址的 ARM 局部仿真中，旧指令均跳错、修正指令均命中。修正模块共 51 条编辑（47 个重定位字、1 个钩子目标、2 条首次打开指令、1 个校验字段）。[逐项地址证据](../evidence/v050-screencal-port-proof.json)、[版本规则](../profiles/v0.5.0-fw203.json)与回归测试可复核。

一台此前正常运行本仓库 v0.4.0 底座的 ILCE-7C FW2.03，在只新增首版 ScreenCal 后首次点击发生闪屏和快速重启；移走旧模块后恢复。仅新增修正模块后，原崩溃步骤、第二次进入、预设切换、背屏/EVF、照片保存、旧插件共存及断电冷启动复查均由用户报告正常。电脑端确认 SD 写入回读 SHA 匹配，原有九件未变。该同机对照支持地址错误是首测故障的主要原因；没有机内崩溃 PC 或堆栈记录，不能排除其它问题。[首次故障记录](../evidence/v050-first-hardware-failure.json)与[修正后记录](../evidence/v050-sc001-fixed-hardware-validation.json)分开保存。

## 使用范围

本地一键适配规则只接受固定上游 v0.5.0 完整发行 ZIP；精简 `new-mods-only.zip` 不能用于完整适配。修正后的单模块已在一台既有底座机身短测；**新机首次整包安装、完整预设与自定义设置、JPG/RAW 输出色彩对照及长期稳定性未测试**。拍照可回放只证明文件已保存，不证明输出色彩不变。

先前故障模块的 SHA 是 `017788269d421af0e91dad513616179bec7ecabe7169b85162362dda4c423a0b`，绝不能复用其两个历史候选 ZIP。若卡上仍有该旧模块，关机、断开 USB、取电池后用读卡器仅移走 `mods/ScreenCal.mod`，保留照片与原有插件，再冷启动核对旧功能。不要把上游 FW2.00 的安装器或升级 ZIP 直接用于 FW2.03。

已安装本仓库 v0.4.0 底座者应先备份 SD、核对修正模块哈希，再逐项复测；新机首次安装应依[本仓库 2.03 安装流程](INSTALLER.md)做机型/版本检查、备份、逐件回读和分阶段验收，相关命令均显式指定 v0.5.0 包及 profile。原作者的[手动教程](https://github.com/waisiwei17/sony-a7c-open-plugin/blob/v0.5.0/docs/MANUAL_INSTALL.md)仅用于了解功能，原命令面向 FW2.00。
