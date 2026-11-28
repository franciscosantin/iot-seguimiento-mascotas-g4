# Pruebas del collar en la PC con make (Linux, macOS, WSL), con AddressSanitizer y UBSan.
# Uso:  make test     En Windows sin make: test.ps1 hace lo mismo sin los sanitizers.

CXX      ?= g++
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -g -O1 \
            -fsanitize=address,undefined -fno-omit-frame-pointer

OWN      := collar command_handler find_me
LIBS     := bytes crc16 frame_codec radio nmea_route battery collar_console $(OWN)
INCLUDES := $(addprefix -Ilib/,$(LIBS)) -Itest/shim
OWN_SRC  := lib/collar/collar.cpp lib/command_handler/command_handler.cpp lib/find_me/find_me.cpp
LIB_SRC  := $(OWN_SRC) lib/crc16/crc16.cpp lib/frame_codec/frame_codec.cpp \
            lib/frame_codec/frame_stream.cpp lib/nmea_route/nmea_route.cpp \
            lib/collar_console/collar_console.cpp

SUITES   := test_protocol test_find_me test_command_handler test_collar test_nmea_route test_console
BINS     := $(addprefix build/,$(SUITES))

# Prueba cruzada contra la unidad del grupo: usa la copia del protocolo de dispositivo2.
UNIT     := ../dispositivo2/lib
UNIT_INC := $(addprefix -I$(UNIT)/,bytes crc16 frame_codec radio ble ble_codec collar_link command_bridge unit) \
            $(addprefix -Ilib/,$(OWN)) -Itest/shim
UNIT_SRC := $(addprefix $(UNIT)/,crc16/crc16.cpp frame_codec/frame_codec.cpp frame_codec/frame_stream.cpp \
            ble_codec/ble_codec.cpp collar_link/collar_link.cpp command_bridge/command_bridge.cpp \
            radio/radio_sim.cpp ble/ble_sim.cpp ble/ble_inbox.cpp unit/unit.cpp)

# src/main.cpp con el Arduino de mentira y el TinyGPS++ que baja PlatformIO (pio run -e nano_sim).
TINY     := .pio/libdeps/nano_sim/TinyGPSPlus/src
GLUE     := src/main.cpp src/hw.cpp src/gps.cpp src/diag.cpp src/console_io.cpp src/radio_console.cpp

.PHONY: test clean

test: $(BINS) build/test_e2e_unit build/check_main
	@for t in $^; do echo "=== $$t ==="; ./$$t || exit 1; done
	@echo "TODAS LAS PRUEBAS OK"

build/%: test/%/test_main.cpp $(LIB_SRC) $(wildcard lib/*/*.h) $(wildcard test/*/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< $(LIB_SRC) -o $@

build/test_e2e_unit: test/test_e2e_unit/test_main.cpp $(OWN_SRC) $(UNIT_SRC)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(UNIT_INC) $< $(OWN_SRC) $(UNIT_SRC) -o $@

build/check_main: $(GLUE) tools/arduino_stub/check_main.cpp tools/arduino_stub/arduino_stub.cpp $(LIB_SRC)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Wno-unused-parameter -Wno-implicit-fallthrough $(INCLUDES) -Iinclude -Isrc \
	    -Itools/arduino_stub -I$(TINY) -DARDUINO=10819 -DBATTERY_ENABLED=1 $^ $(TINY)/TinyGPS++.cpp -o $@

clean:
	rm -rf build
