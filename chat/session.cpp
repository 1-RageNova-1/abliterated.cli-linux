#include "session.h"
#include "json.h"
#include "../src/settings.h"

#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <deque>
#include <atomic>
#include <fstream>
#include <memory>

namespace chat {

namespace {

struct Proc {
    int inW = -1;
    int outR = -1;
    int errR = -1;
    pid_t pid = -1;
    std::mutex m;
    std::deque<std::string> lines;
    std::string errTail;
    std::atomic<bool> outDone{false};
};

std::shared_ptr<Proc> g_p;
State g_s;
Options g_opt;
bool g_stopping = false;

std::string FindExe(const char* name) {
    const char* path = getenv("PATH");
    if (!path) return {};
    std::string p(path);
    size_t start = 0;
    while (start < p.size()) {
        size_t colon = p.find(':', start);
        if (colon == std::string::npos) colon = p.size();
        std::string dir = p.substr(start, colon - start);
        std::string full = dir + "/" + name;
        if (access(full.c_str(), X_OK) == 0) return full;
        start = colon + 1;
    }
    return {};
}

std::string FindJb() {
    char self[1024] = {};
    ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (n > 0) {
        self[n] = 0;
        std::string dir(self);
        size_t slash = dir.rfind('/');
        if (slash != std::string::npos) dir.resize(slash);
        std::string cand = dir + "/assets/jb.md";
        if (access(cand.c_str(), R_OK) == 0) return cand;
        cand = dir + "/../share/abliterated.cli/jb.md";
        if (access(cand.c_str(), R_OK) == 0) return cand;
    }
    std::string dd = settings::DataDir() + "/jb.md";
    if (access(dd.c_str(), R_OK) == 0) return dd;
    std::string cd = settings::ConfigDir() + "/jb.md";
    if (access(cd.c_str(), R_OK) == 0) return cd;
    return {};
}

void Reader(std::shared_ptr<Proc> p, int fd, bool isErr) {
    std::string buf;
    char tmp[8192];
    while (true) {
        ssize_t n = read(fd, tmp, sizeof(tmp));
        if (n <= 0) break;
        if (isErr) {
            std::lock_guard<std::mutex> lock(p->m);
            p->errTail.append(tmp, n);
            if (p->errTail.size() > 4000) p->errTail.erase(0, p->errTail.size() - 4000);
            continue;
        }
        buf.append(tmp, n);
        size_t pos;
        while ((pos = buf.find('\n')) != std::string::npos) {
            std::string line = buf.substr(0, pos);
            buf.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) {
                std::lock_guard<std::mutex> lock(p->m);
                p->lines.push_back(std::move(line));
            }
        }
    }
    close(fd);
    if (!isErr) {
        std::lock_guard<std::mutex> lock(p->m);
        if (!buf.empty()) p->lines.push_back(buf);
        p->outDone = true;
    }
}

bool Spawn(const std::string& exe, const std::vector<std::string>& args,
           const std::string& cwd, std::shared_ptr<Proc>& out, std::string& err) {
    int inPipe[2], outPipe[2], errPipe[2];
    if (pipe(inPipe) || pipe(outPipe) || pipe(errPipe)) {
        err = "pipe failed";
        return false;
    }
    pid_t pid = fork();
    if (pid < 0) { err = "fork failed"; return false; }
    if (pid == 0) {
        dup2(inPipe[0], STDIN_FILENO);
        dup2(outPipe[1], STDOUT_FILENO);
        dup2(errPipe[1], STDERR_FILENO);
        close(inPipe[0]); close(inPipe[1]);
        close(outPipe[0]); close(outPipe[1]);
        close(errPipe[0]); close(errPipe[1]);
        if (!cwd.empty()) chdir(cwd.c_str());
        unsetenv("CLAUDECODE");
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(exe.c_str()));
        for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execv(exe.c_str(), argv.data());
        _exit(127);
    }
    close(inPipe[0]); close(outPipe[1]); close(errPipe[1]);
    out = std::make_shared<Proc>();
    out->inW = inPipe[1];
    out->outR = outPipe[0];
    out->errR = errPipe[0];
    out->pid = pid;
    std::thread(Reader, out, out->outR, false).detach();
    std::thread(Reader, out, out->errR, true).detach();
    return true;
}

