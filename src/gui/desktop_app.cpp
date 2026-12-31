#include "helix/desktop_app.hpp"

#include "chime_player.hpp"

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

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef IM_PI
#  define IM_PI 3.14159265358979323846f
#endif

namespace helix {

namespace {

constexpr float kShellPad = 28.0f;
constexpr float kPanelPad = 36.0f;
constexpr float kGap = 14.0f;
constexpr float kContentMaxW = 640.0f;

struct ThemePalette {
  ImU32 accent;
  ImU32 accentSoft;
  ImU32 accentGlow;
  ImU32 bg0;
  ImU32 bg1;
  ImU32 panel;
  ImU32 panelBorder;
  ImU32 surface;
  ImU32 text;
  ImU32 muted;
  ImU32 danger;
  ImU32 ok;
  ImVec4 accentVec;
};

ThemePalette paletteFor(const std::string& theme) {
  ThemePalette p{};
  p.bg0 = IM_COL32(5, 7, 16, 255);
  p.bg1 = IM_COL32(10, 14, 32, 255);
  p.panel = IM_COL32(16, 22, 48, 245);
  p.panelBorder = IM_COL32(140, 170, 255, 120);
  p.surface = IM_COL32(28, 38, 76, 255);
  p.text = IM_COL32(248, 250, 255, 255);
  p.muted = IM_COL32(186, 200, 230, 255);
  p.danger = IM_COL32(255, 110, 140, 255);
  p.ok = IM_COL32(90, 255, 210, 255);

  if (theme == "frost") {
    p.accentVec = ImVec4(0.40f, 0.88f, 1.0f, 1.0f);
    p.accent = IM_COL32(80, 225, 255, 255);
    p.accentSoft = IM_COL32(80, 225, 255, 50);
    p.accentGlow = IM_COL32(35, 140, 200, 255);
  } else if (theme == "moss") {
    p.accentVec = ImVec4(0.40f, 1.0f, 0.75f, 1.0f);
    p.accent = IM_COL32(80, 255, 190, 255);
    p.accentSoft = IM_COL32(80, 255, 190, 50);
    p.accentGlow = IM_COL32(28, 150, 115, 255);
  } else {
    p.accentVec = ImVec4(1.0f, 0.45f, 0.78f, 1.0f);
    p.accent = IM_COL32(255, 95, 190, 255);
    p.accentSoft = IM_COL32(255, 95, 190, 50);
    p.accentGlow = IM_COL32(180, 45, 125, 255);
  }
  return p;
}

std::string displayLabel(const char* label) {
  const char* hash = std::strstr(label, "##");
  if (!hash) return label;
  return std::string(label, static_cast<std::size_t>(hash - label));
}

void applyStyle(ImGuiStyle& style, const ThemePalette& pal) {
  style.WindowRounding = 0.0f;
  style.ChildRounding = 0.0f;
  style.FrameRounding = 10.0f;
  style.WindowBorderSize = 0.0f;
  style.FrameBorderSize = 0.0f;
  style.WindowPadding = ImVec2(0, 0); // we own all padding explicitly
  style.ItemSpacing = ImVec2(10, 10);
  style.ItemInnerSpacing = ImVec2(8, 6);
  style.FramePadding = ImVec2(12, 8);
  style.ScrollbarSize = 10.0f;

  ImVec4* c = style.Colors;
  c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_Text] = ImVec4(0.97f, 0.98f, 1.0f, 1.0f);
  c[ImGuiCol_TextDisabled] = ImVec4(0.72f, 0.78f, 0.90f, 1.0f);
  c[ImGuiCol_CheckMark] = pal.accentVec;
  c[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.14f, 0.28f, 1.0f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.22f);
  c[ImGuiCol_Border] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.28f);
}

std::string formatTime(int totalSeconds) {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", totalSeconds / 60, totalSeconds % 60);
  return buf;
}

const char* phaseLabel(TimerPhase phase) {
  switch (phase) {
    case TimerPhase::Idle: return "STANDBY";
    case TimerPhase::Focus: return "FOCUS LOCK";
    case TimerPhase::Break: return "RECOVERY";
    case TimerPhase::Paused: return "SUSPENDED";
  }
  return "UNKNOWN";
}

