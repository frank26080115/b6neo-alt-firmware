# USB telemetry

USB-PD diagnostics use `#,millis,USB_PD,event,detail,value` and appear between
CSV rows. A line starting with `#,` can be excluded
from measurement data. For I²C errors, the last field is the decimal HAL error
bitmask, and the detail names the failed read or write.

| Command | Result |
| --- | --- |
| `log_start` | Send the status header and log status every 500 ms. |
| `hwlog_start` | Send the hardware header and log hardware data every 50 ms. |
| `log_stop` | Stop scheduling CSV rows and finish any partially transmitted line. |
| `log_columns` | Send one hardware header line without changing the active mode. |

The last start command selects the mode. The CSV uses CRLF line endings. Data
rows begin with `L` for status or `H` for hardware, then the 32-bit millisecond tick at capture.
The console can echo the command that starts a stream. While streaming it
suppresses command echo and prompts. Explicit CLI command responses can still
appear between complete CSV lines.

Each row uses the latest available values. Rows can be late or skipped when
USB or the foreground loop is busy. The firmware does not queue a backlog of
samples. Column names and positions stay fixed for every chemistry and task.

## Status columns

- Voltage and current use mV and mA. `measured_ma` is positive for charge or
  supply output and negative for discharge. `target_ma` is the controller's
  requested magnitude, or zero when the output is idle.
- Session elapsed time is in seconds and capacity is in mAh. Chemistry, task,
  status, phases and fault codes use the firmware's numeric values.
- Six cell voltages are in mV. In `balance_pins`, bit 0 is cell 1 and bit 5
  is cell 6. A set bit means its physical bleed output is asserted.
- Pack and cell resistance use mΩ and are zero outside the resistance-measurement
  phase. `ir_measuring` indicates that phase. Temperature is in tenths of a
  degree Celsius. `fan_on` is 0 or 1.

## Hardware columns

- The `adc1_*_x16` columns contain filtered ADC1 counts multiplied by 16,
  in decoded result-slot order. Slots 11, 12, and 14 are omitted.
- `buck_ccr_arr` and `boost_ccr_arr` contain the TIM1 compare value and
  shared autoreload value as `CCR/ARR`. `pwm_hz` is the configured timer
  frequency, including when the output channels are disabled.
- `gpio_input` and `gpio_output` are single 64-bit hexadecimal masks of
  sampled logic levels, grouped by the pin mode in the GPIO configuration
  registers. Bits 0–15 are PA0–PA15, 16–31 are PB0–PB15, 32–47 are PC0–PC15,
  and 48–63 are PD0–PD15. Alternate-function outputs report their
  instantaneous pin levels. Use the TIM1 columns for PWM duty information.
- The final column, `adc2_output_voltage_raw`, is the unscaled count last
  read by the fast output-voltage protection check.
