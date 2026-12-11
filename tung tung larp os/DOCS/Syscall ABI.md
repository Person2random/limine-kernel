Trigger syscall via `int 128`


r1: Syscall number
r2-8: args
r9-15: returns

All of args are preserved, regardless of usage
Don't count on preservation of returns



