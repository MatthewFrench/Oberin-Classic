#include "EffectsSnapshotRuntime.h"

#include <exception>
#include <stdio.h>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

void PrintUsage(const char *argv0)
{
    printf("Usage: %s [options]\n", argv0);
    printf("Options:\n");
    printf("  --runtime-contracts\n");
    printf("  --cursor-snapshots\n");
    printf("  --fx-runtime-data-root <path>\n");
    printf("  --fx-baseline-root <path>\n");
    printf("  --fx-artifact-root <path>\n");
    printf("  --fx-profile <path>\n");
    printf("  --fx-background-preset <name>\n");
    printf("  --fx-opaque-background\n");
    printf("  --fx-transparent-background\n");
    printf("  --fx-update\n");
    printf("  --fx-no-update\n");
    printf("  --fx-require-pictures\n");
    printf("  --fx-allow-missing-pictures\n");
    printf("  --fx-review-export\n");
    printf("  --fx-no-review-export\n");
    printf("  --fx-review-exposure <percent>\n");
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
        FxSnapshotRuntimeConfig config{};
        // Harness defaults are strict and explicit by design:
        // no ambient env/marker fallbacks unless caller opts in via flags.
        config.updateBaselines = 0;
        config.requirePictureAssets = 1;
        config.exportReviewArtifacts = -1;
        config.reviewExposurePercent = 0;
        config.opaqueBackgroundOutput = -1;

        std::string runtimeDataRoot;
        std::string baselineRoot;
        std::string artifactRoot;
        std::string profilePath;
        std::string backgroundPreset;
        bool runRuntimeContracts = false;
        bool runCursorSnapshots = false;

        for (int i = 1; i < argc; ++i)
        {
            const std::string arg = argv[i];
            if (arg == "--help")
            {
                PrintUsage(argv[0]);
                return 0;
            }
            else if (arg == "--runtime-contracts")
            {
                runRuntimeContracts = true;
            }
            else if (arg == "--cursor-snapshots")
            {
                runCursorSnapshots = true;
            }
            else if (arg == "--fx-runtime-data-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &runtimeDataRoot))
                {
                    printf("Missing value for --fx-runtime-data-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.runtimeDataRoot = runtimeDataRoot.c_str();
            }
            else if (arg == "--fx-baseline-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &baselineRoot))
                {
                    printf("Missing value for --fx-baseline-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.baselineRoot = baselineRoot.c_str();
            }
            else if (arg == "--fx-artifact-root")
            {
                if (!ConsumeValueArg(argc, argv, &i, &artifactRoot))
                {
                    printf("Missing value for --fx-artifact-root\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.artifactRoot = artifactRoot.c_str();
            }
            else if (arg == "--fx-profile")
            {
                if (!ConsumeValueArg(argc, argv, &i, &profilePath))
                {
                    printf("Missing value for --fx-profile\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.profilePath = profilePath.c_str();
            }
            else if (arg == "--fx-background-preset")
            {
                if (!ConsumeValueArg(argc, argv, &i, &backgroundPreset))
                {
                    printf("Missing value for --fx-background-preset\n");
                    PrintUsage(argv[0]);
                    return 2;
                }
                config.backgroundPreset = backgroundPreset.c_str();
            }
            else if (arg == "--fx-opaque-background")
            {
                config.opaqueBackgroundOutput = 1;
            }
            else if (arg == "--fx-transparent-background")
            {
                config.opaqueBackgroundOutput = 0;
            }
            else if (arg == "--fx-update")
            {
                config.updateBaselines = 1;
            }
            else if (arg == "--fx-no-update")
            {
                config.updateBaselines = 0;
            }
            else if (arg == "--fx-require-pictures")
            {
                config.requirePictureAssets = 1;
            }
            else if (arg == "--fx-allow-missing-pictures")
            {
                config.requirePictureAssets = 0;
            }
            else if (arg == "--fx-review-export")
            {
                config.exportReviewArtifacts = 1;
            }
            else if (arg == "--fx-no-review-export")
            {
                config.exportReviewArtifacts = 0;
            }
            else if (arg == "--fx-review-exposure")
            {
                std::string exposureValue;
                if (!ConsumeValueArg(argc, argv, &i, &exposureValue))
                {
                    printf("Missing value for --fx-review-exposure\n");
                    PrintUsage(argv[0]);
                    return 2;
                }

                try
                {
                    config.reviewExposurePercent = std::stoi(exposureValue);
                }
                catch (const std::exception &)
                {
                    printf("Invalid --fx-review-exposure value: %s\n", exposureValue.c_str());
                    PrintUsage(argv[0]);
                    return 2;
                }
            }
            else
            {
                printf("Unknown argument: %s\n", arg.c_str());
                PrintUsage(argv[0]);
                return 2;
            }
        }

        if (runRuntimeContracts)
        {
            return fxsnap_RunRuntimeCompatibilityContracts();
        }

        if (runCursorSnapshots)
        {
            // Cursor snapshot update recipes commonly flow through ctest env
            // injection; honor it when explicit --fx-update was not provided.
            if (config.updateBaselines == 0 && GetTruthyFlagFromEnvironment("OBERIN_UPDATE_EFFECT_BASELINES"))
            {
                config.updateBaselines = 1;
            }

            if (runtimeDataRoot.empty() || baselineRoot.empty() || artifactRoot.empty() || profilePath.empty())
            {
                printf("Missing required harness paths for cursor snapshots.\n");
                printf("Required: --fx-runtime-data-root, --fx-baseline-root, --fx-artifact-root, --fx-profile\n");
                PrintUsage(argv[0]);
                return 2;
            }

            return fxsnap_RunCursorSnapshotModeWithConfig(&config);
        }

        if (runtimeDataRoot.empty() || baselineRoot.empty() || artifactRoot.empty() || profilePath.empty())
        {
            printf("Missing required harness paths.\n");
            printf("Required: --fx-runtime-data-root, --fx-baseline-root, --fx-artifact-root, --fx-profile\n");
            PrintUsage(argv[0]);
            return 2;
        }

        return fxsnap_RunClientRuntimeSnapshotModeWithConfig(&config);
    }
    catch (const std::exception &e)
    {
        printf("Unhandled exception in FX runtime harness: %s\n", e.what());
        return 1;
    }
    catch (...)
    {
        printf("Unknown exception in FX runtime harness\n");
        return 1;
    }
}
