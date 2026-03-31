#include <Windows.h>
#include <vector>
#include <atomic>
#include <thread>
#include <chrono>
#include <mutex>

class InputRecorder {
public:
    InputRecorder() : recording(false), replaying(false) {
        events.reserve(10000);
    }

    ~InputRecorder() {
        stop_recording();
        stop_replay();
    }

    void start_recording() {
        if (recording) return;
        recording = true;
        events.clear();
        hook_thread = std::thread(&InputRecorder::hook_loop, this);
    }

    void stop_recording() {
        if (!recording) return;
        recording = false;
        if (hook_thread.joinable()) hook_thread.join();
    }

    void start_replay() {
        if (replaying || events.empty()) return;
        replaying = true;
        replay_thread = std::thread(&InputRecorder::replay_loop, this);
    }

    void stop_replay() {
        if (!replaying) return;
        replaying = false;
        if (replay_thread.joinable()) replay_thread.join();
    }

private:
    struct InputEvent {
        enum Type { KEYBOARD, MOUSE } type;
        union {
            struct { DWORD vkCode; bool keyDown; } keyboard;
            struct { LONG dx, dy; DWORD flags; DWORD mouseData; } mouse;
        };
        std::chrono::milliseconds time_since_last;
    };

    std::vector<InputEvent> events;
    std::atomic<bool> recording, replaying;
    std::thread hook_thread, replay_thread;
    std::mutex event_mutex;
    HHOOK keyboard_hook, mouse_hook;
    std::chrono::time_point<std::chrono::steady_clock> last_event_time;

    static LRESULT CALLBACK keyboard_proc(int nCode, WPARAM wParam, LPARAM lParam) {
        KBDLLHOOKSTRUCT* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        if (nCode == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_KEYUP)) {
            InputRecorder* self = reinterpret_cast<InputRecorder*>(GetProp(GetForegroundWindow(), L"InputRecorderInstance"));
            if (self && self->recording) {
                self->record_keyboard_event(kb->vkCode, wParam == WM_KEYDOWN);
            }
        }
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    static LRESULT CALLBACK mouse_proc(int nCode, WPARAM wParam, LPARAM lParam) {
        MSLLHOOKSTRUCT* ms = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
        if (nCode == HC_ACTION) {
            InputRecorder* self = reinterpret_cast<InputRecorder*>(GetProp(GetForegroundWindow(), L"InputRecorderInstance"));
            if (self && self->recording) {
                self->record_mouse_event(ms);
            }
        }
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    void record_keyboard_event(DWORD vkCode, bool keyDown) {
        auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(event_mutex);
        events.push_back({
            InputEvent::KEYBOARD,
            { .keyboard = {vkCode, keyDown} },
            std::chrono::duration_cast<std::chrono::milliseconds>(now - last_event_time)
        });
        last_event_time = now;
    }

    void record_mouse_event(MSLLHOOKSTRUCT* ms) {
        auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(event_mutex);
        events.push_back({
            InputEvent::MOUSE,
            { .mouse = {ms->pt.x, ms->pt.y, ms->flags, ms->mouseData} },
            std::chrono::duration_cast<std::chrono::milliseconds>(now - last_event_time)
        });
        last_event_time = now;
    }

    void hook_loop() {
        SetProp(GetForegroundWindow(), L"InputRecorderInstance", this);
        keyboard_hook = SetWindowsHookEx(WH_KEYBOARD_LL, keyboard_proc, nullptr, 0);
        mouse_hook = SetWindowsHookEx(WH_MOUSE_LL, mouse_proc, nullptr, 0);
        
        MSG msg;
        while (recording && GetMessage(&msg, nullptr, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        UnhookWindowsHookEx(keyboard_hook);
        UnhookWindowsHookEx(mouse_hook);
    }

    void replay_loop() {
        INPUT input[2] = {0};
        auto start_time = std::chrono::steady_clock::now();
        
        for (const auto& event : events) {
            if (!replaying) break;
            
            std::this_thread::sleep_until(start_time + event.time_since_last);
            
            if (event.type == InputEvent::KEYBOARD) {
                input[0].type = INPUT_KEYBOARD;
                input[0].ki.wVk = event.keyboard.vkCode;
                input[0].ki.dwFlags = event.keyboard.keyDown ? 0 : KEYEVENTF_KEYUP;
                SendInput(1, input, sizeof(INPUT));
            }
            else if (event.type == InputEvent::MOUSE) {
                input[0].type = INPUT_MOUSE;
                input[0].mi.dx = event.mouse.dx * (65535 / GetSystemMetrics(SM_CXSCREEN));
                input[0].mi.dy = event.mouse.dy * (65535 / GetSystemMetrics(SM_CYSCREEN));
                input[0].mi.dwFlags = MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_MOVE | event.mouse.flags;
                input[0].mi.mouseData = event.mouse.mouseData;
                SendInput(1, input, sizeof(INPUT));
            }
        }
        replaying = false;
    }
};

// Example usage:
int main() {
    InputRecorder recorder;
    
    std::cout << "Recording for 5 seconds...\n";
    recorder.start_recording();
    std::this_thread::sleep_for(std::chrono::seconds(5));
    recorder.stop_recording();
    
    std::cout << "Replaying recorded input...\n";
    recorder.start_replay();
    recorder.stop_replay();
    
    return 0;
}