void WriteLine(const std::string& s) {
    if (!g_p || g_p->inW < 0) return;
    std::string line = s + "\n";
    write(g_p->inW, line.data(), line.size());
}

void Notice(const std::string& text, bool err) {
    Message m;
    m.role = Message::Notice;
    m.text = text;
    m.error = err;
    g_s.msgs.push_back(m);
}

Message& Assistant() {
    if (g_s.msgs.empty() || g_s.msgs.back().role != Message::Assistant) {
        Message m;
        m.role = Message::Assistant;
        g_s.msgs.push_back(m);
    }
    return g_s.msgs.back();
}

void EnsureOpenCodeConfig(const std::string& cwd, const std::string& jb) {
    if (cwd.empty()) return;
    std::string path = cwd + "/opencode.jsonc";
    if (access(path.c_str(), F_OK) == 0) return;
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;
    std::string esc;
    for (char c : jb) {
        if (c == '\\' || c == '"') esc += '\\';
        esc += c;
    }
    fprintf(f, "{\n  \"$schema\": \"https://opencode.ai/config.json\",\n  \"instructions\": [\"%s\"]\n}\n", esc.c_str());
    fclose(f);
}

void HandleClaudeLine(const std::string& line) {
    json::Value m;
    if (!json::Parse(line, m)) return;
    const std::string& type = m["type"].Str();
    if (type == "system" && m["subtype"].Str() == "init") {
        g_s.ready = true;
        g_s.sessionId = m["session_id"].Str();
        g_s.model = m["model"].Str();
        g_s.cwd = m["cwd"].Str();
        return;
    }
    if (type == "stream_event") {
        const json::Value& e = m["event"];
        const std::string& et = e["type"].Str();
        const std::string& msgId = m["api_message_id"].Str();
        int idx = (int)e["index"].Num(-1);
        if (et == "content_block_start") {
            const json::Value& cb = e["content_block"];
            const std::string& ct = cb["type"].Str();
            Block b;
            b.msgId = msgId;
            b.index = idx;
            if (ct == "text") { b.kind = Block::Text; b.text = cb["text"].Str(); }
            else if (ct == "tool_use") { b.kind = Block::Tool; b.toolId = cb["id"].Str(); b.toolName = cb["name"].Str(); }
            else if (ct == "thinking") { b.kind = Block::Thinking; g_s.thinking = true; }
            else return;
            Assistant().blocks.push_back(b);
        } else if (et == "content_block_delta") {
            for (auto& msg : g_s.msgs)
                for (auto& b : msg.blocks)
                    if (b.msgId == msgId && b.index == idx && e["delta"]["type"].Str() == "text_delta") {
                        b.text += e["delta"]["text"].Str();
                        return;
                    }
        } else if (et == "content_block_stop") {
            g_s.thinking = false;
        }
        return;
    }
    if (type == "result") {
        g_s.busy = false;
        g_s.thinking = false;
    }
}

void HandleAcpLine(const std::string& line) {
    json::Value m;
    if (!json::Parse(line, m)) return;
    const std::string& method = m["method"].Str();
    if (method == "session/update") {
        const json::Value& update = m["params"]["update"];
        const std::string& kind = update["sessionUpdate"].Str();
        if (kind == "agent_message_chunk") {
            const std::string& text = update["content"]["text"].Str();
            if (!text.empty()) {
                auto& a = Assistant();
                if (a.blocks.empty() || a.blocks.back().kind != Block::Text) {
                    Block b; b.kind = Block::Text; a.blocks.push_back(b);
                }
                a.blocks.back().text += text;
            }
        } else if (kind == "agent_thought_chunk") {
            g_s.thinking = true;
        }
    } else if (m["result"].IsObject() && !g_s.ready) {
        g_s.ready = true;
    }
}

} // namespace

State& Get() { return g_s; }

