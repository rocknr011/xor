ODIR=obj
SDIR=src

CC=gcc
CFLAGS=-I$(SDIR) -g -O2 -Wall -Wextra -std=c11

all: xor

$(ODIR):
	mkdir -p $(ODIR)

$(ODIR)/%.o: $(SDIR)/%.c | $(ODIR)
	$(CC) -c -o $@ $< $(CFLAGS)

xor: $(ODIR)/xor.o
	$(CC) -o $@ $^ $(CFLAGS)

xors: $(ODIR)/xor.o
	$(CC) -o $@ $^ $(CFLAGS) -static

.PHONY: all clean
clean:
	rm -rf $(ODIR) xor xors *~ core
