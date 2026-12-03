/*
 * Diagnostic command line over USB CDC.
 *
 * Own line framing, command parsing and dispatch, and response formatting for bring-up and testing. Use
 * middle/usb_cdc.c as the byte transport. Route telemetry and flash inspection through the modules that own
 * those data sources, and define which commands can alter device state before exposing them.
 */

#include "cli.h"
