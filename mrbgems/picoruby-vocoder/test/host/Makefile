# Host test of the vocoder engine: make run -> writes synthetic_*.wav and vocoded_output.wav here.
CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra
CPPFLAGS += -I../../include
LDLIBS := -lm

SRCS := main.c wav.c ../../ports/common/vocoder.c
BIN := vocoder_test

.PHONY: all run clean

all: $(BIN)

$(BIN): $(SRCS) ../../include/vocoder.h wav.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $(BIN) $(SRCS) $(LDLIBS)

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN) coef_check synthetic_modulator.wav synthetic_carrier.wav vocoded_output.wav

coef_check: coef_check.c ../../ports/common/vocoder.c ../../include/vocoder.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o coef_check coef_check.c ../../ports/common/vocoder.c $(LDLIBS)

.PHONY: coef
coef: coef_check
	./coef_check
