@ Still exposure hook of the Safety Shutter (src/zvp_safety_shutter.c, k_safety_stub_bin).
@ Runs on the exposure core at 0x6472B000, called instead of 0x63BD3FDC from 0x63BC9572.
@ r0/r1 = the original arguments, r1 = EC_ctx.
@ Build: clang -target armv7-none-eabi -mcpu=cortex-a5 -mthumb -c tools/safety_still_stub.S
.syntax unified
.cpu cortex-a5
.thumb
.text
.balign 4
stub:
    push    {r4, r5, r6, lr}
    mov     r4, r1
    ldr     r3, lit_orig
    blx     r3                          @ stock "ISO AUTO Min. SS" setup
    ldr     r5, lit_shm
    mcr     p15, #0, r5, c7, c6, #1     @ DCIMVAC: read what Linux wrote
    dsb     sy
    ldrh.w  r6, [r4, #0x50a]
    ldr.w   r3, [r4, #0x2e0]
    ldr     r0, [r5, #0]
    ldr     r1, lit_magic
    cmp     r0, r1
    bne     stats
    subs    r1, r3, #1                  @ 1..3 = movie / S&Q: leave alone
    cmp     r1, #2
    bls     stats
    ldr     r0, [r5, #4]
    tst.w   r0, #2                      @ STILL_ACT
    beq     stats
    ldrh    r1, [r5, #0xc]              @ still_tv
    cbz     r1, stats
    movs    r2, #0                      @ soft part: where Auto ISO starts to rise
    str.w   r2, [r4, #0x500]
    ldr     r2, [r5, #0x10]
    str.w   r2, [r4, #0x504]
    ldr     r2, [r5, #0x14]
    strh.w  r2, [r4, #0x508]
    strh.w  r1, [r4, #0x50a]
    tst.w   r0, #4                      @ HARD: slowest shutter allowed at all
    beq     stats
    ldr.w   r2, [r4, #0x2d8]            @ exposure mode, 1 = A
    cmp     r2, #1
    bne     stats
    ldr.w   r2, [r4, #0x35c]            @ ISO setting, 0 = AUTO
    cbnz    r2, stats
    ldrh.w  r2, [r4, #0x4bc]            @ stock slowest-shutter limit, rewritten every frame
    cmp     r2, r1
    bhs     stats                       @ only ever raise it
    strh.w  r1, [r4, #0x4bc]
stats:
    add.w   r0, r5, #0x20
    ldr     r1, [r0]
    adds    r1, #1
    str     r1, [r0]                    @ hits
    strh    r6, [r0, #4]
    ldrh.w  r2, [r4, #0x50a]
    strh    r2, [r0, #6]
    ldrb.w  r1, [r4, #0x37c]
    ldrb.w  r2, [r4, #0x744]
    strb    r1, [r0, #8]
    strb    r2, [r0, #9]
    strb    r3, [r0, #0xa]
    ldrb.w  r1, [r4, #0x2d8]
    strb    r1, [r0, #0xb]              @ exposure mode
    ldrh.w  r1, [r4, #0x4bc]
    strh    r1, [r0, #0xc]              @ slowest shutter in force
    ldrh.w  r1, [r4, #0x35c]
    strh    r1, [r0, #0xe]              @ ISO setting
    ldr     r2, lit_ae                  @ AE state of the last frame
    ldrh.w  r1, [r2, #0x134]
    strh    r1, [r0, #0x10]             @ exposure error, Q8.8 stops (0 = reachable)
    ldrh.w  r1, [r2, #0x132]
    strh    r1, [r0, #0x12]             @ same, as the M mode readout has it
    ldrh.w  r1, [r2, #0x72]
    strh    r1, [r0, #0x14]             @ darkest and brightest scene the limits can expose
    ldrh.w  r1, [r2, #0x74]
    strh    r1, [r0, #0x16]
    mcr     p15, #0, r0, c7, c10, #1    @ DCCMVAC: let Linux see it
    dsb     sy
    pop     {r4, r5, r6, pc}
    .balign 4
lit_orig:  .word 0x63BD3FDD
lit_shm:   .word 0x6472A000
lit_ae:    .word 0x6448AF6C
lit_magic: .word 0x5A565353
