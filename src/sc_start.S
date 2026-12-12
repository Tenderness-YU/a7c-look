@ 极简启动：main(argc, argv) 后直接 exit，不依赖 libc
        .syntax unified
        .arm
        .global _start
_start:
        ldr     r0, [sp]
        add     r1, sp, #4
        bl      main
        mov     r7, #1
        svc     #0
