#include "RuntimePaths.h"

#include <SDL3/SDL.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <direct.h>
#ifndef S_ISDIR
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)
#endif
#ifndef S_ISREG
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#endif
#else
#include <unistd.h>
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

typedef enum rp_scope_t
{
    kRpScopeShared = 0,
    kRpScopeClient,
    kRpScopeServer
} rp_scope_t;

typedef struct rp_rule_t
{
    const char* legacyPath;
    const char* redirectPath;
    bool prefixMatch;
    rp_scope_t scope;
    bool seedFromLegacyOnWrite;
} rp_rule_t;

typedef struct rp_open_resolution_t
{
    bool redirected;
    bool legacyFallback;
    bool writeMode;
    bool seedFromLegacyOnWrite;
    char legacyPath[PATH_MAX];
    char resolvedPath[PATH_MAX];
} rp_open_resolution_t;

typedef struct rp_startup_migration_stats_t
{
    int scannedRules;
    int copiedFiles;
    int createdDirectories;
    int skippedExistingFiles;
    int missingSources;
    int errors;
} rp_startup_migration_stats_t;

// Keep writable paths and migration behavior in sync with the runtime path tests.
static const rp_rule_t kRpRules[] = {
    {"Oberin Logs/", "Oberin Logs/", true, kRpScopeShared, false},
    {"Healthbar Settings.txt", "Healthbar Settings.txt", false, kRpScopeShared, true},

    {"Oberin Cache/", "Oberin Cache/", true, kRpScopeClient, false},
    {"CC Status", "CC Status", false, kRpScopeServer, false},

    {"Accounts/", "Accounts/", true, kRpScopeServer, true},
    {"Accounts Check/", "Accounts Check/", true, kRpScopeServer, true},
    {"Oberin Signs/", "Oberin Signs/", true, kRpScopeServer, true},
    {"Oberin Halls/", "Oberin Halls/", true, kRpScopeServer, true},
    {"Oberin Containers/", "Oberin Containers/", true, kRpScopeServer, false},
    {"AKA Mac/", "AKA Mac/", true, kRpScopeServer, false},
    {"AKA IP/", "AKA IP/", true, kRpScopeServer, false},
    {"CC Logs/", "CC Logs/", true, kRpScopeServer, false},
    {"GM Logs/", "GM Logs/", true, kRpScopeServer, false},
    {"Activity Logs/", "Activity Logs/", true, kRpScopeServer, false},
    {"Conversation Logs/", "Conversation Logs/", true, kRpScopeServer, false},
    {"Connection Log", "Connection Log", false, kRpScopeServer, false},
    {"IP Log", "IP Log", false, kRpScopeServer, false},
    {"ban", "ban", false, kRpScopeServer, true},
    {"Server Flash Bug", "Server Flash Bug", false, kRpScopeServer, false},
    {"Oberin World", "Oberin World", false, kRpScopeServer, true},
    {"Oberin World 2", "Oberin World 2", false, kRpScopeServer, true},
    {"Server Settings", "Server Settings", false, kRpScopeServer, true},
    {"Item Settings", "Item Settings", false, kRpScopeServer, true},
    {"Weapon Settings", "Weapon Settings", false, kRpScopeServer, true},
    {"NPC Settings", "NPC Settings", false, kRpScopeServer, true},
    {"Custom Trade Settings", "Custom Trade Settings", false, kRpScopeServer, true},
    {"Chests Settings", "Chests Settings", false, kRpScopeServer, true},
    {"Creature Settings/", "Creature Settings/", true, kRpScopeServer, true},
    {"Lighting Areas", "Lighting Areas", false, kRpScopeServer, true},
    {"Login Message", "Login Message", false, kRpScopeServer, true},
};

static bool rp_ShouldLogPathResolution(void);
static bool rp_BuildRedirectedPath(const rp_rule_t* rule,
                                   const char* suffix,
                                   char* redirectedPath,
                                   size_t redirectedPathSize);

static const char* rp_GetLegacyAppPathPrefix(void)
{
#ifdef RELEASE
#ifdef _SERVER
    return "/Applications/Oberin Server/";
#else
    return "/Applications/Oberin Client/";
#endif
#else
    return "";
#endif
}

static bool rp_IsTruthyString(const char* value)
{
    if (value == NULL || value[0] == '\0')
    {
        return false;
    }

    return strcmp(value, "0") != 0 &&
           strcmp(value, "false") != 0 &&
           strcmp(value, "FALSE") != 0;
}

static bool rp_HasWindowsDrivePrefix(const char* path)
{
    return path != NULL &&
           isalpha((unsigned char) path[0]) &&
           path[1] == ':';
}

static bool rp_PathIsAbsolute(const char* path)
{
    if (path == NULL || path[0] == '\0')
    {
        return false;
    }

    return path[0] == '/' ||
           path[0] == '\\' ||
           rp_HasWindowsDrivePrefix(path);
}

static bool rp_PathExists(const char* path)
{
    struct stat st;
    return path != NULL &&
           path[0] != '\0' &&
           stat(path, &st) == 0;
}

static bool rp_StatPath(const char* path, struct stat* outStat)
{
    return path != NULL &&
           path[0] != '\0' &&
           outStat != NULL &&
           stat(path, outStat) == 0;
}

static bool rp_PathIsDirectory(const char* path)
{
    struct stat st;
    return rp_StatPath(path, &st) && S_ISDIR(st.st_mode);
}

static bool rp_IsServerRole(void)
{
#ifdef _SERVER
    bool serverRole = true;
#else
    bool serverRole = false;
#endif

    const char* forcedRole = getenv("OBERIN_RUNTIME_FORCE_ROLE");
    if (forcedRole == NULL || forcedRole[0] == '\0')
    {
        return serverRole;
    }

    if (strcmp(forcedRole, "server") == 0)
    {
        return true;
    }

    if (strcmp(forcedRole, "client") == 0)
    {
        return false;
    }

    return serverRole;
}

