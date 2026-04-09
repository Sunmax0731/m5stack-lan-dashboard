# M5Stack Implementation Prompt Template

Use this template when asking for a new feature.

## Prompt

```md
Target device:
M5Stack Core2

Goal:
[What the feature should do in one sentence]

Inputs:
- [Button / IMU / touch / Wi-Fi / timer / serial]

Outputs:
- Display: [what should appear on screen]
- Sound: [tone / melody / none]
- Serial: [what to log]

State transitions:
- On startup: [initial screen and behavior]
- When user acts: [what changes]
- When idle: [what continues or stops]
- Error case: [what to show or do]

Constraints:
- Keep existing board config in `platformio.ini`
- Use the existing separation:
  - `app_logic.*` for state and display model generation
  - `display_renderer.*` for M5Stack drawing only
  - `main.cpp` for hardware event wiring only
- Avoid blocking delays unless required for audio timing

Acceptance criteria:
- [observable condition 1]
- [observable condition 2]
- [observable condition 3]
```

## Good example

```md
Target device:
M5Stack Core2

Goal:
Tilting the device changes the pitch, and pressing BtnA toggles sound on and off.

Inputs:
- IMU accel x
- BtnA

Outputs:
- Display: current mode, current pitch, current accel x
- Sound: continuous tone while enabled
- Serial: one line every 200ms with accel x and frequency

State transitions:
- On startup: sound off, show "Ready"
- When user acts: BtnA toggles between mute and play
- When idle: update pitch from IMU every 100ms
- Error case: if IMU read fails, show "IMU error"

Constraints:
- Keep existing board config in `platformio.ini`
- Use the existing separation:
  - `app_logic.*` for state and display model generation
  - `display_renderer.*` for M5Stack drawing only
  - `main.cpp` for hardware event wiring only
- Avoid blocking delays unless required for audio timing

Acceptance criteria:
- BtnA starts and stops the tone
- Tilting left and right changes the pitch clearly
- Screen updates without flicker-heavy behavior
```
