OPTS=-fno-pie -no-pie -fno-builtin -Wall -Wextra -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable -Werror -std=c17 -Wpedantic -O0 -g


all: hw4

hw4: hw4.o
	gcc $^ -o $@ $(OPTS)

hw4.o: hw4.c
	gcc $< -c -o $@ $(OPTS)

clean:
	rm -f *.o hw4
