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

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#ifndef IM_PI
#  define IM_PI 3.14159265358979323846f
#endif

namespace helix {

namespace {

struct ThemePalette {
  ImU32 accent;
  ImU32 accentSoft;
  ImU32 accentGlow;
  ImU32 bg0;
  ImU32 bg1;
  ImU32 panel;
  ImU32 panelBorder;
  ImU32 text;
  ImU32 muted;
  ImU32 danger;
  ImU32 ok;
  ImVec4 accentVec;
};

ThemePalette paletteFor(const std::string& theme) {
  ThemePalette p{};
  p.bg0 = IM_COL32(6, 8, 18, 255);
  p.bg1 = IM_COL32(12, 16, 36, 255);
  p.panel = IM_COL32(14, 18, 42, 230);
  p.panelBorder = IM_COL32(120, 160, 255, 90);
  p.text = IM_COL32(248, 250, 255, 255);
  // Secondary copy stays readable on navy (~4.5:1-ish vs panel)
  p.muted = IM_COL32(190, 205, 235, 255);
  p.danger = IM_COL32(255, 110, 140, 255);
  p.ok = IM_COL32(90, 255, 210, 255);

  if (theme == "frost") {
    p.accentVec = ImVec4(0.40f, 0.88f, 1.0f, 1.0f);
    p.accent = IM_COL32(80, 225, 255, 255);
    p.accentSoft = IM_COL32(80, 225, 255, 55);
    p.accentGlow = IM_COL32(80, 225, 255, 160);
  } else if (theme == "moss") {
    p.accentVec = ImVec4(0.40f, 1.0f, 0.75f, 1.0f);
    p.accent = IM_COL32(80, 255, 190, 255);
    p.accentSoft = IM_COL32(80, 255, 190, 55);
    p.accentGlow = IM_COL32(80, 255, 190, 160);
  } else {
    // ember → hot magenta / plasma
    p.accentVec = ImVec4(1.0f, 0.45f, 0.78f, 1.0f);
    p.accent = IM_COL32(255, 95, 190, 255);
    p.accentSoft = IM_COL32(255, 95, 190, 55);
    p.accentGlow = IM_COL32(255, 95, 190, 170);
  }
  return p;
}

/** Visible label only — strip ImGui "##id" suffix if present. */
std::string displayLabel(const char* label) {
  const char* hash = std::strstr(label, "##");
  if (!hash) return label;
  return std::string(label, static_cast<std::size_t>(hash - label));
}

void applyFuturisticStyle(ImGuiStyle& style, const ThemePalette& pal) {
  style.WindowRounding = 0.0f;
  style.ChildRounding = 14.0f;
  style.FrameRounding = 10.0f;
  style.PopupRounding = 10.0f;
  style.ScrollbarRounding = 10.0f;
  style.GrabRounding = 8.0f;
  style.TabRounding = 10.0f;
  style.WindowBorderSize = 0.0f;
  style.FrameBorderSize = 0.0f;
  style.ItemSpacing = ImVec2(10, 10);
  style.ItemInnerSpacing = ImVec2(8, 6);
  style.WindowPadding = ImVec2(22, 18);
  style.FramePadding = ImVec2(14, 10);
  style.ScrollbarSize = 10.0f;

  ImVec4* c = style.Colors;
  c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_ChildBg] = ImVec4(0.05f, 0.07f, 0.14f, 0.72f);
  c[ImGuiCol_Border] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.25f);
  c[ImGuiCol_Text] = ImVec4(0.92f, 0.96f, 1.0f, 1.0f);
  c[ImGuiCol_TextDisabled] = ImVec4(0.70f, 0.78f, 0.90f, 1.0f);
  c[ImGuiCol_Button] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.18f);
  c[ImGuiCol_ButtonHovered] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.35f);
  c[ImGuiCol_ButtonActive] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.55f);
  c[ImGuiCol_Header] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.20f);
  c[ImGuiCol_HeaderHovered] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.35f);
  c[ImGuiCol_HeaderActive] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.45f);
  c[ImGuiCol_FrameBg] = ImVec4(0.08f, 0.10f, 0.20f, 0.85f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.18f);
  c[ImGuiCol_CheckMark] = pal.accentVec;
  c[ImGuiCol_SliderGrab] = pal.accentVec;
  c[ImGuiCol_Separator] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.22f);
  c[ImGuiCol_ScrollbarBg] = ImVec4(0.04f, 0.05f, 0.10f, 0.4f);
  c[ImGuiCol_ScrollbarGrab] = ImVec4(pal.accentVec.x, pal.accentVec.y, pal.accentVec.z, 0.35f);
}

