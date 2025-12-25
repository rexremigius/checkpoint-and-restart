#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <assert.h>
#include <ucontext.h>

ucontext_t old_registers;
int fd;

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
void do_work(int fd)
{
    struct ckpt_segment header;
    while (1)
    {
        int bytes_read = read(fd, &header, sizeof(header));
        if (bytes_read == 0)
        {
            close(fd); 
            break;
        }
        // Memory segments
        if (fd == -1)
        {
            perror("open error\n");
        }
        if (bytes_read == -1)
        {
            perror("read error\n");
        }

        if (header.is_register_context == 1)
        {   
            read(fd, &old_registers, sizeof(ucontext_t));
        }
        else{

            void *addr = mmap(header.start_address, (size_t)(header.data_size),
            PROT_READ | PROT_WRITE | PROT_EXEC,
            MAP_FIXED| MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            
            if (addr == MAP_FAILED)
            {
                perror("mmap failed");
                exit(1);
            }
            int rc = read(fd,addr,header.data_size);
            while(rc<header.data_size){
                int rc2 = read(fd,(char *)addr+rc,header.data_size-rc);
                rc+=rc2;
            }
            while (bytes_read < sizeof(header))
            {
                int bytes_read_remaining = read(fd, &header + bytes_read, sizeof(header) - bytes_read);
                void *addr = mmap(header.start_address , (size_t)header.data_size,
                PROT_READ | PROT_WRITE | PROT_EXEC,
                MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
                if (addr == MAP_FAILED)
                {
                    perror("mmap failed");
                }
                int rc = read(fd,addr,header.data_size);
                while(rc<header.data_size){
                    int rc2 = read(fd,(char *)addr+rc,header.data_size-rc);
                    rc+=rc2;
                }
                bytes_read += bytes_read_remaining;
            }
        }
    }
}

int main(int argc, char *argv[])
{
    char *filename = argv[1];
    fd = open(filename, O_RDONLY);
    if (fd == -1)
    {
        perror("File error");
    }
    else
    {
        printf("************************************************\n");
        void* addr = mmap((void*)0x6000000,(size_t) 0x1000000, PROT_READ | PROT_WRITE,MAP_FIXED| MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        printf("stack addr set!\n");
        if(addr == MAP_FAILED){
        perror("mmap stack failed");
        exit(1);
        }
        void *stack_ptr = (void* )0x6000000 + 0x1000000 - 16;
        asm volatile ("mov %0,%%rsp;" : : "g" (stack_ptr) : "memory");
        printf("stack pointer set!\n");
        printf("************************************************\n");
        do_work(fd);
        printf("memory segments &registers retrieved!\n");
        printf("setContext $pc : %p\n",old_registers.uc_mcontext.gregs[REG_RIP]);
        printf("************************************************\n");
        setcontext(&old_registers);
    }
    return 0;
}
