#pragma once
#include "SharedProp.h"
#include <filesystem>
#include <string>

namespace PropLoader {
// Publishes a normalized triangle mesh only after validating the full model.
bool Load(const std::filesystem::path& path,SharedProp::Model& result,std::string& error);
}
