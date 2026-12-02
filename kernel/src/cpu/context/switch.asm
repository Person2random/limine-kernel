bits 64
; Restore the saved context and resume through the architectural iret frame.
global ring0_context_switch
global ring3_context_switch
ring0_context_switch:
    cli
    mov rax, rdi
    mov rsp, [rax + 144]
    push qword [rax + 136]
    push qword [rax + 128]
    push qword [rax + 120]
    jmp restore_context_registers

ring3_context_switch:
    cli
    mov rax, rdi
    mov rsp, [rax + 144]
    push qword [rax + 152]
    push qword [rax + 144]
    push qword [rax + 136]
    push qword [rax + 128]
    push qword [rax + 120]

restore_context_registers:
    mov r15, [rax]
    mov r14, [rax + 8]
    mov r13, [rax + 16]
    mov r12, [rax + 24]
    mov r11, [rax + 32]
    mov r10, [rax + 40]
    mov r9, [rax + 48]
    mov r8, [rax + 56]
    mov rbp, [rax + 64]
    mov rsi, [rax + 80]
    mov rdx, [rax + 88]
    mov rcx, [rax + 96]
    mov rbx, [rax + 104]
    mov rdi, [rax + 72]
    mov rax, [rax + 112]
    iretq