static rp_scope_t rp_GetProcessWritableScope(void)
{
    return rp_IsServerRole() ? kRpScopeServer : kRpScopeClient;
}

static bool rp_IsRuleApplicableToProcess(const rp_rule_t* rule)
{
    const rp_scope_t processScope = rp_GetProcessWritableScope();
    if (rule->scope == kRpScopeShared)
    {
        return true;
    }

    return rule->scope == processScope;
}

static void rp_NormalizeSlashes(char* path)
{
    if (path == NULL)
    {
        return;
    }

    for (size_t i = 0; path[i] != '\0'; ++i)
    {
        if (path[i] == '\\')
        {
            path[i] = '/';
        }
    }
}

static void rp_TrimTrailingSlash(char* path)
{
    size_t len;

    if (path == NULL || path[0] == '\0')
    {
        return;
    }

    len = strlen(path);
    while (len > 1 && path[len - 1] == '/')
    {
        // Preserve drive roots like C:/.
        if (len == 3 && rp_HasWindowsDrivePrefix(path))
        {
            break;
        }
        path[len - 1] = '\0';
        --len;
    }
}

static bool rp_CopyString(char* destination, size_t destinationSize, const char* source)
{
    if (destination == NULL || destinationSize == 0 || source == NULL)
    {
        return false;
    }

    if (snprintf(destination, destinationSize, "%s", source) >= (int) destinationSize)
    {
        return false;
    }

    return true;
}

static bool rp_IsRunningFromAppBundleInternal(void)
{
#if defined(__APPLE__)
    const char* forcedBundleMode = getenv("OBERIN_RUNTIME_FORCE_APP_BUNDLE_MODE");
    if (forcedBundleMode != NULL && forcedBundleMode[0] != '\0')
    {
        return rp_IsTruthyString(forcedBundleMode);
    }

    {
        bool runningFromBundle = false;
        char normalizedBasePath[PATH_MAX];
        const char* basePath = SDL_GetBasePath();
        if (basePath == NULL || basePath[0] == '\0')
        {
            return false;
        }

        if (rp_CopyString(normalizedBasePath, sizeof(normalizedBasePath), basePath))
        {
            rp_NormalizeSlashes(normalizedBasePath);
            runningFromBundle = strstr(normalizedBasePath, ".app/Contents/") != NULL;
        }

        return runningFromBundle;
    }
#else
    return false;
#endif
}

int rp_IsRunningFromAppBundle(void)
{
    return rp_IsRunningFromAppBundleInternal() ? 1 : 0;
}

static bool rp_JoinPath(char* outPath, size_t outPathSize, const char* left, const char* right)
{
    if (outPath == NULL || outPathSize == 0 || left == NULL || right == NULL)
    {
        return false;
    }

    if (left[0] == '\0')
    {
        return rp_CopyString(outPath, outPathSize, right);
    }

    if (right[0] == '\0')
    {
        return rp_CopyString(outPath, outPathSize, left);
    }

    if (left[strlen(left) - 1] == '/')
    {
        return snprintf(outPath, outPathSize, "%s%s", left, right) < (int) outPathSize;
    }

    return snprintf(outPath, outPathSize, "%s/%s", left, right) < (int) outPathSize;
}

static bool rp_GetWritableRoot(rp_scope_t scope, char* outRoot, size_t outRootSize, bool allowCurrentDirectoryFallback)
{
    const char* override = NULL;

    if (scope == kRpScopeShared)
    {
        scope = rp_GetProcessWritableScope();
    }

    if (scope == kRpScopeServer)
    {
        override = getenv("OBERIN_RUNTIME_SERVER_ROOT");
    }
    else
    {
        override = getenv("OBERIN_RUNTIME_CLIENT_ROOT");
    }

    if (override != NULL && override[0] != '\0')
    {
        if (!rp_CopyString(outRoot, outRootSize, override))
        {
            return false;
        }
        rp_NormalizeSlashes(outRoot);
        rp_TrimTrailingSlash(outRoot);
        return true;
    }

    {
        char* prefPath = SDL_GetPrefPath("Oberin", scope == kRpScopeServer ? "Server" : "Client");
        if (prefPath == NULL || prefPath[0] == '\0')
        {
            if (!allowCurrentDirectoryFallback)
            {
                SDL_free(prefPath);
                return false;
            }
            if (!rp_CopyString(outRoot, outRootSize, "."))
            {
                if (prefPath != NULL)
                {
                    SDL_free(prefPath);
                }
                return false;
            }
            if (prefPath != NULL)
            {
                SDL_free(prefPath);
            }
            return true;
        }

        if (!rp_CopyString(outRoot, outRootSize, prefPath))
        {
            SDL_free(prefPath);
            return false;
        }
        SDL_free(prefPath);
        rp_NormalizeSlashes(outRoot);
        rp_TrimTrailingSlash(outRoot);
        return true;
    }
}

static bool rp_EnsureDirectoryExists(const char* path)
{
#if defined(_WIN32)
    int rc = _mkdir(path);
#else
    int rc = mkdir(path, 0755);
#endif
    return rc == 0 || (errno == EEXIST && rp_PathIsDirectory(path));
}

