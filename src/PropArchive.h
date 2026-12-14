#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace PropArchive {
using Files=std::map<std::string,std::vector<unsigned char>>;

// UTF-8, archive-relative paths with '/' separators. No files are extracted.
// On failure files is empty and error describes the problem.
bool Read(const std::filesystem::path& path,Files& files,std::string& error);
}
