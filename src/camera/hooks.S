    .syntax unified
    .arm
    .section .text.hooks, "ax"
    .global camera_input_orig
camera_input_orig:
    push {r4-r10, lr}          @ displaced first instruction of 0x00BFCFD8
    ldr  pc, =0x00BFCFDC
    .ltorg

@ 0x00B20CAC, shared exit of the aiming code. r4 = player, s18 = reticle speed,
@ s16 = digital pitch step, [sp,#0x18] = new yaw, [sp,#0x5c] = mode.
    .global aim_hook
aim_hook:
    push {r0-r3, r12, lr}
    vmov.f32 s0, s18
    mov  r0, r4
    add  r1, sp, #0x30
    ldr  r2, [sp, #0x74]
    bl   aim_input
    cmp  r0, #0
    vsubne.f32 s16, s16, s16
    pop  {r0-r3, r12, lr}
    ldr  r0, [sp, #0x5c]
    ldr  pc, =0x00B20CB0
    .ltorg
