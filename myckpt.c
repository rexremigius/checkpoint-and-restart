#define _GNU_SOURCE /* Required for 'constructor' attribute (GNU extension) */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <ucontext.h>
#include <assert.h>
#include <asm/prctl.h>        /* Definition of ARCH_* constants */
#include <sys/syscall.h>      /* Definition of SYS_* constants */
int main(int, char *[]);

// The 'context' variable includes the register values to be saved and restored
ucontext_t context;

#define NAME_LEN 100
struct ckpt_segment
{
  void *start_address;
  void *end_address;
  int read, write, execute;
  int is_register_context;
  int data_size;       // Size of DATA after this HEADER.
  char name[NAME_LEN]; // Optional (used only for debugging)
};

struct proc_maps_line
{
  void *start;
  void *end;
  char rwxp[4];
  int read, write, execute; // Not used in this version of the code
  char name[NAME_LEN];      // for debugging only
};
// Returns 0 on success
int match_one_line(int proc_maps_fd,
                   struct proc_maps_line *proc_maps_line, char *filename)
{
  unsigned long int start, end;
  char rwxp[4];
  char tmp[10];
  int tmp_stdin = dup(0); // Make a copy of stdin
  dup2(proc_maps_fd, 0);  // Duplicate proc_maps_fd to stdin
  // scanf() reads stdin (fd:0). It's a dup of proc_maps_fd ('same struct file').
  int rc = scanf("%lx-%lx %4c %*s %*s %*[0-9 ]%[^\n]\n",
                 &start, &end, rwxp, filename);
  // fseek() removes the EOF indicator on stdin for any future calls to scanf().
  assert(fseek(stdin, 0, SEEK_CUR) == 0);
  dup2(tmp_stdin, 0); // Restore original stdin; proc_maps_fd offset was advanced.
  close(tmp_stdin);
  if (rc == EOF || rc == 0)
  {
    proc_maps_line->start = NULL;
    proc_maps_line->end = NULL;
    return EOF;
  }
  if (rc == 3)
  { // if no filename on /proc/self/maps line:
    strncpy(proc_maps_line->name,
            "ANONYMOUS_SEGMENT", strlen("ANONYMOUS_SEGMENT") + 1);
  }
  else
  {
    assert(rc == 4);
    strncpy(proc_maps_line->name, filename, NAME_LEN - 1);
    proc_maps_line->name[NAME_LEN - 1] = '\0';
  }
  proc_maps_line->start = (void *)start;
  proc_maps_line->end = (void *)end;
  memcpy(proc_maps_line->rwxp, rwxp, 4);
  return 0;
}

// This might cause scanf to call mmap().  If this is a problem,
//   you could call it a second time, and scanf() can re-use the
//   previous memory, instead of mmap'ing more.
int proc_self_maps(struct proc_maps_line proc_maps[])
{
  // NOTE:  fopen calls malloc() and potentially extends the heap segment.
  int proc_maps_fd = open("/proc/self/maps", O_RDONLY);
  char filename[100]; // for debugging
  int i = 0;
  int rc = -2; // any value that will not terminate the 'for' loop.
  for (i = 0; rc != EOF; i++)
  {
    rc = match_one_line(proc_maps_fd, &proc_maps[i], filename);
#ifdef DEBUG
    if (rc == 0)
    {
      printf("proc_self_maps: filename: %s\n", filename); // for debugging
    }
#endif
  }
  close(proc_maps_fd);
  return 0;
}

