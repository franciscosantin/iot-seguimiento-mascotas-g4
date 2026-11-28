# Equivalente de "make test" para Windows (PowerShell), sin make ni WSL.
# Requiere g++ en el PATH (ver README). Uso desde la carpeta del proyecto:
#   powershell -ExecutionPolicy Bypass -File .\test.ps1

$flags = "-std=c++11", "-Wall", "-Wextra", "-g", "-O1"
$inc   = "-Ilib/bytes", "-Ilib/crc16", "-Ilib/frame_codec", "-Ilib/ble_codec", "-Ilib/collar_link", "-Ilib/command_bridge", "-Ilib/radio", "-Ilib/ble", "-Ilib/unit", "-Ilib/console", "-Ilib/ui", "-Ilib/supervisor", "-Ilib/cloud", "-Itest/shim", "-Itest/support"
$src   = "lib/crc16/crc16.cpp", "lib/frame_codec/frame_codec.cpp", "lib/frame_codec/frame_stream.cpp", "lib/ble_codec/ble_codec.cpp", "lib/collar_link/collar_link.cpp", "lib/command_bridge/command_bridge.cpp", "lib/radio/radio_sim.cpp", "lib/radio/radio_lora.cpp", "lib/ble/ble_sim.cpp", "lib/ble/ble_inbox.cpp", "lib/ble/ble_profile.cpp", "lib/unit/unit.cpp", "lib/console/console.cpp", "lib/console/dev_host.cpp", "lib/ui/ui_model.cpp", "lib/ui/ui.cpp", "lib/supervisor/boot_record.cpp", "lib/supervisor/supervisor.cpp", "lib/cloud/cloud_json.cpp", "lib/cloud/cloud_bridge.cpp", "lib/cloud/cloud_console.cpp"
$suites = "test_crc", "test_frame_codec", "test_frame_stream", "test_ble_codec", "test_collar_link", "test_command_bridge", "test_sims", "test_unit", "test_console", "test_ui", "test_supervisor", "test_radio_lora", "test_ble_profile", "test_cloud"

New-Item -ItemType Directory -Force build | Out-Null

foreach ($s in $suites) {
  Write-Host "=== $s ==="
  g++ @flags @inc "test/$s/test_main.cpp" @src -o "build/$s.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "ERROR DE COMPILACION en $s"; exit 1 }
  & "./build/$s.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "FALLARON TESTS en $s"; exit 1 }
}
Write-Host "=== check_main (src/main.cpp con puertos falsos) ==="
g++ @flags @inc "-Iinclude" "-Itools/arduino_stub" "-Isrc" src/main.cpp tools/arduino_stub/check_main.cpp tools/arduino_stub/hw_ui_fake.cpp tools/arduino_stub/hw_system_fake.cpp @src -o build/check_main.exe
if ($LASTEXITCODE -ne 0) { Write-Host "ERROR DE COMPILACION en check_main"; exit 1 }
& "./build/check_main.exe"
if ($LASTEXITCODE -ne 0) { Write-Host "FALLO check_main"; exit 1 }
Write-Host "TODOS LOS TESTS OK"
