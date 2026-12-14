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

constexpr float kPad = 28.0f;
constexpr float kGap = 12.0f;
constexpr float kRowH = 40.0f;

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
  p.panel = IM_COL32(16, 22, 48, 240);
  p.panelBorder = IM_COL32(130, 165, 255, 110);
  p.surface = IM_COL32(26, 36, 72, 255);
  p.text = IM_COL32(248, 250, 255, 255);
  p.muted = IM_COL32(186, 200, 230, 255);
  p.danger = IM_COL32(255, 110, 140, 255);
  p.ok = IM_COL32(90, 255, 210, 255);

  if (theme == "frost") {
    p.accentVec = ImVec4(0.40f, 0.88f, 1.0f, 1.0f);
    p.accent = IM_COL32(80, 225, 255, 255);
    p.accentSoft = IM_COL32(80, 225, 255, 50);
    p.accentGlow = IM_COL32(40, 150, 210, 255);
  } else if (theme == "moss") {
    p.accentVec = ImVec4(0.40f, 1.0f, 0.75f, 1.0f);
    p.accent = IM_COL32(80, 255, 190, 255);
    p.accentSoft = IM_COL32(80, 255, 190, 50);
    p.accentGlow = IM_COL32(30, 160, 120, 255);
  } else {
    p.accentVec = ImVec4(1.0f, 0.45f, 0.78f, 1.0f);
    p.accent = IM_COL32(255, 95, 190, 255);
    p.accentSoft = IM_COL32(255, 95, 190, 50);
    p.accentGlow = IM_COL32(190, 50, 130, 255);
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
  style.ChildRounding = 18.0f;
  style.FrameRounding = 10.0f;
  style.WindowBorderSize = 0.0f;
  style.FrameBorderSize = 0.0f;
  style.ItemSpacing = ImVec2(10, 10);
  style.ItemInnerSpacing = ImVec2(8, 6);
  style.WindowPadding = ImVec2(24, 20);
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
  dl->AddCircleFilled(ImVec2(origin.x + size.x * 0.15f, origin.y + size.y * 0.2f), size.x * 0.26f, pal.accentSoft, 64);
  dl->AddCircleFilled(ImVec2(origin.x + size.x * 0.85f, origin.y + size.y * 0.75f), size.x * 0.32f,
                      IM_COL32(70, 50, 180, 30), 64);
  const float gridY0 = origin.y + size.y * 0.68f;
  for (int i = 0; i < 10; ++i) {
    const float y = gridY0 + i * i * 2.0f;
    if (y > origin.y + size.y) break;
    dl->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + size.x, y), IM_COL32(90, 140, 255, 18 + i), 1.0f);
  }
  const float scan = origin.y + std::fmod(t * 36.0f, size.y);
  dl->AddRectFilled(ImVec2(origin.x, scan), ImVec2(origin.x + size.x, scan + 1.5f), IM_COL32(140, 200, 255, 28));
}

struct PanelScope {
  ImVec2 origin{};
  ImVec2 size{};
  ImVec2 contentMin{};
  ImVec2 contentMax{};
  float contentW = 0.0f;
};

PanelScope beginPanel(const char* id, const ThemePalette& pal) {
  ImGui::BeginChild(id, ImVec2(0, 0), false, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  PanelScope s;
  s.origin = ImGui::GetCursorScreenPos();
  s.size = ImGui::GetContentRegionAvail();
  const ImVec2 max(s.origin.x + s.size.x, s.origin.y + s.size.y);
  dl->AddRectFilled(s.origin, max, pal.panel, 18.0f);
  dl->AddRect(s.origin, max, pal.panelBorder, 18.0f, 0, 1.4f);
  const float tick = 14.0f;
  dl->AddLine(ImVec2(s.origin.x + 10, s.origin.y + 3), ImVec2(s.origin.x + 10 + tick, s.origin.y + 3), pal.accent, 2.0f);
  dl->AddLine(ImVec2(s.origin.x + 3, s.origin.y + 10), ImVec2(s.origin.x + 3, s.origin.y + 10 + tick), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 10 - tick, max.y - 3), ImVec2(max.x - 10, max.y - 3), pal.accent, 2.0f);
  dl->AddLine(ImVec2(max.x - 3, max.y - 10 - tick), ImVec2(max.x - 3, max.y - 10), pal.accent, 2.0f);

  s.contentMin = ImVec2(s.origin.x + kPad, s.origin.y + kPad);
  s.contentMax = ImVec2(max.x - kPad, max.y - kPad);
  s.contentW = s.contentMax.x - s.contentMin.x;
  ImGui::SetCursorScreenPos(s.contentMin);
  ImGui::PushItemWidth(s.contentW);
  return s;
}

