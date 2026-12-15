#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the BCM2711 bridge and xHCI driver on a simulated PCI bus."""
import argparse
import subprocess
import tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("--source", type=Path, default=here.parents[1])
source = parser.parse_args().source
with tempfile.TemporaryDirectory() as tmp:
    # Hardware and USB services supplied by host.h.
    for name in """interrupt machineinfo timer memio logger memory util bcmpropertytags
                   rp1int debug usb/usbhostcontroller usb/usbrequest usb/xhcisharedmemallocator
                   usb/xhcimmiospace usb/xhciusbdevice usb/xhcieventmanager usb/xhcicommandmanager
                   usb/xhciroothub""".split():
        stub = Path(tmp, "circle", name + ".h")
        stub.parent.mkdir(exist_ok=True, parents=True)
        stub.touch()
    exe = Path(tmp, "test")
    for mode in (["-DNDEBUG"], []):
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Werror", "-O1",
                        "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-DRASPPI=4", "-DAARCH=64", "-DSTDLIB_SUPPORT=3",
                        "-DUSE_XHCI_CM4_AUTO", *mode, "-I", tmp, "-isystem", source / "include",
                        "-include", here / "host.h", source / "lib/bcmpciehostbridge.cpp",
                        source / "lib/usb/xhcidevice.cpp", source / "lib/usb/xhcislotmanager.cpp",
                        here / "test.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)
