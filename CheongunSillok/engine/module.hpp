#pragma once

#include "event_bus.hpp"
#include "logger.hpp"
#include "theme.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cheongun {

enum class SidebarGroup {
    Main = 0,
    System = 1
};

struct AppContext {
    ThemeManager& theme;
    Logger& logger;
    EventBus& events;
    bool is_fullscreen = false;
    std::function<void()> toggle_fullscreen;
};

class IModule {
public:
    virtual ~IModule() = default;

    virtual const char* id() const = 0;
    virtual const char* title() const = 0;
    virtual const char* icon_key() const { return "home"; }
    virtual SidebarGroup group() const { return SidebarGroup::Main; }
    virtual int sort_order() const { return 100; }

    virtual void on_init(AppContext& /*ctx*/) {}
    virtual void on_render(AppContext& ctx) = 0;
    virtual void on_shutdown() {}
};

struct RegisteredModule {
    std::unique_ptr<IModule> instance;
    bool faulted = false;
    std::string last_error;
};

class ModuleRegistry {
public:
    using FactoryFn = std::unique_ptr<IModule> (*)();

    static ModuleRegistry& instance() {
        static ModuleRegistry reg;
        return reg;
    }

    void register_factory(FactoryFn fn) {
        if (fn) factories_.push_back(fn);
    }

    std::vector<RegisteredModule> instantiate_all() const {
        std::vector<RegisteredModule> list;
        list.reserve(factories_.size());
        for (auto fn : factories_) {
            RegisteredModule entry;
            entry.instance = fn();
            if (entry.instance) list.push_back(std::move(entry));
        }
        std::sort(list.begin(), list.end(), [](const RegisteredModule& a, const RegisteredModule& b) {
            if (a.instance->group() != b.instance->group()) {
                return static_cast<int>(a.instance->group()) < static_cast<int>(b.instance->group());
            }
            return a.instance->sort_order() < b.instance->sort_order();
        });
        return list;
    }

private:
    std::vector<FactoryFn> factories_;
};

#define CHEONGUN_REGISTER_MODULE(ModuleClass)                                         \
    namespace {                                                                       \
    std::unique_ptr<::cheongun::IModule> create_##ModuleClass() {                     \
        return std::make_unique<ModuleClass>();                                       \
    }                                                                                 \
    struct AutoRegister_##ModuleClass {                                               \
        AutoRegister_##ModuleClass() {                                                \
            ::cheongun::ModuleRegistry::instance().register_factory(&create_##ModuleClass); \
        }                                                                             \
    };                                                                                \
    static AutoRegister_##ModuleClass g_auto_register_##ModuleClass;                \
    }

}  // namespace cheongun
