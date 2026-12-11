相机音效表实测（2026-12-11，/usr/share/avsystemsound/beeplist.txt）

FILE PATH 行: /usr/share/avsystemsound/
条目格式: BEEP_ID_SHA 0x0002 PIN Dslr_Emnt_Shutter_Sha.bin AA_RT 6 2 0 0 0
字段: BeepID_Name, BeepID_Number, MemoryType, FileName, RsrcAcsType, Priority, KindID, continuous, contLength, contFirstLength

chooseBeepListPath: 1→/tmp/beeplist.txt 2→/mnt/beeplist.txt else→/usr/share/avsystemsound/beeplist.txt
字符串 VA: 0xEF58AC / 0xEF58BE / 0xEF58D0

引用定位结论：ldr+add,pc 扫描 / 字面量 / 重定位 / movw-movt 四种均未命中
