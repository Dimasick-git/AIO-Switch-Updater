/*
 * Ryazhenka Updater — small helpers of the interface: files, UTF-8, log.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <switch.h>
#include <string>
#include <vector>

namespace base {

using Blob = std::vector<u8>;

/// The whole file (romfs:/..., sdmc:/...); empty when there is none.
Blob ReadFile(const char *path);
bool WriteFile(const char *path, const void *data, size_t size);
/// UTF-8 to code points; a broken byte is skipped.
std::vector<u32> Utf8(const std::string &s);
void Log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

}
