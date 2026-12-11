#include "idt/idt.h"
#include "sched/sched.h"

void handle_syscall(struct interrupt_frame *frame){
	uint64_t syscall_num = frame->rax;
	switch(syscall_num){
		case 1:
			print("A");
			struct thread *t = get_current_thread();
			sched_remove_thread(t);
			break;
	}
	return;
}

