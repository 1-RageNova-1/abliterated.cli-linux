// abliterated.cli — Linux host
// GLFW + OpenGL3 + Dear ImGui launcher for Claude / OpenCode / oh-my-pi
// with built-in jailbreak injection.

#include "host.h"
#include "settings.h"
#include "../ui/ui.h"
#include "../chat/session.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <chrono>
#include <thread>

static GLFWwindow* g_window = nullptr;
static bool g_running = true;
static float g_alpha = 0.0f;
static bool g_fading_in = true;

static void glfw_error_callback(int error, const char* description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        g_running = false;
    ImGui_ImplGlfw_KeyCallback(window, key, scancode, action, mods);
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;

    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    const int kW = 420;
    const int kH = 520;

    g_window = glfwCreateWindow(kW, kH, "abliterated.cli", nullptr, nullptr);
    if (!g_window) {
        fprintf(stderr, "Failed to create window\n");
        glfwTerminate();
        return 1;
    }

    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    if (mon) {
        const GLFWvidmode* mode = glfwGetVideoMode(mon);
        int mx, my;
        glfwGetMonitorPos(mon, &mx, &my);
        glfwSetWindowPos(g_window, mx + (mode->width - kW) / 2, my + (mode->height - kH) / 2);
    }

    glfwMakeContextCurrent(g_window);
    glfwSwapInterval(1);
    glfwSetKeyCallback(g_window, key_callback);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImFont* body = io.Fonts->AddFontFromFileTTF("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15.0f);
    if (!body) body = io.Fonts->AddFontFromFileTTF("/usr/share/fonts/TTF/DejaVuSans.ttf", 15.0f);
    if (!body) body = io.Fonts->AddFontDefault();

    ImFont* mono = io.Fonts->AddFontFromFileTTF("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 13.0f);
    if (!mono) mono = io.Fonts->AddFontFromFileTTF("/usr/share/fonts/TTF/DejaVuSansMono.ttf", 13.0f);
    if (!mono) mono = body;

    ui::SetFonts(body, mono, mono, body);

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 4.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.07f, 0.98f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.08f, 0.09f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.10f, 0.10f, 0.12f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.18f, 0.18f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.28f, 0.32f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.40f, 0.40f, 0.45f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.20f, 0.20f, 0.24f, 1.0f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.28f, 0.28f, 0.34f, 1.0f);

    ImGui_ImplGlfw_InitForOpenGL(g_window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    settings::Load();
    if (settings::Get().folder.empty()) {
        const char* home = getenv("HOME");
        if (home) settings::Get().folder = home;
    }

    ui::Host host;
    host.Minimize = []() { if (g_window) glfwIconifyWindow(g_window); };
    host.Close = []() { g_running = false; };
    host.OpenUrl = [](const char* url) {
        std::string cmd = "xdg-open \"";
        cmd += url;
        cmd += "\" &";
        system(cmd.c_str());
    };
    host.PickFolder = []() -> std::string {
        FILE* f = popen("zenity --file-selection --directory 2>/dev/null || kdialog --getexistingdirectory 2>/dev/null", "r");
        if (!f) return {};
        char buf[1024] = {};
        if (fgets(buf, sizeof(buf), f)) {
            size_t n = strlen(buf);
            while (n && (buf[n-1] == '\n' || buf[n-1] == '\r')) buf[--n] = 0;
            pclose(f);
            return buf;
        }
        pclose(f);
        return {};
    };
    ui::SetHost(host);

    auto last = std::chrono::steady_clock::now();
    while (g_running && !glfwWindowShouldClose(g_window)) {
        glfwPollEvents();

        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        if (g_fading_in) {
            g_alpha += dt * 3.0f;
            if (g_alpha >= 1.0f) { g_alpha = 1.0f; g_fading_in = false; }
            glfwSetWindowOpacity(g_window, g_alpha);
        }

        chat::Pump();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("##main", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoBringToFrontOnFocus);

        ui::Render();

        ImGui::End();
        ImGui::Render();

        int display_w, display_h;
        glfwGetFramebufferSize(g_window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.04f, 0.04f, 0.05f, g_alpha);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(g_window);
    }

    chat::Stop();
    for (int i = 0; i < 50 && chat::Get().running; ++i) {
        chat::Pump();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    settings::Save();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(g_window);
    glfwTerminate();
    return 0;
}
