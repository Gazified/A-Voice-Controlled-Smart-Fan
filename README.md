# Laboratory 3: A Voice-Controlled Smart Fan

**Mindanao State University – Iligan Institute of Technology**<br>
College of Computer Studies · Department of Computer Applications<br>
BCA152 Microcontrollers · Section B186 · December 12, 2026<br>
Instructor: Asst. Prof. Paul Rodolf P. Castor, M.Sc.

## Project Overview

This project uses an ESP32 to control a fan with four physical buttons and a 5 V relay module. Three relay channels select the fan's low, medium, and high speed settings; a fourth button turns the fan off. Sinric Pro connects the ESP32 to its mobile app and Amazon Alexa over Wi-Fi. AWS services are not used directly by this implementation.

The project is based on the voice-controlled smart fan activity and adapts its cloud control to Sinric Pro.

## Team

| Member | Role | Main responsibilities |
| --- | --- | --- |
| Rabbah Alawi | Project Lead / Firmware Developer | ESP-IDF project setup, FreeRTOS application structure, Sinric Pro integration, and firmware coordination |
| Gazawe Casim | Hardware and Testing Engineer | ESP32, button, and relay wiring; hardware checks; test execution and monitor-log recording |
| Abdul Haq Suba | Documentation and Quality Assurance | README and laboratory-report preparation, test evidence organization, and results review |

## Features

- Physical buttons select OFF, LOW (33%), MEDIUM (66%), or HIGH (100%).
- Relay outputs select one speed channel at a time.
- Sinric Pro percentage requests and Alexa-style range levels (1–3) control the same presets.
- Physical button changes can be reported to Sinric Pro when the device is connected.
- Button control starts locally and does not wait for Wi-Fi or Sinric Pro to become available.
- The firmware uses a mutex to protect shared fan state and an event group for Wi-Fi connection signaling.

## Learning Objectives

- Configure ESP32 GPIO pins as active-low button inputs and relay outputs.
- Implement button polling, edge detection, and debounce using FreeRTOS.
- Use a relay module to select discrete fan speeds instead of PWM speed control.
- Connect ESP32 firmware to Wi-Fi and integrate a device with Sinric Pro.
- Handle power and range-value control requests and synchronize physical changes with the cloud.
- Apply a mutex and event group to protect and signal shared runtime state.
- Verify firmware behavior using ESP-IDF build, flash, monitor, and hardware testing.

## System Architecture

The physical buttons and Sinric Pro both select the same four fan states. The ESP32 updates the relay GPIOs, while the Sinric Pro connection carries remote requests and reports physical changes.

```mermaid
flowchart LR
    Buttons[Four physical buttons] -->|GPIO inputs| ESP32[ESP32 firmware]
    Alexa[Amazon Alexa] --> Sinric[Sinric Pro]
    App[Sinric Pro mobile app] --> Sinric
    Sinric <-->|Wi-Fi| ESP32
    ESP32 -->|GPIO 27, 26, 32| Relays[Three relay channels]
    Relays --> Fan[Fan speed selection]
```

**Figure 1.** System-level view of local button and cloud control paths.

## FreeRTOS Architecture

The application creates a button-scanning task. Sinric Pro callbacks handle remote requests, and ESP-IDF's Wi-Fi event loop reports connection changes. The Sinric Pro component manages its own communication processing; its internal task details are not part of this application's task design.

```mermaid
flowchart TD
    AppMain[app_main initialization] --> ButtonTask[button_task<br/>priority 5]
    ButtonTask -->|GPIO polling; delay between polls| Buttons[GPIO 19, 18, 5, 17]
    Buttons --> ButtonTask
    ButtonTask -->|shared-state mutex| FanState[Power and speed state]
    SinricCallbacks[Sinric Pro callbacks] -->|shared-state mutex| FanState
    FanState --> Relays[Relay GPIO outputs]
    WifiEvents[Wi-Fi event handlers] --> WifiGroup[Wi-Fi event group]
```

**Figure 2.** Application task and event interactions. The button task delays between polls; cloud processing is provided by the Sinric Pro component.

## Hardware / Simulated Components

