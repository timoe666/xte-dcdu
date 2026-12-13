# SPDX-License-Identifier: GPL-3.0-or-later
# PlatformIO post-build step: writes one flashable image
#   .pio/build/<env>/xte-dcdu-full.bin   (flash at offset 0x0)
# containing bootloader, partition table, boot_app0 and the app.
# Used by the browser flasher (ESP Web Tools) and by the release build.
Import("env")  # noqa: F821  (provided by PlatformIO)

import os


def merge_bin(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    out = os.path.join(build_dir, "xte-dcdu-full.bin")
    parts = [(env.subst(o), env.subst(p)) for o, p in env.get("FLASH_EXTRA_IMAGES", [])]
    parts.append((env.subst("$ESP32_APP_OFFSET"), env.subst("$BUILD_DIR/${PROGNAME}.bin")))
    args = " ".join('%s "%s"' % (o, p) for o, p in parts)
    chip = env.BoardConfig().get("build.mcu", "esp32s3")
    cmd = '"$PYTHONEXE" "$UPLOADER" --chip %s merge_bin -o "%s" %s' % (chip, out, args)
    print("Merging into " + out)
    env.Execute(cmd)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin)  # noqa: F821
