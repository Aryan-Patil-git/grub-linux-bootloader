CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -O2
BUILD   ?= build

CORE_SRCS := src/core/mbr.c src/core/linux_boot.c src/utils/io.c

.PHONY: all test clean iso

all: $(BUILD)/bootctl

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/bootctl: $(CORE_SRCS) src/interfaces/bootctl.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $(CORE_SRCS) src/interfaces/bootctl.c

$(BUILD)/test_bootloader: $(CORE_SRCS) tests/test_bootloader.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $(CORE_SRCS) tests/test_bootloader.c

test: $(BUILD)/test_bootloader
	./$(BUILD)/test_bootloader

iso:
	bash scripts/build_iso.sh

clean:
	rm -rf $(BUILD)
