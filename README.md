# Transparent Checkpointing Package

## Overview

This project implements **checkpoint-restart**, a fundamental systems technique that allows you to save the complete state of a running process to a file and later restore it from that exact point. This is achieved through signal handling, context preservation, and memory management—key concepts in systems programming.

### What is Checkpoint-Restart?

Checkpoint-restart enables:
- **Saving process state**: Capture all memory segments and register values at any moment
- **Restoring execution**: Resume from the checkpoint at the exact same point with the same memory layout
- **Transparent operation**: Works with unmodified target programs through `LD_PRELOAD`

### Real-World Applications

- **HPC (High-Performance Computing)**: Long-running jobs on supercomputers can checkpoint periodically and recover from failures
- **Container & Cloud**: Docker and Kubernetes use these techniques for live migration
- **Debugging**: Freeze complex program states and inspect them without restarting
- **Fault Tolerance**: Critical systems (finance, healthcare, infrastructure) use checkpoint-restart for graceful recovery


---

## Project Components

### 1. **libckpt.so** - Preloaded Library
- Constructor function that registers a `SIGUSR2` signal handler
- Signal handler captures process state using `getcontext()`
- Reads memory layout from `/proc/self/maps`
- Serializes all memory segments to checkpoint file (`myckpt.dat`)

### 2. **test_ckpt** - Checkpoint Control Program
- Uses `LD_PRELOAD` to load `libckpt.so` into a target executable
- Allows transparent checkpointing without modifying the target program
- Triggered via `kill -12 <PID>` (SIGUSR2 signal)

### 3. **restart** - Recovery Program
- Statically compiled to avoid address space conflicts
- Reads checkpoint image file (`myckpt.dat`)
- Restores memory segments using `mmap()` with `MAP_FIXED`
- Restores registers and jumps back to original program counter using `setcontext()`

### 4. **Test Programs**
- `prime-test`: Searches for prime numbers (compute-intensive)
- `counting-test`: Simple counter (I/O-intensive)

---

## Key Systems Concepts

### getcontext/setcontext
- `getcontext()` captures all CPU registers and execution state
- `setcontext()` restores that state, effectively "teleporting" execution back to the checkpoint point
- Enables seamless transition between checkpoint and restart phases

### Signal Handlers & LD_PRELOAD
- `LD_PRELOAD` forces dynamic linking to load custom library first
- Constructor functions execute before `main()` — perfect for registering signal handlers
- Signal handlers interrupt execution asynchronously to trigger checkpoint

### Memory Management
- `/proc/self/maps` reveals all memory segments (text, data, heap, stack, shared libraries)
- `mmap()` with `MAP_FIXED` allows restoring exact addresses
- Checkpoint file uses header-data format for each memory segment

### Checkpoint File Format

```
HEADER1 (segment metadata)
  - start_address, end_address
  - permissions (read, write, execute)
  - data_size
  - segment name (e.g., "[heap]", "[stack]")
DATA1 (actual memory content)

HEADER2
DATA2

...

HEADER_CONTEXT (register state)
DATA_CONTEXT (ucontext_t)
```

---

## How It Works

### Phase 1: Checkpoint
1. User sends `kill -12 <PID>` to target process
2. Signal handler in `libckpt.so` is invoked
3. `getcontext()` captures all registers and CPU state
4. `/proc/self/maps` is read to identify all memory segments
5. Each segment is written to `myckpt.dat` with its metadata

### Phase 2: Inspect (Optional)
- Run `readckpt` to verify checkpoint contents
- Check memory addresses and segment permissions
- Ensure checkpoint file is consistent

### Phase 3: Restart
1. Run `./restart myckpt.dat`
2. Restart program restores all memory segments to original addresses
3. `setcontext()` restores registers and jumps back to original program counter
4. Program resumes from the exact checkpoint point

---

## Building & Running

### Quick Start

```bash
make clean      # Remove all generated files
make build      # Build libckpt.so, test_ckpt, restart, and test programs
make check      # Run full checkpoint-restart test
```

### Individual Commands

**Build only:**
```bash
make build
```

**Run checkpoint-restart test:**
```bash
make check
```
This will:
1. Start `test_ckpt ./prime-test` in background
2. Wait for initialization
3. Send `kill -12 <PID>` to trigger checkpoint
4. Verify checkpoint file was created
5. Execute `./restart myckpt.dat` to resume