void drawBackdrop(ImDrawList* dl, ImVec2 origin, ImVec2 size, const ThemePalette& pal, float t) {
  dl->AddRectFilledMultiColor(origin, ImVec2(origin.x + size.x, origin.y + size.y), pal.bg0, pal.bg0, pal.bg1,
                              pal.bg1);
  dl->AddCircleFilled(ImVec2(origin.x + size.x * 0.18f, origin.y + size.y * 0.2f), size.x * 0.26f, pal.accentSoft, 64);
  dl->AddCircleFilled(ImVec2(origin.x + size.x * 0.82f, origin.y + size.y * 0.78f), size.x * 0.3f,
                      IM_COL32(70, 50, 180, 28), 64);
  const float gridY0 = origin.y + size.y * 0.7f;
  for (int i = 0; i < 10; ++i) {
    const float y = gridY0 + i * i * 2.0f;
    if (y > origin.y + size.y) break;
    dl->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + size.x, y), IM_COL32(90, 140, 255, 16 + i), 1.0f);
  }
  const float scan = origin.y + std::fmod(t * 36.0f, size.y);
  dl->AddRectFilled(ImVec2(origin.x, scan), ImVec2(origin.x + size.x, scan + 1.5f), IM_COL32(140, 200, 255, 24));
}

void drawPanelFrame(ImDrawList* dl, ImVec2 min, ImVec2 max, const ThemePalette& pal) {
  dl->AddRectFilled(min, max, pal.panel, 20.0f);
  dl->AddRect(min, max, pal.panelBorder, 20.0f, 0, 1.5f);
  const float tick = 16.0f;
  dl->AddLine(ImVec2(min.x + 12, min.y + 4), ImVec2(min.x + 12 + tick, min.y + 4), pal.accent, 2.0f);
  dl->AddLine(ImVec2(min.x + 4, min.y + 12), ImVec2(min.x + 4, min.y + 12 + tick), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 12 - tick, max.y - 4), ImVec2(max.x - 12, max.y - 4), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 4, max.y - 12 - tick), ImVec2(max.x - 4, max.y - 12), pal.accent, 2.0f);
}

struct Layout {
  ImVec2 shellMin{};
  ImVec2 shellMax{};
  ImVec2 panelMin{};
  ImVec2 panelMax{};
  ImVec2 contentMin{};
  ImVec2 contentMax{};
  float contentW = 0.0f;
  float colX = 0.0f;
  float colW = 0.0f;
};

Layout beginShellPanel(const char* id, const ThemePalette& pal) {
  // Child fills remaining space; we draw the panel edge-to-edge inside it.
  ImGui::BeginChild(id, ImVec2(0, 0), false,
                    ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  Layout L;
  L.shellMin = ImGui::GetWindowPos();
  L.shellMax = ImVec2(L.shellMin.x + ImGui::GetWindowSize().x, L.shellMin.y + ImGui::GetWindowSize().y);
  L.panelMin = L.shellMin;
  L.panelMax = L.shellMax;
  drawPanelFrame(dl, L.panelMin, L.panelMax, pal);

  L.contentMin = ImVec2(L.panelMin.x + kPanelPad, L.panelMin.y + kPanelPad);
  L.contentMax = ImVec2(L.panelMax.x - kPanelPad, L.panelMax.y - kPanelPad);
  L.contentW = L.contentMax.x - L.contentMin.x;
  L.colW = std::min(L.contentW, kContentMaxW);
  L.colX = L.contentMin.x + (L.contentW - L.colW) * 0.5f; // center column

  ImGui::SetCursorScreenPos(ImVec2(L.colX, L.contentMin.y));
  return L;
}

void endShellPanel() { ImGui::EndChild(); }

bool pillButton(const char* label, const ThemePalette& pal, ImVec2 size, bool primary) {
  ImGui::PushID(label);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  const std::string text = displayLabel(label);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  const ImU32 fill = primary ? (hovered ? pal.accent : pal.accentGlow)
                             : (hovered ? IM_COL32(44, 58, 112, 255) : pal.surface);
  const ImU32 border = primary ? IM_COL32(255, 255, 255, 90)
                               : (hovered ? pal.accent : IM_COL32(160, 180, 230, 150));
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, size.y * 0.5f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), border, size.y * 0.5f, 0, 1.2f);
  const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
  dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255),
              text.c_str());
  ImGui::InvisibleButton("##pill", size);
  ImGui::PopID();
  return pressed;
}

