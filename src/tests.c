/*
 * Firmware diagnostics and bench tests.
 *
 * Plan explicit checks for ADC readings, input events, display, status
 * telemetry, and other bring-up
 * functions. Make tests callable from an intentional diagnostic entry point. Define
 * bench prerequisites and
 * a safe return to idle for any test that exercises charger outputs.
 */

#include "tests.h"
