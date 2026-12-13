#include "OberinPasswordInput.h"
#include "OberinPasswordPolicy.h"

#include <string.h>

static size_t opi_BoundedLength(const char* text, size_t capacity)
{
    size_t length = 0;
    if (text == NULL)
    {
        return 0;
    }
    while (length < capacity && text[length] != '\0')
    {
        ++length;
    }
    return length;
}

static size_t opi_CodepointBytes(const unsigned char* text, size_t available)
{
    size_t length;
    size_t index;
    if (available == 0)
    {
        return 0;
    }
    if (text[0] < 0x80)
    {
        return 1;
    }
    if (text[0] >= 0xC2 && text[0] <= 0xDF)
    {
        length = 2;
    }
    else if (text[0] >= 0xE0 && text[0] <= 0xEF)
    {
        length = 3;
    }
    else if (text[0] >= 0xF0 && text[0] <= 0xF4)
    {
        length = 4;
    }
    else
    {
        return 0;
    }
    if (length > available)
    {
        return 0;
    }
    for (index = 1; index < length; ++index)
    {
        if (text[index] < 0x80 || text[index] > 0xBF)
        {
            return 0;
        }
    }
    if ((text[0] == 0xE0 && text[1] < 0xA0)
        || (text[0] == 0xED && text[1] >= 0xA0)
        || (text[0] == 0xF0 && text[1] < 0x90)
        || (text[0] == 0xF4 && text[1] > 0x8F))
    {
        return 0;
    }
    return length;
}

OberinPasswordInputResult opi_AppendUtf8(char* password, size_t capacity, const char* text)
{
    OberinPasswordInputResult result = {0, 0, 0};
    size_t currentLength;
    size_t maximumLength;
    size_t textLength;
    size_t offset;
    if (password == NULL || capacity == 0 || text == NULL)
    {
        return result;
    }
    currentLength = opi_BoundedLength(password, capacity);
    if (currentLength == capacity)
    {
        result.invalidUtf8 = 1;
        return result;
    }
    maximumLength = capacity - 1;
    if (maximumLength > kOberinPasswordMaxLength)
    {
        maximumLength = kOberinPasswordMaxLength;
    }
    textLength = strlen(text);

    // Validate before appending so malformed clipboard bytes cannot leave a
    // different, partially entered password behind.
    for (offset = 0; offset < textLength;)
    {
        const size_t codepointBytes = opi_CodepointBytes((const unsigned char*)text + offset, textLength - offset);
        if (codepointBytes == 0)
        {
            result.invalidUtf8 = 1;
            return result;
        }
        offset += codepointBytes;
    }
    for (offset = 0; offset < textLength;)
    {
        const unsigned char firstByte = (unsigned char)text[offset];
        const size_t codepointBytes = opi_CodepointBytes((const unsigned char*)text + offset, textLength - offset);
        if (firstByte < 0x20 || firstByte == 0x7F)
        {
            offset += codepointBytes;
            continue;
        }
        if (currentLength > maximumLength || codepointBytes > maximumLength - currentLength)
        {
            result.truncated = 1;
            break;
        }
        memcpy(password + currentLength, text + offset, codepointBytes);
        currentLength += codepointBytes;
        password[currentLength] = '\0';
        result.changed = 1;
        offset += codepointBytes;
    }
    return result;
}

int opi_BackspaceUtf8(char* password, size_t capacity)
{
    size_t length = opi_BoundedLength(password, capacity);
    if (password == NULL || length == 0 || length == capacity)
    {
        return 0;
    }
    --length;
    while (length > 0 && ((unsigned char)password[length] & 0xC0) == 0x80)
    {
        --length;
    }
    password[length] = '\0';
    return 1;
}

size_t opi_CountCodepoints(const char* password, size_t capacity)
{
    const size_t length = opi_BoundedLength(password, capacity);
    size_t count = 0;
    size_t offset = 0;
    while (offset < length)
    {
        const size_t codepointBytes = opi_CodepointBytes((const unsigned char*)password + offset, length - offset);
        offset += codepointBytes == 0 ? 1 : codepointBytes;
        ++count;
    }
    return count;
}
