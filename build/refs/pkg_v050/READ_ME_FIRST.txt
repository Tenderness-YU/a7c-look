# Sony A7C Open Plugin v0.5.0 — FW 2.03 移植候选

**SC-001 修正模块在一台已安装本仓库 v0.4.0 底座的 ILCE-7C FW2.03 上完成单模块短程复测。新机首次整包安装、完整设置和长期稳定性尚未实测。** 旧首测故障模块 SHA `01778826...3a0b` 不得再用。

本包是 [waisiwei17 主项目 v0.5.0](https://github.com/waisiwei17/sony-a7c-open-plugin/releases/tag/v0.5.0)
的二进制移植，目标为一代 ILCE-7C 原厂 FW 2.03（39119_08.2026013101）。
原有 11 件运行组件与上游 v0.4.0 发布包逐字节相同；新增 ScreenCal.mod
经 2.00/2.03 原厂库逐处映射，并修复首次打开时的构造函数地址计算错误。
修正版 ScreenCal.mod SHA-256 为 a0ba0775114c5fb183d748015bf546b7361d10b8ea8a3b1d4766e44e003534e6。
本包不是 Sony 固件更新或闭源组件源码重编译。

感谢 waisiwei17 及原项目贡献者制作主项目；感谢 tinthien7918 及其项目贡献者
提供 FW 2.03 移植方案与参考；感谢 dino2048/zv-e10-toolkit 的连接依据。
本 FW 2.03 移植版由 yyffqq261020-yu 发布与维护：
https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter
转载、制作教程或再分发时，请同时注明原插件项目、FW 2.03 参考项目和本移植仓库。
严格非商业用途。严禁任何收费代装、淘宝/闲鱼/付费群倒卖、软硬件捆绑或去署名再分发。
保留 LICENSE、NOTICE、THIRD_PARTY_NOTICES.md，遵守原项目非商业条款。
Sony、α7C、ILCE-7C 为 Sony Corporation 的商标或注册商标；本项目与索尼公司无关。
请严格核对机身屏幕 Ver. 2.03，异常时立即停止。

原版教程面向 FW 2.00，仅用于功能说明：
https://github.com/waisiwei17/sony-a7c-open-plugin/blob/v0.5.0/docs/MANUAL_INSTALL.md

FW 2.03 移植证据、根因与实机测试范围：docs/V050_ADAPTATION.md、docs/V050_HARDWARE_VALIDATION.md。
已有 v0.4.0 SS-001 底座的快速升级步骤：docs/V050_UPGRADE_FROM_V040.md。
本仓库：https://github.com/yyffqq261020-yu/sony-a7c-fw203-adapter
完整包请解压至 output/v0.5.0-fw203-sc001-validated/，然后执行：
python install_fw203.py --mode verify-local --package output/v0.5.0-fw203-sc001-validated --profile profiles/v0.5.0-fw203.json

原版 FW 2.00 安装器不能用于本移植包。对已安装本仓库 v0.4.0 FW 2.03
底座的机身，先核对模块哈希并按 docs/V050_HARDWARE_VALIDATION.md 的范围逐项复测。
