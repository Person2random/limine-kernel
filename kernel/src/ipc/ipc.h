#ifndef IPC_H
#define IPC_H
#include <stdint.h>
enum file_role {
	WRITER,
	READER
};

struct file_buffer {
	char buf[4096];
};

struct file_handle {
	enum file_role role;
	uint64_t owner_tid;

};


#endif
