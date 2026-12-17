#ifndef USERPROG_SYSCALL_H
#define USERPROG_SYSCALL_H

extern struct lock filesys_lock;
void close_files (void);
void syscall_init (void);

#endif /* userprog/syscall.h */