bool navTab(const char* label, bool active, const ThemePalette& pal) {
  ImGui::PushID(label);
  const ImVec2 size(118, 40);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImU32 fill = active ? pal.accentGlow : (hovered ? IM_COL32(36, 48, 92, 255) : pal.surface);
  const ImU32 border = active ? pal.accent : IM_COL32(150, 175, 230, 140);
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, 20.0f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), border, 20.0f, 0, active ? 2.0f : 1.2f);
  if (active) dl->AddCircleFilled(ImVec2(pos.x + 18, pos.y + size.y * 0.5f), 3.5f, IM_COL32(255, 255, 255, 255), 12);
  const ImVec2 ts = ImGui::CalcTextSize(label);
  dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f + (active ? 6.0f : 0.0f), pos.y + (size.y - ts.y) * 0.5f),
              IM_COL32(255, 255, 255, 255), label);
  ImGui::InvisibleButton("##nav", size);
  ImGui::PopID();
  return pressed;
}

float drawHeading(ImDrawList* dl, ImVec2 at, const char* title, const ThemePalette& pal) {
  dl->AddText(ImGui::GetFont(), 24.0f, at, pal.text, title);
  return 24.0f + 18.0f; // title + spacing under
}

void drawOrbitalTimer(ImDrawList* dl, ImVec2 center, float radius, float progress, const ThemePalette& pal,
                      const char* timeText, const char* phaseText, float pulse) {
  dl->AddCircle(center, radius + 16.0f + pulse * 3.0f, pal.accentSoft, 128, 2.0f);
  dl->AddCircle(center, radius, IM_COL32(36, 48, 96, 255), 128, 12.0f);
  const float start = -IM_PI * 0.5f;
  const float end = start + progress * IM_PI * 2.0f;
  if (progress > 0.001f) {
    dl->PathClear();
    dl->PathArcTo(center, radius, start, end, 72);
    dl->PathStroke(pal.accent, 0, 12.0f);
    const ImVec2 tip(center.x + std::cos(end) * radius, center.y + std::sin(end) * radius);
    dl->AddCircleFilled(tip, 7.0f, pal.accent, 16);
    dl->AddCircleFilled(tip, 3.0f, IM_COL32(255, 255, 255, 240), 12);
  }
  dl->AddCircleFilled(center, radius - 24.0f, IM_COL32(8, 12, 28, 245), 64);
  dl->AddCircle(center, radius - 24.0f, pal.panelBorder, 64, 1.2f);

  ImFont* font = ImGui::GetFont();
  const float timeSize = 46.0f;
  const ImVec2 timeSz = font->CalcTextSizeA(timeSize, FLT_MAX, 0.0f, timeText);
  dl->AddText(font, timeSize, ImVec2(center.x - timeSz.x * 0.5f, center.y - timeSz.y * 0.72f), pal.text, timeText);

  const ImVec2 phaseSz = ImGui::CalcTextSize(phaseText);
  dl->AddRectFilled(ImVec2(center.x - phaseSz.x * 0.5f - 12, center.y + 16),
                    ImVec2(center.x + phaseSz.x * 0.5f + 12, center.y + 16 + phaseSz.y + 10),
                    IM_COL32(6, 10, 24, 220), 8.0f);
  dl->AddText(ImVec2(center.x - phaseSz.x * 0.5f, center.y + 21.0f), IM_COL32(255, 255, 255, 255), phaseText);
}

void drawHeader(AppController& app, const ThemePalette& pal, float shellWidth) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();

  // Brand row
  dl->AddText(ImGui::GetFont(), 28.0f, origin, pal.text, "HELIX");
  dl->AddText(ImVec2(origin.x + 100, origin.y + 12), pal.muted, "// FOCUS PROTOCOL");

  // Centered nav under brand, matching content column width
  const float navW = 118.0f * 4 + 10.0f * 3;
  const float navX = origin.x + (shellWidth - navW) * 0.5f;
  const float navY = origin.y + 52.0f;
  ImGui::SetCursorScreenPos(ImVec2(navX, navY));
  if (navTab("Timer", app.screens().current() == ScreenId::Timer, pal)) app.screens().navigateTo(ScreenId::Timer);
  ImGui::SameLine(0, 10);
  if (navTab("Sessions", app.screens().current() == ScreenId::Sessions, pal))
    app.screens().navigateTo(ScreenId::Sessions);
  ImGui::SameLine(0, 10);
  if (navTab("Settings", app.screens().current() == ScreenId::Settings, pal))
    app.screens().navigateTo(ScreenId::Settings);
  ImGui::SameLine(0, 10);
  if (navTab("About", app.screens().current() == ScreenId::About, pal)) app.screens().navigateTo(ScreenId::About);

  ImGui::SetCursorScreenPos(ImVec2(origin.x, navY + 40.0f + 20.0f));
}

