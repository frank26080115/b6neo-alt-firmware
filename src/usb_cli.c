/* Foreground command console over the nonblocking USB CDC stream. */

#include "usb_cli.h"
#include "debug_fault_log.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#include "b6neo_hardware.h"
#include "calibration.h"
#include "charge_mgnt.h"
#include "chip_info.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/lcd.h"
#include "middle/pwm.h"
#include "middle/usb_cdc.h"
#include "misc_io.h"
#include "nvm_config.h"
#include "src/lv_misc/lv_printf.h"
#include "stm32f1xx_hal.h"
#include "sys_upgrade.h"
#include "ui_handle.h"
#include "ui_text.h"
#include "data/language_string_tables.h"
#include "usb_log.h"
#include "usb_pd.h"
#include "version.h"

#if B6NEO_DEBUG
#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "ui_debug.h"
#endif
#include "ui_demo.h"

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
    CLI_STORAGE_BYTES     = 736 + 2 * sizeof(CliCommandBinding) + CLI_UINT_SIZE +
                            (B6NEO_DEBUG ? (10 + 2 * B6NEO_DEMO) * sizeof(CliCommandBinding) + CLI_UINT_SIZE : 0),
    CLI_OUTPUT_BYTES      = 688,
};

typedef enum
{
    NVM_DUMP_IDLE,
    NVM_DUMP_FACTORY_HEX,
    NVM_DUMP_FACTORY_TEXT,
    NVM_DUMP_CALIBRATION_STATUS,
    NVM_DUMP_SETTINGS_HEX,
    NVM_DUMP_PRIMARY_TEXT,
    NVM_DUMP_PRESET_TEXT,
    NVM_DUMP_SECONDARY_TEXT,
    NVM_DUMP_FINISH,
} nvm_dump_stage_t;

#if B6NEO_DEBUG
enum
{
    ADC_TEST_STAGE,
    ADC_TEST_APPLY,
    ADC_TEST_STALL
};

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

static struct
{
    uint16_t                ccr1;
    uint16_t                ccr2;
    uint16_t                duration_ms;
    uint16_t                arr;
    uint32_t                bleed_duration_s;
    uint8_t                 bleed_mask;
    output_enable_command_t enable_command;
    bool                    pending;
    bool                    logging;
} hardware_test_request;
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
static struct
{
    adc_calibration_record_t    factory;
    primary_settings_record_t   primary;
    secondary_settings_record_t secondary;
    nvm_dump_stage_t            stage;
    unsigned                    entry;
    bool                        factory_valid;
    bool                        failed;
} nvm_dump;

_Static_assert(3 * (PRIMARY_SETTINGS_RECORD_BYTES + SECONDARY_SETTINGS_RECORD_BYTES) +
                       sizeof("User settings (primary flash record)\r\nUser preferences (secondary flash record)\r\n") +
                       4 <=
                   CLI_OUTPUT_BYTES,
               "Both settings hex lines must fit in the CLI buffer");
// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void queue_output_char(EmbeddedCli* cli, char character);
static void stop_heartbeat(EmbeddedCli* cli);
static void print_version(EmbeddedCli* cli, char* args, void* context);
static void start_nvm_dump(EmbeddedCli* cli, char* args, void* context);
static void service_nvm_dump(void);
static void append_nvm_dump_text(const char* format, ...);
static void append_nvm_dump_hex(const void* record, size_t size);
static void print_factory_calibration(unsigned index);
static void print_primary_settings(void);
static void print_chemistry_preset(unsigned chemistry);
static void print_secondary_settings(void);
static bool nvm_record_is_erased(const uint8_t* bytes, size_t size);
static void stop_output(EmbeddedCli* cli, char* args, void* context);
static void reboot_device(EmbeddedCli* cli, char* args, void* context);
static void emulate_button(EmbeddedCli* cli, char* args, void* context);
static bool read_input(void);
static void set_log_mode(EmbeddedCli* cli, char* args, void* context);
static void print_log_columns(EmbeddedCli* cli, char* args, void* context);
#if B6NEO_DEBUG
static void dispatch_guarded_command(EmbeddedCli* cli, char* args, void* context);
static void request_hardware_output_test(EmbeddedCli* cli, char* args, void* context);
static void request_hardware_bleed_test(EmbeddedCli* cli, char* args, void* context);
#if B6NEO_DEMO
static void request_splash_preview(EmbeddedCli* cli, char* args, void* context);
static void request_charge_demo(EmbeddedCli* cli, char* args, void* context);
#endif
static bool parse_hardware_test_number(const char* token, uint16_t* value);
static bool service_pending_hardware_output_test(void);
static void control_adc_test(EmbeddedCli* cli, char* args, void* context);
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
        {.name = "nvm_dump", .help = "Show saved calibration and settings.", .binding = start_nvm_dump},
        {.name = "stop", .help = "Stop charger output.", .binding = stop_output},
        {.name = "reboot", .help = "Stop output and reboot the charger.", .binding = reboot_device},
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
        {.name         = "hw_out_test",
         .help         = "Test CCR1 CCR2 on|off|freq duration_ms [ARR].",
         .tokenizeArgs = true,
         .binding      = request_hardware_output_test},
        {.name         = "hw_bleed_test",
         .help         = "Test cell 1-6 bleed pins (six 0/1 args), then seconds.",
         .tokenizeArgs = true,
         .binding      = request_hardware_bleed_test},
#if B6NEO_DEMO
        {.name         = "splash",
         .help         = "Preview a splash: 1=ChargeBoy Color, 2=ChargeMon, 3=Pip-Boy; then seconds.",
         .tokenizeArgs = true,
         .binding      = request_splash_preview},
        {.name = "charge_demo", .help = "Show the simulated 6S charging dashboard.", .binding = request_charge_demo},
#endif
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
        {.name = "ta_stage", .help = "Stage ADC overrides.", .tokenizeArgs = true, .binding = control_adc_test},
        {.name         = "ta_apply",
         .help         = "Apply staged ADC values after delay_ms.",
         .tokenizeArgs = true,
         .binding      = control_adc_test,
         .context      = (void*)ADC_TEST_APPLY},
        {.name         = "sim_stall",
         .help         = "Stall adc1 or adc2 until reboot.",
         .tokenizeArgs = true,
         .binding      = control_adc_test,
         .context      = (void*)ADC_TEST_STALL},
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
        {.name    = "calibrate",
         .help    = "Open factory calibration from the dashboard.",
         .binding = emulate_button,
         .context = (void*)(uintptr_t)B6NEO_KEY_ALL_THREE_HOLD},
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
#if B6NEO_DEBUG
        CliCommandBinding binding = bindings[index];
        binding.binding           = dispatch_guarded_command;
        binding.context           = (void*)&bindings[index];
        if (!embeddedCliAddBinding(cli, binding))
#else
        if (!embeddedCliAddBinding(cli, bindings[index]))
#endif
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

#if B6NEO_DEBUG
    if (hardware_test_request.logging && !hardware_output_test_is_active() && !hardware_bleed_test_is_active())
    {
        usb_log_finish_hardware_test();
        hardware_test_request.logging = false;
    }
#endif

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

#if B6NEO_DEBUG
    output_length = debug_read_fault_line(output, sizeof(output));
    if (output_length != 0)
    {
        return;
    }
#endif

    if (nvm_dump.stage != NVM_DUMP_IDLE)
    {
        service_nvm_dump();
        return;
    }

    if (debug_draw_pending)
    {
        debug_draw_pending  = false;
        const bool complete = lcd_debug_redraw();
        invitation[0]       = usb_log_is_streaming() ? '\0' : '>';
        embeddedCliPrint(console, complete ? "OK debug_draw complete" : "\r\nERR: debug_draw USB timeout");
        return;
    }

#if B6NEO_DEBUG
    if (service_pending_hardware_output_test())
    {
        return;
    }