static bool rp_EnsureDirectoryTree(const char* directoryPath)
{
    char scratch[PATH_MAX];
    size_t startIndex = 0;
    size_t len = 0;

    if (directoryPath == NULL || directoryPath[0] == '\0')
    {
        return false;
    }

    if (!rp_CopyString(scratch, sizeof(scratch), directoryPath))
    {
        return false;
    }

    rp_NormalizeSlashes(scratch);
    rp_TrimTrailingSlash(scratch);
    len = strlen(scratch);

    if (len == 0)
    {
        return false;
    }

    if (scratch[0] == '/')
    {
        startIndex = 1;
    }
    else if (rp_HasWindowsDrivePrefix(scratch) && scratch[2] == '/')
    {
        startIndex = 3;
    }

    for (size_t i = startIndex; i < len; ++i)
    {
        if (scratch[i] != '/')
        {
            continue;
        }

        scratch[i] = '\0';
        if (scratch[0] != '\0' && !rp_PathIsDirectory(scratch) && !rp_EnsureDirectoryExists(scratch))
        {
            return false;
        }
        scratch[i] = '/';
    }

    if (!rp_PathIsDirectory(scratch) && !rp_EnsureDirectoryExists(scratch))
    {
        return false;
    }

    return true;
}

int rp_GetPreferencesDirectory(char* directory, size_t directorySize)
{
    if (!rp_GetWritableRoot(rp_GetProcessWritableScope(), directory, directorySize, false))
    {
        return 0;
    }

    // Direct native launches must not turn a malformed override into prefs in
    // the current working directory. Slashes were normalized by the resolver.
#if defined(_WIN32)
    const bool absolute = (directory[0] == '/' && directory[1] == '/')
        || (rp_HasWindowsDrivePrefix(directory) && directory[2] == '/');
#else
    const bool absolute = directory[0] == '/';
#endif
    return absolute && rp_EnsureDirectoryTree(directory);
}

static bool rp_EnsureParentDirectory(const char* filePath)
{
    char scratch[PATH_MAX];
    char* lastSlash = NULL;

    if (filePath == NULL || filePath[0] == '\0')
    {
        return false;
    }

    if (!rp_CopyString(scratch, sizeof(scratch), filePath))
    {
        return false;
    }

    rp_NormalizeSlashes(scratch);
    lastSlash = strrchr(scratch, '/');
    if (lastSlash == NULL)
    {
        return true;
    }

    if (lastSlash == scratch)
    {
        return true;
    }

    *lastSlash = '\0';
    return rp_EnsureDirectoryTree(scratch);
}

static bool rp_GetServerSeedRoot(char* outRoot, size_t outRootSize)
{
    const char* override = getenv("OBERIN_RUNTIME_SERVER_SEED_ROOT");
    if (override != NULL && override[0] != '\0')
    {
        if (!rp_CopyString(outRoot, outRootSize, override))
        {
            return false;
        }

        rp_NormalizeSlashes(outRoot);
        rp_TrimTrailingSlash(outRoot);
        return true;
    }

#if defined(__APPLE__)
    if (!rp_IsRunningFromAppBundleInternal())
    {
        return false;
    }
#endif

    {
        const char* basePath = SDL_GetBasePath();
        if (basePath == NULL || basePath[0] == '\0')
        {
            return false;
        }

        // SDL3 returns bundle Resources on macOS and the executable directory
        // on Linux/Windows. All native packages place immutable seeds there.
        if (!rp_CopyString(outRoot, outRootSize, basePath))
        {
            return false;
        }

        rp_NormalizeSlashes(outRoot);
        rp_TrimTrailingSlash(outRoot);
        return true;
    }
}

static bool rp_CopyFileBinary(const char* sourcePath, const char* destinationPath)
{
    FILE* sourceFile = NULL;
    FILE* destinationFile = NULL;
    char buffer[4096];
    size_t readCount = 0;
    bool success = false;

    if (!rp_EnsureParentDirectory(destinationPath))
    {
        return false;
    }

    sourceFile = fopen(sourcePath, "rb");
    if (sourceFile == NULL)
    {
        return false;
    }

    // Never truncate a live file, including one created after the caller checked.
    destinationFile = fopen(destinationPath, "wbx");
    if (destinationFile == NULL)
    {
        fclose(sourceFile);
        return false;
    }

    while ((readCount = fread(buffer, 1, sizeof(buffer), sourceFile)) > 0)
    {
        if (fwrite(buffer, 1, readCount, destinationFile) != readCount)
        {
            goto cleanup;
        }
    }

    if (ferror(sourceFile) != 0 || ferror(destinationFile) != 0)
    {
        goto cleanup;
    }

    success = true;

cleanup:
    if (fclose(sourceFile) != 0)
    {
        success = false;
    }
    // Buffered writes can fail only at close (for example, on a full disk).
    if (fclose(destinationFile) != 0)
    {
        success = false;
    }
    if (!success && remove(destinationPath) != 0)
    {
        fprintf(stderr,
                "[OBERIN PATH] Failed to remove incomplete seed copy \"%s\"; repair it before restarting.\n",
                destinationPath);
    }
    return success;
}

static bool rp_CopyDirectoryMissingFiles(const char* sourceDirectory,
                                         const char* destinationDirectory,
                                         rp_startup_migration_stats_t* stats);

typedef struct rp_copy_directory_context_t
{
    const char* sourceDirectory;
    const char* destinationDirectory;
    rp_startup_migration_stats_t* stats;
} rp_copy_directory_context_t;

