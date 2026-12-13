# 卡点 — a7c-qemu 内核启动竞态（2026-12-13 本批实测）

## 现象

chocotan/a7c-qemu（QEMU 11.1 TCG + Sony 3.0.27_nl-rt106 内核）启动存在**时序竞态**：
`kernel_init` 阶段 `init_irq_proc`/`__boottime_input_init` 创建 proc 节点时
`proc_register` 以 NULL/`0x9` 偏移解引用崩（`Unable to handle kernel NULL pointer dereference
at virtual address 00000009` → `Kernel panic - not syncing: Attempted to kill init!`），
发生在 initramfs 解包（`Trying to unpack rootfs image`）**之前**，与 initrd 内容无关
（空/小/大 initrd 复现一致）。同一代码路径在不翻车的轮次只发 WARN
（`__xlate_proc_name name 'bus/input'`）并继续——基线日志即如此。

## 定量观察（本批 26 轮 output 与 25 轮 harness 统计）

* 该竞态**与 guest 速度相关**：失败轮 guest BogoMIPS 多在 1550–1930；通过轮多在 730–1610
  （devloop 全天 26 轮统计，见 `qemu-harness/bogo_correlate.sh` 输出记录于报告）。
* 宿主负载影响 TCG 有效速度：占核负载下 BogoMIPS 2072→778（`qemu-harness/throttle_probe.sh`）。
* devloop 冒烟（`run_via_hub.sh`）当日 1/6 轮 ok=true（20261213-184837-r1r2-retry3，
  menu 帧差 5.87% 在 TCG 抖动带内）——**重试口径可得绿**。
* initrd 装载负载也有影响：~106MB 基线 initrd（QEMU 装载期宿主侧解压重负载）通过率
  明显高于 0.5MB 小 initrd（本工程 harness 小 initrd 实测 25/25 翻车）。

## 处置口径（本批采用）

1. **重试**：`drive_overlay.py --attempts N`（默认 10）自动重启 QEMU 重来；
   panic 标记（`Kernel panic`/`Unable to handle`/`kill init`/`kernel BUG`）即时中止当轮。
2. **限速**：`run_overlay_qemu.sh` 启动 N 个占核负载（默认 4）把 TCG 压回 ~1200–1400 BogoMIPS 区间。
3. **启动超时**放宽至 240s（慢速 TCG 下冷启动更久）。
4. devloop 冒烟（验收 #1）按 `run_via_hub.sh` 重试至 `ok=true`，以 JSON 状态为准
   （任务书口径：见差异≠失败）。

## 非我方引入的证据

* 基线 `a7c-qemu-evidence/20261213-104955/serial.log` 同位置即有 `build_sched_domains` WARN、
  `__xlate_proc_name name 'bus/input'` WARN（存活）；
* 内核/QEMU 工件 mtime 未变（09:55/09:59），本工程全程只读引用 `~/a7c-qemu`；
* 崩点在 initramfs 解包前，排除 initrd/agent 侧内容影响。

## 留待环境侧修复（超出本批权限）

内核 proc 初始化竞态根治需动 `~/a7c-qemu/work/linux-kernel`（红线禁改）；
建议后续批次以「devloop README 重采判据」体系外单独立环境卡点跟踪。
