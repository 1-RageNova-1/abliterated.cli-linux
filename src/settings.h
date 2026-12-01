#pragma once
#include <string>

namespace settings {

struct Data {
    int tool = 0;                 // 0=claude, 1=opencode, 2=omp
    std::string opencodeModel;
    bool planMode = false;
    bool skipPrompt = false;
    int claudeModel = 0;
    bool acceptEdits = true;
    int chatW = 720;
    int chatH = 640;
    std::string folder;
};

Data& Get();
void Load();
void Save();
std::string ConfigDir();          // ~/.config/abliterated.cli
std::string DataDir();            // ~/.local/share/abliterated.cli

}