void endPanel() {
  ImGui::PopItemWidth();
  ImGui::EndChild();
}

bool pillButton(const char* label, const ThemePalette& pal, ImVec2 size, bool primary) {
  ImGui::PushID(label);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  const std::string text = displayLabel(label);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  ImU32 fill;
  ImU32 border;
  ImU32 textCol = IM_COL32(255, 255, 255, 255);
  if (primary) {
    fill = hovered ? pal.accent : pal.accentGlow;
    border = IM_COL32(255, 255, 255, 80);
  } else {
    fill = hovered ? IM_COL32(42, 56, 110, 255) : pal.surface;
    border = hovered ? pal.accent : IM_COL32(160, 180, 230, 150);
  }
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, size.y * 0.5f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), border, size.y * 0.5f, 0, 1.2f);
  const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
  dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f), textCol, text.c_str());
  ImGui::InvisibleButton("##pill", size);
  ImGui::PopID();
  return pressed;
}

bool navTab(const char* label, bool active, const ThemePalette& pal) {
  ImGui::PushID(label);
  const ImVec2 size(108, 38);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool hovered = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
  const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImU32 fill = active ? pal.accentGlow : (hovered ? IM_COL32(36, 48, 92, 255) : pal.surface);
  const ImU32 border = active ? pal.accent : IM_COL32(150, 175, 230, 130);
  dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), fill, 19.0f);
  dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), border, 19.0f, 0, active ? 2.0f : 1.2f);
  if (active) {
    dl->AddCircleFilled(ImVec2(pos.x + 16, pos.y + size.y * 0.5f), 3.5f, IM_COL32(255, 255, 255, 255), 12);
  }
  const ImVec2 ts = ImGui::CalcTextSize(label);
  dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f + (active ? 6.0f : 0.0f), pos.y + (size.y - ts.y) * 0.5f),
              IM_COL32(255, 255, 255, 255), label);
  ImGui::InvisibleButton("##nav", size);
  ImGui::PopID();
  return pressed;
}

void sectionTitle(const char* title, const ThemePalette& pal) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  dl->AddText(ImGui::GetFont(), 22.0f, p, pal.text, title);
  ImGui::Dummy(ImVec2(0, 30));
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

void drawHeader(AppController& app, const ThemePalette& pal) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  dl->AddText(ImGui::GetFont(), 28.0f, p, pal.text, "HELIX");
  dl->AddText(ImVec2(p.x + 98, p.y + 11), pal.muted, "// FOCUS PROTOCOL");
  ImGui::Dummy(ImVec2(0, 40));

  if (navTab("Timer", app.screens().current() == ScreenId::Timer, pal)) app.screens().navigateTo(ScreenId::Timer);
  ImGui::SameLine(0, 10);
  if (navTab("Sessions", app.screens().current() == ScreenId::Sessions, pal))
    app.screens().navigateTo(ScreenId::Sessions);
  ImGui::SameLine(0, 10);
  if (navTab("Settings", app.screens().current() == ScreenId::Settings, pal))
    app.screens().navigateTo(ScreenId::Settings);
  ImGui::SameLine(0, 10);
  if (navTab("About", app.screens().current() == ScreenId::About, pal)) app.screens().navigateTo(ScreenId::About);
  ImGui::Dummy(ImVec2(0, 16));
}

