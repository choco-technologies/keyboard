#define DMOD_ENABLE_REGISTRATION ON
#include "dmod_test.h"
#include "libkeyboard.h"
#include <string.h>

/* What the sink was given: a code and 1 for down, 0 for up (no pointers: the host loader does not relocate a table of them) */
#define MAX_EVENTS  32

static struct
{
    uint16_t    code[MAX_EVENTS];
    uint8_t     down[MAX_EVENTS];
    unsigned    count;
    unsigned    ended;
} g_log;

static int sink_post(void* context, uint16_t code, bool down)
{
    (void)context;
    if (g_log.count < MAX_EVENTS)
    {
        g_log.code[g_log.count] = code;
        g_log.down[g_log.count] = down ? 1u : 0u;
        g_log.count++;
    }
    return 0;
}

static void sink_end(void* context)
{
    (void)context;
    g_log.ended++;
}

static libkeyboard_t g_kb = NULL;

static void open_keyboard(const char* layout)
{
    libkeyboard_sink_t sink = { sink_post, sink_end, NULL };
    memset(&g_log, 0, sizeof(g_log));
    (void)Dmod_SetEnv("LIBKEYBOARD_CFG_DIR", LIBKEYBOARD_TEST_CFG, 1);
    g_kb = libkeyboard_create(&sink);
    DMOD_TEST_EXPECT_NOT_NULL(g_kb);
    DMOD_TEST_EXPECT_EQ(libkeyboard_load_named(g_kb, layout), 0);
}

void dmod_test_teardown(void)
{
    libkeyboard_destroy(g_kb);
    g_kb = NULL;
}

static bool event_is(unsigned index, uint16_t code, bool down)
{
    return index < g_log.count && g_log.code[index] == code && (g_log.down[index] != 0u) == down;
}

static bool label_is(unsigned slot, const char* expected)
{
    char label[LIBKEYBOARD_LABEL_MAX];
    return libkeyboard_label(g_kb, slot, label, sizeof(label)) == 0 && strcmp(label, expected) == 0;
}

static bool layer_is(const char* expected)
{
    char name[LIBKEYBOARD_NAME_MAX];
    return libkeyboard_layer_name(g_kb, name, sizeof(name)) == 0 && strcmp(name, expected) == 0;
}

DMOD_TEST_STEP(libkeyboard_refuses_what_it_cannot_use)
{
    libkeyboard_sink_t nothing = { NULL, NULL, NULL };
    DMOD_TEST_EXPECT_NULL(libkeyboard_create(NULL));
    DMOD_TEST_EXPECT_NULL(libkeyboard_create(&nothing));
    libkeyboard_destroy(NULL);                                  /* must not crash */
    DMOD_TEST_EXPECT_EQ(libkeyboard_press(NULL, 0), -22);       /* -EINVAL */
}

DMOD_TEST_STEP(libkeyboard_loads_a_layout_and_says_what_is_on_the_keys)
{
    open_keyboard("en");
    char name[LIBKEYBOARD_NAME_MAX];
    DMOD_TEST_EXPECT_EQ(libkeyboard_layout_name(g_kb, name, sizeof(name)), 0);
    DMOD_TEST_EXPECT_TRUE(strcmp(name, "en") == 0);
    DMOD_TEST_EXPECT_EQ(libkeyboard_slot_count(g_kb), 34u);
    DMOD_TEST_EXPECT_TRUE(layer_is("abc"));
    DMOD_TEST_EXPECT_TRUE(label_is(0, "q"));
    DMOD_TEST_EXPECT_TRUE(label_is(30, "space"));
    DMOD_TEST_EXPECT_TRUE(label_is(33, ""));
    char small[2];
    DMOD_TEST_EXPECT_EQ(libkeyboard_label(g_kb, 30, small, sizeof(small)), -34);    /* -ERANGE */
    DMOD_TEST_EXPECT_EQ(libkeyboard_label(g_kb, 34, name, sizeof(name)), -22);       /* no such slot */
}

