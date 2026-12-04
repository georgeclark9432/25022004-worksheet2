#include "terminal.h"
#include "drivers/frame_buffer.h"
#include "drivers/input.h"
#include "drivers/io.h"
#include "drivers/hardware_interrupt_enabler.h"

#define OS_VERSION       "Tiny OS 0.2"
#define QEMU_POWER_PORT  0x604
#define QEMU_POWER_OFF   0x2000
#define HELP_NAME_WIDTH  10

struct command {
    const char *name;
    const char *description;
    void (*function)(char *args);
};

static void command_help(char *args);
static void command_echo(char *args);
static void command_clear(char *args);
static void command_version(char *args);
static void command_shutdown(char *args);

static const struct command commands[] = {
    { "help",     "show this list of commands",  command_help },
    { "echo",     "echo [text] prints the text", command_echo },
    { "clear",    "clear the screen",            command_clear },
    { "version",  "show the OS version",         command_version },
    { "shutdown", "turn the computer off",       command_shutdown },
};

#define COMMAND_COUNT (sizeof commands / sizeof commands[0])

static u32int string_length(const char *s)
{
    u32int length = 0;

    while (s[length] != '\0')
        length++;
    return length;
}

static int strings_equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static char *skip_spaces(char *s)
{
    while (*s == ' ')
        s++;
    return s;
}

static void command_help(char *args)
{
    (void) args;

    fb_write_string("Commands:\n");
    for (u32int i = 0; i < COMMAND_COUNT; i++) {
        fb_write_string("  ");
        fb_set_colour(FB_YELLOW, FB_BLACK);
        fb_write_string(commands[i].name);
        fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
        for (u32int pad = string_length(commands[i].name); pad < HELP_NAME_WIDTH; pad++)
            fb_write_char(' ');
        fb_write_string(commands[i].description);
        fb_newline();
    }
}

static void command_echo(char *args)
{
    fb_write_string(args);
    fb_newline();
}

static void command_clear(char *args)
{
    (void) args;
    fb_clear();
}

static void command_version(char *args)
{
    (void) args;
    fb_write_string(OS_VERSION " - UFCFWK-15-2 Worksheet 2\n");
}

static void command_shutdown(char *args)
{
    (void) args;

    fb_write_string("Shutting down...\n");
    disable_hardware_interrupts();
    outw(QEMU_POWER_PORT, QEMU_POWER_OFF);
    fb_write_string("It is now safe to turn off the computer.\n");
    halt_cpu();
}

static void run_command(char *line)
{
    char *name = skip_spaces(line);
    char *args = name;

    if (*name == '\0')
        return;

    while (*args != '\0' && *args != ' ')
        args++;
    if (*args == ' ')
        *args++ = '\0';
    args = skip_spaces(args);

    for (u32int i = 0; i < COMMAND_COUNT; i++) {
        if (strings_equal(name, commands[i].name)) {
            commands[i].function(args);
            return;
        }
    }

    fb_set_colour(FB_LIGHT_RED, FB_BLACK);
    fb_write_string("Unknown command: ");
    fb_write_string(name);
    fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
    fb_write_string(". Type help to see the commands.\n");
}

void terminal_run(void)
{
    char line[INPUT_BUFFER_SIZE];

    disable_hardware_interrupts();
    for (;;) {
        fb_set_colour(FB_LIGHT_GREEN, FB_BLACK);
        fb_write_string("myos> ");
        fb_set_colour(FB_LIGHT_GREY, FB_BLACK);
        readline(line, sizeof line);
        disable_hardware_interrupts();
        run_command(line);
    }
}
