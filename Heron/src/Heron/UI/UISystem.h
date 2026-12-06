#pragma once

#include <string>
#include <vector>

namespace Heron {

    enum class UIElementType {
        Panel = 0,
        Text,
        ProgressBar,
        Button,
        Crosshair
    };

    struct UIElement {
        UIElementType Type = UIElementType::Text;
        std::string Text;
        float X = 0.0f;
        float Y = 0.0f;
        float Width = 100.0f;
        float Height = 30.0f;
        float FontSize = 16.0f;
        float Value = 1.0f;
        float Radius = 6.0f;
        float Color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool Hovered = false;
    };

    class UISystem {
    public:
        static void BeginFrame();
        static void Clear();

        static void SetViewportSize(int width, int height);
        static int GetViewportWidth();
        static int GetViewportHeight();

        static void SetMouseState(float x, float y, bool isDown, bool justClicked);
        static void ConsumeClick();

        static void Panel(float x, float y, float w, float h,
                          float r = 0.08f, float g = 0.10f, float b = 0.14f, float a = 0.85f, float radius = 6.0f);

        static void Text(const std::string& text, float x, float y, float fontSize = 18.0f,
                         float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f);

        static void ProgressBar(float x, float y, float w, float h, float value01,
                                float r = 0.13f, float g = 0.77f, float b = 0.37f, float a = 1.0f);

        static bool Button(const std::string& label, float x, float y, float w, float h);

        static void Crosshair(float size = 10.0f, float thickness = 2.0f,
                              float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 0.9f);

        static const std::vector<UIElement>& GetElements();

    private:
        static std::vector<UIElement> s_Elements;
        static int s_ViewportWidth;
        static int s_ViewportHeight;
        static float s_MouseX;
        static float s_MouseY;
        static bool s_MouseDown;
        static bool s_MouseJustClicked;
    };

}