#endif

    if (read_input())
    {
        return;
    }

    const size_t separator  = usb_log_is_streaming() ? 0 : 2;
    const size_t diagnostic = usb_pd_read_diagnostic(output + separator, sizeof(output) - separator);
    if (diagnostic != 0)
    {
        if (separator != 0)
        {
            output[0] = '\r';
            output[1] = '\n';
        }
        output_length = separator + diagnostic;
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
#if B6NEO_DEBUG
    const bool test_pending       = hardware_test_request.pending;
    hardware_test_request.pending = false;
    if (stop_hardware_output_test() || stop_hardware_bleed_test() || test_pending)
    {
        clear_queued_keypad_actions();
        embeddedCliPrint(cli, "OK stopped");
        return;
    }
#endif
#if B6NEO_DEMO
    if (stop_debug_charge_demo())
    {
        embeddedCliPrint(cli, "OK stopped");
        return;
    }
#endif
    embeddedCliPrint(cli, stop_charging_from_console() ? "OK stopped" : "OK already idle");
}

static void reboot_device(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: reboot takes no arguments");
        return;
    }

    /* Keep charger services inactive while SysTick times the USB disconnect. */
    __disable_irq();
    board_application_ready = 0U;
    stop_charger_output_and_clear_mode();
    stop_output_pwm_channels();
    __enable_irq();
    usb_cdc_disconnect_for_reset();
    __disable_irq();
    NVIC_SystemReset();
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
static void dispatch_guarded_command(EmbeddedCli* cli, char* args, void* context)
{
    const CliCommandBinding* binding = context;
    const bool simulated_stall       = binding->binding == control_adc_test &&
                                       (uintptr_t)binding->context == ADC_TEST_STALL && board_outputs_are_simulated();
    if ((hardware_output_test_is_active() || hardware_bleed_test_is_active() || hardware_test_request.pending) &&
        binding->binding != stop_output && binding->binding != reboot_device && !simulated_stall)
    {
        embeddedCliPrint(cli, "ERR: Hardware test running; use stop to cancel");
        return;
    }
#if B6NEO_DEMO
    if (get_debug_charge_demo() != NULL &&
        (binding->binding == request_hardware_output_test || binding->binding == request_hardware_bleed_test))
    {
        embeddedCliPrint(cli, "ERR: Use stop to exit the charge demo first");
        return;
    }
#endif
    binding->binding(cli, args, binding->context);
}

static void request_hardware_output_test(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    uint16_t       ccr1, ccr2, duration_ms;
    uint16_t       arr   = 0;
    const unsigned count = embeddedCliGetTokenCount(args);
    if ((count == 4 || count == 5) && parse_hardware_test_number(embeddedCliGetToken(args, 1), &ccr1) &&
        parse_hardware_test_number(embeddedCliGetToken(args, 2), &ccr2) &&
        parse_hardware_test_number(embeddedCliGetToken(args, 4), &duration_ms) && duration_ms > 0 &&
        duration_ms <= HARDWARE_OUTPUT_TEST_MAX_MS &&
        (count == 4 || parse_hardware_test_number(embeddedCliGetToken(args, 5), &arr)))
    {
        if (arr != 0 && arr != OUTPUT_PWM_ARR_200_KHZ && arr != OUTPUT_PWM_ARR_50_KHZ && arr != OUTPUT_PWM_ARR_10_KHZ)
        {
            embeddedCliPrint(cli, "ERR: ARR must be 0, 359, 1439, or 7199");
            return;
        }
        const char*                   state   = embeddedCliGetToken(args, 3);
        const output_enable_command_t command = strcmp(state, "on") == 0     ? OUTPUT_ENABLE_ON
                                                : strcmp(state, "off") == 0  ? OUTPUT_ENABLE_OFF
                                                : strcmp(state, "freq") == 0 ? OUTPUT_ENABLE_FREQUENCY
                                                                             : OUTPUT_ENABLE_TOGGLE;
        if (command != OUTPUT_ENABLE_TOGGLE)
        {
            hardware_test_request.ccr1             = ccr1;
            hardware_test_request.ccr2             = ccr2;
            hardware_test_request.duration_ms      = duration_ms;
            hardware_test_request.arr              = arr;
            hardware_test_request.enable_command   = command;
            hardware_test_request.bleed_duration_s = 0;
            hardware_test_request.pending          = true;
            invitation[0]                          = '\0';
            return;
        }
    }
    embeddedCliPrint(cli, "Usage: hw_out_test <CCR1> <CCR2> <on|off|freq> <1-2000 ms> [ARR]");
}

