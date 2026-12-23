# POORIA XR — top-level test/build entry points.
#   make test          core C tests + POORIA module/example tests
#   make test-asan    core tests under ASan/UBSan
#   make android      build the debug APK (requires Android SDK/NDK)
#   make marker       generate a sample marker PNG
#   make clean

.PHONY: test test-asan core pooria android marker clean

core:
	$(MAKE) -C core test

pooria:
	bash tests/pooria/run_tests.sh

test: core pooria

test-asan:
	$(MAKE) -C core test-asan

android:
	cd android && gradle :app:assembleDebug

marker:
	python3 tools/make_marker.py --id 42 --size 500 --out marker-42.png

clean:
	$(MAKE) -C core clean
	rm -f marker-42.png
