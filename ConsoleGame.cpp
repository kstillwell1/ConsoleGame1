#include "ConsoleGame.h"
#include <iostream>
#include <algorithm>
#include <cmath>

ConsoleGame::ConsoleGame(const std::string& title)
    : windowTitle(title), keyState(256, false), lastKeyState(256, false) {
    consoleHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    inputHandle = GetStdHandle(STD_INPUT_HANDLE);
    consoleWindow = GetConsoleWindow();
    SetupConsole();
}

ConsoleGame::~ConsoleGame() {
    Stop();
    StopSound();
    if (screenBuffer != INVALID_HANDLE_VALUE) CloseHandle(screenBuffer);
    if (backBuffer != INVALID_HANDLE_VALUE) CloseHandle(backBuffer);
}

void ConsoleGame::SetupConsole() {
    SetConsoleTitleA(windowTitle.c_str());

    screenBuffer = CreateConsoleScreenBuffer(
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        CONSOLE_TEXTMODE_BUFFER,
        nullptr
    );

    backBuffer = CreateConsoleScreenBuffer(
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        CONSOLE_TEXTMODE_BUFFER,
        nullptr
    );

    ResizeConsoleBuffer(screenBuffer, bufferWidth, bufferHeight, true);
    ResizeConsoleBuffer(backBuffer, bufferWidth, bufferHeight, false);
    SetConsoleActiveScreenBuffer(screenBuffer);

    DWORD mode;
    GetConsoleMode(inputHandle, &mode);
    mode |= ENABLE_MOUSE_INPUT | ENABLE_EXTENDED_FLAGS;
    mode &= ~ENABLE_QUICK_EDIT_MODE;
    SetConsoleMode(inputHandle, mode);

    // Hide cursor
    CONSOLE_CURSOR_INFO cursorInfo;
    cursorInfo.dwSize = 100;
    cursorInfo.bVisible = FALSE;
    SetConsoleCursorInfo(screenBuffer, &cursorInfo);
    SetConsoleCursorInfo(backBuffer, &cursorInfo);

    Clear();
    lastConsoleSize = GetConsoleSize();
}

void ConsoleGame::SetTargetFPS(int fps) {
    targetFPS = fps;
}

void ConsoleGame::SetBufferSize(int width, int height) {
    bufferWidth = width;
    bufferHeight = height;
    ResizeConsoleBuffer(screenBuffer, bufferWidth, bufferHeight, true);
    ResizeConsoleBuffer(backBuffer, bufferWidth, bufferHeight, false);
}

void ConsoleGame::ResizeConsoleBuffer(HANDLE buffer, int width, int height, bool resizeWindow) {
    // The window rect can never exceed the buffer size, so shrink it out of the
    // way first or SetConsoleScreenBufferSize fails whenever we're shrinking an axis.
    SMALL_RECT minRect = { 0, 0, 0, 0 };
    SetConsoleWindowInfo(buffer, TRUE, &minRect);

    COORD bufferSize = { (SHORT)width, (SHORT)height };
    SetConsoleScreenBufferSize(buffer, bufferSize);

    if (!resizeWindow) return;

    COORD maxWindow = GetLargestConsoleWindowSize(buffer);
    SHORT windowWidth = std::min((SHORT)width, maxWindow.X);
    SHORT windowHeight = std::min((SHORT)height, maxWindow.Y);
    windowWidth = std::max((SHORT)1, windowWidth);
    windowHeight = std::max((SHORT)1, windowHeight);

    SMALL_RECT windowRect = { 0, 0, (SHORT)(windowWidth - 1), (SHORT)(windowHeight - 1) };
    SetConsoleWindowInfo(buffer, TRUE, &windowRect);
}

void ConsoleGame::Run() {
    running = true;
    lastFrameTime = std::chrono::high_resolution_clock::now();
    OnInit();

    while (running) {
        auto frameStart = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> deltaTime = frameStart - lastFrameTime;
        lastFrameTime = frameStart;

        UpdateInput();

        Rect currentSize = GetConsoleSize();
        if (currentSize.right != lastConsoleSize.right ||
            currentSize.bottom != lastConsoleSize.bottom) {
            lastConsoleSize = currentSize;
            OnResize();
        }

        OnUpdate(deltaTime.count());
        OnDraw();
        Present();
        FrameSync();
    }

    OnExit();
}

void ConsoleGame::Stop() {
    running = false;
}

void ConsoleGame::UpdateInput() {
    inputEvents.clear();
    lastKeyState = keyState;

    DWORD numEvents = 0;
    GetNumberOfConsoleInputEvents(inputHandle, &numEvents);

    if (numEvents == 0) return;

    std::vector<INPUT_RECORD> records(numEvents);
    DWORD eventsRead = 0;
    ReadConsoleInputA(inputHandle, records.data(), numEvents, &eventsRead);

    for (const auto& record : records) {
        if (record.EventType == MOUSE_EVENT) {
            HandleMouseInput(record.Event.MouseEvent);
        } else if (record.EventType == KEY_EVENT) {
            HandleKeyInput(record.Event.KeyEvent);
        }
    }
}

void ConsoleGame::HandleMouseInput(const MOUSE_EVENT_RECORD& mouse) {
    mousePos.x = mouse.dwMousePosition.X;
    mousePos.y = mouse.dwMousePosition.Y;

    if (mouse.dwEventFlags == 0) { // Button event
        if (mouse.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED) {
            InputEvent e;
            e.type = InputEvent::Type::MouseDown;
            e.button = 1;
            e.x = mousePos.x;
            e.y = mousePos.y;
            inputEvents.push_back(e);
        } else if (mouse.dwButtonState & RIGHTMOST_BUTTON_PRESSED) {
            InputEvent e;
            e.type = InputEvent::Type::MouseDown;
            e.button = 2;
            e.x = mousePos.x;
            e.y = mousePos.y;
            inputEvents.push_back(e);
        }
    } else if (mouse.dwEventFlags & MOUSE_MOVED) {
        InputEvent e;
        e.type = InputEvent::Type::MouseMove;
        e.x = mousePos.x;
        e.y = mousePos.y;
        inputEvents.push_back(e);
    }
}