DMOD_TEST_STEP(libkeyboard_a_touch_of_a_key_is_the_key_down_and_up)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 0), 0);
    DMOD_TEST_EXPECT_EQ(g_log.count, 2u);
    DMOD_TEST_EXPECT_TRUE(event_is(0, 0x14, true));            /* Q */
    DMOD_TEST_EXPECT_TRUE(event_is(1, 0x14, false));
}

DMOD_TEST_STEP(libkeyboard_a_key_stays_down_until_it_is_released)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_press(g_kb, 30), 0);        /* space */
    DMOD_TEST_EXPECT_EQ(g_log.count, 1u);
    DMOD_TEST_EXPECT_TRUE(event_is(0, 0x2C, true));
    DMOD_TEST_EXPECT_EQ(libkeyboard_release(g_kb, 30), 0);
    DMOD_TEST_EXPECT_TRUE(event_is(1, 0x2C, false));
    DMOD_TEST_EXPECT_EQ(libkeyboard_release(g_kb, 30), 0);      /* nothing is down: nothing happens */
    DMOD_TEST_EXPECT_EQ(g_log.count, 2u);
}

DMOD_TEST_STEP(libkeyboard_shift_is_for_one_key_and_a_second_touch_locks_it)
{
    open_keyboard("en");
    uint32_t generation = libkeyboard_generation(g_kb);
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 19), 0);          /* shift */
    DMOD_TEST_EXPECT_TRUE(layer_is("ABC"));
    DMOD_TEST_EXPECT_TRUE(libkeyboard_generation(g_kb) != generation);
    DMOD_TEST_EXPECT_TRUE(label_is(0, "Q"));
    DMOD_TEST_EXPECT_EQ(g_log.count, 0u);                       /* shift of the screen is no key: the modifier goes with the letter */
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 0), 0);
    DMOD_TEST_EXPECT_EQ(g_log.count, 4u);
    DMOD_TEST_EXPECT_TRUE(event_is(0, 0xE1, true));            /* left shift, then the key, and back in the opposite order */
    DMOD_TEST_EXPECT_TRUE(event_is(1, 0x14, true));
    DMOD_TEST_EXPECT_TRUE(event_is(2, 0x14, false));
    DMOD_TEST_EXPECT_TRUE(event_is(3, 0xE1, false));
    DMOD_TEST_EXPECT_TRUE(layer_is("abc"));                     /* one key: the letters are small again */

    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 19), 0);
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 19), 0);          /* a second touch: locked */
    DMOD_TEST_EXPECT_TRUE(libkeyboard_shift_locked(g_kb));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 0), 0);
    DMOD_TEST_EXPECT_TRUE(layer_is("ABC"));                     /* it stays */
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 19), 0);          /* a third: off */
    DMOD_TEST_EXPECT_TRUE(layer_is("abc"));
    DMOD_TEST_EXPECT_FALSE(libkeyboard_shift_locked(g_kb));
}

DMOD_TEST_STEP(libkeyboard_a_layer_switch_gives_the_keys_of_the_other_layer)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 28), 0);          /* ?123 */
    DMOD_TEST_EXPECT_TRUE(layer_is("123"));
    DMOD_TEST_EXPECT_TRUE(label_is(0, "1"));
    DMOD_TEST_EXPECT_TRUE(label_is(10, "@"));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 10), 0);          /* @ is shift and 2 */
    DMOD_TEST_EXPECT_EQ(g_log.count, 4u);
    DMOD_TEST_EXPECT_TRUE(event_is(0, 0xE1, true));
    DMOD_TEST_EXPECT_TRUE(event_is(1, 0x1F, true));
    DMOD_TEST_EXPECT_TRUE(layer_is("123"));                     /* a layer stays until another one is asked for */
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 28), 0);
    DMOD_TEST_EXPECT_TRUE(layer_is("abc"));
}