static void request_hardware_bleed_test(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (embeddedCliGetTokenCount(args) == B6NEO_MAX_BALANCE_CELLS + 1)
    {
        uint8_t mask = 0;
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            const char* bit = embeddedCliGetToken(args, cell + 1);
            if ((bit[0] != '0' && bit[0] != '1') || bit[1] != '\0')
            {
                embeddedCliPrint(cli, "ERR: Each cell argument must be 0 or 1");
                return;
            }
            mask |= (uint8_t)((bit[0] - '0') << cell);
        }
        const char* seconds = embeddedCliGetToken(args, B6NEO_MAX_BALANCE_CELLS + 1);
        if (*seconds >= '0' && *seconds <= '9')
        {
            char* end;
            errno                        = 0;
            const unsigned long duration = strtoul(seconds, &end, 10);
            if (*end == '\0' && errno != ERANGE && duration != 0 && duration <= UINT32_MAX)
            {
                hardware_test_request.bleed_mask       = mask;
                hardware_test_request.bleed_duration_s = (uint32_t)duration;
                hardware_test_request.pending          = true;
                invitation[0]                          = '\0';
                return;
            }
        }
    }
    embeddedCliPrint(cli, "Usage: hw_bleed_test <cell1> <cell2> <cell3> <cell4> <cell5> <cell6> <seconds>");
}

#if B6NEO_DEMO
static void request_splash_preview(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
#if B6NEO_SPLASH
    uint16_t image, seconds;
    if (embeddedCliGetTokenCount(args) != 2 || !parse_hardware_test_number(embeddedCliGetToken(args, 1), &image) ||
        image < 1 || image > 3 || !parse_hardware_test_number(embeddedCliGetToken(args, 2), &seconds) || seconds == 0)
    {
        embeddedCliPrint(cli, "Usage: splash <1|2|3> <seconds>");
        return;
    }
    clear_queued_keypad_actions();
    embeddedCliPrint(cli, show_debug_splash(image - 1u, seconds) ? "OK" : "ERR: Splash preview unavailable");
#else
    (void)args;
    embeddedCliPrint(cli, "ERR: Splash images are disabled in this build");
#endif
}

static void request_charge_demo(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "Usage: charge_demo");
        return;
    }
    embeddedCliPrint(cli,
                     start_debug_charge_demo()
                         ? "OK: Charge demo active; use stop to exit"
                         : "ERR: Charge demo requires idle hardware after startup and valid ADC calibration");
}

#endif

static bool parse_hardware_test_number(const char* token, uint16_t* value)
{
    if (*token < '0' || *token > '9')
    {
        return false;
    }
    const int           base = token[0] == '0' && (token[1] == 'x' || token[1] == 'X') ? 16 : 10;
    char*               end;
    const unsigned long parsed = strtoul(token, &end, base);
    if (*end != '\0' || parsed > UINT16_MAX)
    {
        return false;
    }
    *value = (uint16_t)parsed;
    return true;
}

