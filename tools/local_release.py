"""Build or verify all three ESP32-S3 profiles and pack their merged images."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

PROFILES = {"square": 80, "landscape": 80, "landscape40": 40}


def verify(panel):
    root = Path("build-" + panel)
    cfg = set((root / "sdkconfig").read_text().splitlines())
    expected = {
        "CONFIG_IDF_TARGET_ESP32S3=y",
        "CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y",
        "CONFIG_SPIRAM_MODE_OCT=y",
        "CONFIG_SPIRAM_SPEED_80M=y",
        "CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240=y",
        "CONFIG_MC_LCD_MHZ=" + str(PROFILES[panel]),
        "# CONFIG_MC_LANDSCAPE is not set" if panel == "square" else "CONFIG_MC_LANDSCAPE=y",
        "# CONFIG_MC_WORLD_TEST is not set",
        "# CONFIG_MC_SD_PROBE is not set",
    }
    if expected - cfg or "CONFIG_MC_ROTATE_OTHER=y" in cfg:
        raise ValueError(f"{root}: check screen, memory and test options {sorted(expected - cfg)}")

    path = root / f"esp-mc-{panel}.bin"
    image = path.read_bytes()
    args = json.loads((root / "flasher_args.json").read_text())
    if args["extra_esptool_args"]["chip"] != "esp32s3":
        raise ValueError(f"{path}: wrong chip")
    for key in ("bootloader", "partition-table", "app"):
        entry = args[key]
        offset = int(entry["offset"], 0)
        data = (root / entry["file"]).read_bytes()
        if not data or image[offset:offset + len(data)] != data:
            raise ValueError(f"{path}: {key} mismatch at {offset:#x}")
    return path.name, image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-build", action="store_true", help="verify existing builds only and pack")
    options = parser.parse_args()
    if not options.no_build:
        for panel in PROFILES:
            subprocess.run(["bash", "tools/build.sh", panel], check=True)
    files = dict(verify(panel) for panel in PROFILES)
    sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items())
    dest = Path("out/esp-mc-firmware.zip")
    dest.parent.mkdir(exist_ok=True)
    tmp = dest.with_suffix(".tmp")
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, data in files.items():
            archive.writestr(name, data)
        archive.writestr("SHA256SUMS", sums)
        archive.writestr("README.txt", "ESP32-S3 N16R8 / ST7789. Flash ONE merged image at 0x0.\n"
                         "square = 240x240 80 MHz\nlandscape = 320x240 80 MHz\n"
                         "landscape40 = 320x240 40 MHz\n")
    tmp.replace(dest)
    print(sums, dest)


if __name__ == "__main__":
    main()
