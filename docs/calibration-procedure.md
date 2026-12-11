# B6neo calibration procedure

This guide covers the original B6neo running this firmware. **`(idle)`** means calibration is idle. Select the play icon to start a capture or the Back arrow to exit. The voltage calibration footer shows **`(busy)`** during capture. Wait for **`(SUCCESS)`** or an error.

## Choose a procedure

| Procedure | What it updates | Equipment |
| --- | --- | --- |
| Cell balance voltage | All six individual cell voltage gains | Stable 6S pack or suitable six-channel cell simulator, balance connection, accurate DC voltmeter |
| Main output voltage | Main port voltage gain, including the fast voltage protection reading | Stable voltage reference on the main output terminals, accurate DC voltmeter |
| Full factory calibration | Input, output and cell gains, current zero and gain, and two stored voltage correction ratios | Verified factory-equivalent fixture with controlled voltage and current references |

Use voltage-only calibration to correct a specific reading when the charger already has valid calibration. If both primary records are invalid, the charger blocks normal output and requires full factory calibration. The calibration menu remains accessible. [Calibration code](../src/calibration.c)

## Before measuring

1. Stop any charge, discharge, DC Power, or Smoke Stopper session. Let the pack or reference settle with no significant current flowing.
2. If USB is available, run `nvm_dump` and save the output. It shows the saved factory coefficients, the validity of both primary records and the backup, and whether the backup matches the live coefficients.
3. Use the meter readings as the references. The calibration screen fills its fields from the charger's existing readings on entry. Leaving them unchanged will generally reproduce the existing gain. [Reference initialization](../src/screens.c)

## Cell balance voltage

1. With the charger idle, connect the complete 6S balance lead, including pack negative and the six cell taps. The charger must detect **6S** to open cell calibration. If the cell-count confirmation appears, answer it before continuing.
2. Measure each individual cell with the meter across **adjacent balance taps**. A measurement from pack negative to a later tap is cumulative. Avoid bridging adjacent pins with a probe.
3. Open **Cell Monitor** from the dashboard with **Up (+)**. Hold **Confirm + Up (+)** together. The calibration screen opens with **Back** selected.
4. Tap **Up (+)** to cycle through the rows. Tap **Confirm** on a cell row to edit its reference. **Up (+)** raises it and **Down (−)** lowers it in 1 mV steps. Tap **Confirm** again to leave edit mode. Enter the measured value for each cell. The editor accepts up to **4.300 V** per cell.
5. Select **play** and hold **Confirm** for about **2 seconds**. Keep the references steady. The firmware qualifies all six inputs and averages 200 samples per channel with charger output off.
6. After **“(SUCCESS)”**, select **Back** and tap **Confirm**. Recheck all six voltages against the meter in Cell Monitor. [Entry and keys](../src/ui_handle.c) · [Capture and save](../src/calibration.c)

## Main output voltage

1. With the charger idle, connect a stable voltage reference of the correct polarity at the main output terminals. Leave the balance lead disconnected. The charger must read **above 2.5 V** to open this mode.
2. From **Cell Monitor**, hold **Confirm + Up (+)** together. Use **Up (+)** to select the pack reference row and tap **Confirm** to edit it. Enter the voltage measured at the main terminals, then tap **Confirm** to leave edit mode. The editor accepts up to **25.800 V**.
3. Select **play** and hold **Confirm** for about **2 seconds**. Leave the reference connected until **“(SUCCESS)”**. Exit using **Back**, then verify the main output reading against the meter. This gain also sets the scale of the ADC2 overvoltage guard. [Voltage calibration](../src/calibration.c) · [Fast voltage guard](../src/charge_mgnt.c)

## Full factory calibration

The firmware establishes the reference values and capture sequence below. The original fixture schematic and switching arrangement are unverified. Use a verified factory-equivalent fixture. The charger actively drives its output during the sweep and current stages.

1. From the idle dashboard, hold **Up (+), Down (−), and Confirm** together to open **Calibrate**. Stay in Calibrate mode. The alternate Debug view exposes manual output controls.
2. The baseline expects **20.000 V at the input**, **25.200 V measured at the main output**, **4.200 V per cell**, and **zero main-port current**. With the fixture presenting the references, tap **Confirm**. The charger qualifies the readings and captures the voltage gains and current zero.
3. After baseline capture, the fixture must release its externally applied main-output voltage. The sweep can start when the charger reads **5 V or below**. With the fixture in its sweep configuration, hold **Up (+)**. The charger steps through **8 V, 16 V, 24 V, and 27 V** automatically.
4. After the sweep the firmware tries to enable the output stage and waits for current capture. With the fixture establishing the measured reference of **2.000 A**, hold **Up (+)** again. The firmware averages the current samples and stops output.
5. Wait for **“(SUCCESS)”**. The baseline, all four voltage points, and current capture must finish before the firmware saves a valid record. Hold **Confirm** to return to the dashboard. Verify the voltage and current against the reference equipment, then use `nvm_dump` to check the saved records. [Factory state machine and controls](../src/calibration.c)

### Qualification and status codes

The firmware uses its built-in gains for initial qualification and requires 101 consecutive in-range checks before sampling. The qualification windows are wider than the calibration targets.

