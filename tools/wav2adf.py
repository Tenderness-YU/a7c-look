#!/usr/bin/env python3
"""wav2adf.py - 把任意 WAV 转成相机可用的快门声 .BIN（ADF 32 字节帧）

用法:
    python tools/wav2adf.py 输入.wav 输出.BIN [--max-ms 1050] [--gain-db 0]

输出规格（实测自 SHUTTER1.BIN / long.adf）:
    24000 Hz、单声道、32 字节一帧（1 头字节 + 31 个 int8 残差）、
    长度补到 64 字节整数倍、不超过 32768 字节（相机读取上限）。

ADF 编解码逻辑来自 a7c-port/tools/adf_codec.py（32 字节帧 + 一阶预测器）。
"""
import argparse
import os
import sys
import wave

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                '..', '..', 'a7c-port', 'tools'))
from adf_codec import encode_adf, decode_adf  # noqa: E402

RATE = 24000
FRAME = 32
MAX_BYTES = 32768


def read_wav_mono(path):
    """读 WAV → (int16 单声道样本列表, 原采样率)"""
    with wave.open(path, 'rb') as w:
        nch, rate, width, n = w.getnchannels(), w.getframerate(), w.getsampwidth(), w.getnframes()
        raw = w.readframes(n)
    if width != 2:
        raise SystemExit('只支持 16 位 WAV（当前 %d 位）' % (width * 8))
    total = len(raw) // 2
    samples = [int.from_bytes(raw[i * 2:i * 2 + 2], 'little', signed=True) for i in range(total)]
    if nch > 1:
        mono = [sum(samples[i:i + nch]) // nch for i in range(0, len(samples) - nch + 1, nch)]
    else:
        mono = samples
    return mono, rate


def resample(pcm, src, dst):
    """线性插值重采样（快门声这种短促音够用）"""
    if src == dst or not pcm:
        return pcm
    out_len = int(len(pcm) * dst / src)
    out = []
    for i in range(out_len):
        pos = i * src / dst
        i0 = int(pos)
        i1 = min(i0 + 1, len(pcm) - 1)
        frac = pos - i0
        out.append(int(pcm[i0] * (1 - frac) + pcm[i1] * frac))
    return out


def envelope(pcm, rate, gain_db, fade_in_ms=3.0, fade_out_ms=25.0):
    """增益 + 首尾淡入淡出（避免爆音）"""
    g = 10 ** (gain_db / 20.0)
    n = len(pcm)
    fi = max(1, int(rate * fade_in_ms / 1000))
    fo = max(1, int(rate * fade_out_ms / 1000))
    out = []
    for i, s in enumerate(pcm):
        v = s * g
        if i < fi:
            v *= i / fi
        if i >= n - fo:
            v *= max(0.0, (n - i) / fo)
        out.append(int(v))
    return out


def normalize(pcm, peak=30000):
    m = max(1, max(abs(x) for x in pcm))
    k = peak / m
    return [int(x * k) for x in pcm]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('dst')
    ap.add_argument('--max-ms', type=int, default=1050,
                    help='最长毫秒数（默认 1050，对应 26560 字节，与 SHUTTER1.BIN 同量级）')
    ap.add_argument('--gain-db', type=float, default=0.0)
    a = ap.parse_args()

    pcm, rate = read_wav_mono(a.src)
    print('输入: %d 样本 @ %d Hz (%.2f 秒)' % (len(pcm), rate, len(pcm) / rate))

    pcm = resample(pcm, rate, RATE)
    limit = int(RATE * a.max_ms / 1000)
    if len(pcm) > limit:
        pcm = pcm[:limit]
    print('重采样后: %d 样本 @ %d Hz (%.2f 秒)' % (len(pcm), RATE, len(pcm) / RATE))

    pcm = normalize(pcm)
    pcm = envelope(pcm, RATE, a.gain_db)

    # 相机只接受 mode=0 的帧（帧头 00/06/08）；mode=1 的 0x10 会让音频通道崩
    blob = bytearray(encode_adf(pcm, modes=(0,)))
    while len(blob) % 64:                 # 补到 64 字节整数倍
        blob += b'\x00'
    if len(blob) > MAX_BYTES:
        raise SystemExit('结果 %d 字节，超过上限 %d，请减小 --max-ms' % (len(blob), MAX_BYTES))

    with open(a.dst, 'wb') as f:
        f.write(blob)

    back = decode_adf(bytes(blob))
    print('输出: %s  %d 字节  %d 帧  %.2f 秒' %
          (a.dst, len(blob), len(blob) // FRAME, len(back) / RATE))
    print('回读峰值: %d（满量程 32767）' % max(abs(x) for x in back))


if __name__ == '__main__':
    main()
