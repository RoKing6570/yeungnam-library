#pragma once

#include <any>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace cheongun {

class EventBus {
public:
    using Handler = std::function<void(const std::string& event_name, const std::any& payload)>;

    void subscribe(const std::string& event_name, Handler handler) {
        std::lock_guard<std::mutex> lock(mutex_);
        handlers_[event_name].push_back(std::move(handler));
    }

    void publish(const std::string& event_name, const std::any& payload = {}) {
        std::vector<Handler> targets;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = handlers_.find(event_name);
            if (it != handlers_.end()) targets = it->second;
        }
        for (const auto& fn : targets) {
            if (fn) fn(event_name, payload);
        }
    }

private:
    std::mutex mutex_;
    std::unordered_map<std::string, std::vector<Handler>> handlers_;
};

}  // namespace cheongun