DMOD_TEST_STEP(libkeyboard_the_close_slot_asks_for_it_once)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_FALSE(libkeyboard_take_close(g_kb));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 33), 0);
    DMOD_TEST_EXPECT_EQ(g_log.count, 0u);
    DMOD_TEST_EXPECT_TRUE(libkeyboard_take_close(g_kb));
    DMOD_TEST_EXPECT_FALSE(libkeyboard_take_close(g_kb));
}

DMOD_TEST_STEP(libkeyboard_the_polish_letters_are_alt_and_the_letter)
{
    open_keyboard("pl");
    DMOD_TEST_EXPECT_TRUE(label_is(29, "ąć"));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 29), 0);
    DMOD_TEST_EXPECT_TRUE(layer_is("pl"));
    DMOD_TEST_EXPECT_TRUE(label_is(0, "ą"));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 0), 0);
    DMOD_TEST_EXPECT_TRUE(event_is(0, 0xE2, true));            /* alt, A */
    DMOD_TEST_EXPECT_TRUE(event_is(1, 0x04, true));
    DMOD_TEST_EXPECT_EQ(libkeyboard_tap(g_kb, 19), 0);
    DMOD_TEST_EXPECT_TRUE(layer_is("PL"));
    DMOD_TEST_EXPECT_TRUE(label_is(0, "Ą"));
}

DMOD_TEST_STEP(libkeyboard_a_layout_that_is_none_leaves_the_old_one)
{
    open_keyboard("en");
    char path[256];
    Dmod_SnPrintf(path, sizeof(path), "%s/keyboards/bad.ini", LIBKEYBOARD_TEST_CFG);
    DMOD_TEST_EXPECT_EQ(libkeyboard_load(g_kb, path), -22);
    DMOD_TEST_EXPECT_EQ(libkeyboard_load(g_kb, "/nowhere/en.ini"), -2);
    DMOD_TEST_EXPECT_EQ(libkeyboard_slot_count(g_kb), 34u);
    DMOD_TEST_EXPECT_TRUE(label_is(0, "q"));
    Dmod_SnPrintf(path, sizeof(path), "%s/keyboards/tiny.ini", LIBKEYBOARD_TEST_CFG);
    DMOD_TEST_EXPECT_EQ(libkeyboard_load(g_kb, path), 0);
    DMOD_TEST_EXPECT_EQ(libkeyboard_slot_count(g_kb), 3u);
    DMOD_TEST_EXPECT_TRUE(label_is(1, "↑"));
}

DMOD_TEST_STEP(libkeyboard_destroy_lets_go_of_the_keys_and_ends_the_sink)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_press(g_kb, 19), 0);
    DMOD_TEST_EXPECT_EQ(libkeyboard_press(g_kb, 0), 0);
    DMOD_TEST_EXPECT_EQ(libkeyboard_press(g_kb, 1), 0);         /* two fingers */
    unsigned before = g_log.count;
    libkeyboard_destroy(g_kb);
    g_kb = NULL;
    DMOD_TEST_EXPECT_TRUE(g_log.count > before);
    DMOD_TEST_EXPECT_EQ(g_log.ended, 1u);
}

DMOD_TEST_STEP(libkeyboard_a_missing_language_is_the_english_layout)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_load_named(g_kb, "xx"), 0);
    char name[LIBKEYBOARD_NAME_MAX];
    DMOD_TEST_EXPECT_EQ(libkeyboard_layout_name(g_kb, name, sizeof(name)), 0);
    DMOD_TEST_EXPECT_TRUE(strcmp(name, "en") == 0);
}

/* The installer puts the files of a module in the directory of the module: <cfg>/keyboards/libkeyboard/<name>.ini */
DMOD_TEST_STEP(libkeyboard_a_layout_in_the_directory_of_the_module_is_found)
{
    open_keyboard("en");
    DMOD_TEST_EXPECT_EQ(libkeyboard_load_named(g_kb, "inmodule"), 0);
    char name[LIBKEYBOARD_NAME_MAX];
    DMOD_TEST_EXPECT_EQ(libkeyboard_layout_name(g_kb, name, sizeof(name)), 0);
    DMOD_TEST_EXPECT_TRUE(strcmp(name, "inmodule") == 0);
}
