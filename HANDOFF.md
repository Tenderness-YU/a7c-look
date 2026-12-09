# 交接（2026-12-10 01:40）

A7C（FW 2.03）纯 RAM 插件。三个模块：菜单（menusfx）、LUT（18 档）、浮层（look）。

## 一、相机里现在装着什么

```
菜单    tools/a7c_menu_deploy.py --so build/menusfx_v4_0031.so
        · 第 2 页两个开关：4K超采 / 1080超采
LUT     tools/install.py --step lut         （18 档）
浮层    tools/a7c_look_inject.py --ver 493  （三横线录像/视频档让位）
```

重启后三件都没了，需按上面三条依次重装（顺序不能乱）。

## 二、已验证的成果（有实测数据）

| 配置 | 输出 | 码率 | 谁能播 |
|---|---|---|---|
| 原生 4K 30p | 3840×2160 8bit 4:2:0 | 98.5M | 全部 |
| 只开 4K超采 | 3840×2160 8bit 4:2:0 | 154.6M | 全部 |
| 只开 1080超采 | 1920×1080 **10bit 4:2:2** | 106M | 仅电脑 |
| 两个都开 | 1920×1080 10bit 4:2:2 | 149.5M | 仅电脑 |

全部 ffmpeg 完整解码零错误。详见 `docs/超采_操作说明.md`。

**做不到（有依据，别再试）**：4K 4:2:2；1080p 60p 超采（上游同代也只到 30p）；
1080p 60p 4:2:2（HD 表 10 行全改仍出 8bit 4:2:0）。

## 三、未完成的两件事

### 1. Fn 菜单触控（差两个键码）

已完成：6 列 × 2 行几何（实测验证）、UP=0x0003 / DOWN=0x0004 / ENTER=0x1AC、
Fn 打开检测（getFnMenuExistenceStatus）、环形步进逻辑（fn_tap 已写好）。

缺：**RIGHT / LEFT 的 OSAL 键码**（0x1AD/0x1AE 无效）。

明天怎么拿：
```
优先：问 waisiwei17（GitHub Issues 或微信 wxid_otx86wdj4kxe22，备注 a7c）
      — 他的 MenuTouchFull v3.2 在 A7C 上做出了 Fn 12 宫格触控
      问题就问一句：「Fn 网格左右方向键的 OSAL 码值是多少」
备选：自己试，**一次只发一个码**（先 0x0005，再 0x0006…）
      ⚠️ 上次批量试 0x0001..0x0008 把相机弄崩过
```
完整记录见 `docs/Fn触控_进展_2026-12-10.md`。代码入口在 `src/look203.c`：
把 `if (0 && state == 5 && ...)` 的 `0 && ` 去掉即启用。

### 2. 屏幕校色（未开始）

只影响 LCD、不影响文件的显示校准：亮度 ±2 / 环境预设 /
监看 Gamma（S-Log3.Cine、S-Log3、S-Log2、HLG→709）/ 分亮度校色 / 对比原色。

上游源码：`work/up_color_cal.c`（48KB，nvp_color_cal.c）。
需要先在 A7C 固件里定位「11-bit 硬件显示管线」的参数地址（build 相关），
再照上游逻辑接。风险低（只碰显示，写错最多花屏，拔电池恢复）。

## 四、必须记住的坑

```
① 写内存一律用 dd 精确偏移（tools/cal_patch.py 的 wr），
   菜单里的 mem_wr_phy 写 HD 行会错位（把档位写成码率块头）
② 超采开关开着时切相机视频档位 → 崩溃重启，必须先关再切
③ 补丁全在 RAM，重启即失效，开关状态读 /dev/mem 真实值（不会说谎）
④ 未知键码不要批量试 —— 会把相机弄崩
⑤ 插着 USB 时打不开 Fn，涉及 Fn 的测试必须拔线做
⑥ 相机 .so 单次上传上限实际 65536（浮层 57KB 能传），32767 是旧假设
⑦ 一层开机只能用 2 次部署（菜单/浮层各算一次），超了要重启
```

## 五、常用命令

```bash
# 开工先跑，确认基线干净
python tools/a7c_status.py

# 菜单
python tools/a7c_menu_deploy.py --so build/menusfx_v4_0031.so

# LUT（18 档）
python tools/install.py --step lut

# 浮层
python tools/a7c_look_inject.py --ver <N> --allow-lut

# 超采补丁状态 / 打 / 回滚
python tools/cal_patch.py --check
python tools/cal_patch.py --apply cfg0_rate
python tools/cal_patch.py --restore cfg0_rate

# 看录像真实参数（本机 ffmpeg）
python -c "import imageio_ffmpeg,subprocess;subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(),'-i','H:/PRIVATE/M4ROOT/CLIP/C0049.MP4'])"
```

## 六、明天建议顺序

```
1. Fn 左右键码（问作者 / 单发试一个码）—— 最快收尾
2. 屏幕校色（先离线定位显示管线地址，再上机）
3. 打包 v1.7 给测试者（含超采开关的完整说明）
```