void drawTimerScreen(AppController& app, const ThemePalette& pal, float t) {
  const auto snap = app.timer().snapshot();
  const auto settings = app.settings().get();
  const int display = snap.phase == TimerPhase::Idle ? settings.focusMinutes * 60 : snap.remainingSeconds;
  float progress = 0.0f;
  if (snap.totalSeconds > 0) {
    progress = 1.0f - static_cast<float>(snap.remainingSeconds) / static_cast<float>(snap.totalSeconds);
  }

  const PanelScope panel = beginPanel("timer_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  // Orbital chronograph centered in upper content area
  const float footerH = 88.0f;
  const ImVec2 center(panel.contentMin.x + panel.contentW * 0.5f,
                      panel.contentMin.y + (panel.contentMax.y - panel.contentMin.y - footerH) * 0.48f);
  const float radius = std::min(panel.contentW, panel.contentMax.y - panel.contentMin.y - footerH) * 0.30f;
  const float pulse = 0.5f + 0.5f * std::sin(t * 2.4f);
  drawOrbitalTimer(dl, center, radius, progress, pal, formatTime(display).c_str(), phaseLabel(snap.phase), pulse);

  // Footer strip: chips left, actions right — one baseline
  const float footerY = panel.contentMax.y - footerH + 8.0f;
  const ImVec2 stripMin(panel.contentMin.x, footerY);
  const ImVec2 stripMax(panel.contentMax.x, panel.contentMax.y);
  dl->AddRectFilled(stripMin, stripMax, IM_COL32(10, 14, 32, 180), 14.0f);
  dl->AddLine(stripMin, ImVec2(stripMax.x, stripMin.y), IM_COL32(130, 165, 255, 70), 1.0f);

  char chipA[64];
  char chipB[64];
  std::snprintf(chipA, sizeof(chipA), "CYCLES  %d", snap.completedFocusCount);
  std::snprintf(chipB, sizeof(chipB), "SIGNAL  %s", snap.running ? "LIVE" : "IDLE");

  const float chipY = footerY + (footerH - 36.0f) * 0.5f;
  ImGui::SetCursorScreenPos(ImVec2(panel.contentMin.x + 14, chipY));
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
    dl->AddCircleFilled(ImVec2(c0.x + 18, c0.y + 18), 4.5f,
                        snap.running ? pal.ok : IM_COL32(210, 220, 240, 255), 10);
    dl->AddText(ImVec2(c0.x + 32, c0.y + 10), pal.text, chipB);
    ImGui::Dummy(ImVec2(150, 36));
  }

  // Actions aligned to the right of the footer
  const float actionsW = snap.phase == TimerPhase::Idle ? 140.0f + 10.0f + 120.0f
                         : snap.running                 ? 110.0f + 10.0f + 100.0f + 10.0f + 100.0f
                                                        : 110.0f + 10.0f + 100.0f;
  ImGui::SetCursorScreenPos(ImVec2(panel.contentMax.x - actionsW - 14, chipY));
  if (snap.phase == TimerPhase::Idle) {
    if (pillButton("Start focus", pal, ImVec2(140, 36), true)) app.performAction("start");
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

  endPanel();
}

void drawSessionsScreen(AppController& app, const ThemePalette& pal) {
  const PanelScope panel = beginPanel("sessions_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  sectionTitle("SESSION LOG", pal);

  // Toolbar row: meta + clear — vertically centered together
  const ImVec2 rowStart = ImGui::GetCursorScreenPos();
  dl->AddRectFilled(rowStart, ImVec2(rowStart.x + panel.contentW, rowStart.y + kRowH + 8),
                    IM_COL32(12, 16, 36, 160), 12.0f);
  ImGui::SetCursorScreenPos(ImVec2(rowStart.x + 14, rowStart.y + 10));
  char meta[96];
  std::snprintf(meta, sizeof(meta), "Total focus  ·  %s", formatTime(app.sessions().totalFocusSeconds()).c_str());
  const ImVec2 metaSz = ImGui::CalcTextSize(meta);
  dl->AddText(ImVec2(rowStart.x + 14, rowStart.y + (kRowH + 8 - metaSz.y) * 0.5f), pal.muted, meta);

  ImGui::SetCursorScreenPos(ImVec2(rowStart.x + panel.contentW - 140, rowStart.y + (kRowH + 8 - 34) * 0.5f));
  if (pillButton("Clear history", pal, ImVec2(126, 34), false)) app.performAction("clear");
  ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + kRowH + 8 + kGap));

  if (app.sessions().size() == 0) {
    // Designed empty state
    const float boxH = 180.0f;
    const ImVec2 boxMin = ImGui::GetCursorScreenPos();
    const ImVec2 boxMax(boxMin.x + panel.contentW, boxMin.y + boxH);
    dl->AddRectFilled(boxMin, boxMax, pal.surface, 14.0f);
    dl->AddRect(boxMin, boxMax, IM_COL32(160, 180, 230, 90), 14.0f, 0, 1.2f);
    const ImVec2 mid(boxMin.x + panel.contentW * 0.5f, boxMin.y + 52);
    dl->AddCircleFilled(mid, 22.0f, pal.accentSoft, 32);
    dl->AddCircle(mid, 22.0f, pal.accent, 32, 2.0f);
    dl->AddText(ImVec2(mid.x - 5, mid.y - 8), pal.accent, "+");
    const char* title = "No sessions yet";
    const char* body = "Complete a focus lock on the Timer screen to archive a cycle here.";
    const ImVec2 tsz = ImGui::CalcTextSize(title);
    dl->AddText(ImVec2(mid.x - tsz.x * 0.5f, mid.y + 36), pal.text, title);
    const ImVec2 bsz = ImGui::CalcTextSize(body);
    dl->AddText(ImVec2(mid.x - bsz.x * 0.5f, mid.y + 60), pal.muted, body);
    ImGui::Dummy(ImVec2(panel.contentW, boxH));
  } else {
    for (const auto& s : app.sessions().all()) {
      const ImVec2 row = ImGui::GetCursorScreenPos();
      const float h = 52.0f;
      dl->AddRectFilled(row, ImVec2(row.x + panel.contentW, row.y + h), pal.surface, 12.0f);
      dl->AddRect(row, ImVec2(row.x + panel.contentW, row.y + h), IM_COL32(160, 180, 230, 80), 12.0f);
      dl->AddCircleFilled(ImVec2(row.x + 22, row.y + h * 0.5f), 5.0f, s.completed ? pal.ok : pal.danger, 12);
      char line[192];
      std::snprintf(line, sizeof(line), "%s    %s", s.id.c_str(), s.label.c_str());
      dl->AddText(ImVec2(row.x + 40, row.y + 10), pal.text, line);
      char dur[32];
      std::snprintf(dur, sizeof(dur), "%s", formatTime(s.focusSeconds).c_str());
      const ImVec2 dsz = ImGui::CalcTextSize(dur);
      dl->AddText(ImVec2(row.x + panel.contentW - dsz.x - 18, row.y + (h - dsz.y) * 0.5f), pal.muted, dur);
      ImGui::Dummy(ImVec2(panel.contentW, h + 8));
    }
  }

  endPanel();
}

