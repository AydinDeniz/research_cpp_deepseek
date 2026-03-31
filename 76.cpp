#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <dlfcn.h>
#include <unordered_map>

// Define the common algorithm interface
struct Algorithm {
    virtual ~Algorithm() = default;
    virtual const std::string& name() const = 0;
    virtual void execute() = 0;
};

// Plugin interface functions
using CreateAlgorithmFunc = Algorithm* (*)();
using DestroyAlgorithmFunc = void (*)(Algorithm*);

class PluginLoader {
private:
    struct PluginHandle {
        void* handle;
        CreateAlgorithmFunc create;
        DestroyAlgorithmFunc destroy;
        std::unique_ptr<Algorithm> instance;
    };

    std::unordered_map<std::string, PluginHandle> plugins;

public:
    ~PluginLoader() {
        unload_all();
    }

    bool load_plugin(const std::string& path) {
        void* handle = dlopen(path.c_str(), RTLD_LAZY);
        if (!handle) {
            std::cerr << "Error loading plugin: " << dlerror() << std::endl;
            return false;
        }

        auto create = reinterpret_cast<CreateAlgorithmFunc>(
            dlsym(handle, "create_algorithm"));
        auto destroy = reinterpret_cast<DestroyAlgorithmFunc>(
            dlsym(handle, "destroy_algorithm"));

        if (!create || !destroy) {
            std::cerr << "Invalid plugin interface: " << path << std::endl;
            dlclose(handle);
            return false;
        }

        auto instance = std::unique_ptr<Algorithm>(create());
        std::string name = instance->name();

        plugins[name] = {
            handle, 
            create,
            destroy,
            std::move(instance)
        };

        std::cout << "Loaded plugin: " << name << std::endl;
        return true;
    }

    void unload_plugin(const std::string& name) {
        auto it = plugins.find(name);
        if (it != plugins.end()) {
            dlclose(it->second.handle);
            plugins.erase(it);
        }
    }

    void unload_all() {
        for (auto& [name, handle] : plugins) {
            dlclose(handle.handle);
        }
        plugins.clear();
    }

    Algorithm* get_algorithm(const std::string& name) {
        auto it = plugins.find(name);
        return (it != plugins.end()) ? it->second.instance.get() : nullptr;
    }

    std::vector<std::string> list_algorithms() const {
        std::vector<std::string> names;
        for (const auto& [name, _] : plugins) {
            names.push_back(name);
        }
        return names;
    }
};

// Example plugin interface implementation (to be implemented in plugins)
extern "C" {
    Algorithm* create_algorithm();
    void destroy_algorithm(Algorithm*);

#include "AlgorithmInterface.h"
#include <iostream>

class FactorialAlgorithm : public Algorithm {
    std::string name_ = "Factorial";
public:
    const std::string& name() const override { return name_; }
    
    void execute() override {
        int n = 5; // Example input
        int result = 1;
        for(int i = 1; i <= n; ++i) result *= i;
        std::cout << "Factorial of " << n << " is " << result << std::endl;
    }
};

extern "C" {
    Algorithm* create_algorithm() { return new FactorialAlgorithm(); }
    void destroy_algorithm(Algorithm* algo) { delete algo; }
}
int main() {
    PluginLoader loader;
    
    // Load plugins
    loader.load_plugin("./libfactorial_plugin.so");
    loader.load_plugin("./libfibonacci_plugin.so");

    // List available algorithms
    std::cout << "Available algorithms:\n";
    for (const auto& name : loader.list_algorithms()) {
        std::cout << "- " << name << "\n";
    }

    // Execute algorithms
    if (auto algo = loader.get_algorithm("Factorial")) {
        algo->execute();
    }

    if (auto algo = loader.get_algorithm("Fibonacci")) {
        algo->execute();
    }

    return 0;
}