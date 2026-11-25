# Tests nativos en la PC (sin placa, sin simulador).
# Uso:  make test        compila y corre todo con AddressSanitizer + UBSan
#       make clean
#
# Solo compila lib/ (logica pura): nada de Arduino ni de hardware.
# La estructura lib/ + test/<suite>/test_main.cpp es la de PlatformIO, asi que
# mas adelante se puede correr tambien con `pio test -e native`.

CXX      ?= g++
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -g -O1 \
            -fsanitize=address,undefined -fno-omit-frame-pointer
INCLUDES := -Ilib/bytes -Ilib/crc16 -Ilib/frame_codec -Ilib/ble_codec -Ilib/collar_link -Itest/shim

LIB_SRC  := lib/crc16/crc16.cpp \
            lib/frame_codec/frame_codec.cpp \
            lib/frame_codec/frame_stream.cpp \
            lib/ble_codec/ble_codec.cpp \
            lib/collar_link/collar_link.cpp

SUITES   := test_crc test_frame_codec test_frame_stream test_ble_codec test_collar_link
BINS     := $(addprefix build/,$(SUITES))

.PHONY: test clean

test: $(BINS)
	@for t in $(BINS); do \
	  echo "=== $$t ==="; ./$$t || exit 1; \
	done
	@echo "TODOS LOS TESTS OK"

build/%: test/%/test_main.cpp $(LIB_SRC) $(wildcard lib/*/*.h) $(wildcard test/vectors/*.h) test/shim/unity.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(LIB_SRC) -o $@

clean:
	rm -rf build
