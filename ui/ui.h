#pragma once
#include <string>
#include <functional>
#include <imgui.h>

namespace ui {

struct Host {
    std::function<void()> Minimize;
    std::function<void()> Close;
    std::function<void(const char*)> OpenUrl;
    std::function<std::string()> PickFolder;
};

void SetHost(const Host& h);
void SetFonts(ImFont* body, ImFont* mono, ImFont* mono2, ImFont* semi);
void Render();

}
