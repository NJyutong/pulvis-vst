#pragma once
#include "license.hpp"
#include <memory>
namespace pulvis::licensing {
struct Sync;
Status requestActivation(std::string code);
Status activationResult();
Status activate(Manager&,const std::string& code);
std::shared_ptr<Sync> subscribe() noexcept;
unsigned syncGeneration() noexcept;
std::string statusPath(const std::string& id);
std::string fetchStatus(const std::string& id);
}