static bool service_pending_hardware_output_test(void)
{
    if (!hardware_test_request.pending)
    {
        return false;
    }
    hardware_test_request.pending = false;
    clear_queued_keypad_actions();
    service_pending_settings();
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const bool bleed_test = hardware_test_request.bleed_duration_s != 0;
    const bool started =
        bleed_test ? start_hardware_bleed_test(hardware_test_request.bleed_mask, hardware_test_request.bleed_duration_s)
                   : start_hardware_output_test(hardware_test_request.ccr1,
                                                hardware_test_request.ccr2,
                                                hardware_test_request.enable_command,
                                                hardware_test_request.duration_ms,
                                                hardware_test_request.arr);
    if (started)
    {
        usb_log_start_hardware_test(bleed_test ? USB_LOG_NORMAL : USB_LOG_HARDWARE);
        hardware_test_request.logging = true;
    }
    __set_PRIMASK(irq_mask);
    if (!started)
    {
        embeddedCliPrint(console, "ERR: Hardware test requires idle, fault-free hardware and valid ADC readings");
    }
    return true;
}

static void control_adc_test(EmbeddedCli* cli, char* args, void* context)
{
    const unsigned count = embeddedCliGetTokenCount(args);
    const char*    arg   = count == 1 ? embeddedCliGetToken(args, 1) : "";
    bool           ok    = false;
    switch ((uintptr_t)context)
    {
    case ADC_TEST_STAGE:
        ok = count == 0 && debug_adc_stage();
        break;
    case ADC_TEST_APPLY:
    {
        uint16_t delay;
        ok = count == 1 && parse_hardware_test_number(arg, &delay) && debug_adc_apply(delay);
        break;
    }
    case ADC_TEST_STALL:
        if (strcmp(arg, "adc1") == 0 || strcmp(arg, "adc2") == 0)
        {
            ok = debug_adc_stall((unsigned)(arg[3] - '0'));
        }
        break;
    }
    embeddedCliPrint(cli, ok ? "OK" : "ERR: Invalid ADC test request or simulation state");
}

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
        if (!debug_adc_set(group->slots[arg], values[arg]))
        {
            __set_PRIMASK(irq_mask);
            embeddedCliPrint(cli, "ERR: ADC frame pending");
            return;
        }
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

    embeddedCliPrint(cli, debug_adc_set((unsigned)values[0], values[1]) ? "OK" : "ERR: ADC frame pending");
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

/* The dump shares the CLI buffer. Drain each section before formatting the next one. */
static void start_nvm_dump(EmbeddedCli* cli, char* args, void* context)
{
    (void)context;
    if (args != NULL && *args != '\0')
    {
        embeddedCliPrint(cli, "ERR: nvm_dump takes no arguments");
        return;
    }

    nvm_dump.factory_valid = read_factory_calibration_record(&nvm_dump.factory);
    read_saved_settings_records(&nvm_dump.primary, &nvm_dump.secondary);
    nvm_dump.entry  = 0;
    nvm_dump.failed = false;
    nvm_dump.stage  = NVM_DUMP_FACTORY_HEX;
    invitation[0]   = '\0';
}

