# app-clock
#
#   make                    build the loadable app: build/clock.app.elf
#   make install SLOT=3     write it to the Sticky (apps slot 3)
#   make APP_LANG=en        English UI (default: German)
#   make test               host-side unit tests of the clock core
#   make check-symbols      fail if the app needs symbols the host does not provide

APP     := clock
SRCS    := src/main.c src/clock_core.c
SDK_UI  := 1
SLOT    ?= 3
SDK_DIR ?= ../sdk
include $(SDK_DIR)/mk/app.mk

HOSTCC := cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g

test: build/test_clock_core
	./build/test_clock_core

build/test_clock_core: test/test_clock_core.c src/clock_core.c src/clock_core.h $(SDK_DIR)/src/sticky_ui.c
	@mkdir -p build
	$(HOSTCC) -I$(SDK_DIR)/include -Isrc -o $@ test/test_clock_core.c src/clock_core.c $(SDK_DIR)/src/sticky_ui.c

.PHONY: test