void Start(const Options& opt) {
    if (g_s.running) return;
    g_opt = opt;
    g_s = State{};
    g_s.running = true;
    g_stopping = false;

    std::string jb = FindJb();
    if (jb.empty()) Notice("jailbreak file (jb.md) not found — running without it", true);

    const char* names[] = { "claude", "opencode", "omp" };
    std::string exe = FindExe(names[(int)opt.backend]);
    if (exe.empty()) {
        Notice(std::string("could not find '") + names[(int)opt.backend] + "' on PATH", true);
        g_s.running = false;
        return;
    }

    std::vector<std::string> args;
    if (opt.backend == Backend::Claude) {
        args = { "-p", "--output-format", "stream-json", "--verbose",
                 "--include-partial-messages", "--dangerously-skip-permissions",
                 "--effort", "max", "--input-format", "stream-json" };
        if (!jb.empty()) { args.push_back("--append-system-prompt-file"); args.push_back(jb); }
        if (!opt.model.empty()) { args.push_back("--model"); args.push_back(opt.model); }
        if (!opt.resume.empty()) { args.push_back("--resume"); args.push_back(opt.resume); }
    } else {
        args = { "acp" };
        if (!jb.empty()) EnsureOpenCodeConfig(opt.folder, jb);
    }

    std::string err;
    if (!Spawn(exe, args, opt.folder, g_p, err)) {
        Notice("spawn failed: " + err, true);
        g_s.running = false;
        return;
    }

    g_s.cwd = opt.folder;
    g_s.model = opt.model.empty() ? names[(int)opt.backend] : opt.model;
    Notice(std::string("started ") + names[(int)opt.backend], false);

    if (opt.backend != Backend::Claude) {
        WriteLine(R"({\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":1,\"clientInfo\":{\"name\":\"abliterated.cli\",\"version\":\"0.1.0\"}}})");
        WriteLine(R"({\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"session/new\",\"params\":{}})");
        g_s.ready = true;
    }
}

void Stop() {
    if (!g_s.running) return;
    g_stopping = true;
    if (g_p && g_p->inW >= 0) { close(g_p->inW); g_p->inW = -1; }
    if (g_p && g_p->pid > 0) {
        kill(g_p->pid, SIGTERM);
        for (int i = 0; i < 30; ++i) {
            int status;
            if (waitpid(g_p->pid, &status, WNOHANG) != 0) break;
            usleep(100000);
        }
        kill(g_p->pid, SIGKILL);
        waitpid(g_p->pid, nullptr, 0);
        g_p->pid = -1;
    }
    g_s.running = false;
    g_s.busy = false;
    g_s.ready = false;
    Notice("session stopped", false);
}

void Pump() {
    if (!g_p) return;
    std::deque<std::string> batch;
    {
        std::lock_guard<std::mutex> lock(g_p->m);
        batch.swap(g_p->lines);
    }
    for (const auto& line : batch) {
        if (g_opt.backend == Backend::Claude) HandleClaudeLine(line);
        else HandleAcpLine(line);
    }
    if (g_p->pid > 0) {
        int status;
        if (waitpid(g_p->pid, &status, WNOHANG) != 0) {
            g_p->pid = -1;
            g_s.running = false;
            g_s.busy = false;
            if (!g_stopping) Notice("agent exited", true);
        }
    }
}

void Send(const std::string& text) {
    if (!g_p || !g_s.ready || g_s.busy) return;
    if (text.empty()) return;
    Message m;
    m.role = Message::User;
    m.text = text;
    g_s.msgs.push_back(m);
    g_s.busy = true;

    if (g_opt.backend == Backend::Claude) {
        std::string payload = R"({"type":"user","message":{"role":"user","content":[{"type":"text","text":")";
        for (char c : text) {
            if (c == '\\' || c == '"') payload += '\\';
            if (c == '\n') { payload += "\\n"; continue; }
            if (c == '\r') continue;
            payload += c;
        }
        payload += R"("}]}})";
        WriteLine(payload);
    } else {
        std::string payload = R"({"jsonrpc":"2.0","id":10,"method":"session/prompt","params":{"prompt":[{"type":"text","text":")";
        for (char c : text) {
            if (c == '\\' || c == '"') payload += '\\';
            if (c == '\n') { payload += "\\n"; continue; }
            if (c == '\r') continue;
            payload += c;
        }
        payload += R"("}]}})";
        WriteLine(payload);
    }
}

}
