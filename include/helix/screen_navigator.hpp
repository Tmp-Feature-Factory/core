#pragma once

#include "helix/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace helix {

class ScreenNavigator {
public:
  ScreenNavigator();

  ScreenId current() const { return current_; }
  bool navigateTo(ScreenId id);
  bool navigateTo(const std::string& name);
  bool goBack();

  std::vector<ScreenInfo> catalog() const;
  ScreenInfo info(ScreenId id) const;
  std::optional<ScreenId> previous() const;

private:
  ScreenId current_ = ScreenId::Timer;
  std::optional<ScreenId> previous_;
};

} // namespace helix
