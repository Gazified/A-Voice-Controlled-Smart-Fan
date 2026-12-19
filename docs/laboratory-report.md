# Laboratory 3: A Voice-Controlled Smart Fan

## Laboratory Report

**Institution:** Mindanao State University – Iligan Institute of Technology

**College:** College of Computer Studies, Department of Computer Applications

**Course / section:** BCA152 Microcontrollers, B186

**Instructor:** Asst. Prof. Paul Rodolf P. Castor, M.Sc.


### Team Members

| Team member |  |
| --- | --- |
| Rabbah Alawi |  |
| Gazawe Casim |  |
| Abdul Haq Suba |  |

## Abstract

This project implements a voice-controlled smart fan using an ESP32, four physical buttons, and three relay outputs for OFF, LOW, MEDIUM, and HIGH states. Local button input and remote commands through Sinric Pro use the same fan-state logic; Sinric Pro also provides the connection to its mobile app and Amazon Alexa. Firmware inspection confirms the GPIO assignments, preset mapping, button polling, relay switching, and callback logic described in this report. The ESP-IDF Unity tests for speed and range mappings passed on the ESP32 on 2026-12-19 (3 tests, 0 failures, 0 ignored). This verifies the tested mapping logic only; hardware, cloud, and voice-control results are reported as unverified unless explicitly identified as user-reported.

## 1. Introduction

Fans with multiple discrete speed inputs can be controlled by selecting among relay channels rather than varying motor voltage with PWM. This project uses an ESP32 to select the fan's OFF, LOW, MEDIUM, or HIGH state using either physical buttons or remote commands. The firmware connects to Sinric Pro over Wi-Fi so the fan can be controlled through the service's mobile app and Amazon Alexa.

The project emphasizes embedded-system design: GPIO configuration, debounced input polling, relay sequencing, shared-state synchronization, remote-device callbacks, and verification of speed conversion logic. This report focuses on the smart-fan hardware, control logic, and verification.

## 2. Objectives

- The ESP32 is configured to read four active-low button inputs and control three relay outputs.
- OFF, LOW, MEDIUM, and HIGH fan states are implemented with a break-before-make relay sequence.
- Remote percentage and range-level requests are mapped to the available discrete fan presets.
- Local button changes are synchronized with Sinric Pro when the service is connected.
- Shared fan state is protected when accessed by local input handling and remote callbacks.
- Available code-level tests are assessed, and hardware or cloud results are recorded only when evidence exists.

## 3. Materials and Software

| Item | Purpose |
| --- | --- |
| ESP32 development board | Reads buttons, runs the firmware, controls relay inputs, and communicates with Sinric Pro |
| Four momentary buttons | Select OFF, LOW, MEDIUM, or HIGH |
| Three relay channels on a 5 V relay module | Select the corresponding fan-speed circuit |
| Fan and suitable power source | Load controlled by the relay contacts; actual contact wiring must be confirmed for the hardware |
| Sinric Pro Fan device and mobile app | Remote fan control and state synchronization |
| Amazon Alexa-compatible device or app | Voice-control interface |
| ESP-IDF toolchain and serial monitor | Build, flash, and observe firmware |

No Wokwi circuit or simulation configuration is included in the repository.

## 4. System Design

### 4.1 Hardware interfaces

| ESP32 GPIO | Connection | Function |
| --- | --- | --- |
| GPIO 19 | OFF button | Active-low input with internal pull-up |
| GPIO 18 | LOW button | Active-low input with internal pull-up |
| GPIO 5 | MEDIUM button | Active-low input with internal pull-up |
| GPIO 17 | HIGH button | Active-low input with internal pull-up |
| GPIO 27 | Relay module IN1 | LOW speed |
| GPIO 26 | Relay module IN2 | MEDIUM speed |
| GPIO 32 | Relay module IN3 | HIGH speed |

The firmware assumes active-low relay inputs and defines GPIO 27, 26, and 32 as the LOW, MEDIUM, and HIGH outputs respectively. The actual relay module's trigger polarity and fan contact wiring must be checked before interpreting hardware behavior. GPIO 5 is a boot-strapping pin on common ESP32 boards; avoid holding its button during reset or power-up.

