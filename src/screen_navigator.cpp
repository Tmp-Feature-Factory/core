#include "helix/screen_navigator.hpp"

namespace helix {

namespace {

ScreenInfo makeInfo(ScreenId id) {
  ScreenInfo info;
  info.id = id;
  info.name = toString(id);
  switch (id) {
    case ScreenId::Timer:
      info.title = "Focus Timer";
      info.actions = {"start", "pause", "resume", "reset", "skip", "start_break", "goto_sessions", "goto_settings", "goto_about"};
      break;
    case ScreenId::Sessions:
      info.title = "Session History";
      info.actions = {"clear", "goto_timer", "goto_settings", "goto_about"};
      break;
    case ScreenId::Settings:
      info.title = "Settings";
      info.actions = {
          "theme_ember", "theme_frost", "theme_moss",
          "focus_plus", "focus_minus", "break_plus", "break_minus",
          "toggle_sound", "goto_timer", "goto_sessions", "goto_about"};
      break;
    case ScreenId::About:
      info.title = "About Helix";
      info.actions = {"goto_timer", "goto_sessions", "goto_settings"};
      break;
  }
  return info;
}

} // namespace

ScreenNavigator::ScreenNavigator() = default;

bool ScreenNavigator::navigateTo(ScreenId id) {
  if (id == current_) {
    return true;
  }
  previous_ = current_;
  current_ = id;
  return true;
}

bool ScreenNavigator::navigateTo(const std::string& name) {
  return navigateTo(screenFromString(name));
}

bool ScreenNavigator::goBack() {
  if (!previous_) {
    return false;
  }
  const ScreenId target = *previous_;
  previous_ = current_;
  current_ = target;
  return true;
}

std::vector<ScreenInfo> ScreenNavigator::catalog() const {
  return {
      makeInfo(ScreenId::Timer),
      makeInfo(ScreenId::Sessions),
      makeInfo(ScreenId::Settings),
      makeInfo(ScreenId::About),
  };
}

ScreenInfo ScreenNavigator::info(ScreenId id) const {
  return makeInfo(id);
}

std::optional<ScreenId> ScreenNavigator::previous() const {
  return previous_;
}

} // namespace helix
