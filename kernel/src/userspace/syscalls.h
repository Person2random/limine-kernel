#ifndef SYSCALLS_H
#define SYSCALLS_H
#include "idt/idt.h"
void handle_syscall(struct interrupt_frame *frame);

#endif