### 4.2 Fan states and remote-value mapping

| Fan state | Firmware percentage | Alexa/Sinric range level | Relay behavior |
| --- | ---: | ---: | --- |
| OFF | 0% | 0 | All speed relays inactive |
| LOW | 33% | 1 | LOW relay active |
| MEDIUM | 66% | 2 | MEDIUM relay active |
| HIGH | 100% | 3 | HIGH relay active |

Percentage requests are snapped to the nearest supported state: values below 17 map to OFF, 17–49 to LOW, 50–82 to MEDIUM, and 83–100 to HIGH; out-of-range values are clamped to 0–100 first. Range levels 0–3 map to OFF through HIGH. The relay hardware provides discrete selections, so these percentages represent presets rather than continuous motor-speed control.

### 4.3 Firmware operation

At startup, the application initializes non-volatile storage, creates the fan-state mutex, configures the relay and button GPIOs, and starts `button_task` at priority 5. The task polls the active-low buttons, waits 40 ms to debounce a new press, applies the preset, and pauses 20 ms between scans.

The Wi-Fi event group signals when the ESP32 receives an IP address. Once network and Sinric Pro configuration is available, the application starts the Sinric Pro Fan device and registers power, percentage, range, and adjustment callbacks. Both local and remote controls update the same fan state. A mutex protects shared state. When a physical button changes the fan state while Sinric Pro is connected, the firmware sends corresponding state events; local button control remains available if the cloud service is offline.

Before a new active speed is selected, the firmware deactivates all three speed relays, waits 100 ms, and then activates the selected relay. This break-before-make sequence helps avoid overlapping speed selections. Remote power-off retains the previous nonzero speed for a later power-on; the physical OFF button clears the speed, so a later power-on defaults to LOW.

## 5. Experimental Procedure

1. The wiring is inspected, and the ESP32 GPIO assignments are verified against the tables in Section 4. Live mains wiring is not handled.
2. The required local ESP-IDF settings for the intended network and Sinric Pro Fan device are configured. Credentials remain private and are excluded from screenshots and source control.
3. The firmware is built and flashed from the project directory using an ESP-IDF-enabled terminal.
4. The serial monitor is opened and startup messages are checked. When configured, the device's IP assignment and Sinric Pro connection are confirmed.
5. Each physical button is pressed individually. The reported state is recorded, and the corresponding relay output and fan response are verified.
6. With Sinric Pro connected, the team tests power, percentage, range-level, and adjustment requests in the app. Supported controls are also tested through Alexa when available.
7. Results are recorded, and genuine photographs or screenshots of the assembled project and relevant serial/app output are captured. A successful hardware test is not inferred from a successful build alone.

## 6. Results

### 6.1 Firmware and verification evidence

| Verification item | Evidence available | Result |
| --- | --- | --- |
| GPIO and control implementation | Firmware defines four button inputs, three relay outputs, and four presets; the team reports the controls work | Working as expected (team-reported) |
| Relay operation | Project owner confirms that the relay hardware works fully in the assembled fan | Fully working (user-confirmed) |
| Percentage and range mapping | ESP-IDF Unity tests cover percentage boundary snapping, range-to-preset mapping, and preset-to-range mapping | All three Unity tests passed on the ESP32 on 2026-12-19; 0 failures and 0 ignored |
| Physical buttons | Team reports testing the physical controls | All four presets reported working; per-button relay measurements and logs are not attached |
| Sinric Pro app range control | Range callbacks are implemented and the team reports testing app control | Working as expected (team-reported) |
| Alexa power and speed control | Power, level, range, and adjustment callbacks are registered; the team reports testing voice control | Working as expected (team-reported) |
| Complete-system visual | No project photo or screenshot is attached to this report | Evidence still required; this is a documentation item, not a functional failure |
| Wokwi simulation | No `diagram.json` or `wokwi.toml` is included | Not configured; the physical-system results are reported separately |

