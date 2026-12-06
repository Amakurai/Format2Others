#pragma once

#include <optional>
#include <string>
#include <vector>

#include "f2o/model/media_types.hpp"

namespace f2o {

struct Preset {
    std::string id;
    std::string name;
    std::string description;
    std::string badge;
    TranscodeOptions options;
};

class PresetRegistry {
public:
    [[nodiscard]] static const std::vector<Preset>& all();
    [[nodiscard]] static std::vector<Preset> for_mode(ConvertMode mode);
    [[nodiscard]] static std::optional<Preset> find_by_id(const std::string& id);
};

}  // namespace f2o
