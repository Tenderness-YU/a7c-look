#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""seq_defocus_judge.py — ⑤ 背景虚化：0x305→0x1EC 判定序列脚本（任务 B1）

性质：序列编排器 + 离线自检。真机 I/O 必须由持通道专职代理注入 backend（B-4 批准后），
本脚本自身**零 USB / 零相机通道**（红线：禁 jget/jput/pmca）。

序列（一次定论 OK_NG，派工表 §4-5a / impl-05 §3.1）：
  S0  只读基线：读 0x305（1B）与 0x1EC（4B）当前值，留证
  S1  置 0x305 = 控制模式候选值（离线反汇编已证值域，见 FACT 表）
  S2  逐档写 0x1EC = 0/1/2（三档，App 值域 [F]）
  S3  每档后等 MSGID_NOTIFY_BACKGROUND_DEFOCUS_OK_NG_EVT 回执 → 判 OK/NG
  S4  判定落盘：OK=合成管道存在（继续三档观感）；NG=止步封存（S 级证伪）
  S5  还原：写回 S0 基线值（必做）；异常回滚也走这步

用法：
  python seq_defocus_judge.py --dry-run          # 默认：离线自检 + 打印序列（零通道）
  python seq_defocus_judge.py --emit-table       # 输出三档映射表框架（空格待填）
  python seq_defocus_judge.py --run --backend X  # 真机执行（需注入 backend，见 IOBackend）
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

# ===== FACT 常量（全部有 2.03 反汇编证据；禁止改动） =====
PARAMID_CONTROL_MODE = 0x305      # [F] movw 与 CONRTOL 命名日志同基本块（0x51D796）
PARAMID_DEFUSE_LEVEL = 0x1EC      # [F] 0x73B092 映射函数被 LevelAction 直调
PARAMID_CONTROL_MODE_WIDTH = 1    # [F] 经 0x418540 读（strb 1 字节通道）
PARAMID_DEFUSE_LEVEL_WIDTH = 4    # [F] u32 家族（ParamRead4 同类）；真机读回按 u32 解
VALUEID_LEVEL = {0: 0x182, 1: 0x183, 2: 0x184}   # [F] 0x73B092 switch
LEVEL_APP_DOMAIN = (0, 1, 2)                    # [F] 同上，域外 ret=0 拒绝
MSGID_OK_NG_EVT = None            # [U] 数值未钉（字符串 "DEFOCUS_OK_NG_EVT" 在，
                                  #      msgid 数值等真机/后续扫描——不猜）
# 0x305 合法值域：0x51D774 读 1B 后经 0x485A44 归一（==1?1:0）再发 MSG 0x96FB [F]。
# 写侧允许值域 [U]：归一化提示有效面可能就是 {0,1}，但 0x48598C 集群另有 0/1/2 三档映射
# （0x2EA/0x2E9/0x403）语义未定关联——判定序列按「先 1（开）后 0（关）」二值试，
# 若 0x305 读回出现第三值再扩（不猜、不扫写邻近 id）。
CONTROL_MODE_CANDIDATES = (1, 0)  # 试序：先置 1（疑似开），NG 再试 0

ACTION_LEVEL_FN = 0x732320        # [F] Level Action 入口（this, level）；注意非 0x73232C
ACTION_LEVEL_FN_NOTE = "0x73232C 是该函数中部标签，函数入口 0x732320 [F]"
MAP_FN_LEVEL = 0x73B092           # [F] App→VALUEID 映射（0x73B092 是内嵌入口）
CTRL_FN = 0x51D774                # [F] 0x305 读取+MSG 0x96FB（impl-05 记 0x51D784 为中部，勘正）
SEQ_SET_FN = 0xB31308             # [F] SequenceSetBackgroundDefocusLevel（12B 签名唯一）
SIG12_SEQ_SET = "7844b5f755f82046a1694ff2"   # [F] 12B 唯一


class IOBackend:
    """真机 I/O 抽象接口（由持通道专职代理实现；本仓库只定义协议）。

    红线（实现者必须遵守）：
      - 单 USB 进程；有界超时；读-验-写三步留证
      - 任何写操作前 id 断言：PARAMID ∈ {0x305, 0x1EC}，严禁邻近扫写
      - 写 0x1EC 属 RAM 层试写（断电恢复）；写 0x305 同
      - 回滚失败 / 读写异常 → 立即中止并 S5 还原，不重试超 3 次
    """

    def read_param(self, paramid: int, width: int) -> int:
        raise NotImplementedError("真机 backend 未注入（红线：本脚本不自建通道）")

    def write_param(self, paramid: int, value: int, width: int) -> int:
        raise NotImplementedError("真机 backend 未注入（红线：本脚本不自建通道）")

    def wait_ok_ng(self, timeout_s: float) -> str:
        """等 MSGID_NOTIFY_BACKGROUND_DEFOCUS_OK_NG_EVT 回执。

        返回 'OK' / 'NG' / 'TIMEOUT' / 'UNKNOWN(<raw>)'。
        判读口径见 doc-5 §OK_NG 判读。
        """
        raise NotImplementedError("真机 backend 未注入")


