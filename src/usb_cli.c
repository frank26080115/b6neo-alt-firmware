/* Foreground command console over the nonblocking USB CDC stream. */

#include "usb_cli.h"

#include <inttypes.h>
#include <stdlib.h>

#include "b6neo_hardware.h"
#include "chip_info.h"
#include "middle/adc.h"
#include "middle/lcd.h"
#include "middle/usb_cdc.h"
#include "misc_io.h"
#include "src/lv_misc/lv_printf.h"
#include "stm32f1xx_hal.h"
#include "sys_upgrade.h"
#include "ui_handle.h"
#include "usb_log.h"
#include "version.h"

#if B6NEO_DEBUG
#include <string.h>

#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "ui_debug.h"
#include "usb_pd.h"
#endif

#if B6NEO_MEMORY_TRACE
#include <stddef.h>

#include "platform/memory_layout.h"
#include "src/lv_misc/lv_mem.h"

#if !defined(__ARMCC_VERSION)
extern void* _sbrk(ptrdiff_t increment);
#endif
#endif

#define EMBEDDED_CLI_IMPL
#include "embedded_cli.h"

enum
{
    HEARTBEAT_INTERVAL_MS = 3000,
    CLI_STORAGE_BYTES     = 736 + (B6NEO_DEBUG ? 4 * sizeof(CliCommandBinding) + CLI_UINT_SIZE : 0),
    CLI_OUTPUT_BYTES      = 688,
};

#if B6NEO_DEBUG
typedef struct
{
    unsigned count;
    uint8_t  slots[B6NEO_MAX_BALANCE_CELLS];
} adc_cli_group_t;

static const adc_cli_group_t adc_cells = {
    .count = 6,
    .slots = {ADC1_RESULT_CELL_1,
              ADC1_RESULT_CELL_2,
              ADC1_RESULT_CELL_3,
              ADC1_RESULT_CELL_4,
              ADC1_RESULT_CELL_5,
              ADC1_RESULT_CELL_6},
};
static const adc_cli_group_t adc_io = {
    .count = 4,
    .slots = {ADC1_RESULT_INPUT_VOLTAGE,
              ADC1_RESULT_OUTPUT_VOLTAGE,
              ADC1_RESULT_OUTPUT_CURRENT,
              ADC_SIMULATED_ADC2_OUTPUT_VOLTAGE},
};
static const adc_cli_group_t adc_others = {
    .count = 3,
    .slots = {ADC1_RESULT_AUX_ANALOG, ADC1_RESULT_THERMISTOR, ADC1_RESULT_POLARITY_SENSE},
};

#endif

static EmbeddedCli* console;
static CLI_UINT     console_storage[BYTES_TO_CLI_UINTS(CLI_STORAGE_BYTES)];
static char         output[CLI_OUTPUT_BYTES];
static size_t       output_length;
static size_t       output_sent;
static uint32_t     last_heartbeat_ms;
static bool         command_submitted;
static bool         quiet_input;
static bool         printing_response;
static bool         debug_draw_pending;
static char         invitation[] = "> ";

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void queue_output_char(EmbeddedCli* cli, char character);
static void stop_heartbeat(EmbeddedCli* cli);
static void print_version(EmbeddedCli* cli, char* args, void* context);
static void stop_output(EmbeddedCli* cli, char* args, void* context);
static void emulate_button(EmbeddedCli* cli, char* args, void* context);
static bool read_input(void);
static void set_log_mode(EmbeddedCli* cli, char* args, void* context);
static void print_log_columns(EmbeddedCli* cli, char* args, void* context);
#if B6NEO_DEBUG
static void set_adc_group(EmbeddedCli* cli, char* args, void* context);
static void set_adc_slot(EmbeddedCli* cli, char* args, void* context);
static bool parse_adc_args(const char* args, int16_t* values, unsigned count);
static void set_usb_pd_simulation(EmbeddedCli* cli, char* args, void* context);
static void enable_output_simulation(EmbeddedCli* cli, char* args, void* context);
static void freeze_flash(EmbeddedCli* cli, char* args, void* context);
static void report_ui_selection(EmbeddedCli* cli, char* args, void* context);
static void set_selected_value(EmbeddedCli* cli, char* args, void* context);
#endif
static void request_debug_draw(EmbeddedCli* cli, char* args, void* context);

// -----------------------------------------------------------------------------
// Console Setup and Service
// -----------------------------------------------------------------------------

