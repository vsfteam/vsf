    .syntax unified
    .arm

    .section .vectors, "ax"
    .global _vectors
_vectors:
    b _start
    b _fault_halt
    ldr pc, _swi_addr
    b _fault_halt
    b _fault_halt
    b _fault_halt
    ldr pc, _irq_addr
    b _fault_halt

_swi_addr:
    .word _swi_handler
_irq_addr:
    .word _irq_handler

    .text
    .global _start
    .type _start, %function
_start:
    /* Relocate ARM9 exception vectors to 0x00000000 */
    ldr r0, =_vectors
    mov r1, #0
    ldmia r0!, {r2-r9}
    stmia r1!, {r2-r9}
    ldmia r0!, {r2-r9}
    stmia r1!, {r2-r9}

    /* Setup IRQ mode stack */
    mrs r0, cpsr
    bic r1, r0, #0x1F
    orr r1, r1, #0xD2
    msr cpsr_c, r1
    ldr sp, =_irq_stack_top

    /* Enter SVC mode with IRQ/FIQ masked */
    bic r1, r0, #0x1F
    orr r1, r1, #0xD3
    msr cpsr_c, r1
    ldr sp, =_stack_top

    /* Copy .data when load address differs from VMA */
    ldr r0, =__data_load__
    ldr r1, =__data_start__
    ldr r2, =__data_end__
    cmp r0, r1
    beq 2f
1:
    cmp r1, r2
    ldrlo r3, [r0], #4
    strlo r3, [r1], #4
    blo 1b
2:

    /* Zero-initialize .bss */
    ldr r0, =__bss_start__
    ldr r1, =__bss_end__
    mov r2, #0
3:
    cmp r0, r1
    strlo r2, [r0], #4
    blo 3b

    bl main
    bl versatilepb_exit

_fault_halt:
    mov r0, #1
    bl versatilepb_exit
4:
    b 4b

    .weak versatilepb_exit
    .type versatilepb_exit, %function
versatilepb_exit:
5:
    b 5b

    .weak SWI_Handler
    .type SWI_Handler, %function
SWI_Handler:
    bx lr

_swi_handler:
    stmfd sp!, {r0-r3, r12, lr}
    bl SWI_Handler
    ldmfd sp!, {r0-r3, r12, pc}^

_irq_handler:
    sub lr, lr, #4
    stmfd sp!, {r0-r3, r12, lr}
    bl IRQ_Handler
    ldmfd sp!, {r0-r3, r12, pc}^
