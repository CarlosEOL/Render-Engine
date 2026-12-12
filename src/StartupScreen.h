#pragma once

#include <atomic>
#include <thread>

// A separate message loop keeps the loader responsive while the main thread
// creates the graphics device and compiles shaders.
class StartupScreen {
public:
    enum class Stage {
        Window, Device, Models, Lensing, Catalog, Stars, Galaxies, Sky,
        Navigation, Interiors, Explorer, Optics, Planets, Quantum, Menus, Ready
    };
    struct Cancelled {};
    explicit StartupScreen(bool visible);
    ~StartupScreen();
    static void Report(Stage stage);
private:
    std::atomic<bool> finished{false};
    std::thread worker;
};
