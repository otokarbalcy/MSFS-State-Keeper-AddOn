#pragma once

#include "StateKeeperTypes.h"

#include <string>

namespace statekeeper {

bool decode_repository_json(const std::string& text, Repository& repository, std::string& error);
std::string encode_repository_json(const Repository& repository);

}  // namespace statekeeper
