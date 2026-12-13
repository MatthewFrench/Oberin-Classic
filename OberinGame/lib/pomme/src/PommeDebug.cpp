#include "PommeDebug.h"
#include <cstdio>
#include <cstring>
#include <utility>

static const char* GetSeverityLabel(int severity)
{
	if (severity >= 2)
		return "fatal";
	if (severity > 0)
		return "todo";
	return "minor";
}

static const char* GetSeverityColor(int severity)
{
	return severity > 0 ? "\x1b[31m" : "\x1b[33m";
}

static std::string GetShortFileName(const char* file)
{
	if (!file || !*file)
		return "<unknown>";

	const char* rootMarker = std::strstr(file, "/OberinGame/");
	if (rootMarker)
	{
		// Keep path stable and grep-friendly across machines by trimming to repo-relative style.
		return std::string(rootMarker + 1);
	}
	const char* windowsRootMarker = std::strstr(file, "\\OberinGame\\");
	if (windowsRootMarker)
	{
		return std::string(windowsRootMarker + 1);
	}

	const char* basename = std::strrchr(file, '/');
	const char* windowsBasename = std::strrchr(file, '\\');
	if (windowsBasename && (!basename || windowsBasename > basename))
		basename = windowsBasename;
	if (basename && *(basename + 1))
		return std::string(basename + 1);

	return std::string(file);
}

static std::string BuildDiagnosticMessage(
	const char* fn,
	const char* file,
	int line,
	const std::string& msg,
	int severity)
{
	const char* functionName = (fn && *fn) ? fn : "<unknown>";
	std::string message = "[TODO][" + std::string(GetSeverityLabel(severity)) + "] ";
	message += functionName;
	message += " @ ";
	message += GetShortFileName(file);

	if (line > 0)
	{
		message += ":";
		message += std::to_string(line);
	}

	if (!msg.empty())
	{
		message += " - ";
		message += msg;
	}

	return message;
}

void ImplementMe(const char* fn, const char* file, int line, std::string msg, int severity)
{
	std::string formatted = BuildDiagnosticMessage(fn, file, line, msg, severity);
	std::fprintf(stderr, "%s%s\x1b[0m\n", GetSeverityColor(severity), formatted.c_str());
	std::fflush(stderr);

	if (severity >= 2)
		throw std::runtime_error(formatted);
}

void ImplementMe(const char* fn, std::string msg, int severity)
{
	ImplementMe(fn, nullptr, 0, std::move(msg), severity);
}

std::string Pomme::FourCCString(uint32_t fourCC, char filler)
{
	char stringBuffer[5];

	int shift = 24;

	for (int i = 0; i < 4; i++)
	{
		char c = (fourCC >> shift) & 0xFF;

		// Replace symbols to make suitable for use as filename
		if (!isalnum(c) && !strchr("!#$%&'()+,-.;=@[]^_`{}", c))
			c = filler;

		stringBuffer[i] = c;

		shift -= 8;
	}

	stringBuffer[4] = '\0';

	return stringBuffer;
}
