# 给 AI Agent 的安装指令

> 把本文件整段交给能访问本机文件、能执行命令的 AI Agent，它应当能独立完成安装。

## 你的任务

在这台电脑上，把本仓库的 LOOK 滤镜和快门声菜单装到连接的索尼 A7C 相机上。

**不要跳过检查步骤。每一步都要先确认结果，再继续。**

## 步骤 0：前置检查（不满足就停）

按顺序检查，任何一条不满足都**停下来告诉用户**，不要尝试绕过：

```sh
# 1. 相机连上了吗（MSC 模式）
python tools/verify.py --fw-only
```

```sh
# 2. Python 依赖齐吗
python -c "import usb, libusb_package; print('ok')"
```

如果报 `ModuleNotFoundError`：

```sh
pip install pyusb libusb-package
```

**然后检查固件版本**（这一条最关键）：

```sh
python tools/verify.py
```

看到 `❌ 内核版本` 就立刻停 —— 本仓库的地址表只对应 **ILCE-7C 固件 2.03**（内核 `3.0.27_nl-rt106+`）。其他版本注入会崩，甚至可能让相机反复重启。

## 步骤 1：安装

```sh
python tools/install.py
```

它按顺序做三件事，每件完成才继续：

| 步骤 | 做什么 | 成功标志 |
|---|---|---|
| `menu` | 部署音效菜单（含 LOOK 入口 + 快门声） | 输出 `hb n=1024 vis=0 pg=0` |
| `lut` | 加载内核模块 + 灌 18 档滤镜 | 输出 `commit rc=0` 和 `OK` |
| `overlay` | 注入 LOOK 浮层 | 输出 `完成` 和操作提示 |

**如果某一步失败**，可以只重跑那一步：

```sh
python tools/install.py --step menu
python tools/install.py --step lut
python tools/install.py --step overlay
```

## 步骤 2：验证

```sh
python tools/verify.py
```

期望全部 `✅`。特别看这两行：

- `✅ zvc_fl4 模块` —— 内核模块加载了
- `✅ 浮层库` —— 浮层注入成功

## 步骤 3：告诉用户怎么用

安装完成后，告诉用户：

> 长按 MENU 约 1 秒 → 音效菜单 → 点第 2 行「LOOK滤镜」
>
> - **滤镜页**：上下切档（18 档内置）
> - **微调页**：六项参数，每档独立保存
> - **导入页**：刷新可列出 SD 卡 `A7Cmod/A7CLUT/*.bin`，选中后导入
> - 点「应用」收起浮层，或按一下 MENU

## 失败处理

| 现象 | 原因 | 怎么办 |
|---|---|---|
| 相机重启 | 注入的库崩了 | 重跑 `install.py --step overlay`；连续两次失败就停下报告 |
| 导入报 `-8` | 内核网格配额用尽（累计换包超过上限） | 取出电池等 10 秒再装回，然后重跑 `install.py` |
| `verify.py` 卡在连接 | USB 栈挂死 | 拔插一次 USB 线再试 |
| 菜单能开但列表空 | SD 卡目录不对或 Fsys 缓存旧 | 确认文件在 `A7Cmod/A7CLUT/`，然后拔插一次 SD 卡 |
| 画面变黑白 | 滤镜的 `coef[4..7]` 填了 0（应为 128） | 换一个滤镜包；这是数据问题不是安装问题 |

## 卸载

```sh
python tools/rollback.py --hard
```

它会写一个标记让浮层退场。**彻底恢复原厂需要拔电池**（软关机不算断电，内核模块还在）。

## 红线

- **固件不是 2.03 就不要装**。地址不匹配，后果不可控。
- **不要改 `kmod/zvc_fl4_203.ko`**。它已经打过补丁（网格上限 7→127），改错会导致模块加载失败。
- **不要试图 rmmod**。这个模块是 `[permanent]` 的，卸载只能靠断电。
- **所有改动都在内存里**，断电即恢复，不会写入相机固件分区。
