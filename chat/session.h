#pragma once
#include <string>
#include <vector>
#include <atomic>

namespace chat {

enum class Backend { Claude = 0, OpenCode = 1, OhMyPi = 2 };

struct Options {
    Backend backend = Backend::Claude;
    std::string folder;
    std::string model;
    std::string resume;
    bool acceptEdits = true;
    bool skipPrompt = false;
};

struct Block {
    enum Kind { Text, Tool, Thinking };
    Kind kind = Text;
    std::string text;
    std::string toolId;
    std::string toolName;
    std::string summary;
    std::string detail;
    std::string msgId;
    int index = -1;
    bool done = false;
};

struct Message {
    enum Role { User, Assistant, Notice };
    Role role = User;
    std::string text;
    std::vector<Block> blocks;
    bool error = false;
};

struct State {
    bool running = false;
    bool ready = false;
    bool busy = false;
    bool thinking = false;
    std::string sessionId;
    std::string model;
    std::string cwd;
    std::vector<Message> msgs;
};

State& Get();
void Start(const Options& opt);
void Stop();
void Pump();
void Send(const std::string& text);

}
