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
INCLUDES := -Ilib/bytes -Ilib/crc16 -Ilib/frame_codec -Ilib/ble_codec -Ilib/collar_link -Ilib/command_bridge -Ilib/radio -Ilib/ble -Ilib/unit -Ilib/console -Ilib/ui -Ilib/supervisor -Ilib/cloud -Itest/shim -Itest/support

LIB_SRC  := lib/crc16/crc16.cpp \
            lib/frame_codec/frame_codec.cpp \
            lib/frame_codec/frame_stream.cpp \
            lib/ble_codec/ble_codec.cpp \
            lib/collar_link/collar_link.cpp \
            lib/command_bridge/command_bridge.cpp \
            lib/radio/radio_sim.cpp \
            lib/radio/radio_lora.cpp \
            lib/ble/ble_sim.cpp \
            lib/ble/ble_inbox.cpp \
            lib/ble/ble_profile.cpp \
            lib/unit/unit.cpp \
            lib/console/console.cpp \
            lib/console/dev_host.cpp \
            lib/ui/ui_model.cpp \
            lib/ui/ui.cpp \
            lib/supervisor/boot_record.cpp \
            lib/supervisor/supervisor.cpp \
            lib/cloud/cloud_json.cpp \
            lib/cloud/cloud_bridge.cpp \
            lib/cloud/cloud_console.cpp

SUITES   := test_crc test_frame_codec test_frame_stream test_ble_codec test_collar_link test_command_bridge test_sims test_unit test_console test_ui test_supervisor test_radio_lora test_ble_profile test_cloud
BINS     := $(addprefix build/,$(SUITES))

.PHONY: test clean check-main

# Ejecuta src/main.cpp (setup/loop reales) en la PC con un Arduino.h FALSO. Prueba el
# pegamento, NO el hardware ni la compilacion con el Arduino real.
check-main: build/check_main
	@./build/check_main

build/check_main: src/main.cpp src/hw_ui.h tools/arduino_stub/check_main.cpp tools/arduino_stub/hw_ui_fake.cpp tools/arduino_stub/hw_system_fake.cpp $(LIB_SRC) $(wildcard lib/*/*.h) include/config.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -Iinclude -Isrc -Itools/arduino_stub src/main.cpp tools/arduino_stub/check_main.cpp tools/arduino_stub/hw_ui_fake.cpp tools/arduino_stub/hw_system_fake.cpp $(LIB_SRC) -o $@

test: $(BINS) check-main
	@for t in $(BINS); do \
	  echo "=== $$t ==="; ./$$t || exit 1; \
	done
	@echo "TODOS LOS TESTS OK"

build/%: test/%/test_main.cpp $(LIB_SRC) $(wildcard lib/*/*.h) $(wildcard test/vectors/*.h) $(wildcard test/support/*.h) test/shim/unity.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(LIB_SRC) -o $@

clean:
	rm -rf build