void settingStepperRow(const char* caption, int value, const char* unit, const char* minusId, const char* plusId,
                       const ThemePalette& pal, float width, const char* minusAction, const char* plusAction,
                       AppController& app) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 row = ImGui::GetCursorScreenPos();
  const float h = 64.0f;
  dl->AddRectFilled(row, ImVec2(row.x + width, row.y + h), pal.surface, 14.0f);
  dl->AddRect(row, ImVec2(row.x + width, row.y + h), IM_COL32(160, 180, 230, 90), 14.0f);
  dl->AddText(ImVec2(row.x + 18, row.y + 12), pal.muted, caption);
  char val[32];
  std::snprintf(val, sizeof(val), "%d %s", value, unit);
  dl->AddText(ImGui::GetFont(), 20.0f, ImVec2(row.x + 18, row.y + 32), pal.text, val);

  ImGui::SetCursorScreenPos(ImVec2(row.x + width - 108, row.y + (h - 34) * 0.5f));
  if (pillButton(minusId, pal, ImVec2(42, 34), false)) app.performAction(minusAction);
  ImGui::SameLine(0, 8);
  if (pillButton(plusId, pal, ImVec2(42, 34), false)) app.performAction(plusAction);
  ImGui::SetCursorScreenPos(ImVec2(row.x, row.y + h + kGap));
}

