# ESP32-S3 FUN

ESP32-S3-N16R8 development board demo. The board creates a Wi-Fi hotspot and serves a small web page for controlling the onboard RGB LED.

## Board

- Chip: ESP32-S3, QFN56, dual core, 240 MHz
- Flash: 16 MB
- PSRAM: 8 MB
- USB: USB-Serial/JTAG
- Wireless: Wi-Fi, Bluetooth 5 LE
- Tested port on this PC: COM8
- Tested MAC: `44:1b:f6:8c:ec:a4`

The red LED on the board is the power/status LED. The controllable LED is the white square marked `RGB`.

## Features

- ESP32 hosted Wi-Fi AP
- Web control page at `192.168.4.1`
- RGB modes: rainbow, breathe, flash, fixed color, off
- RGB GPIO test buttons for common clone board pins: GPIO48, GPIO38, GPIO21, GPIO8, GPIO2
- BOOT button short press cycles modes, long press turns the RGB LED off

## Use

1. Flash the sketch in `esp32_s3_fun/esp32_s3_fun.ino`.
2. Reboot the board without holding BOOT.
3. Connect to Wi-Fi:
   - SSID: `ESP32-S3-FUN`
   - Password: `12345678`
4. Open `http://192.168.4.1`.
5. If the RGB LED does not respond, test GPIO buttons on the page. Start with GPIO48, then GPIO38, then GPIO21.

## Arduino CLI

Compile:

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PSRAM=disabled,PartitionScheme=app3M_fat9M_16MB" .\esp32_s3_fun
```

Upload:

```powershell
arduino-cli upload -p COM8 --fqbn "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,UploadMode=default,UploadSpeed=921600,FlashSize=16M,PSRAM=disabled,PartitionScheme=app3M_fat9M_16MB" .\esp32_s3_fun
```

If the board is stuck in download mode, unplug USB, make sure BOOT is not held, plug USB back in, then press RST once.