def dry_run_selfcheck() -> None:
    print("## 离线自检（零通道）")
    print("  PARAMID 0x305 = 0x%X  宽度 %dB  [%s]"
          % (PARAMID_CONTROL_MODE, PARAMID_CONTROL_MODE_WIDTH, "F"))
    print("  PARAMID 0x1EC = 0x%X  宽度 %dB  [%s]"
          % (PARAMID_DEFUSE_LEVEL, PARAMID_DEFUSE_LEVEL_WIDTH, "F"))
    print("  0x1EC 值域 %s → VALUEID %s  [F] @0x%X"
          % (LEVEL_APP_DOMAIN, {k: hex(v) for k, v in VALUEID_LEVEL.items()}, MAP_FN_LEVEL))
    print("  Level Action 入口 0x%X（%s）" % (ACTION_LEVEL_FN, ACTION_LEVEL_FN_NOTE))
    print("  0x305 控制函数 0x%X（impl-05 旧记 0x51D784=中部，已勘正）" % CTRL_FN)
    print("  SequenceSetBackgroundDefocusLevel 0x%X  12B sig=%s 唯一✓" % (SEQ_SET_FN, SIG12_SEQ_SET))
    print("  OK_NG msgid 数值 [U] 不猜 —— 回执按事件名匹配，数值真机钉")
    print("  0x305 试序 %s （先开后关；第三值待证）" % (CONTROL_MODE_CANDIDATES,))
    print()
    print("## 判定序列（dry-run 打印，真机执行需 --run --backend）")
    steps = [
        ("S0", "只读基线", "read(0x305,1B) + read(0x1EC,4B) → 记 v305_0 / v1ec_0"),
        ("S1", "置控制模式", "对每个 c ∈ %s: write(0x305,c,1B) → 读回断言==c" % (CONTROL_MODE_CANDIDATES,)),
        ("S2", "逐档试档位", "对每个 lv ∈ %s: write(0x1EC,lv,4B) → 读回断言==lv" % (LEVEL_APP_DOMAIN,)),
        ("S3", "等回执", "wait_ok_ng() → OK/NG/TIMEOUT，逐档留证"),
        ("S4", "一次定论", "任一档 OK → 记「管道存在」继续；全部 NG/超时 → 记「止步」封存（S 级证伪）"),
        ("S5", "还原（必做）", "write(0x305,v305_0) + write(0x1EC,v1ec_0) → 读回断言；拔电池 30s+ 才算硬还原"),
    ]
    for sid, name, detail in steps:
        print("  %s  %-8s %s" % (sid, name, detail))
    print()
    print("  中止条件（fail-closed，任一触发即跳 S5）：")
    print("    - 读失败 / 读回≠写值（连续 2 次）")
    print("    - OK_NG 连续 3 次 TIMEOUT")
    print("    - backend 抛异常 / 通道断开")
    print("  熔断（look-kit 三道熔断精神）：连续 3 次会话 R 失败 → 封存本项实验（flag 可解锁）")


def emit_table() -> None:
    """输出三档数值映射表框架（表头+空格+填表说明；数值等真机，不许编）。"""
    print("## ⑤ 三档数值映射表（框架 —— 待真机填写）")
    print()
    print("填表说明：")
    print("  1. 「真机读回 0x1EC」列：S0/S2 步读回值逐档记录（写 0/1/2 后各自读回）。")
    print("  2. 「OK_NG 回执」列：S3 步每档回执原文（OK/NG/TIMEOUT/UNKNOWN）。")
    print("  3. 「画面观感」列：真机目视（LOW/MID/HIGH 差异是否可辨），只记观察不推断。")
    print("  4. 「VALUEID 名对位」列：真机确认 0x182/0x183/0x184 ↔ LOW/MID/HIGH 顺序。")
    print("     （离线仅有字符串序 LOW@0x10c359b < MID@0x10c35ba < HIGH@0x10c35d9 的 [I] 推断，")
    print("      数值本身 0/1/2→0x182/0x183/0x184 已 [F]，但语义标签顺序未实证——故留空待填。）")
    print("  5. 禁止预填任何未实测数字；离线 [F] 证据见 doc-5 §证据附录，不进本表。")
    print()
    hdr = ["档位 App 值", "VALUEID [F]", "真机读回 0x1EC", "OK_NG 回执", "画面观感", "VALUEID 名对位"]
    print("| " + " | ".join(hdr) + " |")
    print("|" + "|".join([" --- "] * len(hdr)) + "|")
    for lv in LEVEL_APP_DOMAIN:
        print("| %d | 0x%03X |  |  |  |  |" % (lv, VALUEID_LEVEL[lv]))
    print()
    print("## 0x305 控制模式表（框架）")
    print("| 写入值 | 读回 | 归一化后（0x485A44）[F] | OK_NG/行为 | 语义（开/关/其他）|")
    print("| --- | --- | --- | --- | --- |")
    for c in CONTROL_MODE_CANDIDATES:
        norm = "1" if c == 1 else "0"
        print("| %d |  | %s |  |  |" % (c, norm))
    print("| （其他值） |  | 0 [F] |  | 严禁扫写，只测上表 |")


