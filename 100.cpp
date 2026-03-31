#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

class PluginLoader {
public:
    ~PluginLoader() {
        unloadAll();
    }

    void loadPlugins(const std::string& plugin_dir) {
        for (const auto& entry : fs::directory_iterator(plugin_dir)) {
            if (isPluginFile(entry.path())) {
                loadPlugin(entry.path());
            }
        }
    }

    void executePlugins() {
        for (const auto& plugin : plugins) {
            if (plugin.execute) {
                plugin.execute();
            }
        }
    }

private:
    struct Plugin {
        using InitFunc = void(*)();
        using ExecuteFunc = void(*)();

#ifdef _WIN32
        HINSTANCE handle;
#else
        void* handle;
#endif
        ExecuteFunc execute = nullptr;
    };

    std::vector<Plugin> plugins;

    bool isPluginFile(const fs::path& path) {
        std::string ext = path.extension().string();
#ifdef _WIN32
        return ext == ".dll";
#else
        return ext == ".so";
#endif
    }

    void loadPlugin(const fs::path& path) {
        Plugin plugin;

#ifdef _WIN32
        plugin.handle = LoadLibraryW(path.wstring().c_str());
#else
        plugin.handle = dlopen(path.c_str(), RTLD_LAZY);
#endif

        if (!plugin.handle) {
            std::cerr << "Failed to load plugin: " << path << std::endl;
            return;
        }

#ifdef _WIN32
        auto init = (Plugin::InitFunc)GetProcAddress(plugin.handle, "initialize");
        plugin.execute = (Plugin::ExecuteFunc)GetProcAddress(plugin.handle, "execute");
#else
        auto init = (Plugin::InitFunc)dlsym(plugin.handle, "initialize");
        plugin.execute = (Plugin::ExecuteFunc)dlsym(plugin.handle, "execute");
#endif

        if (init) init();
        plugins.push_back(plugin);
    }

    void unloadAll() {
        for (auto& plugin : plugins) {
#ifdef _WIN32
            FreeLibrary(plugin.handle);
#else
            dlclose(plugin.handle);
#endif
        }
        plugins.clear();
    }
};

// Example plugin (compile as shared library)
extern "C" {
    void initialize() {
        std::cout << "Plugin initialized" << std::endl;
    }

    void execute() {
        std::cout << "Plugin executed" << std::endl;
    }
}

int main() {
    PluginLoader loader;
    loader.loadPlugins("plugins");
    loader.executePlugins();
    return 0;
}