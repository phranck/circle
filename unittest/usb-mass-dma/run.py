#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the USB storage driver against a host controller that records DMA buffers."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", type=Path, help="Circle source tree to test")
here = Path(__file__).resolve().parent
source = (parser.parse_args().source or here.parents[1]).resolve()

# test.cpp supplies the hardware interfaces. Use the real driver and its class declaration.
with tempfile.TemporaryDirectory(prefix="circle-mass-") as directory:
    root = Path(directory)
    for name in ("usb/usbfunction", "usb/usbendpoint", "fs/partitionmanager", "numberpool",
                 "types", "usb/usbhostcontroller", "devicenameservice", "logger", "timer",
                 "util", "synchronize", "macros", "new", "memorymap"):
        header = root / "circle" / (name + ".h")
        header.parent.mkdir(parents=True, exist_ok=True)
        header.touch()
    header = "circle/usb/usbmassdevice.h"
    (root / header).symlink_to(source / "include" / header)
    for board in (4, 5):
        exe = root / "test"
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                        "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-DAARCH=64", f"-DRASPPI={board}", "-I", root, "-I", source / "lib",
                        here / "test.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)
