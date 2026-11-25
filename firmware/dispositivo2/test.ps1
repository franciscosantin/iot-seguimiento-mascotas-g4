# Equivalente de "make test" para Windows (PowerShell), sin make ni WSL.
# Requiere g++ en el PATH (ver README). Uso desde la carpeta del proyecto:
#   powershell -ExecutionPolicy Bypass -File .\test.ps1

$flags = "-std=c++11", "-Wall", "-Wextra", "-g", "-O1"
$inc   = "-Ilib/bytes", "-Ilib/crc16", "-Ilib/frame_codec", "-Ilib/ble_codec", "-Ilib/collar_link", "-Itest/shim"
$src   = "lib/crc16/crc16.cpp", "lib/frame_codec/frame_codec.cpp", "lib/frame_codec/frame_stream.cpp", "lib/ble_codec/ble_codec.cpp", "lib/collar_link/collar_link.cpp"
$suites = "test_crc", "test_frame_codec", "test_frame_stream", "test_ble_codec", "test_collar_link"

New-Item -ItemType Directory -Force build | Out-Null

foreach ($s in $suites) {
  Write-Host "=== $s ==="
  g++ @flags @inc "test/$s/test_main.cpp" @src -o "build/$s.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "ERROR DE COMPILACION en $s"; exit 1 }
  & "./build/$s.exe"
  if ($LASTEXITCODE -ne 0) { Write-Host "FALLARON TESTS en $s"; exit 1 }
}
Write-Host "TODOS LOS TESTS OK"
