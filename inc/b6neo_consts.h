#ifndef B6NEO_CONSTS_H
#define B6NEO_CONSTS_H

/*
 * Fixed conversion factors, units, and limits shared across modules.
 *
 * Keep board-specific values in
 *
 * b6neo_hardware.h and module-local constants in their implementation files.
 */

#define B6NEO_MAX_BALANCE_CELLS          6u
#define B6NEO_INPUT_ABSENT_THRESHOLD_MV  7500u
#define B6NEO_INPUT_PRESENT_THRESHOLD_MV 8000u
#define B6NEO_DC_INPUT_MAXIMUM_MV        28000u

#endif /* B6NEO_CONSTS_H */
