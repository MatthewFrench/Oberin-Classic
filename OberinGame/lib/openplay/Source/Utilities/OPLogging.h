/*
 * OPLogging.h - Professional logging infrastructure for OpenPlay
 * 
 * Provides compile-time controlled logging macros that completely
 * remove disabled log statements from the binary.
 *
 * Usage:
 *   LOG_ERROR("Failed to connect: %d", errcode);
 *   LOG_INFO("Server started on port %d", port);
 *   LOG_DEBUG("Processing message type %d", msgType);
 *   LOG_TRACE("Socket event: fd=%d", socket);
 *
 * Build with different log levels:
 *   Release:     -DLOG_LEVEL=2  (INFO and above)
 *   Development: -DLOG_LEVEL=3  (DEBUG and above)
 *   Verbose:     -DLOG_LEVEL=4  (TRACE - everything)
 */

#ifndef __OPLOGGING_H__
#define __OPLOGGING_H__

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

// Warning level (always on in debug, configurable in release)
#if LOG_LEVEL >= LOG_LEVEL_WARN
#define LOG_WARN(fmt, ...) \
	do { fprintf(stderr, "[WARN] " fmt "\n", ##__VA_ARGS__); fflush(stderr); } while(0)
#else
#define LOG_WARN(...) do {} while(0)
#endif

// Info level - user-facing messages (on by default)
#if LOG_LEVEL >= LOG_LEVEL_INFO
#define LOG_INFO(fmt, ...) \
	do { printf("[INFO] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_INFO(...) do {} while(0)
#endif

// Debug level - development diagnostics (off in release)
#if LOG_LEVEL >= LOG_LEVEL_DEBUG
#define LOG_DEBUG(fmt, ...) \
	do { printf("[DEBUG] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_DEBUG(...) do {} while(0)
#endif

// Trace level - verbose internal tracing (off unless explicitly enabled)
#if LOG_LEVEL >= LOG_LEVEL_TRACE
#define LOG_TRACE(fmt, ...) \
	do { printf("[TRACE] " fmt "\n", ##__VA_ARGS__); fflush(stdout); } while(0)
#else
#define LOG_TRACE(...) do {} while(0)
#endif

// Runtime assertions for critical invariants (compiled out in release builds)
#if LOG_LEVEL >= LOG_LEVEL_DEBUG
#ifdef _MSC_VER
#define LOG_CHECK(cond, fmt, ...) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "[CHECK FAILED] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
			fflush(stderr); \
			__debugbreak(); \
		} \
	} while(0)
#else
#define LOG_CHECK(cond, fmt, ...) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "[CHECK FAILED] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
			fflush(stderr); \
			__builtin_trap(); \
		} \
	} while(0)
#endif
#else
#define LOG_CHECK(...) do {} while(0)
#endif

#endif // __OPLOGGING_H__
