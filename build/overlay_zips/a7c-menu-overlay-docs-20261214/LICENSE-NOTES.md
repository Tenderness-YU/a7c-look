# LICENSE-NOTES — 授权、版权与免责声明

> 本文件随 a7c-menu-overlay 社区发布包（文档包 / 完整工程包）分发。
> EN summary at the end of each section.

## 1. 本项目代码与文档

本工程（a7c-menu-overlay）的**源码与文档以社区共享用途发布**：供个人学习、研究与非商业
交流使用。欢迎复核、讨论与二次开发；再发布时请保留本声明与出处。如需其他授权用途，
请联系维护者。

> **EN**: Project source code and documentation are released for community sharing — personal
> study, research and non-commercial exchange. Keep this notice and attribution on redistribution.

## 2. 底座引用声明

以下社区项目仅**只读引用其设计与思路**，**无代码平移**（本工程不含其源码、二进制或资源
文件；开发中的本地克隆亦不随发布包分发）：

| 项目 | 引用内容 |
|---|---|
| chanhf/sony-a7c-menu-touch-2.03 | 2.03 触控/钩点设计思路 |
| huannanfeng/a7c-203-look-kit | 创意外观档位数据/思路 |
| tinthien7918 MenuA7C2 | mlv2 叠层与菜单设计思路 |
| waisiwei17 MenuTouchFull | 触控菜单交互设计思路 |
| bionz-x-research | BIONZ 平台研究思路 |

各项目版权归原作者所有，使用其内容请遵循其各自许可证。

> **EN**: The five base community projects above are referenced **read-only for design ideas
> only** — no code, binaries or assets were copied into this project. Copyrights remain with
> their respective authors; follow their own licenses.

## 3. Sony 版权声明

A7C / A7C II 是 Sony Corporation 的产品/商标。开发过程中参照的 **A7C II 截图与资源版权归
Sony 所有**，**仅作开发参照**；**不得分发其二进制、固件、字体、图形资源或任何原厂资产**，
本发布包亦未包含上述任何内容。本发布包 `samples/` 中的截图均为 QEMU / 宿主机自绘叠层的
渲染输出，**非 Sony 原图**。

> **EN**: All A7C II reference screenshots and assets © Sony Corporation, used as development
> reference only. Do not distribute Sony binaries, firmware, fonts or graphic assets — none are
> included in this package. The `samples/` renders are output of our own overlay in QEMU/host
> preview, not Sony imagery.

## 4. 免责声明

* 本工程涉及相机叠层注入，**变砖风险自负**；作者不对任何设备损坏、数据丢失、保修失效或
  其他后果承担责任。
* 本工程与 Sony Corporation **无任何关联**，非官方、未经其授权或背书。
* **仅限个人学习研究用途**；请遵守当地法律与 Sony 软件许可条款。
* **禁止刷固件**：本工程不写机身 flash；任何刷机行为均超出本工程范围与支持范围
  （见 README「上机安装」RAM 优先阶梯铁律）。

> **EN**: Use at your own risk — brick risk included; no warranty whatsoever. Not affiliated
> with or endorsed by Sony. Personal study/research only. Never flash firmware; this project
> does not write camera flash.