void drawNextStep(AppController& app, const NextStep& step, const ThemePalette& pal, ImVec2 min, ImVec2 max) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(min, max, pal.surface, 14.0f);
  dl->AddRect(min, max, pal.accent, 14.0f, 0, 1.5f);

  const float midY = (min.y + max.y) * 0.5f;
  dl->AddCircleFilled(ImVec2(min.x + 24, midY), 5.0f, pal.accent, 16);
  const ImVec2 ts = ImGui::CalcTextSize(step.message.c_str());
  dl->AddText(ImVec2(min.x + 42, midY - ts.y * 0.5f), pal.text, step.message.c_str());

  const ImVec2 button(160, 36);
  ImGui::SetCursorScreenPos(ImVec2(max.x - button.x - 16, midY - button.y * 0.5f));
  // The footer has buttons with the same labels, so the ID needs a suffix.
  if (pillButton((step.buttonLabel + "##next").c_str(), pal, button, true)) app.performAction(step.action);
}

void drawTimerScreen(AppController& app, const ThemePalette& pal, float t) {
  const auto snap = app.timer().snapshot();
  const auto settings = app.settings().get();
  const auto nextStep = app.nextStep();
  const int display = snap.phase == TimerPhase::Idle ? settings.focusMinutes * 60 : snap.remainingSeconds;
  float progress = 0.0f;
  if (snap.totalSeconds > 0) {
    progress = 1.0f - static_cast<float>(snap.remainingSeconds) / static_cast<float>(snap.totalSeconds);
  }

  const Layout L = beginShellPanel("timer_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  const float footerH = 72.0f;
  const float nextStepH = 56.0f;
  const float reservedH = footerH + (nextStep ? nextStepH + kGap : 0.0f);
  const ImVec2 center(L.colX + L.colW * 0.5f, L.contentMin.y + (L.contentMax.y - L.contentMin.y - reservedH) * 0.45f);
  const float radius = std::min(L.colW, L.contentMax.y - L.contentMin.y - reservedH) * 0.32f;
  drawOrbitalTimer(dl, center, radius, progress, pal, formatTime(display).c_str(), phaseLabel(snap.phase),
                   0.5f + 0.5f * std::sin(t * 2.4f));

  // Footer inside content bounds, full content width (not only column) for balance
  const float footerY = L.contentMax.y - footerH;
  if (nextStep) {
    drawNextStep(app, *nextStep, pal, ImVec2(L.contentMin.x, footerY - kGap - nextStepH),
                 ImVec2(L.contentMax.x, footerY - kGap));
  }
  dl->AddRectFilled(ImVec2(L.contentMin.x, footerY), ImVec2(L.contentMax.x, L.contentMax.y), IM_COL32(10, 14, 32, 200),
                    14.0f);
  dl->AddLine(ImVec2(L.contentMin.x, footerY), ImVec2(L.contentMax.x, footerY), IM_COL32(130, 165, 255, 70), 1.0f);

  const float chipY = footerY + (footerH - 36.0f) * 0.5f;
  char chipA[64];
  char chipB[64];
  std::snprintf(chipA, sizeof(chipA), "CYCLES  %d", snap.completedFocusCount);
  std::snprintf(chipB, sizeof(chipB), "SIGNAL  %s", snap.running ? "LIVE" : "IDLE");

  ImGui::SetCursorScreenPos(ImVec2(L.contentMin.x + 16, chipY));
  {
    const ImVec2 c0 = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(c0, ImVec2(c0.x + 132, c0.y + 36), pal.surface, 10.0f);
    dl->AddRect(c0, ImVec2(c0.x + 132, c0.y + 36), IM_COL32(160, 180, 230, 120), 10.0f);
    const ImVec2 ts = ImGui::CalcTextSize(chipA);
    dl->AddText(ImVec2(c0.x + (132 - ts.x) * 0.5f, c0.y + (36 - ts.y) * 0.5f), pal.text, chipA);
    ImGui::Dummy(ImVec2(132, 36));
  }
  ImGui::SameLine(0, 10);
  {
    const ImVec2 c0 = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(c0, ImVec2(c0.x + 150, c0.y + 36), pal.surface, 10.0f);
    dl->AddRect(c0, ImVec2(c0.x + 150, c0.y + 36), IM_COL32(160, 180, 230, 120), 10.0f);
    dl->AddCircleFilled(ImVec2(c0.x + 18, c0.y + 18), 4.5f, snap.running ? pal.ok : IM_COL32(210, 220, 240, 255), 10);
    dl->AddText(ImVec2(c0.x + 32, c0.y + 10), pal.text, chipB);
    ImGui::Dummy(ImVec2(150, 36));
  }

  const float actionsW = snap.phase == TimerPhase::Idle   ? 270.0f
                         : snap.running                   ? 330.0f
                                                          : 220.0f;
  ImGui::SetCursorScreenPos(ImVec2(L.contentMax.x - actionsW - 16, chipY));
  if (snap.phase == TimerPhase::Idle) {
    if (pillButton("Start focus", pal, ImVec2(140, 36), !nextStep)) app.performAction("start");
    ImGui::SameLine(0, 10);
    if (pillButton("Start break", pal, ImVec2(120, 36), false)) app.performAction("start_break");
  } else if (snap.running) {
    if (pillButton("Pause", pal, ImVec2(110, 36), true)) app.performAction("pause");
    ImGui::SameLine(0, 10);
    if (pillButton("Skip", pal, ImVec2(100, 36), false)) app.performAction("skip");
    ImGui::SameLine(0, 10);
    if (pillButton("Reset", pal, ImVec2(100, 36), false)) app.performAction("reset");
  } else {
    if (pillButton("Resume", pal, ImVec2(110, 36), true)) app.performAction("resume");
    ImGui::SameLine(0, 10);
    if (pillButton("Reset", pal, ImVec2(100, 36), false)) app.performAction("reset");
  }

  endShellPanel();
}

void drawSessionsScreen(AppController& app, const ThemePalette& pal) {
  const Layout L = beginShellPanel("sessions_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  float y = L.contentMin.y;
  y += drawHeading(dl, ImVec2(L.colX, y), "SESSION LOG", pal);

  // Toolbar
  const float toolH = 48.0f;
  dl->AddRectFilled(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + toolH), pal.surface, 12.0f);
  dl->AddRect(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + toolH), IM_COL32(160, 180, 230, 90), 12.0f);
  char meta[96];
  std::snprintf(meta, sizeof(meta), "Total focus  ·  %s", formatTime(app.sessions().totalFocusSeconds()).c_str());
  const ImVec2 metaSz = ImGui::CalcTextSize(meta);
  dl->AddText(ImVec2(L.colX + 18, y + (toolH - metaSz.y) * 0.5f), pal.muted, meta);
  ImGui::SetCursorScreenPos(ImVec2(L.colX + L.colW - 18 - 126, y + (toolH - 34) * 0.5f));
  if (pillButton("Clear history", pal, ImVec2(126, 34), false)) app.performAction("clear");
  y += toolH + kGap;

  if (app.sessions().size() == 0) {
    const float boxH = 200.0f;
    dl->AddRectFilled(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + boxH), pal.surface, 14.0f);
    dl->AddRect(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + boxH), IM_COL32(160, 180, 230, 90), 14.0f);
    const ImVec2 mid(L.colX + L.colW * 0.5f, y + 70);
    dl->AddCircleFilled(mid, 24.0f, pal.accentSoft, 32);
    dl->AddCircle(mid, 24.0f, pal.accent, 32, 2.0f);
    const char* title = "No sessions yet";
    const char* body = "Complete a focus lock on Timer to archive a cycle here.";
    const ImVec2 tsz = ImGui::CalcTextSize(title);
    const ImVec2 bsz = ImGui::CalcTextSize(body);
    dl->AddText(ImVec2(mid.x - tsz.x * 0.5f, mid.y + 40), pal.text, title);
    dl->AddText(ImVec2(mid.x - bsz.x * 0.5f, mid.y + 66), pal.muted, body);
  } else {
    ImGui::SetCursorScreenPos(ImVec2(L.colX, y));
    for (const auto& s : app.sessions().all()) {
      const ImVec2 row = ImGui::GetCursorScreenPos();
      const float h = 56.0f;
      dl->AddRectFilled(row, ImVec2(row.x + L.colW, row.y + h), pal.surface, 12.0f);
      dl->AddRect(row, ImVec2(row.x + L.colW, row.y + h), IM_COL32(160, 180, 230, 80), 12.0f);
      dl->AddCircleFilled(ImVec2(row.x + 24, row.y + h * 0.5f), 5.0f, s.completed ? pal.ok : pal.danger, 12);
      char line[192];
      std::snprintf(line, sizeof(line), "%s    %s", s.id.c_str(), s.label.c_str());
      dl->AddText(ImVec2(row.x + 44, row.y + 18), pal.text, line);
      const std::string dur = formatTime(s.focusSeconds);
      const ImVec2 dsz = ImGui::CalcTextSize(dur.c_str());
      dl->AddText(ImVec2(row.x + L.colW - dsz.x - 20, row.y + (h - dsz.y) * 0.5f), pal.muted, dur.c_str());
      ImGui::Dummy(ImVec2(L.colW, h + 10));
    }
  }

  endShellPanel();
}

