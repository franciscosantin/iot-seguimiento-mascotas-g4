#!/usr/bin/env python3
"""Arma una carpeta plana para pegar en un proyecto Arduino Nano de wokwi.com (web).

Wokwi web trabaja con archivos sueltos (sketch.ino + .h/.cpp + diagram.json + libraries.txt),
no con la estructura lib/ + src/ de PlatformIO. Uso:  python tools/make_wokwi_package.py
"""
import glob, os, shutil, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = os.path.join(root, "wokwi_package")
# El proyecto web usa la consola: no lleva la radio real ni la de tramas crudas.
SKIP = {"main.cpp", "radio_sx1278.cpp", "radio_sx1278.h", "radio_serial.cpp", "radio_serial.h"}

if os.path.isdir(out):
    shutil.rmtree(out)
os.makedirs(out)

files = glob.glob(os.path.join(root, "lib", "*", "*.h")) + glob.glob(os.path.join(root, "lib", "*", "*.cpp"))
files += glob.glob(os.path.join(root, "src", "*.h")) + glob.glob(os.path.join(root, "src", "*.cpp"))
files += [os.path.join(root, "include", "config.h")]
names = set()
for f in sorted(files):
    n = os.path.basename(f)
    if n in SKIP:
        continue
    if n in names:
        sys.exit("ERROR: nombre repetido al aplanar: " + n)
    names.add(n)
    shutil.copy(f, os.path.join(out, n))

shutil.copy(os.path.join(root, "src", "main.cpp"), os.path.join(out, "sketch.ino"))
shutil.copy(os.path.join(root, "diagram.json"), os.path.join(out, "diagram.json"))
with open(os.path.join(out, "libraries.txt"), "w") as fh:
    fh.write("TinyGPSPlus@1.1.0\n")
print("Listo: %d archivos en %s" % (len(os.listdir(out)), out))
