#include "cs15/cvar.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace cs15 {

void Console::registerCVar(const std::string& name, const std::string& defaultVal,
                           const std::string& desc) {
    CVar cv;
    cv.name = name;
    cv.stringVal = defaultVal;
    cv.floatVal = std::strtof(defaultVal.c_str(), nullptr);
    cv.intVal = std::atoi(defaultVal.c_str());
    cv.description = desc;
    cvars_[name] = std::move(cv);
}

void Console::registerCommand(const std::string& name, CommandHandler handler,
                              const std::string& desc) {
    commands_[name] = {std::move(handler), desc};
}

bool Console::setCVar(const std::string& name, const std::string& value) {
    auto it = cvars_.find(name);
    if (it == cvars_.end()) return false;
    it->second.stringVal = value;
    it->second.floatVal = std::strtof(value.c_str(), nullptr);
    it->second.intVal = std::atoi(value.c_str());
    return true;
}

float Console::getFloat(const std::string& name, float fallback) const {
    auto it = cvars_.find(name);
    return it == cvars_.end() ? fallback : it->second.floatVal;
}

int Console::getInt(const std::string& name, int fallback) const {
    auto it = cvars_.find(name);
    return it == cvars_.end() ? fallback : it->second.intVal;
}

std::string Console::getString(const std::string& name, const std::string& fallback) const {
    auto it = cvars_.find(name);
    return it == cvars_.end() ? fallback : it->second.stringVal;
}

static std::vector<std::string> tokenizeLine(const std::string& line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool inQuote = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (!inQuote && c == '/' && i + 1 < line.size() && line[i + 1] == '/') {
            break;
        }
        if (c == '"') {
            inQuote = !inQuote;
            continue;
        }
        if (!inQuote && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
            if (!cur.empty()) {
                tokens.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) tokens.push_back(cur);
    return tokens;
}

void Console::execute(const std::string& line) {
    // Support semicolon-separated commands
    std::stringstream ss(line);
    std::string part;
    while (std::getline(ss, part, ';')) {
        auto tokens = tokenizeLine(part);
        if (tokens.empty()) continue;

        const std::string& cmd = tokens[0];
        auto cit = commands_.find(cmd);
        if (cit != commands_.end()) {
            cit->second.first(tokens);
            continue;
        }

        auto vit = cvars_.find(cmd);
        if (vit != cvars_.end()) {
            if (tokens.size() >= 2) {
                setCVar(cmd, tokens[1]);
                print("\"" + cmd + "\" set to \"" + vit->second.stringVal + "\"");
            } else {
                print("\"" + cmd + "\" is \"" + vit->second.stringVal + "\"");
            }
            continue;
        }

        print("Unknown command: " + cmd);
    }
}

bool Console::execFile(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return false;
    std::string line;
    while (std::getline(ifs, line)) {
        execute(line);
    }
    return true;
}

void Console::print(const std::string& line) {
    log_.push_back(line);
    if (log_.size() > 256) {
        log_.erase(log_.begin(), log_.begin() + (log_.size() - 256));
    }
}

} // namespace cs15
