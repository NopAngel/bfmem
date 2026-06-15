# Compiler and flags configuration
CC = gcc
AS = gcc
CFLAGS = -Wall -Wextra -O2 -ffreestanding -std=c11
ASFLAGS = -c

# Target binary/library name
TARGET = libbfmem.a

# Source and object files mapping
C_SRCS = bfmem.c
ASM_SRCS = sys_brk.s
OBJS = bfmem.o sys_brk.o

# Default rule to build everything
all: $(TARGET)

# Rule to create a static library from object files
$(TARGET): $(OBJS)
	ar rcs $(TARGET) $(OBJS)

# Rule to compile C source files
bfmem.o: bfmem.c
	$(CC) $(CFLAGS) -c bfmem.c -o bfmem.o

# Rule to assemble Assembly source files
sys_brk.o: sys_brk.s
	$(AS) $(ASFLAGS) sys_brk.s -o sys_brk.o

# Rule to clean up build artifacts
clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
