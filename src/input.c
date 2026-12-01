#include "dmod.h"
#include "dmdrvi_ioctl.h"
#include "dmosi.h"
#include "private.h"
#include <errno.h>
#include <string.h>

/*
 * The sink that gives the keys to a virtual keyboard (dmvinput): a node that takes key events by write() and gives them to everything that
 * reads input - inputd, libinput, dmview - as the keys of a keyboard of the display the node is for (docs/architecture.md).
 */

typedef struct
{
    void* node;
} input_sink_t;

static int input_post(void* context, uint16_t code, bool down)
{
    input_sink_t* sink = context;
    dmdrvi_key_event_t event;
    memset(&event, 0, sizeof(event));
    event.time_ms = dmosi_get_tick_count();
    event.code = code;
    event.action = down ? DMDRVI_KEY_ACTION_DOWN : DMDRVI_KEY_ACTION_UP;
    return Dmod_FileWrite(&event, sizeof(event), 1u, sink->node) == 1u ? 0 : -EIO;
}

static void input_end(void* context)
{
    input_sink_t* sink = context;
    Dmod_FileClose(sink->node);
    Dmod_Free(sink);
}

libkeyboard_t kb_input_create(const char* path)
{
    if (path == NULL || path[0] == '\0')
        return NULL;
    input_sink_t* sink = Dmod_Malloc(sizeof(*sink));
    if (sink == NULL)
        return NULL;
    sink->node = Dmod_FileOpen(path, "w");
    if (sink->node == NULL)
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