**Inspect checkpoint file:**
```bash
./readckpt myckpt.dat
```
Output will show:
- Memory segment addresses and sizes
- Segment permissions and types
- Register context information

**Clean up:**
```bash
make clean
```

---

## Manual Testing

### Step 1: Start Checkpointing
```bash
./test_ckpt ./prime-test 1000000 &
sleep 1
PID=$!
```

### Step 2: Trigger Checkpoint
```bash
kill -USR2 $PID    # or: kill -12 $PID
sleep 1
```

### Step 3: Inspect Checkpoint
```bash
./readckpt myckpt.dat
cat /proc/$PID/maps    # Compare with checkpoint info
```

### Step 4: Restart
```bash
pkill -9 prime-test    # Kill original process
./restart myckpt.dat   # Resume from checkpoint
```

---

## Challenges & Learning Opportunities

**Address Conflicts**: The restart process must avoid using addresses that conflict with the original process's memory layout. Solved through static compilation with special linker flags (`-Ttext-segment=...`).

**Call Frame Consistency**: `getcontext()` and `/proc/self/maps` must be called in the same call frame to ensure consistency on restart.

**Register State**: Some registers (like `%fs` for thread-local storage) require special handling via `arch_prctl()` on some systems.

**Modern Security Features**: Stack protectors and ASLR in recent kernels require `-fno-stack-protector` and careful address space management.

---

## Debugging Tips

### Using GDB

```bash
gdb --args ./test_ckpt ./prime-test
(gdb) break my_signal_handler
(gdb) run
(gdb) signal SIGUSR2     # Trigger checkpoint
(gdb) print $pc          # Check program counter
```

### Check Memory Layout
```bash
# While checkpoint program is running in another terminal
cat /proc/PID/maps

# Compare with checkpoint file
./readckpt myckpt.dat
```

### Assembly-Level Debugging (for restart issues)
```bash
gdb --args ./restart myckpt.dat
(gdb) break main
(gdb) run
(gdb) display/10i $pc    # Show next 10 assembly instructions
(gdb) si                 # Step into (assembly instruction)
```

---

## Expected Output

### make check
```
rm -f myckpt.dat  # Remove any older 'myckpt' files
./test_myckpt ./counting-test 5 &  # Start the target program -> counting-test in background
sleep 2
Process ID : 1051134
**************************************
*** TRANSPARENT CHECKPOINT PACKAGE ***
**************************************
Testing for counting, starting with: 5
The next counting number is: 5
The next counting number is: 6
echo Checkpointing ...
Checkpointing ...
kill -12 `pgrep -n counting-test`  # Send a SIGUSR2 to the pid of 'counting-test'
The next counting number is: 7
****************SIGNAL HANDLER CALLED*************
getContext $pc : 0x7f76eea635ca
****** WRITING CHECKPOINT IMAGE FILE ***********
sleep 2
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x400000 - 0x401000 | Data.size : 4096 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x600000 - 0x601000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x601000 - 0x602000 | Data.size : 4096 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [heap] | Address-range: 0x144c000 - 0x146d000 | Data.size : 135168 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f76ee68c000 - 0x7f76ee859000 | Data.size : 1888256 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f76eea58000 - 0x7f76eea5c000 | Data.size : 16384 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f76eea5c000 - 0x7f76eea5e000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f76eea5e000 - 0x7f76eea62000 | Data.size : 16384 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f76eea62000 - 0x7f76eea64000 | Data.size : 8192 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f76eec63000 - 0x7f76eec64000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f76eec64000 - 0x7f76eec65000 | Data.size : 4096 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f76eec65000 - 0x7f76eec94000 | Data.size : 192512 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f76eee7f000 - 0x7f76eee82000 | Data.size : 12288 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f76eee92000 - 0x7f76eee94000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f76eee94000 - 0x7f76eee95000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f76eee95000 - 0x7f76eee97000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [stack] | Address-range: 0x7ffdb42b8000 - 0x7ffdb42de000 | Data.size : 155648 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [vdso] | Address-range: 0x7ffdb43d9000 - 0x7ffdb43db000 | Data.size : 8192 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : [vdso] | Address-range: (nil) - (nil) | Data.size : 968 | rwxp : (r - x)
inside count : 19
***************File write success***************
The next counting number is: 8
The next counting number is: 9
echo Restarting ...
Restarting ...
pkill -9 counting-test  # Kill your 'counting-test' program
./restart myckpt.dat
************************************************
stack addr set!
stack pointer set!
************************************************
memory segments &registers retrieved!
setContext $pc : 0x7f76eea635ca
************************************************
getContext $pc : 0x7f76eea635ca
****************  RESTARTING  ******************
The next counting number is: 8
The next counting number is: 9
The next counting number is: 10
The next counting number is: 11
The next counting number is: 12
The next counting number is: 13
The next counting number is: 14
```