static SDL_EnumerationResult SDLCALL rp_CopyDirectoryEntry(void* userdata,
                                                           const char* dirname,
                                                           const char* filename)
{
    const rp_copy_directory_context_t* context = (const rp_copy_directory_context_t*) userdata;
    rp_startup_migration_stats_t* stats = context->stats;
    struct stat sourceStat;
    struct stat destinationStat;
    char sourceChild[PATH_MAX];
    char destinationChild[PATH_MAX];
    (void) dirname;

    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0)
    {
        return SDL_ENUM_CONTINUE;
    }

    if (!rp_JoinPath(sourceChild, sizeof(sourceChild), context->sourceDirectory, filename) ||
        !rp_JoinPath(destinationChild, sizeof(destinationChild), context->destinationDirectory, filename) ||
        !rp_StatPath(sourceChild, &sourceStat))
    {
        return SDL_ENUM_FAILURE;
    }

    if (S_ISDIR(sourceStat.st_mode))
    {
        const bool destinationAlreadyExists = rp_PathIsDirectory(destinationChild);
        if (!rp_CopyDirectoryMissingFiles(sourceChild, destinationChild, stats))
        {
            return SDL_ENUM_FAILURE;
        }
        if (!destinationAlreadyExists && stats != NULL)
        {
            stats->createdDirectories++;
        }
        return SDL_ENUM_CONTINUE;
    }

    if (!S_ISREG(sourceStat.st_mode))
    {
        // A special file cannot be a complete, portable seed payload.
        return SDL_ENUM_FAILURE;
    }

    if (rp_StatPath(destinationChild, &destinationStat))
    {
        if (!S_ISREG(destinationStat.st_mode))
        {
            return SDL_ENUM_FAILURE;
        }
        if (stats != NULL)
        {
            stats->skippedExistingFiles++;
        }
        return SDL_ENUM_CONTINUE;
    }

    if (!rp_CopyFileBinary(sourceChild, destinationChild))
    {
        return SDL_ENUM_FAILURE;
    }
    if (stats != NULL)
    {
        stats->copiedFiles++;
    }
    return SDL_ENUM_CONTINUE;
}

static bool rp_CopyDirectoryMissingFiles(const char* sourceDirectory,
                                         const char* destinationDirectory,
                                         rp_startup_migration_stats_t* stats)
{
    rp_copy_directory_context_t context = {sourceDirectory, destinationDirectory, stats};
    const int priorErrors = stats != NULL ? stats->errors : 0;

    // SDL enumerates on every native platform, including Windows. Share the
    // copy rules so halls, containers and resource-fork sidecars stay intact.
    if (!rp_EnsureDirectoryTree(destinationDirectory) ||
        !SDL_EnumerateDirectory(sourceDirectory, rp_CopyDirectoryEntry, &context))
    {
        if (stats != NULL && stats->errors == priorErrors)
        {
            stats->errors++;
            fprintf(stderr,
                    "[OBERIN PATH] Failed to seed directory \"%s\" -> \"%s\".\n",
                    sourceDirectory, destinationDirectory);
        }
        return false;
    }
    return true;
}

static bool rp_MigrateRuleToWritableRoot(const rp_rule_t* rule,
                                         const char* seedRoot,
                                         rp_startup_migration_stats_t* stats)
{
    char sourcePath[PATH_MAX];
    char destinationPath[PATH_MAX];
    struct stat pathStat;

    if (rule == NULL || seedRoot == NULL || seedRoot[0] == '\0')
    {
        return false;
    }

    if (!rp_JoinPath(sourcePath, sizeof(sourcePath), seedRoot, rule->legacyPath) ||
        !rp_BuildRedirectedPath(rule, "", destinationPath, sizeof(destinationPath)))
    {
        if (stats != NULL)
        {
            stats->errors++;
        }
        return false;
    }

    if (stats != NULL)
    {
        stats->scannedRules++;
    }

    if (rule->prefixMatch)
    {
        // Rule prefixes end in '/', but stat must also detect a conflicting file.
        rp_TrimTrailingSlash(sourcePath);
        rp_TrimTrailingSlash(destinationPath);
        const bool destinationExists = rp_PathIsDirectory(destinationPath);
        if (!destinationExists)
        {
            if (!rp_EnsureDirectoryTree(destinationPath))
            {
                if (stats != NULL)
                {
                    stats->errors++;
                }
                return false;
            }
            if (stats != NULL)
            {
                stats->createdDirectories++;
            }
        }

        if (!rp_StatPath(sourcePath, &pathStat))
        {
            if (errno != ENOENT)
            {
                if (stats != NULL)
                {
                    stats->errors++;
                }
                return false;
            }
            if (stats != NULL)
            {
                stats->missingSources++;
            }
            return true;
        }
        if (!S_ISDIR(pathStat.st_mode))
        {
            if (stats != NULL)
            {
                stats->errors++;
            }
            return false;
        }

        return rp_CopyDirectoryMissingFiles(sourcePath, destinationPath, stats);
    }

    if (!rp_EnsureParentDirectory(destinationPath))
    {
        if (stats != NULL)
        {
            stats->errors++;
        }
        return false;
    }

    if (rp_StatPath(destinationPath, &pathStat))
    {
        if (!S_ISREG(pathStat.st_mode))
        {
            if (stats != NULL)
            {
                stats->errors++;
            }
            return false;
        }
        if (stats != NULL)
        {
            stats->skippedExistingFiles++;
        }
        return true;
    }

    if (!rp_StatPath(sourcePath, &pathStat))
    {
        if (errno != ENOENT)
        {
            if (stats != NULL)
            {
                stats->errors++;
            }
            return false;
        }
        if (stats != NULL)
        {
            stats->missingSources++;
        }
        return true;
    }

    if (!S_ISREG(pathStat.st_mode) || !rp_CopyFileBinary(sourcePath, destinationPath))
    {
        if (stats != NULL)
        {
            stats->errors++;
        }
        return false;
    }

    if (stats != NULL)
    {
        stats->copiedFiles++;
    }

    return true;
}

