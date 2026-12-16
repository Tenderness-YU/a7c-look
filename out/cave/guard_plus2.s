.syntax unified
.thumb
.text
.global cave, p1, p2, p3, path
cave:
    push {r0, r1, r2, r3, r7, lr}
    adr  r0, path
    movs r1, #0
    movs r7, #33
    svc  #0
    cmp  r0, #0
    beq  visible
    pop  {r0, r1, r2, r3, r7, lr}
    cmp  r6, #0
    bne  cont1
p1: .word 0
cont1:
p2: .word 0
visible:
    pop  {r0, r1, r2, r3, r7, lr}
p3: .word 0
.align 2
path: .asciz "/tmp_bt/mlv2/a7c2_vis"
.align 2
