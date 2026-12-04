/* Foreground command console over the nonblocking USB CDC stream. */

#include "usb_cli.h"

#include <inttypes.h>
#include <stdio.h>

#include "b6neo_hardware.h"
#include "chip_info.h"
#include "middle/usb_cdc.h"
#include "stm32f1xx_hal.h"
#include "sys_upgrade.h"
#include "version.h"

#define EMBEDDED_CLI_IMPL
#include "embedded_cli.h"

enum
{
    HEARTBEAT_INTERVAL_MS = 3000,
    CLI_STORAGE_BYTES     = 512,
    CLI_OUTPUT_BYTES      = 512,
};

static EmbeddedCli* console;
static CLI_UINT     console_storage[BYTES_TO_CLI_UINTS(CLI_STORAGE_BYTES)];
static char         output[CLI_OUTPUT_BYTES];
static size_t       output_length;
static size_t       output_sent;
static uint32_t     last_heartbeat_ms;
static bool         command_submitted;

static void queue_output_char(EmbeddedCli* cli, char character);
static void stop_heartbeat(EmbeddedCli* cli);
static void print_version(EmbeddedCli* cli, char* args, void* context);

void usb_cli_init(void)
{
    EmbeddedCliConfig* config  = embeddedCliDefaultConfig();
    config->maxBindingCount    = 1;
    config->cliBuffer          = console_storage;
    config->cliBufferSize      = sizeof(console_storage);
    config->enableAutoComplete = false;

    EmbeddedCli* cli = embeddedCliNew(config);
    if (cli == NULL)
    {
        return;
    }

    const CliCommandBinding version_binding = {
        .name    = "version",
        .help    = "Show firmware, board, product and chip identification.",
        .binding = print_version,
    };
    if (embeddedCliAddBinding(cli, version_binding) && usb_cdc_init())
    {
        cli->writeChar          = queue_output_char;
        cli->onCommandSubmitted = stop_heartbeat;
        last_heartbeat_ms       = HAL_GetTick();
        console                 = cli;
    }
}

void usb_cli_service(void)
{
    if (console == NULL)
    {
        return;
    }

    /* Drain all output from one input byte before accepting the next. */
    if (output_sent < output_length)
    {
        output_sent += usb_cdc_write(output + output_sent, output_length - output_sent);
        return;
    }
    output_sent   = 0;
    output_length = 0;

    char character;
    if (usb_cdc_read(&character, 1) == 1)
    {
        embeddedCliReceiveChar(console, character);
        embeddedCliProcess(console);
        return;
    }

    const uint32_t now_ms = HAL_GetTick();
    if (!command_submitted && now_ms - last_heartbeat_ms >= HEARTBEAT_INTERVAL_MS && usb_cdc_write(".", 1) == 1)
    {
        last_heartbeat_ms = now_ms;
    }
}

static void queue_output_char(EmbeddedCli* cli, char character)
{
    (void)cli;
    if (output_length < sizeof(output))
    {
        output[output_length++] = character;
    }
}

static void stop_heartbeat(EmbeddedCli* cli)
{
    (void)cli;
    command_submitted = true;
}

static void print_version(EmbeddedCli* cli, char* args, void* context)
{
    (void)args;
    (void)context;

    char line[96];
    char product_identity[B6NEO_PRODUCT_ID_HEX_LENGTH + 1];
    format_b6neo_product_identity(product_identity);
    const chip_info_t chip = read_chip_info();

    snprintf(line, sizeof(line), "Firmware version : %s", firmware_version);
    embeddedCliPrint(cli, line);
    embeddedCliPrint(cli, "Hardware version : " B6NEO_HARDWARE_VERSION);
    snprintf(line, sizeof(line), "Product identity : %s", product_identity);
    embeddedCliPrint(cli, line);
    snprintf(line,
             sizeof(line),
             "Chip unique ID   : %08" PRIX32 "-%08" PRIX32 "-%08" PRIX32,
             chip.uid_words[2],
             chip.uid_words[1],
             chip.uid_words[0]);
    embeddedCliPrint(cli, line);

    if (chip.debug_idcode == 0U)
    {
        embeddedCliPrint(cli, "DBGMCU_IDCODE    : 0x00000000 (unavailable)");
        return;
    }

    snprintf(line, sizeof(line), "DBGMCU_IDCODE    : 0x%08" PRIX32, chip.debug_idcode);
    embeddedCliPrint(cli, line);
    snprintf(line, sizeof(line), "Chip device ID   : 0x%03X", (unsigned)chip.device_id);
    embeddedCliPrint(cli, line);
    snprintf(line, sizeof(line), "Chip revision ID : 0x%04X", (unsigned)chip.revision_id);
    embeddedCliPrint(cli, line);
}