static void rp_LogStartupMigrationSummary(const char* seedRoot,
                                          const char* writableRoot,
                                          const rp_startup_migration_stats_t* stats)
{
    if (stats == NULL)
    {
        return;
    }

    if (!rp_ShouldLogPathResolution() &&
        stats->copiedFiles == 0 &&
        stats->createdDirectories == 0 &&
        stats->errors == 0)
    {
        return;
    }

    fprintf(stderr,
            "[OBERIN PATH] server-startup-migration seed=\"%s\" writable=\"%s\" scanned=%d copied=%d createdDirs=%d skippedExisting=%d missingSource=%d errors=%d\n",
            seedRoot != NULL ? seedRoot : "",
            writableRoot != NULL ? writableRoot : "",
            stats->scannedRules,
            stats->copiedFiles,
            stats->createdDirectories,
            stats->skippedExistingFiles,
            stats->missingSources,
            stats->errors);
}

// SDL_GetPrefPath and the server UI can create preferences before the first world.
// A populated world without CC Status is an operator's /ccoff setting.
static SDL_EnumerationResult SDLCALL rp_CheckForWorldData(void* userdata,
                                                         const char* dirname,
                                                         const char* filename)
{
    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0)
        return SDL_ENUM_CONTINUE;
    if (strcmp(filename, ".DS_Store") == 0 || strcmp(filename, "desktop.ini") == 0 ||
        strcmp(filename, "Thumbs.db") == 0 || strcmp(filename, ".directory") == 0 ||
        strcmp(filename, "Server Recently Online.bin") == 0 || strcmp(filename, "Oberin Prefs (cb)") == 0)
    {
        char path[PATH_MAX];
        struct stat info;
        if (!rp_JoinPath(path, sizeof(path), dirname, filename) || !rp_StatPath(path, &info))
            return SDL_ENUM_FAILURE;
        if (S_ISREG(info.st_mode))
            return SDL_ENUM_CONTINUE;
    }
    *(bool*) userdata = true;
    return SDL_ENUM_SUCCESS;
}

static bool rp_InitializeCharacterCreation(const char* writableRoot)
{
    bool populated = false;
    char marker[PATH_MAX];
    if (!SDL_EnumerateDirectory(writableRoot, rp_CheckForWorldData, &populated))
        return false;
    if (populated)
        return true;

    if (!rp_JoinPath(marker, sizeof(marker), writableRoot, "CC Status"))
        return false;
    FILE* stream = fopen(marker, "wbx");
    if (stream == NULL)
        return false;
    const bool written = fputs("On\n", stream) != EOF;
    if (fclose(stream) != 0 || !written)
    {
        (void) remove(marker);
        return false;
    }
    return true;
}

int rp_RunServerStartupMigration(void)
{
    char writableRoot[PATH_MAX];
    char seedRoot[PATH_MAX];
    rp_startup_migration_stats_t stats;

    if (!rp_IsServerRole())
    {
        return 1;
    }

    if (!rp_GetWritableRoot(kRpScopeServer, writableRoot, sizeof(writableRoot), true))
    {
        errno = EIO;
        return 0;
    }

    if (!rp_EnsureDirectoryTree(writableRoot))
    {
        errno = EIO;
        return 0;
    }

    if (!rp_GetServerSeedRoot(seedRoot, sizeof(seedRoot)))
    {
        return 1;
    }

    memset(&stats, 0, sizeof(stats));
    if (!rp_PathIsDirectory(seedRoot))
    {
        stats.errors++;
        rp_LogStartupMigrationSummary(seedRoot, writableRoot, &stats);
        errno = EIO;
        return 0;
    }
    if (!rp_InitializeCharacterCreation(writableRoot))
    {
        fprintf(stderr, "[OBERIN PATH] Cannot initialize character creation in the world directory.\n");
        errno = EIO;
        return 0;
    }
    for (size_t i = 0; i < sizeof(kRpRules) / sizeof(kRpRules[0]); ++i)
    {
        // Never restore a removed marker from the installation directory.
        if (!rp_IsRuleApplicableToProcess(&kRpRules[i]) ||
            strcmp(kRpRules[i].legacyPath, "CC Status") == 0)
        {
            continue;
        }

        if (!rp_MigrateRuleToWritableRoot(&kRpRules[i], seedRoot, &stats))
        {
            fprintf(stderr, "[OBERIN PATH] Failed startup migration for \"%s\".\n", kRpRules[i].legacyPath);
            rp_LogStartupMigrationSummary(seedRoot, writableRoot, &stats);
            errno = EIO;
            return 0;
        }
    }

    rp_LogStartupMigrationSummary(seedRoot, writableRoot, &stats);
    return 1;
}

static bool rp_IsWriteMode(const char* mode)
{
    return mode != NULL &&
           (strchr(mode, 'w') != NULL ||
            strchr(mode, 'a') != NULL ||
            strchr(mode, '+') != NULL);
}

static bool rp_ModePreservesExistingContent(const char* mode)
{
    if (mode == NULL || mode[0] == '\0')
    {
        return false;
    }

    return strchr(mode, 'a') != NULL || mode[0] == 'r';
}

static bool rp_ShouldLogPathResolution(void)
{
    return rp_IsTruthyString(getenv("OBERIN_RUNTIME_PATH_DEBUG"));
}

static void rp_LogPathResolution(const char* operation,
                                 const char* callsite,
                                 const char* requestedPath,
                                 const char* resolvedPath,
                                 bool redirected,
                                 bool legacyFallback)
{
    if (!rp_ShouldLogPathResolution())
    {
        return;
    }

    fprintf(stderr,
            "[OBERIN PATH] op=%s callsite=%s redirected=%d fallback=%d requested=\"%s\" resolved=\"%s\"\n",
            operation != NULL ? operation : "[unknown]",
            callsite != NULL ? callsite : "[unknown]",
            redirected ? 1 : 0,
            legacyFallback ? 1 : 0,
            requestedPath != NULL ? requestedPath : "",
            resolvedPath != NULL ? resolvedPath : "");
}