void drawSettingsScreen(AppController& app, const ThemePalette& pal) {
  const auto s = app.settings().get();
  const Layout L = beginShellPanel("settings_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  float y = L.contentMin.y;
  y += drawHeading(dl, ImVec2(L.colX, y), "SYSTEM CONFIG", pal);

  auto stepper = [&](const char* caption, int value, const char* minusId, const char* plusId, const char* minusAction,
                     const char* plusAction) {
    const float h = 72.0f;
    dl->AddRectFilled(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + h), pal.surface, 14.0f);
    dl->AddRect(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + h), IM_COL32(160, 180, 230, 90), 14.0f);
    dl->AddText(ImVec2(L.colX + 22, y + 14), pal.muted, caption);
    char val[32];
    std::snprintf(val, sizeof(val), "%d min", value);
    dl->AddText(ImGui::GetFont(), 22.0f, ImVec2(L.colX + 22, y + 36), pal.text, val);
    ImGui::SetCursorScreenPos(ImVec2(L.colX + L.colW - 22 - 92, y + (h - 36) * 0.5f));
    if (pillButton(minusId, pal, ImVec2(42, 36), false)) app.performAction(minusAction);
    ImGui::SameLine(0, 8);
    if (pillButton(plusId, pal, ImVec2(42, 36), false)) app.performAction(plusAction);
    y += h + kGap;
  };

  stepper("FOCUS LENGTH", s.focusMinutes, "-##focus", "+##focus", "focus_minus", "focus_plus");
  stepper("BREAK LENGTH", s.breakMinutes, "-##break", "+##break", "break_minus", "break_plus");

  // Sound row
  {
    const float h = 56.0f;
    dl->AddRectFilled(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + h), pal.surface, 14.0f);
    dl->AddRect(ImVec2(L.colX, y), ImVec2(L.colX + L.colW, y + h), IM_COL32(160, 180, 230, 90), 14.0f);
    ImGui::SetCursorScreenPos(ImVec2(L.colX + 22, y + (h - ImGui::GetFrameHeight()) * 0.5f));
    bool sound = s.soundEnabled;
    if (ImGui::Checkbox("Acoustic cue on phase complete", &sound) && sound != s.soundEnabled) {
      app.performAction("toggle_sound");
    }
    y += h + kGap + 6.0f;
  }

  dl->AddText(ImVec2(L.colX, y), pal.muted, "CHROMATIC FIELD");
  y += 28.0f;
  ImGui::SetCursorScreenPos(ImVec2(L.colX, y));
  if (pillButton("Plasma##theme", pal, ImVec2(120, 40), s.theme == "ember")) app.performAction("theme_ember");
  ImGui::SameLine(0, 12);
  if (pillButton("Cryo##theme", pal, ImVec2(120, 40), s.theme == "frost")) app.performAction("theme_frost");
  ImGui::SameLine(0, 12);
  if (pillButton("Ion##theme", pal, ImVec2(120, 40), s.theme == "moss")) app.performAction("theme_moss");

  endShellPanel();
}

