/*
 * OberinLogging.h - Professional logging for Oberin application
 * 
 * Provides compile-time controlled logging macros that completely
 * remove disabled log statements from the binary (zero performance overhead).
 *
 * Usage:
 *   LOG_ERROR("Failed to load: %s", filename);
 *   LOG_INFO("Server started on port %d", port);
 *   LOG_DEBUG("Processing event type %d", eventType);
 *   LOG_TRACE("Window event: SDL=%p, Mac=%p", sdlWin, macWin);
 */

#ifndef OBERIN_LOGGING_H
#define OBERIN_LOGGING_H

#include <stdio.h>

// Log levels
#define LOG_LEVEL_ERROR 0
#define LOG_LEVEL_WARN  1
#define LOG_LEVEL_INFO  2
#define LOG_LEVEL_DEBUG 3
#define LOG_LEVEL_TRACE 4

// Default log level if not specified at compile time
#ifndef LOG_LEVEL
#ifdef _DEBUG
#define LOG_LEVEL LOG_LEVEL_DEBUG  // Debug builds: show DEBUG
#else
#define LOG_LEVEL LOG_LEVEL_INFO   // Release builds: show INFO only
#endif
#endif

// Always-on error logging
#define LOG_ERROR(fmt, ...) \
	do { fprintf(stderr, "[ERROR] " fmt "\n", ##__VA_ARGS__); fflush(stderr); } while(0)

// Warning level
#if LOG_LEVEL >= LOG_LEVEL_WARN
#define LOG_WARN(fmt, ...) \
	do { fprintf(stderr, "[WARN] " fmt "\n", ##__VA_ARGS__); fflush(stderr); } while(0)
#else
#define LOG_WARN(...) do {} while(0)
#endif

// Info level - user-facing messages
#if LOG_LEVEL >= LOG_LEVEL_INFO
#define LOG_INFO(fmt, ...) \
	do { printf("[INFO] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_INFO(...) do {} while(0)
#endif

// Debug level - development diagnostics (compiled out in release)
#if LOG_LEVEL >= LOG_LEVEL_DEBUG
#define LOG_DEBUG(fmt, ...) \
	do { printf("[DEBUG] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_DEBUG(...) do {} while(0)
#endif

// Trace level - verbose internal tracing (compiled out unless explicitly enabled)
#if LOG_LEVEL >= LOG_LEVEL_TRACE
#define LOG_TRACE(fmt, ...) \
	do { printf("[TRACE] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_TRACE(...) do {} while(0)
#endif

#endif // OBERIN_LOGGING_H