std::string formatTime(int totalSeconds) {
  const int m = totalSeconds / 60;
  const int s = totalSeconds % 60;
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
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

  // Soft vignette orbs
  const ImVec2 c1(origin.x + size.x * 0.18f, origin.y + size.y * 0.22f);
  const ImVec2 c2(origin.x + size.x * 0.82f, origin.y + size.y * 0.78f);
  dl->AddCircleFilled(c1, size.x * 0.28f, pal.accentSoft, 64);
  dl->AddCircleFilled(c2, size.x * 0.34f, IM_COL32(90, 60, 255, 28), 64);

  // Horizon grid
  const float gridY0 = origin.y + size.y * 0.62f;
  for (int i = 0; i < 12; ++i) {
    const float y = gridY0 + i * i * 2.2f;
    if (y > origin.y + size.y) break;
    const int alpha = std::max(8, 55 - i * 4);
    dl->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + size.x, y), IM_COL32(90, 140, 255, alpha), 1.0f);
  }
  for (int i = -10; i <= 10; ++i) {
    const float xMid = origin.x + size.x * 0.5f;
    const float x0 = xMid + i * 28.0f;
    dl->AddLine(ImVec2(x0, gridY0), ImVec2(xMid + i * 90.0f, origin.y + size.y), IM_COL32(90, 140, 255, 22),
                1.0f);
  }

  // Scanning beam
  const float scan = origin.y + std::fmod(t * 40.0f, size.y);
  dl->AddRectFilled(ImVec2(origin.x, scan), ImVec2(origin.x + size.x, scan + 2.0f), IM_COL32(120, 200, 255, 35));
}

void drawPanel(ImDrawList* dl, ImVec2 min, ImVec2 max, const ThemePalette& pal) {
  dl->AddRectFilled(min, max, pal.panel, 16.0f);
  dl->AddRect(min, max, pal.panelBorder, 16.0f, 0, 1.5f);
  // Corner ticks
  const float tick = 12.0f;
  dl->AddLine(ImVec2(min.x + 8, min.y + 2), ImVec2(min.x + 8 + tick, min.y + 2), pal.accent, 2.0f);
  dl->AddLine(ImVec2(min.x + 2, min.y + 8), ImVec2(min.x + 2, min.y + 8 + tick), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 8 - tick, max.y - 2), ImVec2(max.x - 8, max.y - 2), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 2, max.y - 8 - tick), ImVec2(max.x - 2, max.y - 8), pal.accent, 2.0f);
}

bool neonNavButton(const char* label, bool active, const ThemePalette& pal) {
  ImGui::PushID(label);
  const ImVec2 size(102, 36);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  const std::string text = displayLabel(label);

  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImU32 fill = active ? pal.accentGlow : (hovered ? IM_COL32(36, 48, 92, 255) : IM_COL32(28, 36, 72, 255));
  const ImU32 border = active ? pal.accent : IM_COL32(150, 175, 230, 140);
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, 18.0f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), border, 18.0f, 0, active ? 2.0f : 1.2f);
  if (active) {
    dl->AddCircleFilled(ImVec2(pos.x + 14, pos.y + size.y * 0.5f), 3.5f, IM_COL32(255, 255, 255, 255), 12);
  }

  const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
  // Active: white on accent fill; idle: bright secondary (not dim purple)
  const ImU32 textCol = active ? IM_COL32(255, 255, 255, 255) : pal.text;
  dl->AddText(ImVec2(pos.x + (size.x - textSize.x) * 0.5f + (active ? 4 : 0), pos.y + (size.y - textSize.y) * 0.5f),
              textCol, text.c_str());

  ImGui::InvisibleButton("##nav", size);
  ImGui::PopID();
  return pressed;
}