static void service_nvm_dump(void)
{
    if (nvm_dump.failed)
    {
        nvm_dump.stage  = NVM_DUMP_IDLE;
        nvm_dump.failed = false;
        invitation[0]   = usb_log_is_streaming() ? '\0' : '>';
        append_nvm_dump_text("%s", invitation);
        return;
    }
    switch (nvm_dump.stage)
    {
    case NVM_DUMP_IDLE:
        return;
    case NVM_DUMP_FACTORY_HEX:
        append_nvm_dump_text("Factory calibration (flash)\r\n");
        append_nvm_dump_hex(&nvm_dump.factory, sizeof(nvm_dump.factory));
        break;
    case NVM_DUMP_CALIBRATION_STATUS:
    {
        const calibration_flash_status_t status = read_calibration_flash_status();
        append_nvm_dump_text("Calibration page 255: factory=%s active=%s\r\n"
                             "Backup page 252: checksum=%s factory=%s active=%s matches_page_255=%s\r\n"
                             "Backup matches live coefficients: factory=%s active=%s\r\n",
                             status.factory_valid ? "valid" : "invalid",
                             status.active_valid ? "valid" : "invalid",
                             status.backup_checksum_valid ? "valid" : "invalid",
                             status.backup_factory_valid ? "valid" : "invalid",
                             status.backup_active_valid ? "valid" : "invalid",
                             status.backup_matches_primary ? "yes" : "no",
                             status.backup_factory_valid ? (status.backup_factory_matches_live ? "yes" : "no") : "n/a",
                             status.backup_active_valid ? (status.backup_active_matches_live ? "yes" : "no") : "n/a");
        break;
    }
    case NVM_DUMP_FACTORY_TEXT:
        print_factory_calibration(nvm_dump.entry++);
        if (nvm_dump.entry <= ADC_CALIBRATION_COEFFICIENT_COUNT)
        {
            return;
        }
        nvm_dump.entry = 0;
        break;
    case NVM_DUMP_SETTINGS_HEX:
        append_nvm_dump_text("\r\nUser settings (primary flash record)\r\n");
        append_nvm_dump_hex(nvm_dump.primary.bytes, sizeof(nvm_dump.primary.bytes));
        append_nvm_dump_text("User preferences (secondary flash record)\r\n");
        append_nvm_dump_hex(nvm_dump.secondary.bytes, sizeof(nvm_dump.secondary.bytes));
        break;
    case NVM_DUMP_PRIMARY_TEXT:
        if (nvm_record_is_erased(nvm_dump.primary.bytes, sizeof(nvm_dump.primary.bytes)))
        {
            append_nvm_dump_text("User settings decoded (primary): erased\r\n");
            nvm_dump.stage = NVM_DUMP_SECONDARY_TEXT;
            return;
        }
        print_primary_settings();
        break;
    case NVM_DUMP_PRESET_TEXT:
        print_chemistry_preset(nvm_dump.entry++);
        if (nvm_dump.entry < BATTERY_CHEMISTRY_COUNT)
        {
            return;
        }
        break;
    case NVM_DUMP_SECONDARY_TEXT:
        print_secondary_settings();
        break;
    case NVM_DUMP_FINISH:
        nvm_dump.stage = NVM_DUMP_IDLE;
        invitation[0]  = usb_log_is_streaming() ? '\0' : '>';
        append_nvm_dump_text("OK nvm_dump complete\r\n%s", invitation);
        return;
    }
    ++nvm_dump.stage;
}

static void print_factory_calibration(unsigned index)
{
    static const char* const labels[ADC_CALIBRATION_COEFFICIENT_COUNT] = {
        [0]                                            = "Cell 1 gain (mV/scaled count)",
        [1]                                            = "Cell 2 gain (mV/scaled count)",
        [2]                                            = "Cell 3 gain (mV/scaled count)",
        [3]                                            = "Cell 4 gain (mV/scaled count)",
        [4]                                            = "Cell 5 gain (mV/scaled count)",
        [5]                                            = "Cell 6 gain (mV/scaled count)",
        [ADC_CAL_INPUT_VOLTAGE_GAIN]                   = "Input gain (mV/scaled count)",
        [ADC_CAL_OUTPUT_VOLTAGE_GAIN]                  = "Output gain (mV/scaled count)",
        [ADC_CAL_OUTPUT_CURRENT_GAIN]                  = "Output gain (mA/scaled count)",
        [ADC_CAL_OUTPUT_VOLTAGE_8_TO_16_V_CORRECTION]  = "8-16 V correction ratio",
        [ADC_CAL_OUTPUT_VOLTAGE_24_TO_27_V_CORRECTION] = "24-27 V correction ratio",
        [ADC_CAL_OUTPUT_CURRENT_ZERO]                  = "Output current zero (scaled counts)",
    };
    if (index == 0)
    {
        append_nvm_dump_text("Factory calibration decoded: %s\r\n",
                             nvm_dump.factory_valid ? "valid" : "invalid or erased");
    }
    const bool     check = index == ADC_CALIBRATION_COEFFICIENT_COUNT;
    const uint32_t bits  = check ? nvm_dump.factory.check_bits : nvm_dump.factory.coefficient_bits[index];
    const char*    name  = check ? "Check value" : labels[index];
    if (name == NULL)
    {
        append_nvm_dump_text("  Coefficient %u (unmapped)", index);
    }
    else
    {
        append_nvm_dump_text("  %s", name);
    }
    if ((bits & 0x7F800000u) == 0x7F800000u)
    {
        append_nvm_dump_text(": non-finite (0x%08" PRIX32 ")\r\n", bits);
    }
    else
    {
        float value;
        memcpy(&value, &bits, sizeof(value));
        append_nvm_dump_text(": %.8g\r\n", (double)value);
    }
}

