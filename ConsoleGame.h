#pragma once
#define NOMINMAX
#include <Windows.h>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <mmsystem.h>
#pragma comment(lib, "Winmm.lib")

enum class Color {
    Black = 0,
    DarkBlue = 1,
    DarkGreen = 2,
    DarkCyan = 3,
    DarkRed = 4,
    DarkMagenta = 5,
    DarkYellow = 6,
    LightGray = 7,
    DarkGray = 8,
    Blue = 9,
    Green = 10,
    Cyan = 11,
    Red = 12,
    Magenta = 13,
    Yellow = 14,
    White = 15
};

struct InputEvent {
    enum class Type { KeyDown, KeyUp, MouseMove, MouseDown, MouseUp };
    Type type;
    int key;  // virtual key code for keyboard events
    int x, y; // mouse position
    int button; // 1=left, 2=right, 3=middle
};

struct Point {
    int x, y;
};

struct Rect {
    int left, top, right, bottom;
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
};

class ConsoleGame {
public:
    ConsoleGame(const std::string& title = "Console Game");
    virtual ~ConsoleGame();

    // Setup
    void SetTargetFPS(int fps);
    void SetBufferSize(int width, int height); // Before Run()

    // Run the game loop
    void Run();
    void Stop();

    // Rendering
    void Clear(Color bg = Color::Black);
    void SetPixel(int x, int y, char ch, Color fg = Color::White, Color bg = Color::Black);
    void WriteText(int x, int y, const std::string& text, Color fg = Color::White, Color bg = Color::Black);
    void DrawBox(int x, int y, int width, int height, Color fg = Color::White, Color bg = Color::Black);
    void DrawLine(int x1, int y1, int x2, int y2, char ch, Color fg = Color::White, Color bg = Color::Black);
    void Present(); // Swap buffers and display

    // Console info
    Rect GetConsoleSize() const;
    int GetWidth() const { return GetConsoleSize().Width(); }
    int GetHeight() const { return GetConsoleSize().Height(); }

    // Input
    const std::vector<InputEvent>& GetInputEvents() const { return inputEvents; }
    bool IsKeyDown(int vk) const;
    bool IsKeyPressed(int vk) const; // True only on first frame of press
    Point GetMousePos() const { return mousePos; }

    // Sound
    void PlaySound(const std::string& filename, bool loop = false);
    void StopSound();
    void PlayEffect(int frequency, int duration_ms);

protected:
    // Override these in your game class
    virtual void OnInit() {}
    virtual void OnUpdate(float deltaTime) {}
    virtual void OnDraw() {}
    virtual void OnInput(const InputEvent& event) {}
    virtual void OnResize() {}
    virtual void OnExit() {}

private:
    HANDLE consoleHandle;
    HANDLE inputHandle;
    HANDLE screenBuffer;
    HANDLE backBuffer;
    std::string windowTitle;

    int bufferWidth = 120;
    int bufferHeight = 30;
    int targetFPS = 60;
    bool running = false;

    std::vector<InputEvent> inputEvents;
    std::vector<bool> keyState;
    std::vector<bool> lastKeyState;
    Point mousePos = {0, 0};

    std::chrono::high_resolution_clock::time_point lastFrameTime;
    HWND consoleWindow;
    Rect lastConsoleSize;

    void SetupConsole();
    void UpdateInput();
    void HandleMouseInput(const MOUSE_EVENT_RECORD& mouse);
    void HandleKeyInput(const KEY_EVENT_RECORD& key);
    void ResizeConsoleBuffer(HANDLE buffer, int width, int height, bool resizeWindow);
    void FrameSync();
};
