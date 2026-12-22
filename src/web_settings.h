// web_settings - the game's settings and controls on the phone page (src/phone_page.cpp): a chosen list of the settings
// registry's, each saved to ghwor_options.toml as the in-game menu does. The page (ps5/phone/index.html) has their names.
#pragma once

#include <string>
#include <string_view>
#include <utility>

namespace ghwor::web_settings {

// "/settings" (GET); "/setting/<name>" with the value as the body, "/default/<name>" (POST). The status and the JSON.
std::pair<int, std::string> Handle(std::string_view method, std::string_view path, const std::string& body);

}  // namespace ghwor::web_settings
