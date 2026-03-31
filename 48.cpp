#include <iostream>
#include <string>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

class PluginLoader {
public:
    using PluginFunction = void(*)();

    PluginLoader(const std::string& pluginPath) : m_handle(nullptr) {
        load(pluginPath);
    }

    ~PluginLoader() {
        unload();
    }

    PluginFunction getFunction(const std::string& funcName) {
        #ifdef _WIN32
        FARPROC func = GetProcAddress(m_handle, funcName.c_str());
        #else
        void* func = dlsym(m_handle, funcName.c_str());
        #endif

        if (!func) {
            throw std::runtime_error("Failed to find function: " + funcName);
        }

        return reinterpret_cast<PluginFunction>(func);
    }

private:
    #ifdef _WIN32
    HMODULE m_handle;
    #else
    void* m_handle;
    #endif

    void load(const std::string& path) {
        #ifdef _WIN32
        m_handle = LoadLibraryA(path.c_str());
        if (!m_handle) {
            DWORD error = GetLastError();
            throw std::runtime_error("Failed to load library (Error " + 
                                    std::to_string(error) + ")");
        }
        #else
        m_handle = dlopen(path.c_str(), RTLD_LAZY);
        if (!m_handle) {
            throw std::runtime_error(dlerror());
        }
        #endif
    }

    void unload() {
        if (m_handle) {
            #ifdef _WIN32
            FreeLibrary(m_handle);
            #else
            dlclose(m_handle);
            #endif
            m_handle = nullptr;
        }
    }
};

// Example plugin interface
extern "C" {
    void hello();
    void goodbye();
}

int main() {
    try {
        #ifdef _WIN32
        PluginLoader loader("plugin.dll");
        #else
        PluginLoader loader("./plugin.so");
        #endif

        auto helloFunc = loader.getFunction("hello");
        auto goodbyeFunc = loader.getFunction("goodbye");

        helloFunc();
        goodbyeFunc();
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
#include <iostream>

extern "C" {
    void hello() {
        std::cout << "Hello from plugin!\n";
    }

    void goodbye() {
        std::cout << "Goodbye from plugin!\n";
    }
}