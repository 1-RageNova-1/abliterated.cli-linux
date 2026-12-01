#include "ui.h"
#include "../src/settings.h"
#include "../chat/session.h"
#include <imgui.h>
#include <cstring>
#include <vector>

namespace ui {

static Host g_host;
static ImFont* g_body = nullptr;
static ImFont* g_mono = nullptr;
static char g_input[4096] = {};
static bool g_autoScroll = true;

void SetHost(const Host& h) { g_host = h; }
void SetFonts(ImFont* body, ImFont* mono, ImFont* /*mono2*/, ImFont* /*semi*/) {
    g_body = body;
    g_mono = mono;
}

static const char* ToolName(int t) {
    switch (t) {
        case 0: return "Claude";
        case 1: return "OpenCode";
        case 2: return "oh-my-pi";
        default: return "?";
    }
}

void Render() {
    auto& s = settings::Get();
    auto& st = chat::Get();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.08f, 0.09f, 1.0f));
    ImGui::BeginChild("##title", ImVec2(0, 36), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(12, 8));
    ImGui::TextUnformatted("abliterated.cli");
    ImGui::SameLine(ImGui::GetWindowWidth() - 70);
    if (ImGui::SmallButton("_")) { if (g_host.Minimize) g_host.Minimize(); }
    ImGui::SameLine();
    if (ImGui::SmallButton("x")) { if (g_host.Close) g_host.Close(); }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::Spacing();

    if (!st.running) {
        ImGui::Text("Folder");
        ImGui::SetNextItemWidth(-80);
        char folderBuf[1024];
        strncpy(folderBuf, s.folder.c_str(), sizeof(folderBuf) - 1);
        folderBuf[sizeof(folderBuf) - 1] = 0;
        if (ImGui::InputText("##folder", folderBuf, sizeof(folderBuf)))
            s.folder = folderBuf;
        ImGui::SameLine();
        if (ImGui::Button("...") && g_host.PickFolder) {
            std::string p = g_host.PickFolder();
            if (!p.empty()) s.folder = p;
        }

        ImGui::Text("Tool");
        const char* tools[] = { "Claude", "OpenCode", "oh-my-pi" };
        ImGui::SetNextItemWidth(160);
        ImGui::Combo("##tool", &s.tool, tools, 3);

        if (s.tool == 0) {
            ImGui::Text("Model");
            const char* models[] = {
                "Opus 4.7", "Opus 4.6", "Opus 4.5",
                "Sonnet 4.6", "Sonnet 4.5", "Haiku 4.5"
            };
            ImGui::SetNextItemWidth(160);
            ImGui::Combo("##model", &s.claudeModel, models, 6);
        } else {
            ImGui::Text("Model id");
            char modelBuf[256];
            strncpy(modelBuf, s.opencodeModel.c_str(), sizeof(modelBuf) - 1);
            modelBuf[sizeof(modelBuf) - 1] = 0;
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputText("##ocmodel", modelBuf, sizeof(modelBuf)))
                s.opencodeModel = modelBuf;
        }

        ImGui::Checkbox("Accept edits", &s.acceptEdits);
        ImGui::SameLine();
        ImGui::Checkbox("Skip prompt", &s.skipPrompt);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("Launch", ImVec2(-1, 40))) {
            chat::Options opt;
            opt.backend = static_cast<chat::Backend>(s.tool);
            opt.folder = s.folder;
            opt.acceptEdits = s.acceptEdits;
            opt.skipPrompt = s.skipPrompt;
            if (s.tool == 0) {
                static const char* ids[] = {
                    "claude-opus-4-7", "claude-opus-4-6", "claude-opus-4-5",
                    "claude-sonnet-4-6", "claude-sonnet-4-5", "claude-haiku-4-5"
                };
                int idx = s.claudeModel;
                if (idx < 0 || idx > 5) idx = 0;
                opt.model = ids[idx];
            } else {
                opt.model = s.opencodeModel;
            }
            chat::Start(opt);
        }
    } else {
        ImGui::Text("%s  ·  %s", ToolName(s.tool), st.model.c_str());
        ImGui::SameLine(ImGui::GetWindowWidth() - 90);
        if (ImGui::SmallButton("Stop")) chat::Stop();

        ImGui::Separator();

        ImGui::BeginChild("##msgs", ImVec2(0, -70), false);
        for (const auto& m : st.msgs) {
            if (m.role == chat::Message::User) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.85f, 1.0f, 1.0f));
                ImGui::TextWrapped("you: %s", m.text.c_str());
                ImGui::PopStyleColor();
            } else if (m.role == chat::Message::Assistant) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.9f, 0.9f, 1.0f));
                for (const auto& b : m.blocks) {
                    if (b.kind == chat::Block::Text)
                        ImGui::TextWrapped("%s", b.text.c_str());
                    else if (b.kind == chat::Block::Tool) {
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.8f, 0.6f, 1.0f));
                        ImGui::Text("[%s] %s", b.toolName.c_str(), b.summary.c_str());
                        ImGui::PopStyleColor();
                    } else if (b.kind == chat::Block::Thinking) {
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.55f, 1.0f));
                        ImGui::TextWrapped("thinking…");
                        ImGui::PopStyleColor();
                    }
                }
                ImGui::PopStyleColor();
            } else if (m.role == chat::Message::Notice) {
                ImGui::PushStyleColor(ImGuiCol_Text, m.error
                    ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f)
                    : ImVec4(0.6f, 0.6f, 0.65f, 1.0f));
                ImGui::TextWrapped("%s", m.text.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::Spacing();
        }
        if (g_autoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20)
            ImGui::SetScrollHereY(1.0f);
        ImGui::EndChild();

        ImGui::Separator();
        bool send = false;
        ImGui::SetNextItemWidth(-70);
        if (ImGui::InputText("##in", g_input, sizeof(g_input),
                ImGuiInputTextFlags_EnterReturnsTrue))
            send = true;
        ImGui::SameLine();
        if (ImGui::Button("Send") || send) {
            if (g_input[0] && !st.busy) {
                chat::Send(g_input);
                g_input[0] = 0;
            }
        }
    }
}

}
