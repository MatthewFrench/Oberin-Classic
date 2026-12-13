#include "ServerRuntimeLocalSupport.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

// Keep this helper file deliberately tiny and synchronous.
// It exists only for local/manual behavior that must be available without
// pulling in the async server-directory/bootstrap stack.

static TBoolean serverRuntimeLocalStringEqualsIgnoreCase(const char *left, const char *right)
{
    size_t index = 0;

    if (left == NULL || right == NULL)
    {
        return false;
    }

    while (left[index] != '\0' && right[index] != '\0')
    {
        if (tolower((unsigned char)left[index]) != tolower((unsigned char)right[index]))
        {
            return false;
        }
        index++;
    }

    return left[index] == '\0' && right[index] == '\0';
}

static TBoolean serverRuntimeLocalEndsWithIgnoreCase(const char *text, const char *suffix)
{
    size_t textLength;
    size_t suffixLength;

    if (text == NULL || suffix == NULL)
    {
        return false;
    }

    textLength = strlen(text);
    suffixLength = strlen(suffix);
    if (suffixLength > textLength)
    {
        return false;
    }

    return serverRuntimeLocalStringEqualsIgnoreCase(text + (textLength - suffixLength), suffix);
}

static TBoolean serverRuntimeLocalCopyFirstLabel(const char *hostname, char *destination, size_t destinationSize)
{
    size_t index = 0;

    if (hostname == NULL || destination == NULL || destinationSize == 0)
    {
        return false;
    }

    while (hostname[index] != '\0' && hostname[index] != '.')
    {
        if ((index + 1) >= destinationSize)
        {
            return false;
        }

        destination[index] = hostname[index];
        index++;
    }

    if (index == 0)
    {
        destination[0] = '\0';
        return false;
    }

    destination[index] = '\0';
    return true;
}

static TBoolean serverRuntimeLocalLabelMatchesExplicitBackendHost(const char *label)
{
    size_t labelLength;
    size_t suffixLength;
    size_t index;
    TBoolean sawAlphaNumeric = false;
    TBoolean previousWasHyphen = false;

    if (label == NULL)
    {
        return false;
    }

    labelLength = strlen(label);
    suffixLength = strlen("-server");

    if (!serverRuntimeLocalEndsWithIgnoreCase(label, "-server")
        || labelLength <= suffixLength)
    {
        return false;
    }

    for (index = 0; index < (labelLength - suffixLength); index++)
    {
        if (isalnum((unsigned char)label[index]))
        {
            sawAlphaNumeric = true;
            previousWasHyphen = false;
            continue;
        }

        if (label[index] == '-'
            && sawAlphaNumeric
            && !previousWasHyphen
            && (index + 1) < (labelLength - suffixLength)
            && isalnum((unsigned char)label[index + 1]))
        {
            previousWasHyphen = true;
            continue;
        }

        return false;
    }

    return sawAlphaNumeric && !previousWasHyphen;
}

TBoolean serverRuntimeLocalIsLoopbackHost(const char *hostname)
{
    return serverRuntimeLocalStringEqualsIgnoreCase(hostname, "localhost")
           || serverRuntimeLocalStringEqualsIgnoreCase(hostname, "127.0.0.1")
           || serverRuntimeLocalStringEqualsIgnoreCase(hostname, "::1")
           || serverRuntimeLocalStringEqualsIgnoreCase(hostname, "[::1]");
}

TBoolean serverRuntimeLocalIsExplicitBackendHost(const char *hostname)
{
    char firstLabel[kStringLength];

    if (!serverRuntimeLocalCopyFirstLabel(hostname, firstLabel, sizeof(firstLabel)))
    {
        return false;
    }

    return serverRuntimeLocalLabelMatchesExplicitBackendHost(firstLabel);
}
