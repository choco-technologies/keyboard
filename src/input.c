#include "dmod.h"
#include "dmdrvi_ioctl.h"
#include "dmosi.h"
#include "libinput.h"
#include "private.h"
#include <errno.h>
#include <string.h>

/* The sink that gives the keys to libinput, as the keys of a keyboard of a display */
typedef struct
{
    libinput_feed_t feed;
} input_sink_t;

static int input_post(void* context, uint16_t code, bool down)
{
    input_sink_t* sink = context;
    dmdrvi_key_event_t event;
    memset(&event, 0, sizeof(event));
    event.time_ms = dmosi_get_tick_count();
    event.code = code;
    event.action = down ? DMDRVI_KEY_ACTION_DOWN : DMDRVI_KEY_ACTION_UP;
    return libinput_feed_post_key(sink->feed, &event);
}

static void input_end(void* context)
{
    input_sink_t* sink = context;
    libinput_feed_destroy(sink->feed);
    Dmod_Free(sink);
}

/* "dmlcdtft0/5" is a rent of the display dmlcdtft0 */
static bool group_of(const char* display, char* group, size_t size)
{
    size_t length = 0;
    while (display[length] != '\0' && display[length] != '/')
        length++;
    char* path = Dmod_Malloc(length + 6u);
    if (path == NULL)
        return false;
    memcpy(path, "/dev/", 5u);
    memcpy(path + 5, display, length);
    path[5u + length] = '\0';
    void* node = Dmod_FileOpen(path, "r");
    Dmod_Free(path);
    if (node == NULL)
        return false;
    dmdrvi_devfs_group_t answer;
    memset(&answer, 0, sizeof(answer));
    bool ok = Dmod_Ioctl(node, DMDRVI_IOCTL_DEVFS_GET_GROUP, &answer) == 0 && strlen(answer.name) < size;
    if (ok)
        memcpy(group, answer.name, strlen(answer.name) + 1u);
    Dmod_FileClose(node);
    return ok;
}

libkeyboard_t kb_input_create(const char* display)
{
    char group[LIBINPUT_GROUP_MAX];
    if (display == NULL || !group_of(display, group, sizeof(group)))
        return NULL;
    dmdrvi_input_info_t info;
    memset(&info, 0, sizeof(info));
    info.type = DMDRVI_INPUT_TYPE_KEYBOARD;
    info.capabilities = DMDRVI_INPUT_CAP_KEYS;
    Dmod_SnPrintf(info.name, sizeof(info.name), "screen");
    input_sink_t* sink = Dmod_Malloc(sizeof(*sink));
    if (sink == NULL)
        return NULL;
    sink->feed = libinput_feed_create(group, &info);
    if (sink->feed == NULL)
    {
        Dmod_Free(sink);
        return NULL;
    }
    libkeyboard_sink_t out = { input_post, input_end, sink };
    libkeyboard_t kb = kb_create(&out);
    if (kb == NULL)
        input_end(sink);
    return kb;
}