| Component | Purpose | Status |
| --- | --- | --- |
| ESP32 development board | Reads buttons, controls relay inputs, and connects to Wi-Fi | Used |
| Four momentary buttons | Select OFF, LOW, MEDIUM, or HIGH | Used |
| 5 V four-channel optocoupled relay module | Switches three fan speed selections; IN4 is unused | Used; active-low behavior is assumed in firmware and must be confirmed on the actual board |
| Fan and suitable power source | Load controlled through the relay contacts | Load/contact wiring is not confirmed or verified here |
| Wokwi simulation | Simulated hardware environment | Not configured in this repository |

No Wokwi circuit or simulation configuration is currently included.

## Pin Configuration

| ESP32 GPIO | Connection | Firmware role |
| --- | --- | --- |
| GPIO 19 | OFF button | Active-low input with internal pull-up |
| GPIO 18 | LOW button | Active-low input with internal pull-up |
| GPIO 5 | MEDIUM button | Active-low input with internal pull-up |
| GPIO 17 | HIGH button | Active-low input with internal pull-up |
| GPIO 27 | Relay module IN1 | LOW speed relay output |
| GPIO 26 | Relay module IN2 | MEDIUM speed relay output |
| GPIO 32 | Relay module IN3 | HIGH speed relay output |

The button inputs are expected to be pulled to GND when pressed. Do not connect 5 V to an ESP32 GPIO. GPIO 5 is a boot-strapping pin on common ESP32 boards; avoid holding its button during reset or power-up.

## Task Design

| Task or execution context | Responsibility | Timing / trigger | Priority / blocking |
| --- | --- | --- | --- |
| `button_task` | Polls the four button inputs, debounces presses, and applies the selected preset | Polling loop with 20 ms delay and 40 ms debounce check | Application priority 5; blocks between polls |
| Sinric Pro callbacks | Apply remote power or speed requests and update relay state | Invoked for incoming device requests | Runs in the Sinric Pro component's request-processing context; internal priority is not specified here |
| Wi-Fi event handlers | Start/retry station connection and signal IP connection status | Wi-Fi/IP events | ESP-IDF event-loop context |
| `app_main` | Initializes GPIO, Wi-Fi, Sinric Pro, callbacks, and the button task | Startup, then 1 s delay loop | ESP-IDF application context |

## Inter-Task Communication

- **Mutex (`s_fan_mutex`):** Protects `fan_power_state`, `fan_speed`, `sinricpro_connected`, and access to the device handle where shared between the button task and Sinric Pro callbacks. It prevents concurrent state updates from leaving the relay selection inconsistent.
- **Event group (`s_wifi_event_group`):** `WIFI_CONNECTED_BIT` is set when the station receives an IP address and cleared when Wi-Fi disconnects. Wi-Fi initialization waits for the connection bit before starting Sinric Pro.
- **Queue:** No application queue is used. Button and remote-control paths update the same shared fan state under the mutex.

```mermaid
flowchart LR
    ButtonTask[button_task] --> StateMutex[Fan-state mutex]
    SinricCallbacks[Sinric Pro callbacks] --> StateMutex
    StateMutex --> SharedState[Power and speed state]
    SharedState --> RelayGPIO[Relay GPIOs]
    WifiEvents[Wi-Fi events] --> WifiGroup[WIFI_CONNECTED_BIT event group]
    WifiGroup --> SinricStart[Start Sinric Pro after IP connection]
```

**Figure 3.** Shared fan state is protected by a mutex; the event group signals Wi-Fi readiness. No application queue is used.

## State Machine

The fan uses four discrete states. OFF de-energizes all three speed relays. Each active speed first de-energizes all speed relays, waits briefly, and then activates the selected relay.

