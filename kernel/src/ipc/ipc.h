#ifndef IPC_H
#define IPC_H
#include <stddef.h>
#include <stdint.h>
#define FILE_BUF_SIZE 4096


enum file_role {
	WRITER,
	READER
};

struct file_buffer {
	char* buffer;

	uint64_t writer_index;
	uint64_t reader_index;
};

struct file_handle {
	struct file_buffer* file_buf;
	enum file_role role;
	uint64_t owner_tid;

};


#endif
