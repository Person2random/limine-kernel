#include "./context.h"
#include "../../terminal/terminal.h"
void test_thread(void){
  print("Ready to mog all other kernel threads, threadgamy\n");
  for (;;) {
  }
}


extern void ring0_context_switch(struct thread_context* context)
    __attribute__((noreturn));
extern void ring0_context_start(struct thread_context* context)
    __attribute__((noreturn));
extern void ring3_context_switch(struct thread_context* context)
    __attribute__((noreturn));
void context_switch(struct thread_context* context) {
  if((context->cs & 3) == 3){
    ring3_context_switch(context);
  }
  else {
	  ring0_context_switch(context);
  }
}

void context_start(struct thread_context* context) {
  if ((context->cs & 3) == 3) {
    ring3_context_switch(context);
  }
  ring0_context_start(context);
}
