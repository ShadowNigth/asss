#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs15 {

struct CVar {
    std::string name;
    std::string stringVal;
    float floatVal = 0.0f;
    int intVal = 0;
    std::string description;
};

class Console {
public:
    using CommandHandler = std::function<void(const std::vector<std::string>& args)>;

    void registerCVar(const std::string& name, const std::string& defaultVal,
                      const std::string& desc = "");
    void registerCommand(const std::string& name, CommandHandler handler,
                         const std::string& desc = "");

    bool setCVar(const std::string& name, const std::string& value);
    float getFloat(const std::string& name, float fallback = 0.0f) const;
    int getInt(const std::string& name, int fallback = 0) const;
    std::string getString(const std::string& name, const std::string& fallback = "") const;

    void execute(const std::string& line);
    bool execFile(const std::string& path);

    void print(const std::string& line);
    const std::vector<std::string>& lines() const { return log_; }
    const std::unordered_map<std::string, CVar>& cvars() const { return cvars_; }

private:
    std::unordered_map<std::string, CVar> cvars_;
    std::unordered_map<std::string, std::pair<CommandHandler, std::string>> commands_;
    std::vector<std::string> log_;
};

} // namespace cs15
