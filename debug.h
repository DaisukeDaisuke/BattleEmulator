#pragma once
#if defined(DEBUG_TRACE_BOUNDARIES) || !defined(NDEBUG)
#define DEBUG_TRACE_IF(condition, statement) do { if (condition) { statement; } } while (false)
#else
#define DEBUG_TRACE_IF(condition, statement) do { } while (false)
#endif
