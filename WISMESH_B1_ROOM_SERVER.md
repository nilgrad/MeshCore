# WisMesh Board ONE (B1) Custom Room Server Firmware

Build, flash, and upgrade guide for running a custom MeshCore Room Server on the **RAKwireless WisMesh Board ONE (B1)** (RAK4630/RAK4631 core with nRF52840 MCU, Semtech SX1262 LoRa transceiver, no GPS module, and soldered 1.3" I2C OLED display).

## What This Customization Changes

Stock `RAK_4631_room_server` firmware does not drive `WB_IO2` (GPIO 34, the `3V3_S` switched peripheral power rail on WisMesh Board ONE) HIGH, and it powers off the display after `AUTO_OFF_MILLIS` (20 seconds) with no live status view. This custom build fixes those issues on top of MeshCore **v1.19.0**:

1. **`variants/rak4631/RAK4631Board.cpp`**: When `ENABLE_3V3_S` is defined, drives `WB_IO2` (GPIO 34) HIGH and waits 50 ms before I2C and display initialization so the `3V3_S` OLED rail is powered and stable.
2. **`variants/rak4631/platformio.ini`**: Adds `[env:RAK_4631_B1_room_server]` extending `rak4631`:
   - Uses v1.19.0's `AutoDetectDisplay` (automatically detects SSD1306/SSD1315 vs SH1106 at I2C `0x3C`) with `-D ENABLE_3V3_S=1`.
   - Enables the custom live OLED status screen (`-D UI_B1_ROOM_STATUS=1`), disables screen sleep (`-D AUTO_OFF_MILLIS=0`), uses a 30-second heartbeat (`-D UI_REFRESH_MILLIS=30000`) with immediate event-driven redraws on new packets/posts, and dims OLED contrast (`-D DISPLAY_CONTRAST=0x30`) for 24/7 longevity.
   - Tags the build `-D FIRMWARE_VERSION='"v1.19.0-b1"'` and disables GPS probing (`-UENV_INCLUDE_GPS`).
   - Enables `-D MESH_PACKET_LOGGING=1` so the room server streams `RAW: <hex>` and `RX`/`TX` metadata lines over USB serial (`115200` baud) for RF capture bridges such as `meshcoretomqtt` (`mctomqtt`) feeding CoreScope.
3. **`src/helpers/ui/SSD1306Display.cpp`** and **`SH1106Display.cpp`**: Applies `DISPLAY_CONTRAST` at display init when defined.
4. **`examples/simple_room_server/MyMesh.h`** and **`MyMesh.cpp`**: Exposes lightweight read-only status getters (`getStoredPostCount()`, `getUptimeSecs()`, `getBattMilliVolts()`, `isExternalPowered()`, `getPacketsRecv()`, `getLastRSSI()`, `getLastSNR()`) and adds a `disp` USB serial diagnostic command (reports init state, on state, I2C scan, and `0x3C` status byte).
5. **`src/helpers/ui/server/UITask.h`**, **`UITask.cpp`**, and **`examples/simple_room_server/main.cpp`** (gated under `#ifdef UI_B1_ROOM_STATUS`):
   - Displays the MeshCore boot splash for 4 seconds, then switches to a persistent 6-row status screen that redraws immediately on new RX packets, stored posts, or USB power changes (rate-limited to 1s during bursts) and on a 30-second heartbeat with zero heap allocation and rollover-safe `millis()` timing.
   - **OLED layout (128x64):**
     - Row 0: Node / Room Name (ellipsized if long) + mini battery gauge icon when running on battery + 1px divider
     - Row 1: Radio frequency (MHz) and bandwidth (kHz)
     - Row 2: Spreading factor, coding rate, and TX power (dBm)
     - Row 3: Stored posts (`Posts:X/32`) and RX packet count (`Rx:N`)
     - Row 4: Last packet RSSI and SNR (`-XXdBm SNR:+X.XdB`, or `--` until first RX)
     - Row 5: Uptime (`Up Mm` / `HhMMm` / `DdHHh`) and power (`USB X.XXV` on USB power, or `XX% X.XXV` on battery)
   - **Burn-in protection:** Shifts the layout across a 3x3 pixel grid (`0..2` px on X and Y) every 60 seconds (`UI_PIXEL_SHIFT_SECS`) and runs at dimmed contrast (`0x30`).

---

## Building the Firmware

From the root of your MeshCore repository (with PlatformIO `pio` installed and on your `PATH`):

```bash
pio run -e RAK_4631_B1_room_server -t create_uf2
```

This compiles the firmware and converts `firmware.hex` into an nRF52840 UF2 image (family `0xADA52840`, start address `0x26000`) at:

```text
.pio/build/RAK_4631_B1_room_server/firmware.uf2
```

> Tip: If you want the build stamped with a custom version string and copied to `out/`, you can also use MeshCore's build script:
> ```bash
> FIRMWARE_VERSION=v1.19.0-b1 sh build.sh build-firmware RAK_4631_B1_room_server
> ```

---

## Flashing to the WisMesh Board ONE (B1)

1. Connect the WisMesh Board ONE (B1) to your computer via USB.
2. Double-tap the **RESET** button quickly. The board enters UF2 bootloader mode and mounts as a USB mass-storage drive named `RAK4631`.
3. Copy `.pio/build/RAK_4631_B1_room_server/firmware.uf2` onto the `RAK4631` drive.
4. Wait a few seconds. The drive will unmount and the board will reboot automatically into the new firmware.

Normal UF2 flashes do not erase `InternalFS`, so your node identity, room name, radio settings, passwords, and ACL are preserved.

---

## Diagnostics

You can run `disp` over USB serial (`115200` baud) to inspect the display init state, on state, I2C bus scan, and controller status byte at `0x3C` (`0x03` for SSD1306/SSD1315, `0x00`/`0x08` for SH1106 — handled automatically by `AutoDetectDisplay`).

---

## Upgrading When a New MeshCore Release Comes Out

Keep `main` clean (matching `upstream/main`) and keep all WisMesh B1 customizations on `custom/b1-room-server`.

1. **Fetch upstream commits and release tags:**
   ```bash
   git fetch upstream --tags
   ```
2. **Find the latest room server release tag:**
   ```bash
   git tag -l "room-server-*" --sort=-creatordate | head -n 5
   ```
3. **Sync `main` and rebase `custom/b1-room-server`:**
   ```bash
   git checkout main && git merge --ff-only upstream/main && git push origin main
   git checkout custom/b1-room-server
   git rebase <tag-or-upstream/main>
   ```
4. **Update `-D FIRMWARE_VERSION` in `variants/rak4631/platformio.ini`**, clean, and rebuild:
   ```bash
   pio run -e RAK_4631_B1_room_server -t clean
   pio run -e RAK_4631_B1_room_server -t create_uf2
   ```
5. **Flash the updated `.uf2`** by double-tapping **RESET** and copying `.pio/build/RAK_4631_B1_room_server/firmware.uf2` onto the `RAK4631` drive.
6. **Push the rebased branch:**
   ```bash
   git push --force-with-lease origin custom/b1-room-server
   ```
