# Uno Flight Stick

A DIY USB flight controller for Microsoft Flight Simulator 2024 built around an Arduino Uno R3. One USB cable carries joystick input, live aircraft data and firmware updates.

- **Controls** — a two-axis thumbstick, a throttle knob and three assignable buttons.
- **Artificial horizon** — an 8×8 MAX7219 matrix shows bank and pitch. The horizon moves down as the nose rises.
- **Throttle meter** — six LEDs show engine 1’s throttle setting, with the last LED fading between steps.

The ATmega328P reads the controls and drives the displays. Custom [LUFA](src/usb/vendor/LUFA/License.txt) firmware on the ATmega16U2 presents a standard USB joystick and keeps the serial port available for PlatformIO.

The controls work on their own. For live displays, run **FlightBridge** on the Windows simulator PC. It reads aircraft data through SimConnect and sends it to the Uno over USB. A built-in demo exercises both displays without launching the game.

![Uno Flight Stick showing the artificial horizon and throttle LEDs in action](assets/uno-flight-stick.gif)

## Hardware and wiring

**Check the chip next to the USB socket before buying parts.** This build needs an Uno R3 with a programmable ATmega16U2. The USB firmware is incompatible with CH340 and CP210x boards and the Uno R4.

### Parts

- Arduino Uno R3 with an ATmega328P and a flashable ATmega16U2, plus a USB data cable
- Two-axis analog joystick module with a push switch
- Linear potentiometer for throttle, for example 10 kΩ
- Two normally open momentary pushbuttons
- One MAX7219 8×8 LED matrix module
- Six indicator LEDs and six individual series resistors, for example 330 Ω for typical indicator LEDs
- Breadboard and jumpers

Disconnect USB before changing wires. Use a shared ground and 5 V rail. Check for breaks in the breadboard power rails. The firmware starts the matrix at low brightness.

### Pin map

| Uno | Connect to | Function |
| --- | --- | --- |
| 5V / GND | Joystick and matrix supply pins, potentiometer outer terminals | Shared supply |
| A0 | Joystick VRx | Y axis, elevator |
| A1 | Joystick VRy | X axis, ailerons, inverted |
| A2 | Potentiometer wiper | Z axis, throttle, inverted |
| D8 | Joystick SW | Button 1 |
| D9 | Pushbutton to GND | Button 2 |
| A3 | Pushbutton to GND | Button 3 |
| D10 | Matrix CS or LOAD | Chip select |
| D11 | Matrix DIN | Data input |
| D13 | Matrix CLK | Clock |
| D7, D2, D3, D4, D5, D6 | Six individual LEDs in this order | Throttle, bottom to top |
| D0, D1 | Leave free | Serial link between processors |

All three switches use internal pull-ups. Pressing a switch connects its pin to ground. A3 works as a digital input. The axis assignments assume the joystick cable exits at the **top**. The test sketch reports raw A0 and A1 before flight-axis mapping.

### Throttle meter

Wire each pin through its own resistor to the LED anode (long leg). Connect the cathode to ground. D7 is the first LED, followed by D2 through D6.

```text
  Full     D6  ── resistor ── LED ── GND
           D5  ── resistor ── LED ── GND
           D4  ── resistor ── LED ── GND
           D3  ── resistor ── LED ── GND
           D2  ── resistor ── LED ── GND
  First    D7  ── resistor ── LED ── GND
```

Each LED covers one sixth of the range. The last active LED fades in gradually. At 50% throttle, D7, D2 and D3 settle at full brightness. The meter tracks the simulator's engine 1 lever position, which can differ from the physical knob.

### Artificial horizon

Use the **DIN** end of the module. The single line moves down as the nose rises and up as it falls. A left bank lowers the right end. Vertical travel is one pixel per 5° of pitch, limited to three pixels in either direction.

If level flight gives a vertical line, adjust `rotation` in [main.cpp](src/main.cpp) in clockwise quarter turns. Use `mirror` for a reflected module. Compare pitch and bank separately against the cockpit. Upload only the main sketch after these changes.

## Firmware installation

### 1. Build from the repository root

Download and extract the repository or clone it with Git. Open a terminal in the folder containing [platformio.ini](platformio.ini). Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) or open the project in PlatformIO IDE. Use a PlatformIO terminal for these commands. The first build fetches the AVR toolchain. LUFA is included.

```sh
pio run -e hardware_test -e uno -e usb16u2
pio device list
```

