CC = gcc
CFLAGS = -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
LDLIBS = -lquibble -lOpenCL -lm

verses: verses.c engine.c film.c engine.h film.h qv_types.h
	$(CC) $(CFLAGS) -o $@ verses.c engine.c film.c $(LDLIBS)

clean:
	rm -f verses
