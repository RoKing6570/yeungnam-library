#pragma once

#include <string>

#ifdef CHEONGUN_HAS_IMGUI
#include "imgui.h"
#endif

namespace cheongun {

enum class IconType {
    Home,
    Members,
    Attendance,
    Calendar,
    Book,
    Console,
    Theme,
    Collapse,
    Expand
};

inline IconType parse_icon_key(const std::string& key) {
    if (key == "home") return IconType::Home;
    if (key == "members") return IconType::Members;
    if (key == "attendance") return IconType::Attendance;
    if (key == "calendar") return IconType::Calendar;
    if (key == "book") return IconType::Book;
    if (key == "console") return IconType::Console;
    if (key == "theme") return IconType::Theme;
    if (key == "collapse") return IconType::Collapse;
    if (key == "expand") return IconType::Expand;
    return IconType::Home;
}

#ifdef CHEONGUN_HAS_IMGUI
inline void draw_vector_icon(ImDrawList* dl, IconType icon, ImVec2 center, float size, ImU32 color) {
    if (!dl) return;
    const float r = size * 0.44f;
    const float t = 1.6f;

    switch (icon) {
        case IconType::Home: {
            dl->AddTriangle(
                ImVec2(center.x, center.y - r),
                ImVec2(center.x - r, center.y - r * 0.1f),
                ImVec2(center.x + r, center.y - r * 0.1f),
                color, t);
            dl->AddRect(
                ImVec2(center.x - r * 0.65f, center.y - r * 0.1f),
                ImVec2(center.x + r * 0.65f, center.y + r * 0.85f),
                color, 2.0f, 0, t);
            break;
        }
        case IconType::Members: {
            dl->AddCircle(ImVec2(center.x, center.y - r * 0.35f), r * 0.36f, color, 20, t);
            dl->PathArcTo(ImVec2(center.x, center.y + r * 0.95f), r * 0.72f, 3.4f, 6.02f, 16);
            dl->PathStroke(color, 0, t);
            break;
        }
        case IconType::Attendance: {
            dl->AddCircle(center, r * 0.85f, color, 24, t);
            dl->AddLine(center, ImVec2(center.x, center.y - r * 0.45f), color, t);
            dl->AddLine(center, ImVec2(center.x + r * 0.42f, center.y + r * 0.12f), color, t);
            break;
        }
        case IconType::Calendar: {
            dl->AddRect(ImVec2(center.x - r * 0.8f, center.y - r * 0.65f),
                        ImVec2(center.x + r * 0.8f, center.y + r * 0.8f), color, 3.0f, 0, t);
            dl->AddLine(ImVec2(center.x - r * 0.8f, center.y - r * 0.15f),
                        ImVec2(center.x + r * 0.8f, center.y - r * 0.15f), color, t);
            break;
        }
        case IconType::Book: {
            dl->AddRect(ImVec2(center.x - r * 0.75f, center.y - r * 0.8f),
                        ImVec2(center.x + r * 0.75f, center.y + r * 0.8f), color, 2.0f, 0, t);
            dl->AddLine(ImVec2(center.x - r * 0.35f, center.y - r * 0.8f),
                        ImVec2(center.x - r * 0.35f, center.y + r * 0.8f), color, t);
            break;
        }
        case IconType::Console: {
            dl->AddRect(ImVec2(center.x - r * 0.85f, center.y - r * 0.68f),
                        ImVec2(center.x + r * 0.85f, center.y + r * 0.68f), color, 3.0f, 0, t);
            dl->AddLine(ImVec2(center.x - r * 0.45f, center.y - r * 0.2f),
                        ImVec2(center.x - r * 0.15f, center.y), color, t);
            dl->AddLine(ImVec2(center.x - r * 0.15f, center.y),
                        ImVec2(center.x - r * 0.45f, center.y + r * 0.2f), color, t);
            dl->AddLine(ImVec2(center.x, center.y + r * 0.22f),
                        ImVec2(center.x + r * 0.45f, center.y + r * 0.22f), color, t);
            break;
        }
        case IconType::Theme: {
            dl->AddCircle(center, r * 0.55f, color, 20, t);
            dl->AddCircleFilled(ImVec2(center.x + r * 0.15f, center.y), r * 0.28f, color, 16);
            break;
        }
        case IconType::Collapse: {
            dl->AddLine(ImVec2(center.x + r * 0.25f, center.y - r * 0.55f),
                        ImVec2(center.x - r * 0.35f, center.y), color, t);
            dl->AddLine(ImVec2(center.x - r * 0.35f, center.y),
                        ImVec2(center.x + r * 0.25f, center.y + r * 0.55f), color, t);
            break;
        }
        case IconType::Expand: {
            dl->AddLine(ImVec2(center.x - r * 0.25f, center.y - r * 0.55f),
                        ImVec2(center.x + r * 0.35f, center.y), color, t);
            dl->AddLine(ImVec2(center.x + r * 0.35f, center.y),
                        ImVec2(center.x - r * 0.25f, center.y + r * 0.55f), color, t);
            break;
        }
    }
}
#endif

}  // namespace cheongun
