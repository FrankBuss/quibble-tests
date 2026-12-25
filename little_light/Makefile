CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra

little_light: little_light.c
	$(CC) $(CFLAGS) -o $@ $< -lquibble -lOpenCL -lm

clean:
	rm -f little_light

.PHONY: clean
