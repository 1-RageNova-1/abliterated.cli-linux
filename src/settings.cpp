#include "settings.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace settings {

static Data g_data;

Data& Get() { return g_data; }

std::string ConfigDir() {
    const char* xdg = getenv("XDG_CONFIG_HOME");
    std::string dir;
    if (xdg && xdg[0]) dir = std::string(xdg) + "/abliterated.cli";
    else {
        const char* home = getenv("HOME");
        if (!home) home = ".";
        dir = std::string(home) + "/.config/abliterated.cli";
    }
    mkdir(dir.c_str(), 0755);
    return dir;
}

std::string DataDir() {
    const char* xdg = getenv("XDG_DATA_HOME");
    std::string dir;
    if (xdg && xdg[0]) dir = std::string(xdg) + "/abliterated.cli";
    else {
        const char* home = getenv("HOME");
        if (!home) home = ".";
        dir = std::string(home) + "/.local/share/abliterated.cli";
    }
    mkdir(dir.c_str(), 0755);
    return dir;
}

void Load() {
    std::string path = ConfigDir() + "/settings.txt";
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        size_t n = strlen(line);
        while (n && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = 0;
        if (strncmp(line, "tool=", 5) == 0) g_data.tool = atoi(line + 5);
        else if (strncmp(line, "opencodeModel=", 14) == 0) g_data.opencodeModel = line + 14;
        else if (strncmp(line, "planMode=", 9) == 0) g_data.planMode = atoi(line + 9) != 0;
        else if (strncmp(line, "skipPrompt=", 11) == 0) g_data.skipPrompt = atoi(line + 11) != 0;
        else if (strncmp(line, "claudeModel=", 12) == 0) g_data.claudeModel = atoi(line + 12);
        else if (strncmp(line, "acceptEdits=", 12) == 0) g_data.acceptEdits = atoi(line + 12) != 0;
        else if (strncmp(line, "chatW=", 6) == 0) g_data.chatW = atoi(line + 6);
        else if (strncmp(line, "chatH=", 6) == 0) g_data.chatH = atoi(line + 6);
        else if (strncmp(line, "folder=", 7) == 0) g_data.folder = line + 7;
    }
    fclose(f);
}

void Save() {
    std::string path = ConfigDir() + "/settings.txt";
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;
    fprintf(f, "tool=%d\nopencodeModel=%s\nplanMode=%d\nskipPrompt=%d\nclaudeModel=%d\nacceptEdits=%d\nchatW=%d\nchatH=%d\nfolder=%s\n",
            g_data.tool, g_data.opencodeModel.c_str(),
            g_data.planMode ? 1 : 0, g_data.skipPrompt ? 1 : 0,
            g_data.claudeModel, g_data.acceptEdits ? 1 : 0,
            g_data.chatW, g_data.chatH, g_data.folder.c_str());
    fclose(f);
}

}
