#include "dmod.h"
#include "dmosi.h"
#include "libdmview.h"
#include "libkeyboard.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

/**
 * @brief keyboard - the on-screen keyboard: the strip of keys that the phone rents for it.
 *
 * Usage: keyboard [--display NAME] [--node PATH] [--layout NAME] [<view>]
 *
 * The page (screens/480x800/index.html) is only the keys: where they are and what they look like. What is on them, and what a touch
 * of one of them means, is libkeyboard's: this application tells it which slot was touched (the event "tap") and shows the labels of the
 * layer that it says is now on the keys (the properties l0 ... lN). The key events that come out reach the application that has the
 * focus through libinput, as the events of any keyboard do (docs/architecture.md).
 * It ends when its claim is gone (the owner took the rent back) or when the layout has a key that closes it.
 */

#define DEFAULT_VIEW        "/eviews/keyboard/keyboard.dmv"     /* dmod-boot: the views of the flash modules */
#define EXT_VIEW            "/ext/views/keyboard/keyboard.dmv"  /* the view of the module on the external flash (it comes first) */
#define DEFAULT_NODE        "/dev/dmvinput0"                        /* the virtual keyboard (dmvinput) of the screen */
#define WAIT_MS             100u
#define DISPLAY_WAIT_MS     10000u
#define LABEL_PROP_MAX      8
#define KEY_BACKSPACE       0x2A
#define PREVIEW_MAX         24u         /* characters of the preview line that fit the page */

/* The rent or the display may be there a moment after this starts */
static int claim_display(const char* display, const char* view, uint32_t* claim)
{
    dmosi_semaphore_t wakeup = dmosi_semaphore_create(0, 1);
    if (wakeup == NULL)
        return -ENOMEM;
    int ret = -ENODEV;
    for (uint32_t waited = 0; waited <= DISPLAY_WAIT_MS; waited += WAIT_MS)
    {
        ret = libdmview_claim(display, view, claim);
        if (ret != -ENODEV)
            break;
        (void)dmosi_semaphore_wait(wakeup, 1, (int32_t)WAIT_MS);
    }
    dmosi_semaphore_destroy(wakeup);
    return ret;
}

/* The preview: what the keys typed (the keys come back to this application as the events of its own claim, it has the focus of the rent) */
typedef struct
{
    uint32_t chars[PREVIEW_MAX];
    unsigned count;
} preview_t;

static size_t encode(uint32_t cp, char* out)
{
    if (cp < 0x80u) { out[0] = (char)cp; return 1u; }
    if (cp < 0x800u) { out[0] = (char)(0xC0u | (cp >> 6)); out[1] = (char)(0x80u | (cp & 0x3Fu)); return 2u; }
    out[0] = (char)(0xE0u | (cp >> 12));
    out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[2] = (char)(0x80u | (cp & 0x3Fu));
    return 3u;
}

static void show_preview(uint32_t claim, const preview_t* preview)
{
    char text[PREVIEW_MAX * 3u + 1u];
    size_t length = 0;
    for (unsigned i = 0; i < preview->count; i++)
        length += encode(preview->chars[i], &text[length]);
    text[length] = '\0';
    (void)libdmview_prop_set_string(claim, "text", text);
}

/* True when the preview changed */
static bool preview_event(preview_t* preview, const libdmview_event_t* ev)
{
    if (strcmp(ev->name, "char") == 0 && ev->value >= 0x20)
    {
        if (preview->count == PREVIEW_MAX)
        {
            memmove(preview->chars, preview->chars + 1, (PREVIEW_MAX - 1u) * sizeof(preview->chars[0]));
            preview->count--;
        }
        preview->chars[preview->count++] = (uint32_t)ev->value;
        return true;
    }
    if (strcmp(ev->name, "key") == 0 && ev->value == KEY_BACKSPACE && preview->count > 0)
    {
        preview->count--;
        return true;
    }
    return false;
}

/* The labels of the layer that is on the keys go to the page */
static void show_labels(uint32_t claim, libkeyboard_t kb)
{
    char prop[LABEL_PROP_MAX];
    char label[LIBKEYBOARD_LABEL_MAX];
    for (uint32_t slot = 0; slot < libkeyboard_slot_count(kb); slot++)
    {
        if (libkeyboard_label(kb, slot, label, sizeof(label)) != 0)
            label[0] = '\0';
        Dmod_SnPrintf(prop, sizeof(prop), "l%u", (unsigned)slot);
        (void)libdmview_prop_set_string(claim, prop, label);
    }
}

int main(int argc, char* argv[])
{
    const char* display = NULL;
    const char* layout = NULL;
    const char* node = DEFAULT_NODE;
    const char* view = Dmod_FileAvailable(EXT_VIEW) ? EXT_VIEW : DEFAULT_VIEW;
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--display") == 0 && i + 1 < argc)
            display = argv[++i];
        else if (strcmp(argv[i], "--node") == 0 && i + 1 < argc)
            node = argv[++i];
        else if (strcmp(argv[i], "--layout") == 0 && i + 1 < argc)
            layout = argv[++i];
        else if (argv[i][0] != '\0')
            view = argv[i];
    }

    uint32_t claim = 0;
    int ret = claim_display(display, view, &claim);
    if (ret != 0)
    {
        DMOD_LOG_ERROR("keyboard: cannot claim %s (%d)\n", (display != NULL) ? display : "a display", ret);
        return ret;
    }

    /* the keys are written to the virtual keyboard of the display: whatever has the focus there gets them */
    libkeyboard_t kb = libkeyboard_create_for_node(node);
    if (kb == NULL)
        DMOD_LOG_ERROR("keyboard: cannot open %s (is there a dmvinput device?)\n", node);
    if (kb == NULL || libkeyboard_load_named(kb, layout) != 0)
    {
        if (kb != NULL)
            DMOD_LOG_ERROR("keyboard: no layout %s\n", (layout != NULL) ? layout : "(of the language)");
        libkeyboard_destroy(kb);
        (void)libdmview_release(claim);
        return -ENOENT;
    }
    DMOD_LOG_INFO("keyboard: layout on %s\n", (display != NULL) ? display : "the display");

    uint32_t shown = libkeyboard_generation(kb) - 1u;       /* (not shown yet) */
    bool running = true;
    preview_t preview;
    memset(&preview, 0, sizeof(preview));
    while (running)
    {
        if (shown != libkeyboard_generation(kb))
        {
            shown = libkeyboard_generation(kb);
            show_labels(claim, kb);
        }
        libdmview_event_t ev;
        int got = libdmview_wait_event(claim, &ev, -1);
        if (got == -ENOENT)
            running = false;                                /* the claim is gone - the rent with it */
        else if (got == 0 && strcmp(ev.name, "tap") == 0 && ev.value >= 0)
        {
            (void)libkeyboard_tap(kb, (uint32_t)ev.value);
            running = !libkeyboard_take_close(kb);
        }
        else if (got == 0 && preview_event(&preview, &ev))
            show_preview(claim, &preview);
    }
    libkeyboard_destroy(kb);
    (void)libdmview_release(claim);
    return 0;
}
