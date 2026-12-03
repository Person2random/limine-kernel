#include "ipc.h"
#include "kmalloc/kmalloc.h"
struct file_buffer* create_file_buffer(){
	struct file_buffer* fbuf = (struct file_buffer*)kmalloc(sizeof(struct file_buffer));
	if(fbuf == 0 || fbuf == NULL){
		return NULL;
	}
	char* buffer = (char*)kmalloc(FILE_BUF_SIZE);
	if(buffer == NULL || buffer == 0){
		kfree((void*)fbuf);
		return NULL;
	}
	fbuf->buffer = buffer;
	fbuf->reader_index = 0;
	fbuf->reader_index = 0;
	return fbuf;

}

void free_file_buffer(struct file_buffer* fbuf){
	kfree(fbuf->buffer);
	kfree(fbuf);
	return;
}

struct file_handle* create_file_handle(struct file_buffer* fbuf,enum file_role role,uint64_t owner_tid  ){
	struct file_handle* fh = (struct file_handle*)kmalloc(sizeof(struct file_handle));

	fh->file_buf = fbuf;
	fh->owner_tid = owner_tid;
	fh->role = role;
	return fh;
}

void free_file_handle(struct file_handle* fh){
	free_file_buffer(fh->file_buf);
	kfree(fh);
	return;
}