### Inspecting Checkpoint file
```
./readckpt myckpt.dat

************** READING CHECKPOINT IMAGE FILE **************
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x400000 - 0x401000 | Data.size : 4096 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x600000 - 0x601000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/counting-test | Address-range: 0x601000 - 0x602000 | Data.size : 4096 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [heap] | Address-range: 0x2579000 - 0x259a000 | Data.size : 135168 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f8bd9a64000 - 0x7f8bd9c31000 | Data.size : 1888256 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f8bd9e30000 - 0x7f8bd9e34000 | Data.size : 16384 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /usr/lib64/libc-2.28.so | Address-range: 0x7f8bd9e34000 - 0x7f8bd9e36000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f8bd9e36000 - 0x7f8bd9e3a000 | Data.size : 16384 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f8bd9e3a000 - 0x7f8bd9e3c000 | Data.size : 8192 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f8bda03b000 - 0x7f8bda03c000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /home/rexremigius/hw2/libmyckpt.so | Address-range: 0x7f8bda03c000 - 0x7f8bda03d000 | Data.size : 4096 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f8bda03d000 - 0x7f8bda06c000 | Data.size : 192512 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f8bda257000 - 0x7f8bda25a000 | Data.size : 12288 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : ANONYMOUS_SEGMENT | Address-range: 0x7f8bda26a000 - 0x7f8bda26c000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f8bda26c000 - 0x7f8bda26d000 | Data.size : 4096 | rwxp : (r - -)
-----------------------------------------------------------------------
Name : /usr/lib64/ld-2.28.so | Address-range: 0x7f8bda26d000 - 0x7f8bda26f000 | Data.size : 8192 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [stack] | Address-range: 0x7ffc6cc6a000 - 0x7ffc6cc90000 | Data.size : 155648 | rwxp : (r w -)
-----------------------------------------------------------------------
Name : [vdso] | Address-range: 0x7ffc6cdda000 - 0x7ffc6cddc000 | Data.size : 8192 | rwxp : (r - x)
-----------------------------------------------------------------------
Name : [vdso] | Address-range: (nil) - (nil) | Data.size : 968 | rwxp : (r - x)
Register context datasize: 968
Context $sp : 0x7ffc6cc6ad40
Context $pc : 0x7f8bd9e3b5ca
```

---

## File Structure

```
checkpoint-restart/
├── Makefile              # Build rules
├── libckpt.c             # Core checkpointing library
├── test_ckpt.c           # Control program (LD_PRELOAD wrapper)
├── restart.c             # Restart program
├── readckpt.c            # Checkpoint file reader
├── prime-test.c          # Test program (compute-heavy)
├── counting-test.c       # Test program (simple loop)
├── myckpt.dat            # Generated checkpoint file
└── README.md             # This file
```

---

## Execution Order

For first-time setup:

```bash
make clean        # Remove old artifacts
make build        # Compile all components
make check        # Run full test suite
```

---

## Key Learning Outcomes

By completing this project, you will understand:

1. **Memory Management**: Process memory layout and `/proc/self/maps`
2. **Signal Handling**: POSIX signals, signal handlers, asynchronous events
3. **System Calls**: `getcontext()`, `setcontext()`, `mmap()`, file I/O
4. **Low-Level Programming**: Assembly concepts, register manipulation, stack management
5. **Debugging Skills**: GDB usage at both C and assembly levels
6. **Real-World Systems**: How production tools like CRIU implement fault tolerance


## License & Attribution

This project is based on Gene Cooperman's Checkpoint-Restart Assignment from Northeastern University.

**Original Copyright**: Copyright (c) Gene Cooperman, 2021-2025

This work may be copied, modified, and re-distributed (and additional copyrights added) 
as long as this copyright notice remains.
