CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2 -g
CFLAGS += -I.
LDFLAGS ?= -lm

SRCS = xr_math.c xr_sensor.c xr_ray.c xr_marker.c xr_capability.c xr_vr.c xr_sync.c xr_scene.c xr_backend.c
OBJS = $(SRCS:.c=.o)

all: libxr.a

libxr.a: $(OBJS)
	$(AR) rcs $@ $(OBJS)

tests/test_xr_core: $(OBJS) tests/test_xr_core.c
	$(CC) $(CFLAGS) -o $@ $(OBJS) tests/test_xr_core.c $(LDFLAGS)

test: tests/test_xr_core
	./tests/test_xr_core

test-asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -I." LDFLAGS="-lm -fsanitize=address,undefined" tests/test_xr_core
	./tests/test_xr_core
	$(MAKE) clean

clean:
	rm -f $(OBJS) libxr.a tests/test_xr_core

.PHONY: all test test-asan clean
