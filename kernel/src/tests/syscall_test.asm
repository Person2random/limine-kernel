bits 64

global syscall_test

syscall_test:
	mov rax,1
	int 128