void drawSettingsScreen(AppController& app, const ThemePalette& pal) {
  const auto s = app.settings().get();
  const PanelScope panel = beginPanel("settings_panel", pal);

  sectionTitle("SYSTEM CONFIG", pal);

  settingStepperRow("FOCUS LENGTH", s.focusMinutes, "min", "-##focus", "+##focus", pal, panel.contentW,
                    "focus_minus", "focus_plus", app);
  settingStepperRow("BREAK LENGTH", s.breakMinutes, "min", "-##break", "+##break", pal, panel.contentW,
                    "break_minus", "break_plus", app);

  // Sound card
  {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 row = ImGui::GetCursorScreenPos();
    const float h = 56.0f;
    dl->AddRectFilled(row, ImVec2(row.x + panel.contentW, row.y + h), pal.surface, 14.0f);
    dl->AddRect(row, ImVec2(row.x + panel.contentW, row.y + h), IM_COL32(160, 180, 230, 90), 14.0f);
    ImGui::SetCursorScreenPos(ImVec2(row.x + 18, row.y + (h - ImGui::GetFrameHeight()) * 0.5f));
    bool sound = s.soundEnabled;
    if (ImGui::Checkbox("Acoustic cue on phase complete", &sound) && sound != s.soundEnabled) {
      app.performAction("toggle_sound");
    }
    ImGui::SetCursorScreenPos(ImVec2(row.x, row.y + h + kGap));
  }

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "CHROMATIC FIELD");
  ImGui::Dummy(ImVec2(0, 6));
  if (s.theme == "ember" ? pillButton("Plasma##theme", pal, ImVec2(110, 38), true)
                         : pillButton("Plasma##theme", pal, ImVec2(110, 38), false)) {
    app.performAction("theme_ember");
  }
  ImGui::SameLine(0, 10);
  if (s.theme == "frost" ? pillButton("Cryo##theme", pal, ImVec2(110, 38), true)
                         : pillButton("Cryo##theme", pal, ImVec2(110, 38), false)) {
    app.performAction("theme_frost");
  }
  ImGui::SameLine(0, 10);
  if (s.theme == "moss" ? pillButton("Ion##theme", pal, ImVec2(110, 38), true)
                        : pillButton("Ion##theme", pal, ImVec2(110, 38), false)) {
    app.performAction("theme_moss");
  }

  endPanel();
}

void drawAboutScreen(const ThemePalette& pal) {
  const PanelScope panel = beginPanel("about_panel", pal);
  ImDrawList* dl = ImGui::GetWindowDrawList();

  sectionTitle("ABOUT HELIX", pal);

  dl->AddRectFilled(ImGui::GetCursorScreenPos(),
                    ImVec2(ImGui::GetCursorScreenPos().x + panel.contentW, ImGui::GetCursorScreenPos().y + 160),
                    pal.surface, 14.0f);
  const ImVec2 card = ImGui::GetCursorScreenPos();
  dl->AddRect(card, ImVec2(card.x + panel.contentW, card.y + 160), IM_COL32(160, 180, 230, 90), 14.0f);
  ImGui::SetCursorScreenPos(ImVec2(card.x + 20, card.y + 20));
  ImGui::TextColored(pal.accentVec, "HELIX FOCUS TIMER");
  ImGui::Text("Version %s", HELIX_VERSION);
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::PushTextWrapPos(card.x + panel.contentW - 20);
  ImGui::TextWrapped(
      "A native desktop chronograph for deep work. Orbital progress, session telemetry, and "
      "chromatic fields — tuned for macOS, Windows, and Linux.");
  ImGui::PopTextWrapPos();
  ImGui::SetCursorScreenPos(ImVec2(card.x, card.y + 172));

  ImGui::TextColored(ImVec4(0.82f, 0.88f, 1.0f, 1), "PLATFORM");
#if defined(HELIX_PLATFORM_MACOS)
  ImGui::TextUnformatted("macOS");
#elif defined(HELIX_PLATFORM_WINDOWS)
  ImGui::TextUnformatted("Windows");
#else
  ImGui::TextUnformatted("Linux");
#endif

  endPanel();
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

  GLFWwindow* window = glfwCreateWindow(960, 680, title, nullptr, nullptr);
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
    applyStyle(ImGui::GetStyle(), pal);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImVec2 display = io.DisplaySize;
    drawBackdrop(ImGui::GetBackgroundDrawList(), ImVec2(0, 0), display, pal, static_cast<float>(now));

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
