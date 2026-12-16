.syntax unified
.thumb
.text
.global cave
cave:
    push {r3, lr}
    ldr  r3, =0x000C0000
1:  subs r3, #1
    bne  1b
    ldr  r0, =0x15010042
    .word 0xF000F800          @ BL placeholder
    pop {r3, lr}
    .hword 0xE000             @ B placeholder
    .ltorg