void write_ckpt(struct proc_maps_line *proc_maps,int myckpt) 
{
  proc_self_maps(proc_maps);
  struct ckpt_segment header = {0};
  int total_size = 0;
  int i = 0;
  int total = 0;
  int inside_count = 0;
  for (i = 0; proc_maps[i].start != NULL; i++)
  {
    if ((proc_maps[i].rwxp[0] != 'r') || (strstr(proc_maps[i].name, "[vvar]") || strstr(proc_maps[i].name, "[vsyscall]")))
    {
      continue;
    }
    else
    {
      inside_count++;
      header.start_address = proc_maps[i].start;
      header.end_address = proc_maps[i].end;
      header.read = proc_maps[i].rwxp[0];
      header.write = proc_maps[i].rwxp[1];
      header.execute = proc_maps[i].rwxp[2];
      header.is_register_context = 0;
      strncpy(header.name, proc_maps[i].name, NAME_LEN - 1);
      header.name[NAME_LEN - 1] = '\0';
      header.data_size = ((char *)proc_maps[i].end - (char *)proc_maps[i].start);
      printf("-----------------------------------------------------------------------\n");
      printf("Name : %s | Address-range: %p - %p | Data.size : %d | rwxp : (%c %c %c)\n",
             header.name, header.start_address, header.end_address, header.data_size, header.read, header.write, header.execute);
      int header_size = 0;
      while (header_size < sizeof(header))
      {
        int rc = write(myckpt, ((char *)(&header) + header_size), (sizeof(header) - header_size));
        if (rc == -1)
        {
          perror("write header\n");
          exit(1);
        }
        header_size += rc;
      }
      int data_size = write(myckpt, (header.start_address), (header.data_size));
      while (data_size < header.data_size)
      {
        int rc = write(myckpt, (&header.start_address + data_size), (header.data_size - data_size));
        if (rc == -1)
        {
          perror("write data\n");
          exit(1);
        }
        data_size += rc;
      }
    }
  }
  // context data - register values
  
  inside_count++;
  header.start_address = NULL;
  header.end_address = NULL;
  header.is_register_context = 1;
  header.data_size = sizeof(context);
  header.name;
  int header_size = write(myckpt, &header, sizeof(header));
  while (header_size < sizeof(header))
  {
    int rc = write(myckpt, ((char *)(&header) + header_size), (sizeof(header) - header_size));
    if (rc == -1)
    {
      perror("write head - context \n");
      exit(1);
    }
    header_size += rc;
  }
  printf("-----------------------------------------------------------------------\n");
  printf("Name : %s | Address-range: %p - %p | Data.size : %d | rwxp : (%c %c %c)\n",
         header.name, header.start_address, header.end_address, header.data_size, header.read, header.write, header.execute);
  total_size += sizeof(header);
  int data_size = write(myckpt, &context, sizeof(context));
  while (data_size < sizeof(context))
  {
    int rc = write(myckpt, ((char *)(&context) + data_size), (sizeof(context) - data_size));
    if (rc == -1)
    {
      perror("write data - context \n");
      exit(1);
    }
    data_size += rc;
  }

  printf("inside count : %d\n", inside_count);

  if (total_size != -1)
  {
    printf("***************File write success***************\n");
  }
  else
  {
    printf("**************File write failed*****************\n");
  }
  close(myckpt);
}
void signal_handler(int signal)
{
  printf("****************SIGNAL HANDLER CALLED*************\n");
  static int is_restart;
  is_restart=0;
  unsigned long saved_fs;
  syscall(SYS_arch_prctl, ARCH_GET_FS, &saved_fs);
  getcontext(&context);
  syscall(SYS_arch_prctl, ARCH_SET_FS, saved_fs);
  printf("getContext $pc : %p\n",context.uc_mcontext.gregs[REG_RIP]);
  if(is_restart==1){
    is_restart=0;
    printf("****************  RESTARTING  ******************\n");
    // sleep(15);
    return;
  }
  else{
    printf("****** WRITING CHECKPOINT IMAGE FILE ***********\n");
    is_restart=1;
    char *filename = "myckpt.dat";
    int myckpt = open(filename, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);
    // proc/self/maps - memory segments
    struct proc_maps_line proc_maps[1000];
    write_ckpt(proc_maps,myckpt);
  }
}

#ifdef LOOKUP_MAIN_SYMBOL
typedef void *(*main_ptr_t)(char *, char *[]);
void *get_main_address(char *target)
{
  char command[100];
  long unsigned int main_address;
  snprintf(command, sizeof command, "nm %s | grep ' main$'", target);
  FILE *cmd = popen(command, "r");
  fscanf(cmd, "%x", (void *)&main_address);
  return (void *)main_address;
}
#endif

void __attribute__((constructor))
my_constructor()
{
  signal(SIGUSR2, &signal_handler);
  pid_t pid = getpid();
  printf("Process ID : %d\n", pid);
  fprintf(stderr, "**************************************\n"
                  "*** TRANSPARENT CHECKPOINT PACKAGE ***\n"
                  "**************************************\n");

  char *argv[] = {"UNKNOWN", "12345", NULL};
  argv[0] = getenv("TARGET");
  argv[1] = getenv("VALUE");
#ifdef LOOKUP_MAIN_SYMBOL
  // If the target was cmopiled with -rdynamic in 'gcc', then we don't
  //   need this code.  If we didn't use -rdynamic, then this code would
  //   find the address of 'main()' by more obscure means.
  main_ptr_t = get_main_address(getenv("TARGET"));
  (*main_ptr_t)(argv /* argc */ 2, argv);
#endif
  // This assumes that our target was compiled with the -rdynamic to gcc.
  // Otherwise, we would define LOOKUP_MAIN_SYMBOL in this code.
#ifndef LOOKUP_MAIN_SYMBOL
  main(/* argc */ 2, argv);
#endif
  // The constructor exits now.  Otherwise, if it returns, then the linker
  // will then call 'main()' in the normal way.
  exit(0);
}

