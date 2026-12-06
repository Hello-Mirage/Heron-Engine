#include "hrnpch.h"
#include "UISystem.h"
#include <algorithm>

namespace Heron {

    std::vector<UIElement> UISystem::s_Elements;
    int UISystem::s_ViewportWidth = 1280;
    int UISystem::s_ViewportHeight = 720;
    float UISystem::s_MouseX = 0.0f;
    float UISystem::s_MouseY = 0.0f;
    bool UISystem::s_MouseDown = false;
    bool UISystem::s_MouseJustClicked = false;

    void UISystem::BeginFrame()
    {
        s_Elements.clear();
    }

    void UISystem::Clear()
    {
        s_Elements.clear();
        s_MouseJustClicked = false;
    }

    void UISystem::SetViewportSize(int width, int height)
    {
        s_ViewportWidth = std::max(1, width);
        s_ViewportHeight = std::max(1, height);
    }

    int UISystem::GetViewportWidth() { return s_ViewportWidth; }
    int UISystem::GetViewportHeight() { return s_ViewportHeight; }

    void UISystem::SetMouseState(float x, float y, bool isDown, bool justClicked)
    {
        s_MouseX = x;
        s_MouseY = y;
        s_MouseDown = isDown;
        if (justClicked) s_MouseJustClicked = true;
    }

    void UISystem::ConsumeClick()
    {
        s_MouseJustClicked = false;
    }

    void UISystem::Panel(float x, float y, float w, float h,
                         float r, float g, float b, float a, float radius)
    {
        UIElement el;
        el.Type = UIElementType::Panel;
        el.X = x; el.Y = y; el.Width = w; el.Height = h;
        el.Radius = radius;
        el.Color[0] = r; el.Color[1] = g; el.Color[2] = b; el.Color[3] = a;
        s_Elements.push_back(std::move(el));
    }

    void UISystem::Text(const std::string& text, float x, float y, float fontSize,
                        float r, float g, float b, float a)
    {
        UIElement el;
        el.Type = UIElementType::Text;
        el.Text = text;
        el.X = x; el.Y = y;
        el.FontSize = fontSize;
        el.Color[0] = r; el.Color[1] = g; el.Color[2] = b; el.Color[3] = a;
        s_Elements.push_back(std::move(el));
    }

    void UISystem::ProgressBar(float x, float y, float w, float h, float value01,
                               float r, float g, float b, float a)
    {
        UIElement el;
        el.Type = UIElementType::ProgressBar;
        el.X = x; el.Y = y; el.Width = w; el.Height = h;
        el.Value = std::clamp(value01, 0.0f, 1.0f);
        el.Color[0] = r; el.Color[1] = g; el.Color[2] = b; el.Color[3] = a;
        s_Elements.push_back(std::move(el));
    }

    bool UISystem::Button(const std::string& label, float x, float y, float w, float h)
    {
        bool hovered = (s_MouseX >= x && s_MouseX <= x + w && s_MouseY >= y && s_MouseY <= y + h);
        bool clicked = hovered && s_MouseJustClicked;

        UIElement el;
        el.Type = UIElementType::Button;
        el.Text = label;
        el.X = x; el.Y = y; el.Width = w; el.Height = h;
        el.Hovered = hovered;
        s_Elements.push_back(std::move(el));

        return clicked;
    }

    void UISystem::Crosshair(float size, float thickness,
                             float r, float g, float b, float a)
    {
        UIElement el;
        el.Type = UIElementType::Crosshair;
        el.Width = size;
        el.Height = thickness;
        el.Color[0] = r; el.Color[1] = g; el.Color[2] = b; el.Color[3] = a;
        s_Elements.push_back(std::move(el));
    }

    const std::vector<UIElement>& UISystem::GetElements()
    {
        return s_Elements;
    }

}