bool primaryAction(const char* label, const ThemePalette& pal, ImVec2 size = ImVec2(140, 42)) {
  ImGui::PushID(label);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  const std::string text = displayLabel(label);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  // Solid accent fill + white label for WCAG-friendly contrast
  const ImU32 fill = hovered ? pal.accent : pal.accentGlow;
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, 21.0f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(255, 255, 255, 70), 21.0f, 0, 1.2f);
  const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
  dl->AddText(ImVec2(pos.x + (size.x - textSize.x) * 0.5f, pos.y + (size.y - textSize.y) * 0.5f),
              IM_COL32(255, 255, 255, 255), text.c_str());
  ImGui::InvisibleButton("##primary", size);
  ImGui::PopID();
  return pressed;
}

bool ghostAction(const char* label, const ThemePalette& pal, ImVec2 size = ImVec2(110, 42)) {
  ImGui::PushID(label);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  const std::string text = displayLabel(label);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                    hovered ? IM_COL32(42, 56, 110, 255) : IM_COL32(28, 36, 72, 255), 21.0f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), hovered ? pal.accent : IM_COL32(160, 180, 230, 150),
              21.0f, 0, 1.2f);
  const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
  dl->AddText(ImVec2(pos.x + (size.x - textSize.x) * 0.5f, pos.y + (size.y - textSize.y) * 0.5f), pal.text,
              text.c_str());
  ImGui::InvisibleButton("##ghost", size);
  ImGui::PopID();
  return pressed;
}

void drawOrbitalTimer(ImDrawList* dl, ImVec2 center, float radius, float progress, const ThemePalette& pal,
                      const char* timeText, const char* phaseText, float pulse) {
  // Outer glow rings
  dl->AddCircle(center, radius + 18.0f + pulse * 4.0f, pal.accentSoft, 128, 2.0f);
  dl->AddCircle(center, radius + 8.0f, IM_COL32(255, 255, 255, 18), 128, 1.0f);
  dl->AddCircle(center, radius, IM_COL32(40, 55, 110, 255), 128, 10.0f);

  const float start = -IM_PI * 0.5f;
  const float end = start + progress * IM_PI * 2.0f;
  if (progress > 0.001f) {
    dl->PathClear();
    dl->PathArcTo(center, radius, start, end, 64);
    dl->PathStroke(pal.accent, 0, 10.0f);
    // Leading tip
    const ImVec2 tip(center.x + std::cos(end) * radius, center.y + std::sin(end) * radius);
    dl->AddCircleFilled(tip, 7.0f, pal.accent, 16);
    dl->AddCircleFilled(tip, 3.0f, IM_COL32(255, 255, 255, 230), 12);
  }

  // Inner core disc
  dl->AddCircleFilled(center, radius - 22.0f, IM_COL32(8, 12, 28, 230), 64);
  dl->AddCircle(center, radius - 22.0f, pal.panelBorder, 64, 1.2f);

  ImFont* font = ImGui::GetFont();
  const float timeSize = 42.0f;
  const ImVec2 timeSz = font->CalcTextSizeA(timeSize, FLT_MAX, 0.0f, timeText);
  dl->AddText(font, timeSize, ImVec2(center.x - timeSz.x * 0.5f, center.y - timeSz.y * 0.65f), pal.text, timeText);

  const ImVec2 phaseSz = ImGui::CalcTextSize(phaseText);
  // Bright accent label with a soft dark plate behind for contrast on the ring core
  dl->AddRectFilled(ImVec2(center.x - phaseSz.x * 0.5f - 10, center.y + 14),
                    ImVec2(center.x + phaseSz.x * 0.5f + 10, center.y + 14 + phaseSz.y + 8),
                    IM_COL32(6, 10, 24, 200), 6.0f);
  dl->AddText(ImVec2(center.x - phaseSz.x * 0.5f, center.y + 18.0f), IM_COL32(255, 255, 255, 255), phaseText);
}