void usb_cli_init(void)
{
    static const CliCommandBinding bindings[] = {
        {.name = "version", .help = "Show firmware and device IDs.", .binding = print_version},
        {.name = "stop", .help = "Stop charger output.", .binding = stop_output},
        {.name = "debug_draw", .help = "Dump one full LCD redraw.", .binding = request_debug_draw},
        {.name    = "log_start",
         .help    = "Log status CSV at 500 ms.",
         .binding = set_log_mode,
         .context = (void*)(uintptr_t)USB_LOG_NORMAL},
        {.name    = "hwlog_start",
         .help    = "Log hardware CSV at 50 ms.",
         .binding = set_log_mode,
         .context = (void*)(uintptr_t)USB_LOG_HARDWARE},
        {.name = "log_stop", .help = "Stop CSV logging.", .binding = set_log_mode},
        {.name = "log_columns", .help = "Print hardware CSV columns.", .binding = print_log_columns},
#if B6NEO_DEBUG
        {.name         = "ta_cells",
         .help         = "Set six cell ADC slots.",
         .tokenizeArgs = true,
         .context      = (void*)&adc_cells,
         .binding      = set_adc_group},
        {.name         = "ta_io",
         .help         = "Set input, output, current, ADC2.",
         .tokenizeArgs = true,
         .context      = (void*)&adc_io,
         .binding      = set_adc_group},
        {.name         = "ta_others",
         .help         = "Set aux, thermistor, polarity.",
         .tokenizeArgs = true,
         .context      = (void*)&adc_others,
         .binding      = set_adc_group},
        {.name = "ta_set", .help = "Set one ADC slot by index.", .tokenizeArgs = true, .binding = set_adc_slot},
        {.name         = "sim_pd",
         .help         = "Simulate USB PD: off, none, 27, 65, 100.",
         .tokenizeArgs = true,
         .binding      = set_usb_pd_simulation},
        {.name         = "enable_sim_outputs",
         .help         = "Simulate actuators until reset.",
         .tokenizeArgs = true,
         .binding      = enable_output_simulation},
        {.name         = "freeze_flash",
         .help         = "Simulate flash writes until reset.",
         .tokenizeArgs = true,
         .binding      = freeze_flash},
        {.name = "see", .help = "Print millis;screen;selected-item.", .binding = report_ui_selection},
        {.name = "set_selected_value", .help = "Set the focused setting.", .binding = set_selected_value},
#endif
        {.name    = "plus",
         .help    = "Tap Plus.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PA10_TAP},
        {.name    = "minus",
         .help    = "Tap Minus.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PC14_TAP},
        {.name    = "confirm",
         .help    = "Tap Confirm.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PC15_TAP},
        {.name    = "plus-hold",
         .help    = "Hold Plus once.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PA10_HOLD},
        {.name    = "minus-hold",
         .help    = "Hold Minus once.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PC14_HOLD},
        {.name    = "confirm-hold",
         .help    = "Hold Confirm once.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_PC15_HOLD},
    };

    EmbeddedCliConfig* config  = embeddedCliDefaultConfig();
    config->maxBindingCount    = sizeof(bindings) / sizeof(bindings[0]);
    config->cliBuffer          = console_storage;
    config->cliBufferSize      = sizeof(console_storage);
    config->enableAutoComplete = false;
    config->invitation         = invitation;

    EmbeddedCli* cli = embeddedCliNew(config);
    if (cli == NULL)
    {
        return;
    }

    for (unsigned index = 0; index < config->maxBindingCount; ++index)
    {
        if (!embeddedCliAddBinding(cli, bindings[index]))
        {
            return;
        }
    }
    if (usb_cdc_init())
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

    /* Keep a CSV line together. Silent log commands can still be received while a line is waiting for USB to accept
     * the remaining bytes. */
    if (usb_log_line_in_progress())
    {
        usb_log_service();
        if (output_sent == output_length && !debug_draw_pending)
        {
            output_sent   = 0;
            output_length = 0;
            read_input();
        }
        return;
    }

    /* Drain command output before starting a new CSV line. */
    if (output_sent < output_length)
    {
        output_sent += usb_cdc_write(output + output_sent, output_length - output_sent);
        return;
    }
    output_sent   = 0;
    output_length = 0;

    if (debug_draw_pending)
    {
        debug_draw_pending  = false;
        const bool complete = lcd_debug_redraw();
        invitation[0]       = usb_log_is_streaming() ? '\0' : '>';
        embeddedCliPrint(console, complete ? "OK debug_draw complete" : "\r\nERR: debug_draw USB timeout");
        return;
    }

    if (read_input())
    {
        return;
    }

    usb_log_service();
    const uint32_t now_ms = HAL_GetTick();
    if (!command_submitted && now_ms - last_heartbeat_ms >= HEARTBEAT_INTERVAL_MS && usb_cdc_write(".", 1) == 1)
    {
        last_heartbeat_ms = now_ms;
    }
}

#if B6NEO_MEMORY_TRACE
void usb_cli_report_memory(const char* tag)
{
    const size_t available = sizeof(output) - output_length;
    if (console == NULL || available == 0 || usb_log_is_streaming() || __get_IPSR() != 0)
    {
        return;
    }

    lv_mem_monitor_t lvgl_memory;
    lv_mem_monitor(&lvgl_memory);
    const uintptr_t stack_limit = (uintptr_t)&__stack_limit;
    const uintptr_t stack_top   = (uintptr_t)&__stack_top;
#if defined(__ARMCC_VERSION)
    /* Arm's C runtime receives the entire heap range at startup. */
    const uintptr_t heap_unclaimed = 0;
#else
    const uintptr_t heap_end       = (uintptr_t)_sbrk(0);
    const uintptr_t heap_unclaimed = stack_limit - heap_end;
#endif
    uintptr_t first_used = stack_limit;
    while (first_used < stack_top && *(const volatile uint32_t*)first_used == B6NEO_STACK_TRACE_PATTERN)
    {
        first_used += sizeof(uint32_t);
    }

    /* Append a complete record to the CLI's existing nonblocking TX queue. */
    const int length = lv_snprintf(output + output_length,
                                   available,
                                   "<%lu:%.48s:%lu:%lu:%lu:%lu>\r\n",
                                   (unsigned long)HAL_GetTick(),
                                   tag,
                                   (unsigned long)heap_unclaimed,
                                   (unsigned long)(first_used - stack_limit),
                                   (unsigned long)lvgl_memory.free_size,
                                   (unsigned long)lvgl_memory.free_biggest_size);
    if (length > 0 && (size_t)length < available)
    {
        output_length += (size_t)length;
    }
}
#endif

static void queue_output_char(EmbeddedCli* cli, char character)
{
    (void)cli;
    if ((!quiet_input || printing_response) && output_length < sizeof(output))
    {
        output[output_length++] = character;
    }
}

static void stop_heartbeat(EmbeddedCli* cli)
{
    (void)cli;
    command_submitted = true;
    printing_response = true;
}

static bool read_input(void)
{
    char character;
    if (usb_cdc_read(&character, 1) != 1)
    {
        return false;
    }
    quiet_input       = usb_log_is_streaming();
    printing_response = false;
    invitation[0]     = quiet_input ? '\0' : '>';
    embeddedCliReceiveChar(console, character);
    embeddedCliProcess(console);
    quiet_input = false;
    return true;
}

// -----------------------------------------------------------------------------
// Command Handlers
// -----------------------------------------------------------------------------

static void set_log_mode(EmbeddedCli* cli, char* args, void* context)
{
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: log commands take no arguments");
        return;
    }
    const usb_log_mode_t mode = (usb_log_mode_t)(uintptr_t)context;
    usb_log_set_mode(mode);
    invitation[0] = '\0';
}

static void print_log_columns(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: log_columns takes no arguments");
        return;
    }
    usb_log_request_columns();
    invitation[0] = '\0';
}

static void emulate_button(EmbeddedCli* cli, char* args, void* context)
{
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: button commands take no arguments");
        return;
    }

    const b6neo_keypad_action_t action = (b6neo_keypad_action_t)(uintptr_t)context;
    embeddedCliPrint(cli, queue_keypad_action(action) ? "OK queued" : "ERR: keypad unavailable or queue full");
}

static void stop_output(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: stop takes no arguments");
        return;
    }
    embeddedCliPrint(cli, stop_charging_from_console() ? "OK stopped" : "OK already idle");
}

static void request_debug_draw(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: debug_draw takes no arguments");
        return;
    }
    invitation[0]      = '\0';
    debug_draw_pending = true;
}

#if B6NEO_DEBUG
static void set_adc_group(EmbeddedCli* cli, char* args, void* context)
{
    const adc_cli_group_t* const group = context;
    int16_t                      values[B6NEO_MAX_BALANCE_CELLS];
    if (!parse_adc_args(args, values, group->count))
    {
        char message[48];
        lv_snprintf(message, sizeof(message), "ERR: expected %u signed decimal int16 values", group->count);
        embeddedCliPrint(cli, message);
        return;
    }

    /* Publish a complete group between charger service interrupts. */
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    for (unsigned arg = 0; arg < group->count; ++arg)
    {
        adc_simulated_readings[group->slots[arg]] = values[arg];
    }
    __set_PRIMASK(irq_mask);
    embeddedCliPrint(cli, "OK");
}

static void set_adc_slot(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    int16_t values[2];
    if (!parse_adc_args(args, values, 2))
    {
        embeddedCliPrint(cli, "ERR: expected a decimal index and int16 value");
        return;
    }
    if (values[0] < 0 || values[0] >= ADC_SIMULATED_RESULT_COUNT)
    {
        embeddedCliPrint(cli, "ERR: ADC index out of range");
        return;
    }

    adc_simulated_readings[values[0]] = values[1];
    embeddedCliPrint(cli, "OK");
}

static void set_usb_pd_simulation(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    static const struct
    {
        const char*         name;
        usb_pd_simulation_t mode;
    } modes[] = {
        {"off", USB_PD_SIMULATION_OFF},
        {"none", USB_PD_SIMULATION_DISCONNECTED},
        {"27", USB_PD_SIMULATION_27W},
        {"65", USB_PD_SIMULATION_65W},
        {"100", USB_PD_SIMULATION_100W},
    };
    if (embeddedCliGetTokenCount(args) == 1)
    {
        const char* token = embeddedCliGetToken(args, 1);
        for (unsigned index = 0; index < sizeof(modes) / sizeof(modes[0]); ++index)
        {
            if (strcmp(token, modes[index].name) == 0)
            {
                usb_pd_set_simulation(modes[index].mode);
                embeddedCliPrint(cli, "OK");
                return;
            }
        }
    }
    embeddedCliPrint(cli, "Usage: sim_pd off|none|27|65|100");
}

static void enable_output_simulation(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (embeddedCliGetTokenCount(args) != 0)
    {
        embeddedCliPrint(cli, "Usage: enable_sim_outputs");
        return;
    }
    enable_simulated_outputs();
    embeddedCliPrint(cli, "OK: outputs simulated until reset");
}

static void freeze_flash(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (embeddedCliGetTokenCount(args) != 0)
    {
        embeddedCliPrint(cli, "Usage: freeze_flash");
        return;
    }
    freeze_internal_flash();
    embeddedCliPrint(cli, "OK: flash writes simulated until reset");
}

static void report_ui_selection(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "Usage: see");
        return;
    }
    char                    line[96];
    const b6neo_screen_id_t screen = debug_displayed_screen();
    lv_snprintf(line,
                sizeof(line),
                "%lu;%s;%s",
                (unsigned long)HAL_GetTick(),
                debug_screen_name(screen),
                debug_selected_ui_item(screen));
    embeddedCliPrint(cli, line);
}