```mermaid
stateDiagram-v2
    [*] --> OFF
    OFF --> LOW: Remote ON / LOW saved or no preset saved
    OFF --> MEDIUM: Remote ON / MEDIUM saved
    OFF --> HIGH: Remote ON / HIGH saved
    OFF --> LOW: LOW button / range 1 / percentage 17-49
    OFF --> MEDIUM: MEDIUM button / range 2 / percentage 50-82
    OFF --> HIGH: HIGH button / range 3 / percentage 83-100
    LOW --> OFF: OFF button / remote speed 0 / power OFF
    MEDIUM --> OFF: OFF button / remote speed 0 / power OFF
    HIGH --> OFF: OFF button / remote speed 0 / power OFF
    LOW --> MEDIUM: MEDIUM button / range 2 / percentage 50-82
    LOW --> HIGH: HIGH button / range 3 / percentage 83-100
    MEDIUM --> LOW: LOW button / range 1 / percentage 17-49
    MEDIUM --> HIGH: HIGH button / range 3 / percentage 83-100
    HIGH --> LOW: LOW button / range 1 / percentage 17-49
    HIGH --> MEDIUM: MEDIUM button / range 2 / percentage 50-82
```

**Figure 4.** Fan operating states and preset transitions. Range levels 1, 2, and 3 select LOW, MEDIUM, and HIGH; percentage requests are mapped to the nearest supported preset.

A remote power-off request stops the fan but retains the last nonzero speed, so a later power-on request resumes that preset. Pressing the physical OFF button or setting speed to 0 clears the speed; a subsequent power-on then selects LOW.

## Repository Structure

```text
.
├── main/
│   ├── CMakeLists.txt
│   ├── fan_example.c
│   └── idf_component.yml
├── managed_components/
│   └── sinricpro__esp-idf/   # ESP-IDF-managed dependency; locally modified for range control
├── CMakeLists.txt
├── dependencies.lock
├── sdkconfig.defaults
└── README.md
```

Generated build files are omitted from this overview.

## Getting Started

### Prerequisites

- ESP-IDF and its Windows tools installed and available in an ESP-IDF-enabled PowerShell terminal.
- An ESP32 development board and its USB serial driver.
- A Sinric Pro account with a Fan device configured.
- A 2.4 GHz Wi-Fi network supported by the ESP32.
- Relay, buttons, and fan wired for the intended low-voltage control signals.

### Credentials

Credentials are supplied through ESP-IDF's local `sdkconfig`, which is ignored by Git. Configure them before running the cloud-connected firmware:

```powershell
idf.py menuconfig
```

Set the Wi-Fi and Sinric Pro values under **Smart Fan Configuration**, save, then build. Do not commit `sdkconfig` or share its contents. Without all five values, the device keeps local button control available but does not start Wi-Fi or Sinric Pro. Rotate credentials that were previously exposed before using them again.

## Building the Project

Open an ESP-IDF-enabled PowerShell terminal, change to the project directory, and build:

```powershell
cd C:\esp\smart_fan\fan
idf.py build
```

To flash and monitor the board, close any other serial monitor using the port, then run:

```powershell
idf.py -p COM7 flash monitor
```

Change `COM7` if Windows assigns a different port.

## Running the Wokwi Simulation

Wokwi is not currently configured for this project. The repository does not include `diagram.json` or `wokwi.toml`, so a Wokwi simulation cannot be started from this checkout.

**Required visual to add if simulation is implemented:** a Wokwi circuit image showing the ESP32, buttons, and relay-control connections.

## Unit Testing

The speed-preset and Alexa range-level mapping logic has ESP-IDF Unity unit tests in `tests/unit`. These tests run on the ESP32 and do not operate the relays.

Open an ESP-IDF-enabled PowerShell terminal and run:

```powershell
cd C:\esp\smart_fan\fan\tests\unit
idf.py build
idf.py -p COM7 flash monitor
```

In the serial monitor, press Enter to display the Unity menu, then type `*` to run all tests. A passing run reports `3 Tests 0 Failures`. Close the monitor with `Ctrl+]` when finished. The test app replaces the firmware on the board; restore the fan app by flashing it from the project root:

```powershell
cd C:\esp\smart_fan\fan
idf.py -p COM7 flash monitor
```

Change `COM7` if Windows assigns a different port. Verified on the ESP32 on 2026-12-19: `3 Tests 0 Failures 0 Ignored`, covering percentage boundary snapping and range/preset mappings. These Unity tests verify mapping logic only; they do not verify physical relay operation or end-to-end app/Alexa control.

## Static Code Analysis

