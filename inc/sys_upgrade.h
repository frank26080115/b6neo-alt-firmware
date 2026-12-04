#ifndef B6NEO_SYS_UPGRADE_H
#define B6NEO_SYS_UPGRADE_H

#include <stdint.h>

/*
 * Application-facing System Upgrade request and status interfaces.
 */

enum
{
    B6NEO_MODEL_IDENTITY_BYTES  = 16,
    B6NEO_PRODUCT_ID_HEX_LENGTH = B6NEO_MODEL_IDENTITY_BYTES * 2,
};
extern const uint8_t b6neo_model_identity[B6NEO_MODEL_IDENTITY_BYTES];

void format_b6neo_product_identity(char text[B6NEO_PRODUCT_ID_HEX_LENGTH + 1]);
void initialize_flash_identity_record(void);

#endif /* B6NEO_SYS_UPGRADE_H */
