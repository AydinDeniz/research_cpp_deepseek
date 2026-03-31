// Common interface header (plugin_interface.h)
#pragma once
#include <string>

class Plugin {
public:
    virtual ~Plugin() = default;
    virtual std::string name() const = 0;
    virtual void execute() = 0;
    virtual int version() const = 0;
};

// Plugin API version and function signatures
#define PLUGIN_API_VERSION 1
extern "C" {
    typedef Plugin* (*CreatePluginFunc)();
    typedef void (*DestroyPluginFunc)(Plugin*);
}
// Plugin Manager (plugin_manager.h)
#include <vector>
#include <string>
#include <memory>
#include "plugin_interface.h"

class PluginManager {
public:
    PluginManager();
    ~PluginManager();

    void loadAllPlugins(const std::string& directory);
    void unloadAllPlugins();
    void executeAll();

private:
    struct PluginHandle {
        void* handle;
        Plugin* instance;
        DestroyPluginFunc destroyFunc;
    };

    std::vector<PluginHandle> plugins;
    
    void* loadLibrary(const std::string& path);
    void unloadLibrary(void* handle);
    CreatePluginFunc getCreateFunction(void* handle);
    DestroyPluginFunc getDestroyFunction(void* handle);
};
// Plugin Manager Implementation (plugin_manager.cpp)
#include "plugin_manager.h"
#include <filesystem>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

PluginManager::PluginManager() = default;

PluginManager::~PluginManager() {
    unloadAllPlugins();
}

void PluginManager::loadAllPlugins(const std::string& directory) {
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.path().extension() == 
#ifdef _WIN32
            ".dll"
#else
            ".so"
#endif
        ) {
            void* libraryHandle = loadLibrary(entry.path().string());
            if (!libraryHandle) continue;

            auto createFunc = (CreatePluginFunc)getCreateFunction(libraryHandle);
            auto destroyFunc = (DestroyPluginFunc)getDestroyFunction(libraryHandle);
            
            if (createFunc && destroyFunc) {
                Plugin* plugin = createFunc();
                if (plugin && plugin->version() == PLUGIN_API_VERSION) {
                    plugins.push_back({libraryHandle, plugin, destroyFunc});
                    std::cout << "Loaded plugin: " << plugin->name() << "\n";
                }
            }
        }
    }
}

void PluginManager::executeAll() {
    for (auto& handle : plugins) {
        std::cout << "Executing plugin: " << handle.instance->name() << "\n";
        handle.instance->execute();
    }
}

// Platform-specific implementations
void* PluginManager::loadLibrary(const std::string& path) {
#ifdef _WIN32
    return LoadLibraryA(path.c_str());
#else
    return dlopen(path.c_str(), RTLD_LAZY);
#endif
}

void PluginManager::unloadLibrary(void* handle) {
#ifdef _WIN32
    FreeLibrary((HMODULE)handle);
#else
    dlclose(handle);
#endif
}

CreatePluginFunc PluginManager::getCreateFunction(void* handle) {
#ifdef _WIN32
    return (CreatePluginFunc)GetProcAddress((HMODULE)handle, "createPlugin");
#else
    return (CreatePluginFunc)dlsym(handle, "createPlugin");
#endif
}

DestroyPluginFunc PluginManager::getDestroyFunction(void* handle) {
#ifdef _WIN32
    return (DestroyPluginFunc)GetProcAddress((HMODULE)handle, "destroyPlugin");
#else
    return (DestroyPluginFunc)dlsym(handle, "destroyPlugin");
#endif
}

void PluginManager::unloadAllPlugins() {
    for (auto& handle : plugins) {
        handle.destroyFunc(handle.instance);
        unloadLibrary(handle.handle);
    }
    plugins.clear();
}
#include "plugin_interface.h"
#include <iostream>

class ExamplePlugin : public Plugin {
public:
    std::string name() const override { return "Example Plugin"; }
    int version() const override { return PLUGIN_API_VERSION; }
    
    void execute() override {
        std::cout << "Example plugin executed!\n";
    }
};

extern "C" {
    Plugin* createPlugin() { return new ExamplePlugin; }
    void destroyPlugin(Plugin* p) { delete p; }
}
#include "plugin_manager.h"

int main() {
    PluginManager manager;
    manager.loadAllPlugins("plugins");
    manager.executeAll();
    return 0;
}