| Environment | Processor | Purpose |
| --- | --- | --- |
| hardware_test | ATmega328P | Temporary bench checks |
| uno | ATmega328P | Main flight firmware |
| usb16u2 | ATmega16U2 | Joystick, telemetry and USB serial |

The output of each build is `.pio/build/ENVIRONMENT/firmware.hex`. The two processors require different images. PlatformIO only uploads sketches to the 328P. USB flashing is a separate, manual step.

### 2. Test the wiring

Compare the device list before and after connecting the board. On macOS, `python3 tools/devices.py` also shows USB IDs. Replace `PORT` in the commands below with your board's path or COM port. Close any application holding that port before uploading.

```sh
pio run -e hardware_test -t upload --upload-port PORT
pio device monitor --port PORT --baud 115200
```

Check the LED chase, matrix row and column sweeps, moving cursor and independent meter ramp. Press D8 for an X. Look for each of D8, D9 and A3 changing from UP to DOWN in the monitor. Turn the knob to check A2. Exit the monitor with Ctrl+C.

### 3. Install the main sketch

```sh
pio run -e uno -t upload --upload-port PORT
```

Wait for upload verification. The screen and meter now wait for telemetry. The serial stream is binary. Opening the serial monitor with DTR resets the main chip and interrupts the joystick, so keep it closed during use.

### 4. Prepare recovery before changing the USB chip

