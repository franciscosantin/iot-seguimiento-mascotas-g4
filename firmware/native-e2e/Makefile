# Harness nativo punta a punta: Collar + Unit + RadioSim + BLE simulado, en la PC.
# Uso:  make test                 corre todos los escenarios
#       make run SCENARIO=smoke   corre uno solo
#       make clean

CXX      ?= g++
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -g -O1 \
            -fsanitize=address,undefined -fno-omit-frame-pointer

D1 := ../dispositivo1
D2 := ../dispositivo2/lib

INCLUDES := -I. \
            -I$(D1)/lib/collar -I$(D1)/lib/command_handler -I$(D1)/lib/find_me \
            -I$(D2)/bytes -I$(D2)/crc16 -I$(D2)/frame_codec -I$(D2)/radio \
            -I$(D2)/ble -I$(D2)/ble_codec -I$(D2)/collar_link \
            -I$(D2)/command_bridge -I$(D2)/unit -I$(D2)/cloud \
            -I$(D2)/console -I$(D2)/supervisor

# El protocolo es la copia de dispositivo2, igual que en el test_e2e_unit original:
# asi no hay simbolos repetidos entre el Collar y la Unit.
D1_SRC := $(D1)/lib/collar/collar.cpp $(D1)/lib/command_handler/command_handler.cpp \
          $(D1)/lib/find_me/find_me.cpp
D2_SRC := $(D2)/crc16/crc16.cpp $(D2)/frame_codec/frame_codec.cpp \
          $(D2)/frame_codec/frame_stream.cpp $(D2)/ble_codec/ble_codec.cpp \
          $(D2)/collar_link/collar_link.cpp $(D2)/command_bridge/command_bridge.cpp \
          $(D2)/radio/radio_sim.cpp $(D2)/ble/ble_sim.cpp $(D2)/ble/ble_inbox.cpp \
          $(D2)/ble/ble_profile.cpp $(D2)/unit/unit.cpp \
          $(D2)/cloud/cloud_json.cpp $(D2)/cloud/cloud_bridge.cpp

SRC  := main.cpp world.cpp $(D1_SRC) $(D2_SRC)
BIN  := build/native-e2e
REAL_BIN := build/native-e2e-real
CURLFLAGS := $(shell pkg-config --cflags --libs libcurl)

.PHONY: test run clean

test: $(BIN)
	@./$(BIN) --scenario smoke
	@./$(BIN) --scenario cloud_bridge_smoke
	@./$(BIN) --scenario telemetry_uplink
	@./$(BIN) --scenario find_me_acked
	@./$(BIN) --scenario find_me_no_ack
	@./$(BIN) --scenario find_me_retry
	@./$(BIN) --scenario find_me_stop
	@./$(BIN) --scenario unsupported_cloud_command
	@printf 'TODOS LOS TESTS OK\n'

run: $(BIN)
	@./$(BIN) --scenario $(SCENARIO)

$(BIN): $(SRC) world.h fake_cloud.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) main.cpp world.cpp $(D1_SRC) $(D2_SRC) -o $@

# Variante de smoke real: misma logica y mismo contrato, con IHttp sobre libcurl.
$(REAL_BIN): $(SRC) world.h fake_cloud.h real_cloud.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -DUSE_REAL_CLOUD -pthread $(INCLUDES) main.cpp world.cpp $(D1_SRC) $(D2_SRC) -o $@ $(CURLFLAGS)

clean:
	rm -rf build