void drawHeader(AppController& app, const ThemePalette& pal) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  dl->AddText(ImGui::GetFont(), 26.0f, p, pal.text, "HELIX");
  dl->AddText(ImVec2(p.x + 92, p.y + 10), pal.muted, "// FOCUS PROTOCOL");
  ImGui::Dummy(ImVec2(0, 34));

  if (neonNavButton("Timer", app.screens().current() == ScreenId::Timer, pal)) {
    app.screens().navigateTo(ScreenId::Timer);
  }
  ImGui::SameLine();
  if (neonNavButton("Sessions", app.screens().current() == ScreenId::Sessions, pal)) {
    app.screens().navigateTo(ScreenId::Sessions);
  }
  ImGui::SameLine();
  if (neonNavButton("Settings", app.screens().current() == ScreenId::Settings, pal)) {
    app.screens().navigateTo(ScreenId::Settings);
  }
  ImGui::SameLine();
  if (neonNavButton("About", app.screens().current() == ScreenId::About, pal)) {
    app.screens().navigateTo(ScreenId::About);
  }
  ImGui::Dummy(ImVec2(0, 8));
}

void drawTimerScreen(AppController& app, const ThemePalette& pal, float t) {
  const auto snap = app.timer().snapshot();
  const auto settings = app.settings().get();
  const int display =
      snap.phase == TimerPhase::Idle ? settings.focusMinutes * 60 : snap.remainingSeconds;
  float progress = 0.0f;
  if (snap.totalSeconds > 0) {
    progress = 1.0f - static_cast<float>(snap.remainingSeconds) / static_cast<float>(snap.totalSeconds);
  } else if (snap.phase == TimerPhase::Idle) {
    progress = 0.0f;
  }

  ImGui::BeginChild("timer_panel", ImVec2(0, 0), false, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  drawPanel(dl, origin, ImVec2(origin.x + avail.x, origin.y + avail.y), pal);

  const ImVec2 center(origin.x + avail.x * 0.5f, origin.y + avail.y * 0.42f);
  const float radius = std::min(avail.x, avail.y) * 0.28f;
  const float pulse = 0.5f + 0.5f * std::sin(t * 2.4f);
  drawOrbitalTimer(dl, center, radius, progress, pal, formatTime(display).c_str(), phaseLabel(snap.phase), pulse);

  // Status chips
  char chipA[64];
  char chipB[64];
  std::snprintf(chipA, sizeof(chipA), "CYCLES  %d", snap.completedFocusCount);
  std::snprintf(chipB, sizeof(chipB), "SIGNAL  %s", snap.running ? "LIVE" : "IDLE");
  const ImVec2 chipPos(origin.x + 28, origin.y + avail.y - 110);
  dl->AddRectFilled(chipPos, ImVec2(chipPos.x + 150, chipPos.y + 30), IM_COL32(24, 34, 72, 255), 8.0f);
  dl->AddRect(chipPos, ImVec2(chipPos.x + 150, chipPos.y + 30), IM_COL32(160, 180, 230, 120), 8.0f);
  dl->AddText(ImVec2(chipPos.x + 12, chipPos.y + 7), pal.text, chipA);
  dl->AddRectFilled(ImVec2(chipPos.x + 160, chipPos.y), ImVec2(chipPos.x + 330, chipPos.y + 30),
                    IM_COL32(24, 34, 72, 255), 8.0f);
  dl->AddRect(ImVec2(chipPos.x + 160, chipPos.y), ImVec2(chipPos.x + 330, chipPos.y + 30),
              IM_COL32(160, 180, 230, 120), 8.0f);
  dl->AddCircleFilled(ImVec2(chipPos.x + 178, chipPos.y + 15), 4.5f, snap.running ? pal.ok : IM_COL32(210, 220, 240, 255),
                      10);
  dl->AddText(ImVec2(chipPos.x + 190, chipPos.y + 7), pal.text, chipB);

  ImGui::SetCursorScreenPos(ImVec2(origin.x + avail.x * 0.5f - 180, origin.y + avail.y - 70));
  if (snap.phase == TimerPhase::Idle) {
    if (primaryAction("Start focus", pal)) app.performAction("start");
    ImGui::SameLine();
    if (ghostAction("Start break", pal)) app.performAction("start_break");
  } else if (snap.running) {
    if (primaryAction("Pause", pal)) app.performAction("pause");
    ImGui::SameLine();
    if (ghostAction("Skip", pal)) app.performAction("skip");
    ImGui::SameLine();
    if (ghostAction("Reset", pal)) app.performAction("reset");
  } else if (snap.phase == TimerPhase::Paused) {
    if (primaryAction("Resume", pal)) app.performAction("resume");
    ImGui::SameLine();
    if (ghostAction("Reset", pal)) app.performAction("reset");
  }

  ImGui::EndChild();
}

void drawSessionsScreen(AppController& app, const ThemePalette& pal) {
  ImGui::BeginChild("sessions_panel", ImVec2(0, 0), false);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  drawPanel(dl, origin, ImVec2(origin.x + avail.x, origin.y + avail.y), pal);

  ImGui::SetCursorScreenPos(ImVec2(origin.x + 24, origin.y + 22));
  ImGui::PushFont(ImGui::GetFont());
  dl->AddText(ImGui::GetFont(), 22.0f, ImGui::GetCursorScreenPos(), pal.text, "SESSION LOG");
  ImGui::Dummy(ImVec2(0, 28));
  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "Total focus  ·  %s",
                     formatTime(app.sessions().totalFocusSeconds()).c_str());
  ImGui::SameLine(0, 24);
  if (ghostAction("Clear history", pal, ImVec2(130, 34))) app.performAction("clear");

  ImGui::Dummy(ImVec2(0, 8));
  if (app.sessions().size() == 0) {
    ImGui::TextColored(ImVec4(0.78f, 0.84f, 0.96f, 1), "No telemetry yet. Complete a focus lock to archive a cycle.");
  } else {
    for (const auto& s : app.sessions().all()) {
      const ImVec2 row = ImGui::GetCursorScreenPos();
      dl->AddRectFilled(row, ImVec2(row.x + avail.x - 48, row.y + 44), IM_COL32(18, 24, 52, 220), 10.0f);
      dl->AddRect(row, ImVec2(row.x + avail.x - 48, row.y + 44), pal.panelBorder, 10.0f);
      dl->AddCircleFilled(ImVec2(row.x + 18, row.y + 22), 5.0f, s.completed ? pal.ok : pal.danger, 12);
      char line[192];
      std::snprintf(line, sizeof(line), "%s   %s   ·   %ds", s.id.c_str(), s.label.c_str(), s.focusSeconds);
      dl->AddText(ImVec2(row.x + 36, row.y + 14), pal.text, line);
      ImGui::Dummy(ImVec2(avail.x - 48, 52));
    }
  }
  ImGui::PopFont();
  ImGui::EndChild();
}

