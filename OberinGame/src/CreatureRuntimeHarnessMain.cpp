#include "CreatureSnapshotRuntime.h"

#include <exception>
#include <stdio.h>
#include <cstdlib>
#include <string>

namespace
{

void PrintUsage(const char *argv0)
{
    printf("Usage: %s [options]\n", argv0);
    printf("Options:\n");
    printf("  --creature-runtime-data-root <path>\n");
    printf("  --creature-baseline-root <path>\n");
    printf("  --creature-artifact-root <path>\n");
    printf("  --creature-profile <path>\n");
    printf("  --creature-update\n");
    printf("  --creature-no-update\n");
    printf("  --creature-require-pictures\n");
    printf("  --creature-allow-missing-pictures\n");
    printf("  --help\n");
}

bool ConsumeValueArg(int argc, char **argv, int *index, std::string *outValue)
{
    if (outValue == nullptr || index == nullptr)
    {
        return false;
    }

    const int nextIndex = *index + 1;
    if (nextIndex >= argc)
    {
        return false;
    }

    *outValue = argv[nextIndex];
    *index = nextIndex;
    return true;
}

bool GetTruthyFlagFromEnvironment(const char *name)
{
    if (name == nullptr)
    {
        return false;
    }

    const char *value = std::getenv(name);
    if (value == nullptr || value[0] == '\0')
    {
        return false;
    }

    const std::string raw(value);
    return raw == "1" || raw == "true" || raw == "TRUE" || raw == "yes" || raw == "YES";
}

} // namespace

int main(int argc, char **argv)
{
    try
    {
        CreatureSnapshotRuntimeConfig config{};
        // Harness defaults are strict and explicit by design.
        config.updateBaselines = 0;
        config.requirePictureAssets = 1;

        std::string runtimeDataRoot;
        std::string baselineRoot;
        std::string artifactRoot;
        std::string profilePath;

        for (int i = 1; i < argc; ++i)
        {
            const std::string arg = argv[i];
            if (arg == "--help")
            {
                PrintUsage(argv[0]);
                return 0;
            }
            else if (arg == "--creature-runtime-data-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &runtimeDataRoot))
                {
                    printf("Missing value for --creature-runtime-data-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.runtimeDataRoot = runtimeDataRoot.c_str();
            }
            else if (arg == "--creature-baseline-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &baselineRoot))
                {
                    printf("Missing value for --creature-baseline-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.baselineRoot = baselineRoot.c_str();
            }
            else if (arg == "--creature-artifact-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &artifactRoot))
                {
                    printf("Missing value for --creature-artifact-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.artifactRoot = artifactRoot.c_str();
            }
            else if (arg == "--creature-profile")
            {
                if (!ConsumeValueArg(argc, argv, &i, &profilePath))
                {
                    printf("Missing value for --creature-profile\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.profilePath = profilePath.c_str();
            }
            else if (arg == "--creature-update")
            {
                config.updateBaselines = 1;
            }
            else if (arg == "--creature-no-update")
            {
                config.updateBaselines = 0;
            }
            else if (arg == "--creature-require-pictures")
            {
                config.requirePictureAssets = 1;
            }
            else if (arg == "--creature-allow-missing-pictures")
            {
                config.requirePictureAssets = 0;
            }
            else
            {
                printf("Unknown argument: %s\n", arg.c_str());
                PrintUsage(argv[0]);
                return 2;
            }
        }

        // Baseline update is frequently supplied via ctest env injection.
        if (config.updateBaselines == 0 &&
            (GetTruthyFlagFromEnvironment("OBERIN_UPDATE_CREATURE_BASELINES") ||
             GetTruthyFlagFromEnvironment("OBERIN_UPDATE_EFFECT_BASELINES")))
        {
            config.updateBaselines = 1;
        }

        if (runtimeDataRoot.empty() || baselineRoot.empty() || artifactRoot.empty() || profilePath.empty())
        {
            printf("Missing required harness paths.\n");
            printf("Required: --creature-runtime-data-root, --creature-baseline-root, --creature-artifact-root, --creature-profile\n");
            PrintUsage(argv[0]);
            return 2;
        }

        return crsnap_RunCreatureRuntimeSnapshotModeWithConfig(&config);
    }
    catch (const std::exception &e)
    {
        printf("Unhandled exception in creature runtime harness: %s\n", e.what());
        return 1;
    }
    catch (...)
    {
        printf("Unknown exception in creature runtime harness\n");
        return 1;
    }
}