### 6.2 Functional test record

The team reports that each functional test below worked as expected. The results are recorded as team-reported; serial logs or photographs may be included as supporting evidence when available.

| Test | Stimulus | Expected behavior | Observed result | Status |
| --- | --- | --- | --- | --- |
| OFF button | GPIO 19 button is pressed | All speed relays deactivate and the fan stops | Reported working as expected by the team | Pass (team-reported) |
| LOW button | GPIO 18 button is pressed | LOW relay is selected; state is 33% | Reported working as expected by the team | Pass (team-reported) |
| MEDIUM button | GPIO 5 button is pressed | MEDIUM relay is selected; state is 66% | Reported working as expected by the team | Pass (team-reported) |
| HIGH button | GPIO 17 button is pressed | HIGH relay is selected; state is 100% | Reported working as expected by the team | Pass (team-reported) |
| App range control | Range 0, 1, 2, or 3 is requested in Sinric Pro | OFF, LOW, MEDIUM, or HIGH is selected | Reported working as expected by the team | Pass (team-reported) |
| Alexa control | Power or a supported speed is requested | Corresponding fan state is selected and reflected by the device | Reported working as expected by the team | Pass (team-reported) |

## 7. Discussion

The design combines local control and cloud control through shared state rather than implementing separate relay behavior for each interface. Mapping app percentages to four presets makes requests consistent with the discrete relay hardware. The range-level mapping is similarly explicit: levels 1, 2, and 3 select LOW, MEDIUM, and HIGH, while level 0 selects OFF.

The mutex protects fan state accessed by the button task and Sinric Pro callbacks, while the Wi-Fi event group signals network readiness. These mechanisms address concurrency and startup coordination in the firmware; they do not establish that the physical wiring, relay polarity, cloud account configuration, or Alexa integration has passed an end-to-end test.

The project owner confirms that the relay hardware works fully. The team also reports that the physical presets, Sinric Pro app control, and Alexa control work as expected. The ESP-IDF Unity suite passed all three percentage/range-mapping tests on the ESP32 on 2026-12-19, with no failures or ignored tests. This confirms the conversion logic only; detailed relay measurements, end-to-end app/Alexa logs, and a finished-system photo are not attached.

## 8. Safety and Limitations

- The relay hardware is confirmed fully working in the assembled project.
- Mains-voltage wiring is not verified by this report. Live mains connections must not be handled; qualified supervision and appropriate isolation are required.
- GPIO 5 may affect ESP32 boot behavior if its button is pressed during reset or power-up.
- The relay outputs provide discrete speed selection, not continuous PWM speed regulation.
- Cloud and voice-control behavior depends on valid local configuration, network access, and Sinric Pro/Alexa setup.
- Functional controls are reported working by the team, but no complete-system photo or serial transcript is attached as supporting evidence.

## 9. Conclusion

The repository implements an ESP32 smart-fan controller with four physical presets, three relay outputs, and Sinric Pro callbacks for remote power and speed control. Firmware inspection supports the documented pin mapping, state conversion, input polling, synchronization, and relay transition logic. The three ESP-IDF Unity tests for percentage and range mapping passed on the ESP32 on 2026-12-19 (0 failures, 0 ignored). The project owner confirms that the relay hardware works fully, and the team reports that local buttons, app control, and Alexa control work as expected. Supporting logs and a finished-system photo should still be attached; the Unity result does not independently verify relay or cloud behavior.

## References

1. *Internet of Things with ESP32*, Chapter 12, “A Voice-Controlled Smart Fan” (project inspiration).
2. ESP-IDF Programming Guide, https://docs.espressif.com/projects/esp-idf/en/latest/esp32/.
3. Sinric Pro ESP-IDF component, https://github.com/sinricpro/esp-idf.
4. Sinric Pro Alexa integration guide, https://help.sinric.pro/pages/alexa.html.
5. Project firmware and unit-test source: `main/fan_example.c`, `components/fan_control/`, and `tests/unit/main/test_fan_control.c`.