def run_with_backend(backend: IOBackend) -> int:
    print("## 真机判定序列（backend 已注入）")
    log = []

    def rec(step, msg):
        line = "[%s] %s" % (step, msg)
        print("  " + line)
        log.append(line)

    # S0
    try:
        v305_0 = backend.read_param(PARAMID_CONTROL_MODE, PARAMID_CONTROL_MODE_WIDTH)
        v1ec_0 = backend.read_param(PARAMID_DEFUSE_LEVEL, PARAMID_DEFUSE_LEVEL_WIDTH)
        rec("S0", "基线 0x305=%d 0x1EC=%d" % (v305_0, v1ec_0))
    except Exception as e:
        rec("S0", "读失败 %r → 中止" % e)
        return 2

    verdict = "TIMEOUT-ALL"
    try:
        for c in CONTROL_MODE_CANDIDATES:
            rc = backend.write_param(PARAMID_CONTROL_MODE, c, PARAMID_CONTROL_MODE_WIDTH)
            back = backend.read_param(PARAMID_CONTROL_MODE, PARAMID_CONTROL_MODE_WIDTH)
            rec("S1", "写 0x305=%d rc=%d 读回=%d %s" % (c, rc, back, "✓" if back == c else "✗"))
            if back != c:
                raise RuntimeError("0x305 读回不一致")
            for lv in LEVEL_APP_DOMAIN:
                rc = backend.write_param(PARAMID_DEFUSE_LEVEL, lv, PARAMID_DEFUSE_LEVEL_WIDTH)
                back = backend.read_param(PARAMID_DEFUSE_LEVEL, PARAMID_DEFUSE_LEVEL_WIDTH)
                rec("S2", "写 0x1EC=%d rc=%d 读回=%d %s" % (lv, rc, back, "✓" if back == lv else "✗"))
                if back != lv:
                    raise RuntimeError("0x1EC 读回不一致")
                receipt = backend.wait_ok_ng(2.0)
                rec("S3", "档 %d 回执=%s" % (lv, receipt))
                if receipt == "OK":
                    verdict = "OK"
                    break
                if receipt.startswith("UNKNOWN"):
                    verdict = receipt
            if verdict == "OK":
                break
        rec("S4", "一次定论: %s" % verdict)
    except Exception as e:
        rec("EXC", "%r → 跳 S5 还原" % e)
        verdict = "ABORT"
    finally:
        try:
            backend.write_param(PARAMID_CONTROL_MODE, v305_0, PARAMID_CONTROL_MODE_WIDTH)
            backend.write_param(PARAMID_DEFUSE_LEVEL, v1ec_0, PARAMID_DEFUSE_LEVEL_WIDTH)
            b1 = backend.read_param(PARAMID_CONTROL_MODE, PARAMID_CONTROL_MODE_WIDTH)
            b2 = backend.read_param(PARAMID_DEFUSE_LEVEL, PARAMID_DEFUSE_LEVEL_WIDTH)
            rec("S5", "还原 0x305=%d 0x1EC=%d %s" % (b1, b2, "✓" if (b1, b2) == (v305_0, v1ec_0) else "✗"))
        except Exception as e:
            rec("S5", "还原失败 %r —— 立即拔电池 30s+ 硬还原" % e)

    print()
    print("VERDICT: %s" % verdict)
    print("（NG/ABORT/TIMEOUT-ALL → 按 S 级证伪止步封存；OK → 进三档观感对比）")
    return 0 if verdict == "OK" else 1


def main():
    ap = argparse.ArgumentParser(description="⑤ 0x305→0x1EC 判定序列（默认 dry-run 零通道）")
    ap.add_argument("--dry-run", action="store_true", help="离线自检+打印序列（默认）")
    ap.add_argument("--emit-table", action="store_true", help="输出三档映射表框架")
    ap.add_argument("--run", action="store_true", help="真机执行（必须同时 --backend）")
    ap.add_argument("--backend", default=None, help="IOBackend 实现模块路径（真机专职代理注入）")
    args = ap.parse_args()

    if args.emit_table:
        emit_table()
        return 0
    if args.run:
        if not args.backend:
            print("[!] --run 必须配 --backend（红线：本脚本不自建相机通道）")
            return 2
        import importlib
        mod = importlib.import_module(args.backend)
        backend = mod.BACKEND   # 模块须导出 BACKEND: IOBackend 实例
        return run_with_backend(backend)
    dry_run_selfcheck()
    return 0


if __name__ == "__main__":
    sys.exit(main())