static void print_primary_settings(void)
{
    const primary_settings_record_t*      saved           = &nvm_dump.primary;
    const battery_task_settings_prefix_t* task            = &saved->fields.task;
    const bool                            known_chemistry = task->chemistry < BATTERY_CHEMISTRY_COUNT;
    append_nvm_dump_text(
        "User settings decoded (primary)\r\n"
        "  Chemistry: %s (%u); task: %s (%u)\r\n"
        "  Series cells: %u selected, %u configured\r\n"
        "  Charge/discharge current: %u/%u mA; cell target: %u mV\r\n"
        "  Cycles: %u; delay: %u min; nickel first direction: %u\r\n"
        "  Temperature cutoff: %u C; skip balanced full check: %u\r\n"
        "  DC output: %u mV, %u mA; requested: %u mV, saved current target: %u mA\r\n"
        "  Lead-acid charge preset indexes (Normal/AGM/Cold): %u/%u/%u\r\n",
        known_chemistry ? battery_type_names[task->chemistry] : "Unknown",
        (unsigned)task->chemistry,
        known_chemistry ? get_task_mode_label(UI_LANGUAGE_ENGLISH, task->chemistry, task->task_mode) : "Unknown",
        (unsigned)task->task_mode,
        (unsigned)task->working_series_cells,
        (unsigned)task->configured_series_cells,
        (unsigned)saved->fields.task_charge_current_ma,
        (unsigned)saved->fields.task_discharge_current_ma,
        (unsigned)saved->fields.task_cell_target_mv,
        (unsigned)saved->fields.cycle_count,
        (unsigned)saved->fields.cycle_delay_minutes,
        (unsigned)saved->fields.nickel_cycle_first_direction,
        (unsigned)saved->fields.temperature_cutoff_c,
        (unsigned)saved->fields.skip_balanced_startup_full_check,
        (unsigned)saved->fields.dc_output_voltage_mv,
        (unsigned)saved->fields.dc_output_current_ma,
        (unsigned)saved->fields.requested_dc_output_voltage_mv,
        (unsigned)saved->fields.saved_dc_current_target_ma,
        (unsigned)saved->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_NORMAL_CHARGE],
        (unsigned)saved->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_AGM_CHARGE],
        (unsigned)saved->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_COLD_CHARGE]);
}

static void print_chemistry_preset(unsigned chemistry)
{
    const primary_settings_record_t* saved     = &nvm_dump.primary;
    const unsigned                   charge    = BATTERY_CONDITION_CHARGE;
    const unsigned                   discharge = BATTERY_CONDITION_DISCHARGE;
    const char* charge_condition = chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD
                                       ? "charge delta peak"
                                       : "charge cutoff";
    append_nvm_dump_text("  %s preset: %uS, task %u; charge/discharge %u/%u mA;"
                         " %s %u mV, discharge cutoff %u mV; cutoff indexes %u/%u",
                         battery_type_names[chemistry],
                         (unsigned)saved->fields.task.remembered_series_cells[chemistry],
                         (unsigned)saved->fields.task.remembered_task_modes[chemistry],
                         (unsigned)saved->fields.charge_current_by_chemistry_ma[chemistry],
                         (unsigned)saved->fields.discharge_current_by_chemistry_ma[chemistry],
                         charge_condition,
                         (unsigned)saved->fields.condition_mv_by_chemistry[chemistry][charge],
                         (unsigned)saved->fields.condition_mv_by_chemistry[chemistry][discharge],
                         (unsigned)saved->fields.condition_preset_index_by_chemistry[chemistry][charge],
                         (unsigned)saved->fields.condition_preset_index_by_chemistry[chemistry][discharge]);
    if (chemistry <= BATTERY_CHEMISTRY_LIHV)
    {
        append_nvm_dump_text(", storage %u mV", (unsigned)saved->fields.lithium_storage_voltage_mv[chemistry]);
    }
    append_nvm_dump_text("\r\n");
}

