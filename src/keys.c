#include "dmod.h"
#include "private.h"
#include <string.h>

/* A key by its name in a layout file: a letter or a digit as it is, the others by a name (USB HID usages), or a number */
typedef struct
{
    char        name[12];
    uint16_t    code;
} key_name_t;

static const key_name_t NAMES[] =
{
    { "ENTER", 0x28 },     { "ESCAPE", 0x29 },    { "BACKSPACE", 0x2A }, { "TAB", 0x2B },       { "SPACE", 0x2C },
    { "MINUS", 0x2D },     { "EQUAL", 0x2E },     { "LBRACKET", 0x2F },  { "RBRACKET", 0x30 },  { "BACKSLASH", 0x31 },
    { "SEMICOLON", 0x33 }, { "APOSTROPHE", 0x34 }, { "GRAVE", 0x35 },    { "COMMA", 0x36 },     { "DOT", 0x37 },
    { "SLASH", 0x38 },     { "DELETE", 0x4C },    { "RIGHT", 0x4F },     { "LEFT", 0x50 },      { "DOWN", 0x51 },
    { "UP", 0x52 },
};

static bool parse_number(const char* text, size_t length, uint16_t* code)
{
    if (length < 3u || text[0] != '0' || (text[1] != 'x' && text[1] != 'X'))
        return false;
    uint32_t value = 0;
    for (size_t i = 2; i < length; i++)
    {
        char c = text[i];
        uint32_t digit = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
                       : (c >= 'a' && c <= 'f') ? (uint32_t)(c - 'a' + 10)
                       : (c >= 'A' && c <= 'F') ? (uint32_t)(c - 'A' + 10) : 16u;
        if (digit > 15u)
            return false;
        value = value * 16u + digit;
        if (value > 0xFFu)
            return false;
    }
    *code = (uint16_t)value;
    return value != 0;
}

bool kb_key_code(const char* text, size_t length, uint16_t* code)
{
    if (length == 1u)
    {
        char c = text[0];
        if (c >= 'A' && c <= 'Z')
            *code = (uint16_t)(0x04 + (c - 'A'));
        else if (c >= '1' && c <= '9')
            *code = (uint16_t)(0x1E + (c - '1'));
        else if (c == '0')
            *code = 0x27;
        else
            return false;
        return true;
    }
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++)
    {
        if (strlen(NAMES[i].name) == length && strncmp(NAMES[i].name, text, length) == 0)
        {
            *code = NAMES[i].code;
            return true;
        }
    }
    return parse_number(text, length, code);
}
