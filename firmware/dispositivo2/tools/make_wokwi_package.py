#!/usr/bin/env python3
"""Arma una carpeta PLANA para pegar en un proyecto ESP32 de wokwi.com (web).

Wokwi web trabaja con archivos sueltos (sketch.ino + .h/.cpp + diagram.json + libraries.txt),
no con la estructura lib/ + src/ de PlatformIO. Este script junta lo necesario en `wokwi_package/`.

Uso:  python tools/make_wokwi_package.py
No incluye: tests, driver real del SX1278 ni BLE NimBLE (con UNIT_REAL_HW=0 no se usan).
"""
import glob, os, shutil, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = os.path.join(root, "wokwi_package")
SKIP = {"radio_sx1278.cpp", "radio_sx1278.h", "ble_nimble.cpp", "ble_nimble.h", "main.cpp"}

if os.path.isdir(out):
    shutil.rmtree(out)
os.makedirs(out)

names = {}
files = glob.glob(os.path.join(root, "lib", "*", "*.h")) + glob.glob(os.path.join(root, "lib", "*", "*.cpp"))
files += glob.glob(os.path.join(root, "src", "*.h")) + glob.glob(os.path.join(root, "src", "*.cpp"))
files += [os.path.join(root, "include", "config.h")]
for f in sorted(files):
    n = os.path.basename(f)
    if n in SKIP:
        continue
    if n in names:
        sys.exit("ERROR: nombre repetido al aplanar: " + n)
    names[n] = f
    shutil.copy(f, os.path.join(out, n))

# main.cpp pasa a ser sketch.ino (Wokwi necesita ese nombre como archivo principal)
shutil.copy(os.path.join(root, "src", "main.cpp"), os.path.join(out, "sketch.ino"))
shutil.copy(os.path.join(root, "diagram.json"), os.path.join(out, "diagram.json"))
with open(os.path.join(out, "libraries.txt"), "w") as fh:
    fh.write("Adafruit GFX Library\nAdafruit SSD1306\n")
print("Listo: %d archivos en %s" % (len(os.listdir(out)), out))
