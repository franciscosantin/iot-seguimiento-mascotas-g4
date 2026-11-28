# Pruebas del collar en la PC, sin placa ni simulador. Requiere g++ en el PATH.
# Uso, desde esta carpeta:  powershell -ExecutionPolicy Bypass -File .\test.ps1

$flags = "-std=c++11", "-Wall", "-Wextra", "-g", "-O1"
$own   = "collar", "command_handler", "find_me"
$libs  = "bytes", "crc16", "frame_codec", "radio", "nmea_route", "battery", "collar_console"
$inc   = ($libs + $own | ForEach-Object { "-Ilib/$_" }) + "-Itest/shim"
$ownSrc = "lib/collar/collar.cpp", "lib/command_handler/command_handler.cpp", "lib/find_me/find_me.cpp"
$src   = $ownSrc + "lib/crc16/crc16.cpp", "lib/frame_codec/frame_codec.cpp", "lib/frame_codec/frame_stream.cpp", "lib/nmea_route/nmea_route.cpp", "lib/collar_console/collar_console.cpp"
$suites = "test_protocol", "test_find_me", "test_command_handler", "test_collar", "test_nmea_route", "test_console"

New-Item -ItemType Directory -Force build | Out-Null

function Invoke-Suite($name, $compileArgs) {
  Write-Host "=== $name ==="
  g++ @flags @compileArgs -o "build/$name.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "ERROR DE COMPILACION en $name"; exit 1 }
  & "./build/$name.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "FALLARON PRUEBAS en $name"; exit 1 }
}

foreach ($s in $suites) {
  Invoke-Suite $s (@($inc) + "test/$s/test_main.cpp" + $src)
}

# Prueba cruzada: la logica del collar contra la unidad real del grupo (firmware/dispositivo2).
# En este binario el protocolo es la copia de la unidad, asi no hay simbolos repetidos.
$unit = "../dispositivo2/lib"
if (Test-Path "$unit/unit/unit.cpp") {
  $unitLibs = "bytes", "crc16", "frame_codec", "radio", "ble", "ble_codec", "collar_link", "command_bridge", "unit"
  $unitInc = ($unitLibs | ForEach-Object { "-I$unit/$_" }) + ($own | ForEach-Object { "-Ilib/$_" }) + "-Itest/shim"
  $unitSrc = "crc16/crc16.cpp", "frame_codec/frame_codec.cpp", "frame_codec/frame_stream.cpp", "ble_codec/ble_codec.cpp", "collar_link/collar_link.cpp", "command_bridge/command_bridge.cpp", "radio/radio_sim.cpp", "ble/ble_sim.cpp", "ble/ble_inbox.cpp", "unit/unit.cpp" | ForEach-Object { "$unit/$_" }
  Invoke-Suite "test_e2e_unit" (@($unitInc) + "test/test_e2e_unit/test_main.cpp" + $ownSrc + $unitSrc)
} else {
  Write-Host "=== test_e2e_unit: OMITIDA (no esta firmware/dispositivo2) ==="
}

# src/main.cpp completo con un Arduino.h de mentira y el TinyGPS++ real que baja PlatformIO.
# Se compila con la medicion de bateria habilitada para ejercitar tambien ese camino.
$tiny = ".pio/libdeps/nano_sim/TinyGPSPlus/src"
if (Test-Path "$tiny/TinyGPS++.cpp") {
  $glue = "src/main.cpp", "src/hw.cpp", "src/gps.cpp", "src/diag.cpp", "src/console_io.cpp", "src/radio_console.cpp"
  Invoke-Suite "check_main" (@($inc) + "-Iinclude" + "-Isrc" + "-Itools/arduino_stub" + "-I$tiny" + "-DARDUINO=10819" + "-DBATTERY_ENABLED=1" + "-Wno-unused-parameter" + $glue + "tools/arduino_stub/arduino_stub.cpp" + "tools/arduino_stub/check_main.cpp" + "$tiny/TinyGPS++.cpp" + $src)
} else {
  Write-Host "=== check_main: OMITIDA (falta TinyGPS++; correr antes: python -m platformio run -e nano_sim) ==="
}

Write-Host "TODAS LAS PRUEBAS OK"