| Status | Meaning |
| --- | --- |
| C10 | Cell qualification failed. In cell calibration mode, all six estimated cell voltages must be 3.2–5.2 V. |
| C11 | Main output qualification failed. Pack-only capture accepts 2.0–27.2 V after entry. Factory baseline accepts 20.0–27.2 V. |
| C12 | Factory input qualification failed. Estimated input must be 18–22 V. |
| C15 | Factory sweep timed out at 8 V or 24 V. The accepted readings are strictly inside 6–10 V and 22–26 V, respectively. |
| C16 | Factory sweep timed out at 16 V or 27 V. The accepted readings are strictly inside 14–18 V and 25–29 V, respectively. |
| C17 | A coefficient failed its validity limits or the save failed verification. Check the reference, then inspect flash validity with `nvm_dump`. |
| C18 | Factory current capture failed its sanity check. Estimated current must be strictly between 1.2 A and 2.8 A. The actual gain reference is 2.000 A. |
| Full factory calibration required | The charger has no valid primary calibration to use as the basis for a voltage-only adjustment. |

The factory sweep waits 100 ms for each point to settle and requires more than 20 in-window samples within its one-second capture interval. [Capture limits](../src/calibration.c) · [Status definitions](../inc/calibration.h)

## Calibration values

Voltage is **scaled ADC count × voltage gain**. Signed current is **(scaled ADC count − current zero) × current gain** before the discharge-path correction. ADC1 averages raw samples and multiplies the result by 16. The ADC2 voltage guard also scales its raw count by 16.

The table gives the built-in defaults, rounded for readability. The hardware descriptions identify the types of tolerances the calibration can absorb. Exact resistor values and the analog front-end schematic are unverified. [ADC scaling](../src/middle/adc.c) · [Board signal map](../inc/b6neo_hardware.h) · [Current conversion](../src/charge_mgnt.c)

| Index | Value and default | Purpose |
| --- | --- | --- |
| 0 | Cell 1 gain, 0.1029 mV/scaled count | Scales the dedicated PA3 sense path. Compensates for analog gain and ADC reference tolerances. |
| 1 | Cell 2 gain, 0.1029 mV/scaled count | Same correction for the dedicated PA1 sense path. |
| 2 | Cell 3 gain, 0.1038 mV/scaled count | Scales cell 3 through the PA2 multiplexer path. Compensates for the channel's sense-network gain and common ADC reference error. |
| 3 | Cell 4 gain, 0.1038 mV/scaled count | Same correction for the cell 4 multiplexer position. |
| 4 | Cell 5 gain, 0.1023 mV/scaled count | Same correction for the cell 5 multiplexer position. |
| 5 | Cell 6 gain, 0.1000 mV/scaled count | Same correction for the cell 6 multiplexer position. |
| 6 | Input gain, 0.5878 mV/scaled count | Converts PA5 to input voltage. Absorbs input-divider and ADC gain tolerances. Used for input protection and power calculations. |
| 7 | Main output gain, 0.5589 mV/scaled count | Converts PA7 to main-port voltage for regulation, display, and protection. Absorbs output-divider and ADC gain tolerances. ADC1 and ADC2 share this coefficient. |
| 8 | Unmapped, 0.1041 | Preserved for stock compatibility. No confirmed live use in this firmware. |
| 9 | Output current gain, 0.550459 mA/scaled count | Converts PA4 current sense after zero subtraction. Can compensate for current-sense resistance, amplifier gain, and ADC gain tolerances. The fallback uses 102% of the reference unit's measured factory gain. |
| 10 | 8–16 V correction ratio, 1.0 | Derived from the measured voltage span divided by 8 V. Records deviation from the expected span. Current regulation and protection code do not consume it. |
| 11 | 24–27 V correction ratio, 1.0 | Derived from the measured voltage span divided by 3 V. Current regulation and protection code do not consume it. |
| 12 | Output current zero, 32,961 scaled counts | Zero-current reading near half scale, taken from the reference unit's factory calibration. Compensates for the current-sense bias and amplifier or ADC offset. It sets the boundary between charge and discharge current. |
| 13 | Unmapped, 1.0 | Preserved for stock compatibility. No confirmed live use. |

For the two span ratios, the firmware stores `2 − ratio` when the measured ratio exceeds 1.0. The discharge path also applies a fixed voltage-dependent current correction after the calibrated conversion. That fixed curve is separate from the stored coefficients. [Span calculations](../src/calibration.c) · [Discharge current conversion](../src/charge_mgnt.c)

The MCU runs its own ADC calibration during startup. The saved records described here account for the charger’s measurement paths and reference readings. There is no user-adjustable temperature calibration in these records. [ADC startup](../src/middle/adc.c)

## What gets saved

Each stock record contains 14 binary32 coefficients followed by the stock check value, the sum of the coefficients plus 8.888888 rounded to binary32. The firmware checks coefficient ranges as well as the check value. A voltage-only calibration updates the **active** record. Full factory calibration updates **both** the factory and active records.

The cell, input, and output voltage gains must be within ±10% of their defaults. Current gain must be 0.30–0.85 mA per scaled count, and current zero must be 24,576–40,960 scaled counts. The remaining coefficients must be within ±25% of their defaults. [Coefficient validation](../src/calibration.c)

The firmware verifies a backup of the calibration page before changing it. The backup has its own Fletcher-16 checksum and can hold the previous valid calibration after a successful save. At boot the firmware can restore an invalid primary from a valid backup. [Flash memory map and recovery conditions](flash-memory-map.md#calibration-recovery-added-by-this-firmware)