static void print_secondary_settings(void)
{
    const secondary_settings_record_t* saved = &nvm_dump.secondary;
    if (nvm_record_is_erased(saved->bytes, sizeof(saved->bytes)))
    {
        append_nvm_dump_text("User preferences decoded (secondary): erased\r\n");
        return;
    }
    const unsigned language = saved->fields.language_index;
    const unsigned profile  = saved->fields.dc_input_profile;
    append_nvm_dump_text(
        "User preferences decoded (secondary)\r\n"
        "  Language: %s (%u); LCD brightness level: %u; buzzer volume level: %u\r\n"
        "  Repeat completion beep: %u; startup warning: %u\r\n"
        "  Input profile: %s (%u); input limit: %" PRIu32 " W; cutoff: %" PRIu32 " mV\r\n"
        "  Capacity limit: %u mAh (enabled: %u); safety timer: %u min (enabled: %u)\r\n"
        "  Trickle current: %u mA; holding voltage enabled: %u\r\n",
        language < UI_LANGUAGE_COUNT ? language_names_english[language] : "Unknown",
        language,
        (unsigned)saved->fields.lcd_brightness,
        (unsigned)saved->fields.buzzer_volume,
        (unsigned)saved->fields.repeat_completion_buzzer,
        (unsigned)saved->fields.startup_warning_enabled,
        profile <= DC_INPUT_PROFILE_PSA100 ? dc_input_profile_labels[UI_LANGUAGE_ENGLISH][profile] : "Unknown",
        profile,
        saved->fields.input_power_limit_w,
        saved->fields.input_cutoff_mv,
        (unsigned)saved->fields.capacity_limit_mah,
        (unsigned)saved->fields.capacity_limit_enabled,
        (unsigned)saved->fields.safety_timer_minutes,
        (unsigned)saved->fields.safety_timer_enabled,
        (unsigned)saved->fields.trickle_charge_current_ma,
        (unsigned)saved->fields.holding_voltage_enabled);
}

static void append_nvm_dump_text(const char* format, ...)
{
    if (nvm_dump.failed)
    {
        return;
    }
    va_list args;
    va_start(args, format);
    const size_t remaining = sizeof(output) - output_length;
    const int    length    = lv_vsnprintf(output + output_length, remaining, format, args);
    va_end(args);
    if (length >= 0 && (size_t)length < remaining)
    {
        output_length += (size_t)length;
    }
    else
    {
        static const char error[] = "ERR: nvm_dump section exceeds CLI buffer\r\n";
        memcpy(output, error, sizeof(error) - 1);
        output_length   = sizeof(error) - 1;
        nvm_dump.failed = true;
    }
}

static void append_nvm_dump_hex(const void* record, size_t size)
{
    const uint8_t* bytes = record;
    for (size_t index = 0; index < size; ++index)
    {
        append_nvm_dump_text("%s%02X", index == 0 ? "" : " ", (unsigned)bytes[index]);
    }
    append_nvm_dump_text("\r\n");
}

static bool nvm_record_is_erased(const uint8_t* bytes, size_t size)
{
    for (size_t index = 0; index < size; ++index)
    {
        if (bytes[index] != UINT8_MAX)
        {
            return false;
        }
    }
    return true;
}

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
