#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <assert.h>
#include <ucontext.h>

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

void *read_ckpt(char *filename)
{
    ucontext_t context;
    int fd = open(filename, O_RDONLY);
    if (fd < 0)
    {
        perror("Open error");
        exit(1);
    }

    struct ckpt_segment header;
    ssize_t rc;

    size_t n_bytes = sizeof(header);
    size_t total_read = 0;
    int count = 0;
    printf("************** READING CHECKPOINT IMAGE FILE **************\n");
    while (1)
    {   
        count++;
        // Memory segments
        int bytes_read = read(fd, &header, sizeof(header));
        if (bytes_read == 0)
        {
            printf("count : %d\n",count-1);
            exit(1);
        }
        printf("-----------------------------------------------------------------------\n");
        printf("Name : %s | Address-range: %p - %p | Data.size : %d | rwxp : (%c %c %c)\n",
            header.name, header.start_address, header.end_address,header.data_size, header.read,header.write,header.execute);
        // Context Data
        if(header.is_register_context==1){
            printf("Register context datasize: %d\n",header.data_size);
            read(fd, &context, sizeof(ucontext_t)); // Reading the context data written to checkpoint file
           printf("Context $sp : %p\n",(void*)context.uc_mcontext.gregs[REG_RSP]);
           printf("Context $pc : %p\n",context.uc_mcontext.gregs[REG_RIP]);
        }
        while (bytes_read < sizeof(header))
        {
            int bytes_read_remaining = read(fd, &header + bytes_read, sizeof(header) - bytes_read);
            printf("-----------------------------------------------------------------------\n");
            printf("Name : %s | Address-range: %p - %p | Data.size : %d | rwxp : (%c %c %c)\n",
                header.name, header.start_address, header.end_address,header.data_size, header.read,header.write,header.execute);
            if(header.is_register_context==1){
                printf("Register context datasize: %d\n",header.data_size);
                read(fd, &context, header.data_size); 
                printf("Context $sp : %p\n",(void*)context.uc_mcontext.gregs[REG_RSP]);
                printf("Context $pc : %lld\n",(void*)context.uc_mcontext.gregs[REG_RIP]);
            }
            bytes_read += bytes_read_remaining;
        }
        if (lseek(fd, header.data_size, SEEK_CUR) == (off_t)-1)
        {
            printf("data skipped");
            close(fd);
            exit(1);
        }
    }
}

int main(int argc, char *argv[])
{
    ucontext_t context;
    char *filename = "myckpt.dat";
    read_ckpt(filename);

    return 0;
}
