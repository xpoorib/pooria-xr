CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2 -g
OPENXR_INCLUDE ?= ../vendor/openxr/include
CFLAGS += -I. -I$(OPENXR_INCLUDE)
LDFLAGS ?= -lm -ldl

SRCS = xr_math.c xr_sensor.c xr_ray.c xr_marker.c xr_capability.c xr_vr.c xr_sync.c xr_scene.c xr_backend.c xr_openxr.c
OBJS = $(SRCS:.c=.o)

all: libxr.a

libxr.a: $(OBJS)
	$(AR) rcs $@ $(OBJS)

tests/test_xr_core: $(OBJS) tests/test_xr_core.c
	$(CC) $(CFLAGS) -o $@ $(OBJS) tests/test_xr_core.c $(LDFLAGS)

# Deterministic fake OpenXR loader (TEST DOUBLE - not a runtime).
tests/mock_openxr_loader.so: tests/mock_openxr_loader.c
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -O2 -fPIC -shared -I$(OPENXR_INCLUDE) -o $@ tests/mock_openxr_loader.c

# Mock OpenXR backend test: fake loader only, no hardware involved.
tests/test_xr_openxr_mock: $(OBJS) tests/test_xr_openxr_mock.c tests/mock_openxr_loader.so
	$(CC) $(CFLAGS) -o $@ $(OBJS) tests/test_xr_openxr_mock.c $(LDFLAGS)

# Real-device OpenXR test: compiled here for coverage, RUN only via
# `make device-test` with POORIA_XR_DEVICE_TEST=1 on a machine with a
# real runtime. Never run by `make test`.
tests/test_xr_device_openxr: $(OBJS) tests/test_xr_device_openxr.c
	$(CC) $(CFLAGS) -o $@ $(OBJS) tests/test_xr_device_openxr.c $(LDFLAGS)

test: tests/test_xr_core tests/test_xr_openxr_mock tests/test_xr_device_openxr
	./tests/test_xr_core
	./tests/test_xr_openxr_mock ./tests/mock_openxr_loader.so
	./tests/test_xr_openxr_mock ./tests/mock_openxr_loader.so events

device-test: tests/test_xr_device_openxr
	./tests/test_xr_device_openxr

test-asan:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -I. -I$(OPENXR_INCLUDE)" LDFLAGS="-lm -ldl -fsanitize=address,undefined" tests/test_xr_core tests/test_xr_openxr_mock
	./tests/test_xr_core
	./tests/test_xr_openxr_mock ./tests/mock_openxr_loader.so
	./tests/test_xr_openxr_mock ./tests/mock_openxr_loader.so events
	$(MAKE) clean

clean:
	rm -f $(OBJS) libxr.a tests/test_xr_core tests/test_xr_openxr_mock tests/test_xr_device_openxr tests/mock_openxr_loader.so

.PHONY: all test test-asan device-test clean