Only continue on an Uno R3 with a working ATmega16U2 DFU bootloader. Save the [stock Uno R3 USB serial image](https://github.com/arduino/ArduinoCore-avr/blob/master/firmwares/atmegaxxu2/arduino-usbserial/Arduino-usbserial-atmega16u2-Uno-Rev3.hex) locally using **Download raw file**. This restores Arduino's factory USB behaviour. Keep a separate backup of any custom firmware you need.

Choose the tool for the computer you use to flash the board.

- **macOS** — install dfu-programmer 1.1 with `brew install dfu-programmer` and use the commands below.
- **Windows** — follow [Arduino’s FLIP instructions](https://support.arduino.cc/hc/en-us/articles/4408887452434) for the driver and programmer. After entering DFU in steps 1 and 2 below, select the ATmega16U2 in FLIP, open USB, and load `.pio/build/usb16u2/firmware.hex`. Run erase, blank check, program and verify in FLIP instead of using the terminal commands.

The USB build reserves the top 4 KiB for DFU. Do not change fuses or erase the bootloader.

### 5. Install the USB application

1. Close the bridge and any serial monitor. Disconnect other DFU boards.
2. Keep the target board powered by USB. Follow [Arduino's pin diagram](https://support.arduino.cc/hc/en-us/articles/4410804625682) to briefly connect RESET to GND on the six-pin header by the USB socket. Remove the jumper immediately.
3. Confirm a single ATmega16U2 in DFU mode (`03eb:2fef`). Run `dfu-programmer atmega16u2 get bootloader-version`. Stop if identification fails.
4. From the project root, run the following command. It replaces the USB application and validates the write.

```sh
dfu-programmer atmega16u2 flash --erase-first .pio/build/usb16u2/firmware.hex
```

Wait for **Validating... Success**. If validation fails, stay in DFU and check the target and image. Once validated, unplug and reconnect the board with the jumper removed. Look for **Uno Flight Stick** (`1209:0001`) and a serial port. Run `pio device list` again because the port may change.

## Windows and MSFS 2024

### 1. Check the controls

Connect the flashed Uno to the Windows simulator PC. Press **Win + R**, enter `joy.cpl`, select **Uno Flight Stick** and open **Properties**. Move the stick, turn the throttle and press all three buttons separately. This check works with the bridge closed.

In **MSFS 2024 → Settings → Controls**, select **Uno Flight Stick**. Show all controls, including unassigned ones, and save a custom profile.

| Input | Suggested binding |
| --- | --- |
| X | Ailerons Axis |
| Y | Elevator Axis |
| Z | Throttle Axis (0 to 100%) |
| Button 1 · D8 | Joystick click, assign as desired |
| Button 2 · D9 | Toggle Landing Gear, on press without repeat |
| Button 3 · A3 | Any independent action, such as Toggle Parking Brake |

Use continuous axis bindings. Check direction against the cockpit controls and invert axes in the profile if necessary. Remove duplicate throttle bindings. Try a retractable-gear aircraft when testing Button 2.

### 2. Build the Windows bridge

With the [.NET 9 SDK](https://dotnet.microsoft.com/en-us/download/dotnet/9.0) installed, run this from the repository root. You can cross-compile the Windows x64 package on another machine.

```sh
dotnet publish windows-bridge -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -o release/windows
```

Copy the **entire** resulting `release/windows` folder to a permanent, writable location on the simulator PC. Keep `SimConnect.dll` beside `FlightBridge.exe`. The app includes the .NET runtime. The native DLL requires the [Microsoft Visual C++ x64 runtime](https://aka.ms/vs/17/release/vc_redist.x64.exe).

### 3. Test the displays

Double-click **Demo.cmd** with other copies of FlightBridge closed. The demo waits for the stick, plays ten seconds of simulated flight data and stops. Both displays should clear after about a second.

Run **FlightBridge.exe** and leave it open. Launch MSFS before or after the bridge and load a flight. Start with a stock single-engine aircraft. On connection the bridge reports the first bank, pitch and throttle sample. Check the instruments against the cockpit before binding extra controls.

| In the simulator | On the controller |
| --- | --- |
| Wings level, zero pitch | One horizontal line near the centre |
| Nose up, then down | The line moves down, then up |
| Bank left, then right | The right end drops, then rises |
| Set engine 1 to 50% throttle | The bottom three LEDs light |
| Stop the bridge | Both displays clear after one second. The controls still work. |

### Data path

```mermaid
flowchart LR
    Controls["Stick, knob and switches"] --> AVR[ATmega328P]
    AVR -->|UART controls| USB[ATmega16U2]
    USB -->|USB HID joystick| Sim[MSFS 2024]
    Sim -->|SimConnect| App[FlightBridge]
    App -->|HID feature report| USB
    USB -->|UART telemetry| AVR
    AVR --> Panel[Horizon and LED meter]
```

The 328P sends controls every 10 ms. The Windows bridge samples simulator data and limits display updates to about 30 Hz. USB serial remains available for PlatformIO at 115200 baud, 8N1. Opening it with DTR resets the main chip. The USB firmware returns neutral after 150 ms without controls and suppresses display traffic during uploads.

### Wire format

Each UART frame contains a sync byte, five payload bytes and a CRC-8/ATM over the first six bytes (polynomial 0x07, initial value zero). Both HID reports carry only the five payload bytes. HidSharp reserves an extra leading zero for the unnumbered report ID.

| Direction | Sync | Payload |
| --- | --- | --- |
| Main → USB | `0xA6` | X, Y, Z in bits 0–9, 10–19 and 20–29. D8, D9, A3 in bits 32–34. Other bits zero. |
| USB → main | `0x5A` | Signed little-endian 16-bit bank and pitch in tenths of a degree, then one byte for throttle (0–100). |

The bridge requests `PLANE BANK DEGREES` and `PLANE PITCH DEGREES` in degrees, and `GENERAL ENG THROTTLE LEVER POSITION:1` in percent. Keep report lengths, the device name and USB IDs in [Descriptors.c](src/usb/Descriptors.c) consistent with [Program.cs](windows-bridge/Program.cs).

### Calibration

- [main.cpp](src/main.cpp) sets the stick centre, dead zone, pitch direction and matrix orientation.
- [controls.h](src/controls.h) maps the rotated stick and reversed lever and packs all three buttons.
- [panel.h](src/panel.h) and [meter.h](src/meter.h) use Timer1 and PORTD for six-channel 400 Hz software PWM. Preserve the D0/D1 serial bits when changing the mask.

### Dependencies and distribution

- PlatformIO Atmel AVR 5.3.0 provides the Arduino framework and SPI library.
- [LUFA 210130](https://github.com/abcminiuser/lufa/tree/LUFA-210130) supplies the USB stack. The descriptors derive from VirtualSerialMouse. Keep Dean Camera's copyright and [license notice](src/usb/vendor/LUFA/License.txt) with the source.
- [HidSharp 2.1.0](https://www.nuget.org/packages/HidSharp/2.1.0) handles USB feature reports. [CTrue.FsConnect 1.4.0](https://www.nuget.org/packages/CTrue.FsConnect/1.4.0) provides the native x64 SimConnect client used by the bridge.
- The prototype uses test VID/PID `1209:0001`. For distributed hardware, obtain an assigned ID and update both the descriptor and bridge discovery filter.
- Generated binaries, Arduino's factory recovery image and the native simulator DLL are excluded from Git. Review dependency redistribution terms before publishing binary packages.