static void set_selected_value(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args == NULL || *args == '\0')
    {
        embeddedCliPrint(cli, "ERR: expected a value");
        return;
    }
    size_t length = strlen(args);
    while (length != 0 && args[length - 1] == ' ')
    {
        args[--length] = '\0';
    }
    const char* error = debug_set_selected_ui_value(args);
    if (error != NULL)
    {
        char line[96];
        lv_snprintf(line, sizeof(line), "ERR: %s", error);
        embeddedCliPrint(cli, line);
    }
    else
    {
        embeddedCliPrint(cli, "OK");
    }
}

static bool parse_adc_args(const char* args, int16_t* values, unsigned count)
{
    if (embeddedCliGetTokenCount(args) != count)
    {
        return false;
    }
    for (unsigned index = 0; index < count; ++index)
    {
        const char* const token = embeddedCliGetToken(args, index + 1);
        char*             end;
        const long        parsed = strtol(token, &end, 10);
        if (end == token || *end != '\0' || parsed < INT16_MIN || parsed > INT16_MAX)
        {
            return false;
        }
        values[index] = (int16_t)parsed;
    }
    return true;
}
#endif

static void print_version(EmbeddedCli* cli, char* args, void* context)
{
    (void)args;
    (void)context;

    char line[96];
    char product_identity[B6NEO_PRODUCT_ID_HEX_LENGTH + 1];
    format_b6neo_product_identity(product_identity);
    const chip_info_t chip = read_chip_info();

    lv_snprintf(line, sizeof(line), "Firmware version : %s", firmware_version);
    embeddedCliPrint(cli, line);
    embeddedCliPrint(cli, "Hardware version : " B6NEO_HARDWARE_VERSION);
    lv_snprintf(line, sizeof(line), "Product identity : %s", product_identity);
    embeddedCliPrint(cli, line);
    lv_snprintf(line,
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

    lv_snprintf(line, sizeof(line), "DBGMCU_IDCODE    : 0x%08" PRIX32, chip.debug_idcode);
    embeddedCliPrint(cli, line);
    lv_snprintf(line, sizeof(line), "Chip device ID   : 0x%03X", (unsigned)chip.device_id);
    embeddedCliPrint(cli, line);
    lv_snprintf(line, sizeof(line), "Chip revision ID : 0x%04X", (unsigned)chip.revision_id);
    embeddedCliPrint(cli, line);
}
