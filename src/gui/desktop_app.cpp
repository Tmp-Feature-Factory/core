#include "helix/desktop_app.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#if defined(__APPLE__)
#  define GL_SILENCE_DEPRECATION
#  define GLFW_INCLUDE_GLCOREARB
#  include <GLFW/glfw3.h>
#else
#  include <GLFW/glfw3.h>
#  include <GL/gl.h>
#endif

#include <cstdio>
#include <string>

namespace helix {

namespace {

ImVec4 themeAccent(const std::string& theme) {
  if (theme == "frost") return ImVec4(0.35f, 0.62f, 0.95f, 1.0f);
  if (theme == "moss") return ImVec4(0.32f, 0.72f, 0.48f, 1.0f);
  return ImVec4(0.95f, 0.45f, 0.28f, 1.0f); // ember
}

std::string formatTime(int totalSeconds) {
  const int m = totalSeconds / 60;
  const int s = totalSeconds % 60;
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
  return buf;
}

void drawNav(AppController& app) {
  if (ImGui::Button("Timer")) app.screens().navigateTo(ScreenId::Timer);
  ImGui::SameLine();
  if (ImGui::Button("Sessions")) app.screens().navigateTo(ScreenId::Sessions);
  ImGui::SameLine();
  if (ImGui::Button("Settings")) app.screens().navigateTo(ScreenId::Settings);
  ImGui::SameLine();
  if (ImGui::Button("About")) app.screens().navigateTo(ScreenId::About);
}

void drawTimerScreen(AppController& app) {
  const auto snap = app.timer().snapshot();
  const auto settings = app.settings().get();
  ImGui::TextUnformatted("Focus Timer");
  ImGui::Spacing();

  const int display = snap.phase == TimerPhase::Idle ? settings.focusMinutes * 60 : snap.remainingSeconds;
  ImGui::SetWindowFontScale(2.2f);
  ImGui::Text("%s", formatTime(display).c_str());
  ImGui::SetWindowFontScale(1.0f);

  ImGui::Text("Phase: %s", toString(snap.phase));
  ImGui::Text("Completed focus sessions: %d", snap.completedFocusCount);

  ImGui::Spacing();
  if (snap.phase == TimerPhase::Idle) {
    if (ImGui::Button("Start focus")) app.performAction("start");
    ImGui::SameLine();
    if (ImGui::Button("Start break")) app.performAction("start_break");
  } else if (snap.running) {
    if (ImGui::Button("Pause")) app.performAction("pause");
    ImGui::SameLine();
    if (ImGui::Button("Skip")) app.performAction("skip");
    ImGui::SameLine();
    if (ImGui::Button("Reset")) app.performAction("reset");
  } else if (snap.phase == TimerPhase::Paused) {
    if (ImGui::Button("Resume")) app.performAction("resume");
    ImGui::SameLine();
    if (ImGui::Button("Reset")) app.performAction("reset");
  }
}

void drawSessionsScreen(AppController& app) {
  ImGui::TextUnformatted("Session History");
  ImGui::Text("Total focus time: %s", formatTime(app.sessions().totalFocusSeconds()).c_str());
  if (ImGui::Button("Clear history")) app.performAction("clear");
  ImGui::Separator();
  if (app.sessions().size() == 0) {
    ImGui::TextDisabled("No sessions yet. Complete a focus block to see it here.");
    return;
  }
  for (const auto& s : app.sessions().all()) {
    ImGui::BulletText("%s — %s (%ds)%s", s.id.c_str(), s.label.c_str(), s.focusSeconds,
                      s.completed ? "" : " [open]");
  }
}

void drawSettingsScreen(AppController& app) {
  const auto s = app.settings().get();
  ImGui::TextUnformatted("Settings");
  ImGui::Text("Focus: %d min", s.focusMinutes);
  ImGui::SameLine();
  if (ImGui::SmallButton("-##focus")) app.performAction("focus_minus");
  ImGui::SameLine();
  if (ImGui::SmallButton("+##focus")) app.performAction("focus_plus");

  ImGui::Text("Break: %d min", s.breakMinutes);
  ImGui::SameLine();
  if (ImGui::SmallButton("-##break")) app.performAction("break_minus");
  ImGui::SameLine();
  if (ImGui::SmallButton("+##break")) app.performAction("break_plus");

  bool sound = s.soundEnabled;
  if (ImGui::Checkbox("Chime when phase ends", &sound) && sound != s.soundEnabled) {
    app.performAction("toggle_sound");
  }

  ImGui::TextUnformatted("Theme");
  if (ImGui::RadioButton("Ember", s.theme == "ember")) app.performAction("theme_ember");
  ImGui::SameLine();
  if (ImGui::RadioButton("Frost", s.theme == "frost")) app.performAction("theme_frost");
  ImGui::SameLine();
  if (ImGui::RadioButton("Moss", s.theme == "moss")) app.performAction("theme_moss");
}

void drawAboutScreen() {
  ImGui::TextUnformatted("About Helix");
  ImGui::Spacing();
  ImGui::Text("Helix Focus Timer");
  ImGui::Text("Version %s", HELIX_VERSION);
  ImGui::TextWrapped(
      "A native desktop focus timer for deep work on macOS, Windows, and Linux. "
      "Run focus blocks, review session history, and tune your rhythm in Settings.");
  ImGui::Spacing();
  ImGui::Text("Platform:");
#if defined(HELIX_PLATFORM_MACOS)
  ImGui::SameLine();
  ImGui::TextUnformatted("macOS");
#elif defined(HELIX_PLATFORM_WINDOWS)
  ImGui::SameLine();
  ImGui::TextUnformatted("Windows");
#else
  ImGui::SameLine();
  ImGui::TextUnformatted("Linux");
#endif
}

} // namespace

int runDesktopApp(AppController& app, const char* title) {
  if (!glfwInit()) {
    std::fprintf(stderr, "helix: failed to init GLFW\n");
    return 1;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  GLFWwindow* window = glfwCreateWindow(720, 480, title, nullptr, nullptr);
  if (!window) {
    std::fprintf(stderr, "helix: failed to create window\n");
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 330");

  double lastTick = glfwGetTime();

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();

    const double now = glfwGetTime();
    if (now - lastTick >= 1.0) {
      app.tick(static_cast<int>(now - lastTick));
      lastTick = now;
    }

    const auto accent = themeAccent(app.settings().get().theme);
    ImGui::GetStyle().Colors[ImGuiCol_Button] = accent;
    ImGui::GetStyle().Colors[ImGuiCol_ButtonHovered] =
        ImVec4(accent.x * 1.1f, accent.y * 1.1f, accent.z * 1.1f, 1.0f);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("Helix", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse);

    ImGui::Text("Helix");
    ImGui::Separator();
    drawNav(app);
    ImGui::Separator();

    switch (app.screens().current()) {
      case ScreenId::Timer:
        drawTimerScreen(app);
        break;
      case ScreenId::Sessions:
        drawSessionsScreen(app);
        break;
      case ScreenId::Settings:
        drawSettingsScreen(app);
        break;
      case ScreenId::About:
        drawAboutScreen();
        break;
    }

    ImGui::End();
    ImGui::Render();

    int displayW = 0, displayH = 0;
    glfwGetFramebufferSize(window, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(0.08f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}

} // namespace helix