void drawSettingsScreen(AppController& app, const ThemePalette& pal) {
  const auto s = app.settings().get();
  ImGui::BeginChild("settings_panel", ImVec2(0, 0), false);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  drawPanel(dl, origin, ImVec2(origin.x + avail.x, origin.y + avail.y), pal);

  ImGui::SetCursorScreenPos(ImVec2(origin.x + 24, origin.y + 22));
  dl->AddText(ImGui::GetFont(), 22.0f, ImGui::GetCursorScreenPos(), pal.text, "SYSTEM CONFIG");
  ImGui::Dummy(ImVec2(0, 36));

  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "FOCUS LENGTH");
  ImGui::Text("%d min", s.focusMinutes);
  ImGui::SameLine();
  if (ghostAction("-##focus", pal, ImVec2(42, 34))) app.performAction("focus_minus");
  ImGui::SameLine();
  if (ghostAction("+##focus", pal, ImVec2(42, 34))) app.performAction("focus_plus");

  ImGui::Dummy(ImVec2(0, 6));
  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "BREAK LENGTH");
  ImGui::Text("%d min", s.breakMinutes);
  ImGui::SameLine();
  if (ghostAction("-##break", pal, ImVec2(42, 34))) app.performAction("break_minus");
  ImGui::SameLine();
  if (ghostAction("+##break", pal, ImVec2(42, 34))) app.performAction("break_plus");

  ImGui::Dummy(ImVec2(0, 6));
  bool sound = s.soundEnabled;
  if (ImGui::Checkbox("Acoustic cue on phase complete", &sound) && sound != s.soundEnabled) {
    app.performAction("toggle_sound");
  }

  ImGui::Dummy(ImVec2(0, 10));
  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "CHROMATIC FIELD");
  ImGui::Dummy(ImVec2(0, 4));
  if (s.theme == "ember" ? primaryAction("Plasma##theme", pal, ImVec2(100, 36))
                         : ghostAction("Plasma##theme", pal, ImVec2(100, 36))) {
    app.performAction("theme_ember");
  }
  ImGui::SameLine();
  if (s.theme == "frost" ? primaryAction("Cryo##theme", pal, ImVec2(100, 36))
                         : ghostAction("Cryo##theme", pal, ImVec2(100, 36))) {
    app.performAction("theme_frost");
  }
  ImGui::SameLine();
  if (s.theme == "moss" ? primaryAction("Ion##theme", pal, ImVec2(100, 36))
                        : ghostAction("Ion##theme", pal, ImVec2(100, 36))) {
    app.performAction("theme_moss");
  }

  ImGui::EndChild();
}