static bool rp_MakeAbsolutePath(const char* path, char* absolutePath, size_t absolutePathSize)
{
    char currentDir[PATH_MAX];

    if (path == NULL || absolutePath == NULL || absolutePathSize == 0)
    {
        return false;
    }

    if (rp_PathIsAbsolute(path))
    {
        return rp_CopyString(absolutePath, absolutePathSize, path);
    }

#if defined(_WIN32)
    if (_getcwd(currentDir, sizeof(currentDir)) == NULL)
#else
    if (getcwd(currentDir, sizeof(currentDir)) == NULL)
#endif
    {
        return rp_CopyString(absolutePath, absolutePathSize, path);
    }

    rp_NormalizeSlashes(currentDir);
    return rp_JoinPath(absolutePath, absolutePathSize, currentDir, path);
}

static bool rp_IsBundlePath(const char* path)
{
    char absolutePath[PATH_MAX];

    if (!rp_MakeAbsolutePath(path, absolutePath, sizeof(absolutePath)))
    {
        return false;
    }

    return strstr(absolutePath, ".app/Contents/") != NULL;
}

static void rp_ReportBundleWriteViolation(const char* operation, const char* callsite, const char* path)
{
#if defined(__APPLE__)
    fprintf(stderr, "\n");
    fprintf(stderr, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    fprintf(stderr, "!!! OBERIN BUNDLE WRITE VIOLATION: CREATE/DELETE/EDIT INSIDE .app BUNDLE !!!\n");
    fprintf(stderr, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    fprintf(stderr, "Operation: %s\n", operation != NULL ? operation : "[unknown]");
    fprintf(stderr, "Callsite : %s\n", callsite != NULL ? callsite : "[unknown]");
    fprintf(stderr, "Path     : %s\n", path != NULL ? path : "");
    fprintf(stderr, "BundleMode: %s\n", rp_IsRunningFromAppBundleInternal() ? "RUNNING_FROM_APP_BUNDLE" : "NOT_RUNNING_FROM_APP_BUNDLE");
    fprintf(stderr, "This operation is forbidden. App bundle content must be treated as read-only.\n");
    fprintf(stderr, "Redirect mutable data to writable runtime roots (Application Support / pref path).\n");
    fprintf(stderr, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    fprintf(stderr, "\n");
    fflush(stderr);
#else
    (void) operation;
    (void) callsite;
    (void) path;
#endif
}

static bool rp_WriteGuardBlocksPath(const char* path, const char* callsite, const char* operation)
{
#if defined(__APPLE__)
    bool allowOverride = false;

    if (!rp_IsBundlePath(path))
    {
        return false;
    }

#if !defined(NDEBUG)
    allowOverride = rp_IsTruthyString(getenv("OBERIN_ALLOW_BUNDLE_WRITES"));
#endif

    if (allowOverride)
    {
        fprintf(stderr,
                "[OBERIN PATH GUARD] WARNING: allowing bundle write due to OBERIN_ALLOW_BUNDLE_WRITES at %s path=\"%s\"\n",
                callsite != NULL ? callsite : "[unknown]",
                path != NULL ? path : "");
        return false;
    }

    rp_ReportBundleWriteViolation(operation, callsite, path);
    errno = EACCES;
    return true;
#else
    (void) path;
    (void) callsite;
    (void) operation;
    return false;
#endif
}

static bool rp_NormalizeRequestedPath(const char* requestedPath,
                                      char* normalizedPath,
                                      size_t normalizedPathSize,
                                      char* matchKey,
                                      size_t matchKeySize)
{
    bool hasDrivePrefix;
    bool hasSlash;
    bool hasColon;
    bool classicColonPath;
    size_t readIndex = 0;
    size_t writeIndex = 0;
    const char* appPathPrefix;
    char appPathNormalized[PATH_MAX];
    const char* keySource = NULL;

    if (requestedPath == NULL ||
        normalizedPath == NULL ||
        matchKey == NULL ||
        normalizedPathSize == 0 ||
        matchKeySize == 0)
    {
        return false;
    }

    hasDrivePrefix = rp_HasWindowsDrivePrefix(requestedPath);
    hasSlash = strchr(requestedPath, '/') != NULL || strchr(requestedPath, '\\') != NULL;
    hasColon = strchr(requestedPath, ':') != NULL;
    classicColonPath = (requestedPath[0] == ':') || (hasColon && !hasDrivePrefix && !hasSlash);

    for (readIndex = 0; requestedPath[readIndex] != '\0'; ++readIndex)
    {
        char c = requestedPath[readIndex];
        if (classicColonPath && c == ':')
        {
            c = '/';
        }
        else if (c == '\\')
        {
            c = '/';
        }

        if (writeIndex + 1 >= normalizedPathSize)
        {
            return false;
        }
        normalizedPath[writeIndex++] = c;
    }
    normalizedPath[writeIndex] = '\0';

    while (normalizedPath[0] == '.' && normalizedPath[1] == '/')
    {
        memmove(normalizedPath, normalizedPath + 2, strlen(normalizedPath + 2) + 1);
    }

    if (classicColonPath)
    {
        while (normalizedPath[0] == '/')
        {
            memmove(normalizedPath, normalizedPath + 1, strlen(normalizedPath + 1) + 1);
        }
    }

    appPathPrefix = rp_GetLegacyAppPathPrefix();
    if (appPathPrefix[0] != '\0')
    {
        if (!rp_CopyString(appPathNormalized, sizeof(appPathNormalized), appPathPrefix))
        {
            return false;
        }
        rp_NormalizeSlashes(appPathNormalized);
        if (strncmp(normalizedPath, appPathNormalized, strlen(appPathNormalized)) == 0)
        {
            keySource = normalizedPath + strlen(appPathNormalized);
        }
    }

    if (keySource == NULL && !rp_PathIsAbsolute(normalizedPath))
    {
        keySource = normalizedPath;
    }

    if (keySource == NULL)
    {
        matchKey[0] = '\0';
        return true;
    }

    while (keySource[0] == '/')
    {
        ++keySource;
    }

    while (keySource[0] == '.' && keySource[1] == '/')
    {
        keySource += 2;
    }

    if (!rp_CopyString(matchKey, matchKeySize, keySource))
    {
        return false;
    }

    return true;
}

static const rp_rule_t* rp_FindMatchingRule(const char* key, const char** suffixOut)
{
    const rp_rule_t* rule = NULL;
    size_t keyLength = 0;

    if (suffixOut != NULL)
    {
        *suffixOut = NULL;
    }

    if (key == NULL || key[0] == '\0')
    {
        return NULL;
    }

    keyLength = strlen(key);
    for (size_t i = 0; i < sizeof(kRpRules) / sizeof(kRpRules[0]); ++i)
    {
        size_t ruleLength = strlen(kRpRules[i].legacyPath);
        if (!rp_IsRuleApplicableToProcess(&kRpRules[i]))
        {
            continue;
        }

        if (kRpRules[i].prefixMatch)
        {
            if (keyLength >= ruleLength &&
                strncmp(key, kRpRules[i].legacyPath, ruleLength) == 0)
            {
                rule = &kRpRules[i];
                if (suffixOut != NULL)
                {
                    *suffixOut = key + ruleLength;
                }
                break;
            }
        }
        else
        {
            if (strcmp(key, kRpRules[i].legacyPath) == 0)
            {
                rule = &kRpRules[i];
                if (suffixOut != NULL)
                {
                    *suffixOut = "";
                }
                break;
            }
        }
    }

    return rule;
}

static bool rp_BuildRedirectedPath(const rp_rule_t* rule,
                                   const char* suffix,
                                   char* redirectedPath,
                                   size_t redirectedPathSize)
{
    char writableRoot[PATH_MAX];
    char redirectedRelativePath[PATH_MAX];
    rp_scope_t effectiveScope = rule->scope;

    if (effectiveScope == kRpScopeShared)
    {
        effectiveScope = rp_GetProcessWritableScope();
    }

    if (!rp_GetWritableRoot(effectiveScope, writableRoot, sizeof(writableRoot), true))
    {
        return false;
    }

    if (snprintf(redirectedRelativePath,
                 sizeof(redirectedRelativePath),
                 "%s%s",
                 rule->redirectPath,
                 suffix != NULL ? suffix : "") >= (int) sizeof(redirectedRelativePath))
    {
        return false;
    }

    return rp_JoinPath(redirectedPath, redirectedPathSize, writableRoot, redirectedRelativePath);
}

static bool rp_ResolveOpenPathInternal(const char* requestedPath,
                                       const char* mode,
                                       const char* callsite,
                                       bool prepareForWrite,
                                       rp_open_resolution_t* outResolution)
{
    char normalizedPath[PATH_MAX];
    char key[PATH_MAX];
    const char* suffix = NULL;
    const rp_rule_t* rule = NULL;

    if (requestedPath == NULL ||
        mode == NULL ||
        outResolution == NULL)
    {
        errno = EINVAL;
        return false;
    }

    memset(outResolution, 0, sizeof(*outResolution));
    outResolution->writeMode = rp_IsWriteMode(mode);

    if (!rp_NormalizeRequestedPath(requestedPath,
                                   normalizedPath,
                                   sizeof(normalizedPath),
                                   key,
                                   sizeof(key)))
    {
        errno = ENAMETOOLONG;
        return false;
    }

    if (!rp_CopyString(outResolution->legacyPath, sizeof(outResolution->legacyPath), normalizedPath))
    {
        errno = ENAMETOOLONG;
        return false;
    }

    rule = rp_FindMatchingRule(key, &suffix);
    if (rule != NULL)
    {
        if (!rp_BuildRedirectedPath(rule, suffix, outResolution->resolvedPath, sizeof(outResolution->resolvedPath)))
        {
            errno = ENAMETOOLONG;
            return false;
        }
        outResolution->redirected = true;
        outResolution->seedFromLegacyOnWrite = rule->seedFromLegacyOnWrite;
    }
    else
    {
        if (!rp_CopyString(outResolution->resolvedPath, sizeof(outResolution->resolvedPath), normalizedPath))
        {
            errno = ENAMETOOLONG;
            return false;
        }
    }

    if (prepareForWrite && outResolution->writeMode)
    {
        const bool preserveExistingContent = rp_ModePreservesExistingContent(mode);

        if (!rp_EnsureParentDirectory(outResolution->resolvedPath))
        {
            errno = EIO;
            return false;
        }

        if (outResolution->redirected &&
            outResolution->seedFromLegacyOnWrite &&
            preserveExistingContent &&
            !rp_PathExists(outResolution->resolvedPath) &&
            rp_PathExists(outResolution->legacyPath))
        {
            if (!rp_CopyFileBinary(outResolution->legacyPath, outResolution->resolvedPath))
            {
                fprintf(stderr,
                        "[OBERIN PATH] Warning: failed to seed redirected file from legacy path \"%s\" -> \"%s\"\n",
                        outResolution->legacyPath,
                        outResolution->resolvedPath);
            }
        }

        if (rp_WriteGuardBlocksPath(outResolution->resolvedPath, callsite, "fopen-write"))
        {
            return false;
        }
    }

    return true;
}

int rp_ResolvePathForOpen(const char* requestedPath,
                          const char* mode,
                          char* resolvedPath,
                          size_t resolvedPathSize,
                          RuntimePathResolutionInfo* info)
{
    rp_open_resolution_t resolution;

    if (resolvedPath == NULL || resolvedPathSize == 0)
    {
        errno = EINVAL;
        return 0;
    }

    if (!rp_ResolveOpenPathInternal(requestedPath, mode, NULL, false, &resolution))
    {
        return 0;
    }

    if (!rp_CopyString(resolvedPath, resolvedPathSize, resolution.resolvedPath))
    {
        errno = ENAMETOOLONG;
        return 0;
    }

    if (info != NULL)
    {
        info->redirected = resolution.redirected ? 1 : 0;
        info->legacyFallback = resolution.legacyFallback ? 1 : 0;
    }

    return 1;
}

FILE* rp_FOpen(const char* requestedPath, const char* mode, const char* callsite)
{
    rp_open_resolution_t resolution;
    FILE* file = NULL;

    if (!rp_ResolveOpenPathInternal(requestedPath, mode, callsite, true, &resolution))
    {
        return NULL;
    }

    file = fopen(resolution.resolvedPath, mode);
    if (file == NULL)
    {
        rp_LogPathResolution("fopen-failed",
                             callsite,
                             requestedPath,
                             resolution.resolvedPath,
                             resolution.redirected,
                             resolution.legacyFallback);
        return NULL;
    }

    rp_LogPathResolution("fopen",
                         callsite,
                         requestedPath,
                         resolution.resolvedPath,
                         resolution.redirected,
                         resolution.legacyFallback);
    return file;
}

static bool rp_ResolveMutationPath(const char* requestedPath,
                                   char* resolvedPath,
                                   size_t resolvedPathSize,
                                   char* legacyPath,
                                   size_t legacyPathSize,
                                   bool* redirectedOut)
{
    char normalizedPath[PATH_MAX];
    char key[PATH_MAX];
    const char* suffix = NULL;
    const rp_rule_t* rule = NULL;

    if (requestedPath == NULL ||
        resolvedPath == NULL ||
        legacyPath == NULL ||
        redirectedOut == NULL)
    {
        errno = EINVAL;
        return false;
    }

    if (!rp_NormalizeRequestedPath(requestedPath, normalizedPath, sizeof(normalizedPath), key, sizeof(key)))
    {
        errno = ENAMETOOLONG;
        return false;
    }

    if (!rp_CopyString(legacyPath, legacyPathSize, normalizedPath))
    {
        errno = ENAMETOOLONG;
        return false;
    }

    rule = rp_FindMatchingRule(key, &suffix);
    if (rule != NULL)
    {
        if (!rp_BuildRedirectedPath(rule, suffix, resolvedPath, resolvedPathSize))
        {
            errno = ENAMETOOLONG;
            return false;
        }
        *redirectedOut = true;
    }
    else
    {
        if (!rp_CopyString(resolvedPath, resolvedPathSize, normalizedPath))
        {
            errno = ENAMETOOLONG;
            return false;
        }
        *redirectedOut = false;
    }

    return true;
}

int rp_Remove(const char* requestedPath, const char* callsite)
{
    char mappedPath[PATH_MAX];
    char legacyPath[PATH_MAX];
    const char* targetPath = NULL;
    bool redirected = false;

    if (!rp_ResolveMutationPath(requestedPath,
                                mappedPath,
                                sizeof(mappedPath),
                                legacyPath,
                                sizeof(legacyPath),
                                &redirected))
    {
        return -1;
    }

    if (redirected)
    {
        if (!rp_PathExists(mappedPath))
        {
            errno = ENOENT;
            return -1;
        }

        targetPath = mappedPath;
    }
    else
    {
        targetPath = legacyPath;
    }

    if (rp_WriteGuardBlocksPath(targetPath, callsite, "remove"))
    {
        return -1;
    }

    rp_LogPathResolution("remove", callsite, requestedPath, targetPath, redirected, false);
    return remove(targetPath);
}

int rp_Rename(const char* requestedOldPath, const char* requestedNewPath, const char* callsite)
{
    char mappedOldPath[PATH_MAX];
    char legacyOldPath[PATH_MAX];
    char mappedNewPath[PATH_MAX];
    char legacyNewPath[PATH_MAX];
    const char* sourcePath = NULL;
    const char* destinationPath = NULL;
    bool oldRedirected = false;
    bool newRedirected = false;

    if (!rp_ResolveMutationPath(requestedOldPath,
                                mappedOldPath,
                                sizeof(mappedOldPath),
                                legacyOldPath,
                                sizeof(legacyOldPath),
                                &oldRedirected))
    {
        return -1;
    }

    if (!rp_ResolveMutationPath(requestedNewPath,
                                mappedNewPath,
                                sizeof(mappedNewPath),
                                legacyNewPath,
                                sizeof(legacyNewPath),
                                &newRedirected))
    {
        return -1;
    }

    sourcePath = oldRedirected ? mappedOldPath : legacyOldPath;

    if (newRedirected)
    {
        destinationPath = mappedNewPath;
    }
    else
    {
        destinationPath = legacyNewPath;
    }

    if (oldRedirected && !rp_PathExists(sourcePath))
    {
        errno = ENOENT;
        return -1;
    }

    if (!rp_EnsureParentDirectory(destinationPath))
    {
        errno = EIO;
        return -1;
    }

    if (rp_WriteGuardBlocksPath(sourcePath, callsite, "rename-source") ||
        rp_WriteGuardBlocksPath(destinationPath, callsite, "rename-destination"))
    {
        return -1;
    }

    rp_LogPathResolution("rename-old",
                         callsite,
                         requestedOldPath,
                         sourcePath,
                         oldRedirected,
                         false);
    rp_LogPathResolution("rename-new",
                         callsite,
                         requestedNewPath,
                         destinationPath,
                         newRedirected,
                         false);

    return rename(sourcePath, destinationPath);
}