void drawAboutScreen(const ThemePalette& pal) {
  const Layout L = beginShellPanel("about_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  float y = L.contentMin.y;
  y += drawHeading(dl, ImVec2(L.colX, y), "ABOUT HELIX", pal);

  const float cardPad = 28.0f;
  const float cardH = 200.0f;
  const ImVec2 cardMin(L.colX, y);
  const ImVec2 cardMax(L.colX + L.colW, y + cardH);
  dl->AddRectFilled(cardMin, cardMax, pal.surface, 16.0f);
  dl->AddRect(cardMin, cardMax, IM_COL32(160, 180, 230, 100), 16.0f);

  float ty = cardMin.y + cardPad;
  const float tx = cardMin.x + cardPad;
  dl->AddText(ImGui::GetFont(), 20.0f, ImVec2(tx, ty), pal.accent, "HELIX FOCUS TIMER");
  ty += 32.0f;
  char ver[64];
  std::snprintf(ver, sizeof(ver), "Version %s", HELIX_VERSION);
  dl->AddText(ImVec2(tx, ty), pal.text, ver);
  ty += 28.0f;

  const char* body =
      "A native desktop chronograph for deep work. Orbital progress, session telemetry, and chromatic "
      "fields - tuned for macOS, Windows, and Linux.";
  ImGui::SetCursorScreenPos(ImVec2(tx, ty));
  ImGui::PushTextWrapPos(cardMax.x - cardPad);
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.78f, 0.84f, 0.96f, 1.0f));
  ImGui::TextWrapped("%s", body);
  ImGui::PopStyleColor();
  ImGui::PopTextWrapPos();

  y = cardMax.y + 24.0f;
  dl->AddText(ImVec2(L.colX, y), pal.muted, "PLATFORM");
  y += 26.0f;