void drawAboutScreen(const ThemePalette& pal) {
  ImGui::BeginChild("about_panel", ImVec2(0, 0), false);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  drawPanel(dl, origin, ImVec2(origin.x + avail.x, origin.y + avail.y), pal);

  ImGui::SetCursorScreenPos(ImVec2(origin.x + 24, origin.y + 22));
  dl->AddText(ImGui::GetFont(), 22.0f, ImGui::GetCursorScreenPos(), pal.text, "ABOUT HELIX");
  ImGui::Dummy(ImVec2(0, 40));
  ImGui::TextColored(pal.accentVec, "HELIX FOCUS TIMER");
  ImGui::Text("Version %s", HELIX_VERSION);
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::PushTextWrapPos(origin.x + avail.x - 40);
  ImGui::TextWrapped(
      "A native desktop chronograph for deep work. Orbital progress, session telemetry, and "
      "chromatic fields — tuned for macOS, Windows, and Linux.");
  ImGui::PopTextWrapPos();
  ImGui::Dummy(ImVec2(0, 16));
  ImGui::TextColored(ImVec4(0.55f, 0.65f, 0.82f, 1), "PLATFORM");
#if defined(HELIX_PLATFORM_MACOS)
  ImGui::TextUnformatted("macOS");
#elif defined(HELIX_PLATFORM_WINDOWS)
  ImGui::TextUnformatted("Windows");
#else
  ImGui::TextUnformatted("Linux");
#endif
  ImGui::EndChild();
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

  GLFWwindow* window = glfwCreateWindow(920, 640, title, nullptr, nullptr);
  if (!window) {
    std::fprintf(stderr, "helix: failed to create window\n");
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.FontGlobalScale = 1.12f;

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

    const auto pal = paletteFor(app.settings().get().theme);
    applyFuturisticStyle(ImGui::GetStyle(), pal);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImVec2 display = io.DisplaySize;
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    drawBackdrop(bg, ImVec2(0, 0), display, pal, static_cast<float>(now));

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(display);
    ImGui::Begin("Helix", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoBackground);

    drawHeader(app, pal);

    switch (app.screens().current()) {
      case ScreenId::Timer:
        drawTimerScreen(app, pal, static_cast<float>(now));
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

    ImGui::End();
    ImGui::Render();

    int displayW = 0, displayH = 0;
    glfwGetFramebufferSize(window, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(0.02f, 0.03f, 0.07f, 1.0f);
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
