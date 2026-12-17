#include "userprog/syscall.h"
#include <stdio.h>
#include <syscall-nr.h>
#include "devices/input.h"
#include "devices/shutdown.h"
#include "filesys/file.h"
#include "filesys/filesys.h"
#include "threads/interrupt.h"
#include "threads/palloc.h"
#include "threads/synch.h"
#include "threads/thread.h"
#include "threads/vaddr.h"
#include "userprog/pagedir.h"
#include "userprog/process.h"

#define FD_LIMIT (PGSIZE / sizeof (struct file *))
struct lock filesys_lock;
static void syscall_handler (struct intr_frame *);

void
syscall_init (void)
{
  lock_init (&filesys_lock);
  intr_register_int (0x30, 3, INTR_ON, syscall_handler, "syscall");
}

/* Validate before taking the file system lock.  Pages stay mapped
   throughout a call because each process has a single thread. */
static void
check_range (const void *ptr, size_t size, bool writable)
{
  uintptr_t start = (uintptr_t) ptr;
  uint32_t *pd = thread_current ()->pagedir;
  if (!size)
    return;
  if (!is_user_vaddr (ptr) || size > (uintptr_t) PHYS_BASE - start)
    thread_exit ();
  for (uintptr_t p = (uintptr_t) pg_round_down (ptr); p < start + size; p += PGSIZE)
    if (!pagedir_get_page (pd, (void *) p)
        || (writable && !pagedir_writable (pd, (void *) p)))
      thread_exit ();
}

static void
check_string (const char *s)
{
  do
    {
      check_range (s, 1, false);
      do
        {
          if (!*s++)
            return;
        }
      while (pg_ofs (s));
    }
  while (true);
}

void
close_files (void)
{
  struct thread *t = thread_current ();
  lock_acquire (&filesys_lock);
  file_close (t->executable);
  if (t->fds)
    {
      for (unsigned i = 2; i < FD_LIMIT; i++)
        file_close (t->fds[i]);
      palloc_free_page (t->fds);
    }
  lock_release (&filesys_lock);
}

static int
open_file (const char *name)
{
  struct thread *t = thread_current ();
  if (!t->fds)
    t->fds = palloc_get_page (PAL_ZERO);
  if (t->fds)
    for (unsigned i = 2; i < FD_LIMIT; i++)
      if (!t->fds[i])
        {
          t->fds[i] = filesys_open (name);
          return t->fds[i] ? (int) i : -1;
        }
  return -1;
}

static void
syscall_handler (struct intr_frame *f)
{
  static const unsigned nargs[] = {0, 1, 1, 1, 2, 1, 1, 1, 3, 3, 2, 1, 1};
  uint32_t *args = f->esp;
  struct thread *t = thread_current ();
  check_range (args, sizeof *args, false);
  unsigned call = *args++;
  if (call > SYS_CLOSE)
    thread_exit ();
  check_range (args, nargs[call] * sizeof *args, false);
  if (call == SYS_HALT)
    shutdown_power_off ();

  unsigned fd = args[0];
  const char *name = (const char *) fd;
  void *buf = NULL;
  unsigned size = 0;
  if (call == SYS_EXEC || call == SYS_CREATE || call == SYS_REMOVE || call == SYS_OPEN)
    check_string (name);
  switch (call)
    {
    case SYS_EXIT:
      t->exit_status = (int) fd;
      thread_exit ();
    case SYS_EXEC:
      f->eax = process_execute (name);
      return;
    case SYS_WAIT:
      f->eax = process_wait (fd);
      return;
    case SYS_READ:
    case SYS_WRITE:
      buf = (void *) args[1];
      size = args[2];
      check_range (buf, size, call == SYS_READ);
      if (call == SYS_WRITE && fd == 1)
        {
          putbuf (buf, size);
          f->eax = size;
          return;
        }
      if (call == SYS_READ && fd == 0)
        {
          for (unsigned i = 0; i < size; i++)
            ((char *) buf)[i] = input_getc ();
          f->eax = size;
          return;
        }
      break;
    }

  struct file *file = t->fds && fd < FD_LIMIT ? t->fds[fd] : NULL;
  f->eax = -1;
  if (call >= SYS_FILESIZE && !file)
    return;
  lock_acquire (&filesys_lock);
  switch (call)
    {
    case SYS_CREATE:
      f->eax = filesys_create (name, args[1]);
      break;
    case SYS_REMOVE:
      f->eax = filesys_remove (name);
      break;
    case SYS_OPEN:
      f->eax = open_file (name);
      break;
    case SYS_FILESIZE:
      f->eax = file_length (file);
      break;
    case SYS_READ:
      f->eax = file_read (file, buf, size);
      break;
    case SYS_WRITE:
      f->eax = file_write (file, buf, size);
      break;
    case SYS_SEEK:
      if ((int) args[1] >= 0)
        file_seek (file, args[1]);
      break;
    case SYS_TELL:
      f->eax = file_tell (file);
      break;
    case SYS_CLOSE:
      file_close (file);
      t->fds[fd] = NULL;
      break;
    }
  lock_release (&filesys_lock);
}
