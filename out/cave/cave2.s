.syntax unified
.thumb
.text
.global cave, bl_ph, b_ph
cave:
    push {r2, r3, lr}
    movs r2, #16
outer_loop:
    ldr  r3, =0x000C0000
inner_loop:
    subs r3, #1
    bne  inner_loop
    subs r2, #1
    bne  outer_loop
    ldr  r0, =0x15010042
bl_ph:
    .word 0xF000F800
    pop {r2, r3, lr}
b_ph:
    .hword 0xE000
    .ltorg