#if defined(HELIX_PLATFORM_MACOS)
  dl->AddText(ImVec2(L.colX, y), pal.text, "macOS");
#elif defined(HELIX_PLATFORM_WINDOWS)
  dl->AddText(ImVec2(L.colX, y), pal.text, "Windows");
#else
  dl->AddText(ImVec2(L.colX, y), pal.text, "Linux");
#endif

  endShellPanel();
}

void renderFrame(AppController& app, GLFWwindow* window, float now) {
  auto guard = app.lock(); // the HTTP thread may change state at any time
  ImGuiIO& io = ImGui::GetIO();
  const auto pal = paletteFor(app.settings().get().theme);
  applyStyle(ImGui::GetStyle(), pal);

  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();

  const ImVec2 display = io.DisplaySize;
  drawBackdrop(ImGui::GetBackgroundDrawList(), ImVec2(0, 0), display, pal, now);

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(display);
  ImGui::Begin("Helix", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
                   ImGuiWindowFlags_NoBackground);

  ImGui::SetCursorScreenPos(ImVec2(kShellPad, kShellPad));
  ImGui::BeginChild("shell", ImVec2(display.x - kShellPad * 2, display.y - kShellPad * 2), false,
                    ImGuiWindowFlags_NoScrollbar);

  const float shellW = display.x - kShellPad * 2;
  drawHeader(app, pal, shellW);

  switch (app.screens().current()) {
    case ScreenId::Timer:
      drawTimerScreen(app, pal, now);
      break;
    case ScreenId::Sessions:
      drawSessionsScreen(app, pal);
      break;
    case ScreenId::Settings:
      drawSettingsScreen(app, pal);
      break;
    case ScreenId::About:
      drawAboutScreen(pal);
      break;
  }

  ImGui::EndChild();
  ImGui::End();
  ImGui::Render();
  guard.unlock(); // waiting for vsync below must not block the HTTP thread

  int displayW = 0, displayH = 0;
  glfwGetFramebufferSize(window, &displayW, &displayH);
  glViewport(0, 0, displayW, displayH);
  glClearColor(0.02f, 0.03f, 0.07f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  glfwSwapBuffers(window);
}

bool writeFramebufferPng(GLFWwindow* window, const char* path) {
  int w = 0, h = 0;
  glfwGetFramebufferSize(window, &w, &h);
  if (w <= 0 || h <= 0) return false;

  std::vector<unsigned char> rgba(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

  // OpenGL origin is bottom-left; flip vertically for PNG.
  const int stride = w * 4;
  std::vector<unsigned char> flipped(rgba.size());
  for (int y = 0; y < h; ++y) {
    std::memcpy(flipped.data() + static_cast<std::size_t>(y) * stride,
                rgba.data() + static_cast<std::size_t>(h - 1 - y) * stride,
                static_cast<std::size_t>(stride));
  }

  return stbi_write_png(path, w, h, 4, flipped.data(), stride) != 0;
}

bool initGlfwWindow(GLFWwindow** outWindow, const char* title, bool visible) {
  if (!glfwInit()) {
    std::fprintf(stderr, "helix: failed to init GLFW\n");
    return false;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(__APPLE__)
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
  glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);

  GLFWwindow* window = glfwCreateWindow(980, 700, title, nullptr, nullptr);
  if (!window) {
    std::fprintf(stderr, "helix: failed to create window\n");
    glfwTerminate();
    return false;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(visible ? 1 : 0);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.FontGlobalScale = 1.1f;
  io.IniFilename = nullptr;

  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 330");
  *outWindow = window;
  return true;
}

void shutdownGlfwWindow(GLFWwindow* window) {
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
}

void deliverAlerts(AppController& app, GLFWwindow* window, ChimePlayer& chime) {
  for (const auto& alert : app.takeAlerts()) {
    const bool active = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
    const auto effects = alertEffects(alert, active);
    if (effects.playSound) chime.play(alert.block);
    if (effects.requestAttention) glfwRequestWindowAttention(window);
  }
}

} // namespace

int runDesktopApp(AppController& app, const char* title) {
  GLFWwindow* window = nullptr;
  if (!initGlfwWindow(&window, title, true)) return 1;

  ChimePlayer chime;
  double lastTick = glfwGetTime();
  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    const double now = glfwGetTime();
    if (now - lastTick >= 1.0) {
      const int elapsed = static_cast<int>(now - lastTick);
      app.tick(elapsed);
      lastTick += elapsed; // keep the fraction, or blocks run long
    }
    deliverAlerts(app, window, chime); // every frame: /api/tick completes blocks too
    renderFrame(app, window, static_cast<float>(now));
  }

  shutdownGlfwWindow(window);
  return 0;
}

int dumpDesktopScreenshots(AppController& app, const char* outDir) {
  GLFWwindow* window = nullptr;
  if (!initGlfwWindow(&window, "Helix Focus Timer", false)) return 1;

  struct Shot {
    const char* name;
    ScreenId screen;
    bool running = false;
  };
  const Shot shots[] = {
      {"timer.png", ScreenId::Timer, false},
      {"timer-running.png", ScreenId::Timer, true},
      {"sessions.png", ScreenId::Sessions, false},
      {"settings.png", ScreenId::Settings, false},
      {"about.png", ScreenId::About, false},
  };

  // Seed one completed session so Sessions is not empty.
  app.screens().navigateTo(ScreenId::Timer);
  app.performAction("start");
  app.performAction("skip");

  int failures = 0;
  for (const Shot& shot : shots) {
    if (shot.running) {
      app.screens().navigateTo(ScreenId::Timer);
      app.performAction("reset");
      app.performAction("start");
    } else if (shot.screen == ScreenId::Timer) {
      app.performAction("reset");
    }
    app.screens().navigateTo(shot.screen);

    // Warm a couple of frames so layout settles.
    for (int i = 0; i < 3; ++i) {
      glfwPollEvents();
      renderFrame(app, window, 1.2f + static_cast<float>(i) * 0.05f);
    }

    std::string path = std::string(outDir) + "/" + shot.name;
    if (!writeFramebufferPng(window, path.c_str())) {
      std::fprintf(stderr, "helix: failed to write %s\n", path.c_str());
      ++failures;
    } else {
      std::printf("helix: wrote %s\n", path.c_str());
    }
  }

  shutdownGlfwWindow(window);
  return failures == 0 ? 0 : 1;
}

} // namespace helix
