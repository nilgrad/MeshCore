# Elecrow ThinkNode M1 Custom BLE Companion Firmware

Build, flash, and upgrade guide for running a custom MeshCore BLE Companion firmware on the **Elecrow ThinkNode M1** (nRF52840 MCU, Semtech SX1262 LoRa transceiver, Quectel L76K GPS with hardware switch, buzzer, and 1.54" 200x200 monochrome e-ink display).

## What This Customization Changes

Stock `ThinkNode_M1_companion_radio_ble` firmware (v1.19.0+) puts the e-ink screen to sleep after 5 minutes (`AUTO_OFF_MILLIS=300000`). This custom build keeps the e-ink display continuously updated and replaces the default Home page with a compact status dashboard across 5 files:

1. **`variants/thinknode_m1/platformio.ini`**: Adds `[env:ThinkNode_M1_custom_companion_ble]` extending `env:ThinkNode_M1_companion_radio_ble` (inheriting v1.19.0's `GxEPD2_154_D67` e-ink driver, `EINK_REFRESH_LOOP` non-blocking refresh, `BACKLIGHT_BTN=PIN_BUTTON2`, 9-row lists, and 165-char message previews):
   - Overrides `-D AUTO_OFF_MILLIS=0` so the e-ink panel stays live continuously (CRC32 skips unchanged frames).
   - Sets `-D EINK_MAX_PARTIAL_REFRESH=60` (default for `ui.max_partial`) to trigger a periodic full wipe every 60 partial updates and prevent ghosting.
   - Enables the custom M1 status Home screen (`-D UI_M1_STATUS_HOME=1`) and stamps `-D FIRMWARE_VERSION='"v1.19.0-m1"'`.
2. **`src/helpers/ui/GxEPDDisplay.cpp`**: Powers off the EPD high-voltage booster (`display.powerOff()`) after each partial refresh in `endFrame()` (preventing panel drift/tearing while always-on, without losing controller RAM) and always configures `setPartialWindow()` in `startFrame()` even after a periodic full wipe.
3. **`variants/thinknode_m1/ThinkNodeM1Board.h`**: Drives `DISP_BACKLIGHT` LOW during `powerOff()` so the frontlight rail shuts down cleanly on shutdown.
4. **`src/helpers/ui/companion-new/UITask.h`** and **`UITask.cpp`** (gated under `#ifdef UI_M1_STATUS_HOME`):
   - **Always-on 200x200 e-ink Home screen layout:**
     - Header: Node name (ellipsized so long names never overlap icons) + charging/muted icons + piecewise LiPo battery gauge
     - Page dots + divider
     - Connection hero (`Connected`, `PIN: XXXXXX`, `BLE Off`, or `BLE Ready`)
     - Unread message count (`Msg: N`) and synced local date/time (`MM/DD HH:MM`, or `--:--` before BLE/GPS time sync)
     - Radio parameters (`906.875MHz` / `BW250`, `SF11 CR4/5` / `22dBm`)
     - Mesh traffic (`Nodes:N` contacts and `Rx:N` received packets)
     - Most recently heard advert (`Last:<name>` with coarse age `now`/`Xm`/`Xh`/`Xd`, or `Last: --`)
     - Footer: GPS status (`GPS:Off`, `GPS:NoFix`, or `GPS:Nsat`) and power (`USB X.XV` on USB power, or `XX% X.XV` on battery)
   - **E-ink friendly refresh behavior:**
     - Refreshes immediately when BLE connects/disconnects, USB power changes, the hardware GPS switch flips, a button is pressed, or an unread message arrives while disconnected.
     - Uses a calm 60-second heartbeat on the Home screen and rounds voltage to `0.1V` and battery percentage to `5%` steps so minor ADC jitter does not trigger unnecessary e-ink refreshes.
     - Double-clicking the backlight button triggers an immediate full-screen e-ink refresh; triple-clicking blanks and sleeps the screen.
     - While connected over BLE, incoming messages handled directly by the phone app do not hijack the display to `MsgPreviewScreen` (preventing double e-ink flashes on every chat message). When disconnected, incoming messages display on `MsgPreviewScreen` and play the buzzer as usual.
   - **All other built-in pages remain available** via the Function button (click: next page, double-click: previous page, long-press: page action, triple-click: toggle buzzer mute): Recent Adverts, Radio (with live Noise Floor), Bluetooth toggle, Send Advert, GPS details, and Repeater Discovery.

---

## Building the Firmware

From the root of your MeshCore repository (with PlatformIO `pio` installed):

```bash
pio run -e ThinkNode_M1_custom_companion_ble -t create_uf2
```

This compiles the firmware and generates an nRF52840 UF2 image (family `0xADA52840`, start address `0x26000`) at:

```text
.pio/build/ThinkNode_M1_custom_companion_ble/firmware.uf2
```

---

## Flashing to the ThinkNode M1

1. Connect the ThinkNode M1 to your computer via USB-C (make sure the rotary power switch is ON).
2. Double-tap the **RESET** button quickly to enter UF2 bootloader mode. The device mounts as a USB mass-storage drive.
3. Copy `.pio/build/ThinkNode_M1_custom_companion_ble/firmware.uf2` onto the mounted UF2 drive.
4. Wait a few seconds. The drive unmounts and the ThinkNode M1 reboots automatically into the new firmware.

Normal UF2 flashes do not erase `InternalFS` or QSPI flash, so your node identity, contacts, channels, radio settings, and BLE PIN are preserved.

---

## Upgrading When a New MeshCore Release Comes Out

Keep `main` clean (matching `upstream/main`) and keep all ThinkNode M1 customizations on `custom/m1-companion`.

1. **Fetch upstream commits and release tags:**
   ```bash
   git fetch upstream --tags
   ```
2. **Find the latest companion release tag:**
   ```bash
   git tag -l "companion-*" --sort=-creatordate | head -n 5
   ```
3. **Sync `main` and rebase `custom/m1-companion` onto the new release tag (or `upstream/main`):**
   ```bash
   git checkout main && git merge --ff-only upstream/main && git push origin main
   git checkout custom/m1-companion
   git rebase <tag-or-upstream/main>
   ```
4. **Update `-D FIRMWARE_VERSION` in `variants/thinknode_m1/platformio.ini`** if the release version bumped, then clean and rebuild:
   ```bash
   pio run -e ThinkNode_M1_custom_companion_ble -t clean
   pio run -e ThinkNode_M1_custom_companion_ble -t create_uf2
   ```
5. **Flash the rebuilt `.uf2`** by double-tapping **RESET** and copying `.pio/build/ThinkNode_M1_custom_companion_ble/firmware.uf2` onto the UF2 drive.