void ConsoleGame::HandleKeyInput(const KEY_EVENT_RECORD& key) {
    if (key.bKeyDown) {
        keyState[key.wVirtualKeyCode] = true;
        InputEvent e;
        e.type = InputEvent::Type::KeyDown;
        e.key = key.wVirtualKeyCode;
        inputEvents.push_back(e);
    } else {
        keyState[key.wVirtualKeyCode] = false;
        InputEvent e;
        e.type = InputEvent::Type::KeyUp;
        e.key = key.wVirtualKeyCode;
        inputEvents.push_back(e);
    }
}

bool ConsoleGame::IsKeyDown(int vk) const {
    return vk < keyState.size() && keyState[vk];
}

bool ConsoleGame::IsKeyPressed(int vk) const {
    return vk < keyState.size() && keyState[vk] && !lastKeyState[vk];
}

Rect ConsoleGame::GetConsoleSize() const {
    CONSOLE_SCREEN_BUFFER_INFO info;
    GetConsoleScreenBufferInfo(screenBuffer, &info);
    return {
        info.srWindow.Left,
        info.srWindow.Top,
        info.srWindow.Right + 1,
        info.srWindow.Bottom + 1
    };
}

void ConsoleGame::Clear(Color bg) {
    COORD pos = { 0, 0 };
    DWORD written = 0;
    DWORD cellCount = bufferWidth * bufferHeight;

    FillConsoleOutputCharacterA(backBuffer, ' ', cellCount, pos, &written);
    FillConsoleOutputAttribute(backBuffer, (WORD)bg, cellCount, pos, &written);
}

void ConsoleGame::SetPixel(int x, int y, char ch, Color fg, Color bg) {
    if (x < 0 || x >= bufferWidth || y < 0 || y >= bufferHeight) return;

    COORD pos = { (SHORT)x, (SHORT)y };
    DWORD written = 0;
    WriteConsoleOutputCharacterA(backBuffer, &ch, 1, pos, &written);
    WORD attr = ((WORD)bg << 4) | (WORD)fg;
    WriteConsoleOutputAttribute(backBuffer, &attr, 1, pos, &written);
}

void ConsoleGame::WriteText(int x, int y, const std::string& text, Color fg, Color bg) {
    for (size_t i = 0; i < text.length(); i++) {
        SetPixel(x + i, y, text[i], fg, bg);
    }
}

void ConsoleGame::DrawBox(int x, int y, int width, int height, Color fg, Color bg) {
    if (width < 2 || height < 2) return;

    SetPixel(x, y, (char)218, fg, bg); // top-left
    SetPixel(x + width - 1, y, (char)191, fg, bg); // top-right
    SetPixel(x, y + height - 1, (char)192, fg, bg); // bottom-left
    SetPixel(x + width - 1, y + height - 1, (char)217, fg, bg); // bottom-right

    for (int i = 1; i < width - 1; i++) {
        SetPixel(x + i, y, (char)196, fg, bg); // top
        SetPixel(x + i, y + height - 1, (char)196, fg, bg); // bottom
    }

    for (int i = 1; i < height - 1; i++) {
        SetPixel(x, y + i, (char)179, fg, bg); // left
        SetPixel(x + width - 1, y + i, (char)179, fg, bg); // right
    }
}

void ConsoleGame::DrawLine(int x1, int y1, int x2, int y2, char ch, Color fg, Color bg) {
    int dx = abs(x2 - x1);
    int dy = abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx - dy;

    int x = x1, y = y1;
    while (true) {
        SetPixel(x, y, ch, fg, bg);
        if (x == x2 && y == y2) break;

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }
}

void ConsoleGame::Present() {
    COORD source = { 0, 0 };
    Rect size = GetConsoleSize();
    SMALL_RECT dest = {
        0, 0,
        (SHORT)(size.Width() - 1),
        (SHORT)(size.Height() - 1)
    };

    CHAR_INFO* charBuffer = new CHAR_INFO[bufferWidth * bufferHeight];
    COORD bufSize = { (SHORT)bufferWidth, (SHORT)bufferHeight };

    ReadConsoleOutput(backBuffer, charBuffer, bufSize, source, &dest);
    WriteConsoleOutput(screenBuffer, charBuffer, bufSize, source, &dest);

    delete[] charBuffer;
}

void ConsoleGame::PlaySound(const std::string& filename, bool loop) {
    StopSound();
    ::PlaySoundA(filename.c_str(), nullptr, SND_FILENAME | (loop ? SND_LOOP : 0) | SND_ASYNC);
}

void ConsoleGame::StopSound() {
    ::PlaySoundA(nullptr, nullptr, 0);
}

void ConsoleGame::PlayEffect(int frequency, int duration_ms) {
    Beep(frequency, duration_ms);
}

void ConsoleGame::FrameSync() {
    auto frameEnd = std::chrono::high_resolution_clock::now();
    std::chrono::duration<float> frameTime = frameEnd - lastFrameTime;
    float targetFrameTime = 1.0f / targetFPS;

    if (frameTime.count() < targetFrameTime) {
        int sleepMs = (int)((targetFrameTime - frameTime.count()) * 1000);
        if (sleepMs > 0) Sleep(sleepMs);
    }
}
