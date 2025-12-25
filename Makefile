# You may decide to replace 'gcc' by 'clang' if you have 'clang on your
# local machine.  It has better error reporting.

# Some reasonable tests to try this out might be:
# make all
# ./test1 primtes-test 12345678912345
# ./test1 counting-test 12345678912345

CC=gcc
CFLAGS=-g3 -O0

all: primes-test counting-test test_myckpt libmyckpt.so

build: test_myckpt read_ckpt restart counting-test primes-test

check :
	rm -f myckpt.dat  # Remove any older 'myckpt' files
	./test_myckpt ./counting-test 5 &  # Start the target program -> counting-test in background
	sleep 2
	echo Checkpointing ...
	kill -12 `pgrep -n counting-test`  # Send a SIGUSR2 to the pid of 'counting-test'
	sleep 2
	echo Restarting ...
	pkill -9 counting-test  # Kill your 'counting-test' program
	./restart myckpt.dat

restart : restart

#========================

# https://stackoverflow.com/questions/36692315/what-exactly-does-rdynamic-do-and-when-exactly-is-it-needed
primes-test: primes-test.c
	${CC} ${CFLAGS} -rdynamic -o $@ $<

counting-test: counting-test.c 
	${CC} ${CFLAGS} -rdynamic -o $@ $<

test_myckpt: test_myckpt.c libmyckpt.so
	${CC} ${CFLAGS} -o $@ $<

read_ckpt: read_ckpt.c
	${CC} ${CFLAGS} -o $@ $<

restart : restart.c
	${CC} -static -Wl,-Ttext-segment=5000000 -Wl,-Tdata=5100000 -Wl,-Tbss=5200000 -g3 -o $@ $<
	
libmyckpt.so: myckpt.o
	${CC} ${CFLAGS} -shared -fPIC -o $@ $<

myckpt.o: myckpt.c
	if uname -a | grep -i Darwin; then \
		echo '*** This is Darwin/Apple, not GNU: Incompatible constructors';\
	else \
		${CC} ${CFLAGS} -fPIC -c $<; \
	fi

clean:
	rm -f a.out primes-test counting-test test_myckpt read_ckpt restart
	rm -f libmyckpt.so myckpt.o
	rm -f myckpt.dat

dist: clean
	dir=`basename $$PWD` && cd .. && tar czvf $$dir.tar.gz ./$$dir
	dir=`basename $$PWD` && ls -l ../$$dir.tar.gz
