#include "idt/idt.h"
#include "sched/sched.h"
#include <ipc/ipc.h>


/*
 *
 *
 * 
SYSCALL NUMBER
  r0  (RAX) - Syscall ID (in)

ARGUMENTS (6)
  r7  (RDI) - Arg 1
  r6  (RSI) - Arg 2
  r2  (RDX) - Arg 3
  r1  (RCX) - Arg 4
  r8  (R8)  - Arg 5
  r9  (R9)  - Arg 6

RETURN VALUES (6)
  r10 (R10) - Return 1 (Primary return / Status / Error code)
  r11 (R11) - Return 2
  r12 (R12) - Return 3
  r13 (R13) - Return 4
  r14 (R14) - Return 5
  r15 (R15) - Return 6

EXCLUDED / DO NOT TOUCH
  r3  (RBX) - Reserved (historically used as PIC/GOT base pointer)
  r4  (RSP) - User stack pointer
  r5  (RBP) - User frame pointer
 *
 *
 *
 */






void handle_syscall(struct interrupt_frame *frame){
	uint64_t syscall_num = frame->rax;
	uint64_t arg1 = frame->rdi;
	struct thread *t = get_current_thread();

	switch(syscall_num){
		//exit syscall
		case 1:
			sched_remove_thread(t);
			break;
		


		//read syscall
		case 2:
			if(arg1 > FILE_DESCS_PER_T){
				frame->r10 = -1;
				break;
			}

			struct file_handle* handle = t->file_descs[arg1];
			char buf;
			frame->r10 = read_c(handle,t->tid,&buf);
			frame->r11 = buf;
			break;
	}
	return;
}