GCC's `-fanalyzer` is enabled for both the firmware component and the fan-control component through their CMake files. Running the normal ESP-IDF build therefore analyzes these project sources with the same target, configuration, and include paths used to compile them:

```powershell
cd C:\esp\smart_fan\fan
idf.py build
```

Analyzer diagnostics appear in the build output; ESP-IDF treats compiler warnings as errors by default. To rerun analysis after a clean build:

```powershell
idf.py fullclean
idf.py build
```

| Finding | File/line | Cause | Resolution |
| --- | --- | --- | --- |
| No diagnostics reported | `main/fan_example.c`; `components/fan_control/fan_control.c` | GCC `-fanalyzer` reported no issues in the most recent analyzed build | No analyzer findings to resolve |

Analysis covers those two project components, not third-party components. It does not verify hardware behavior or provide a security certification, and it does not replace unit or integration testing.

## Publishing Notes

The Sinric Pro ESP-IDF component is locally modified to support Fan range-control callbacks. Its implementation, public headers, manifest, and license are retained under `managed_components/sinricpro__esp-idf` so the change is preserved when this project is cloned. Upstream example projects, other generated managed components, and build outputs are ignored.

## Functional Verification

Only observations reported so far are recorded below. Add actual outcomes for the remaining tests before marking them passed.

| Test | Stimulus | Expected result | Observed result | Status |
| --- | --- | --- | --- | --- |
| Physical buttons | Press the wired preset buttons | Matching OFF/LOW/MEDIUM/HIGH selection appears in the monitor and updates the relays | User reported that the buttons work; individual relay-channel results were not recorded here | Partially verified |
| Sinric Pro range control | Set the fan range/speed in the mobile app | Firmware handles `setRangeValue` and applies the nearest preset | SDK range handling was added and the firmware built; end-to-end app test has not been reported | Not verified |
| Alexa power control | Ask Alexa to turn the fan on and off | Power callback updates the fan state and relay outputs | No observed result recorded | Not verified |
| Alexa speed control | Request low, medium, or high speed | The corresponding relay is selected | No observed result recorded | Not verified |

**Required finished-system visual:** add a real photo or screenshot of the completed fan setup after capturing it; none is included yet.

## Engineering Decisions

- Three relay outputs implement discrete fan speeds; PWM is not used to control the relay module.
- A brief all-relays-off interval is used before selecting another speed to reduce overlap during transitions.
- Remote percentage values are snapped to the four supported states, while Alexa range levels 1–3 map directly to LOW, MEDIUM, and HIGH because the relay hardware provides discrete speed selection, not continuous speed control.
- The button task starts before Wi-Fi initialization so local controls can work while network connection is pending.
- A mutex protects fan state accessed by both local button handling and cloud callbacks.
- The Sinric Pro mobile app sends `setRangeValue`; the managed Fan component was extended locally to dispatch range-controller requests to the fan callbacks.

## Limitations

- The relay board's active-low trigger behavior is an assumption and must be checked against the exact module.
- The firmware exposes three speed relays and assumes their contact wiring selects the intended fan speed.
- No Wokwi simulation is included; the Unity tests and GCC static analysis are described in their sections above.
- Alexa and Sinric Pro range-control changes require end-to-end verification on the flashed device.
- The range-controller change is vendored under `managed_components/sinricpro__esp-idf` to preserve it in source control.
- GPIO 5 may affect ESP32 boot behavior if held during reset.
- Mains-voltage fan wiring is not reviewed or verified by this README. Do not work on live mains wiring.

## Future Improvements

- Move the Sinric Pro range-controller patch into a maintained upstream fork when one is available.
- Add automated tests for percentage-to-preset mapping and state transitions.
- Add Wokwi configuration and test only the peripherals supported by the simulator.
- Record repeatable physical relay, mobile-app, and Alexa test results.

## References and Acknowledgments

- *Internet of Things with ESP32*, Chapter 12, “A Voice-Controlled Smart Fan” (project inspiration).
- [Sinric Pro ESP-IDF component](https://github.com/sinricpro/esp-idf).
- [Sinric Pro Alexa integration guide](https://help.sinric.pro/pages/alexa.html).
- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/).
- Laboratory course materials and instructor.
