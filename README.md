# ConsoleGame Framework - Windows Console Games in C++

A lightweight C++ framework for creating games in Windows console applications with support for colors, keyboard/mouse input, frame-based updates, and sound.

## Features

- **Adaptive Console Sizing** — automatically detects and adapts to console window resizing
- **16-Color Rendering** — full foreground and background color support
- **Keyboard & Mouse Input** — capture both with event system
- **Frame-Based Updates** — configurable FPS with delta time
- **Sound Support** — background music (via WAV files) and sound effects (beep/frequency)
- **Double Buffering** — smooth rendering with no flicker

## Building

### Visual Studio (Recommended)

1. Create a new C++ Console Application project
2. Add these files to your project:
   - `ConsoleGame.h`
   - `ConsoleGame.cpp`
   - Your game class (e.g., `KevNeedsANewBike.cpp` or your own)
3. Project Properties → C/C++ → Language Standard → set to `/std:c++17` or later
4. Build and run

### Command Line (cl.exe)

```cmd
cl /std:c++17 ConsoleGame.cpp KevNeedsANewBike.cpp /link Winmm.lib
```

### MinGW/g++

```bash
g++ -std=c++17 ConsoleGame.cpp KevNeedsANewBike.cpp -o game.exe -lWinmm
```

## Quick Start

1. **Create a game class** inheriting from `ConsoleGame`:

```cpp
class MyGame : public ConsoleGame {
public:
    MyGame() : ConsoleGame("My Game") {
        SetTargetFPS(60);
        SetBufferSize(120, 30);
    }

protected:
    void OnInit() override {
        // Initialize game state
    }

    void OnUpdate(float deltaTime) override {
        // Update game logic
        if (IsKeyDown('W')) { /* move up */ }
        if (IsKeyDown(VK_SPACE)) PlayEffect(800, 50);
    }

    void OnDraw() override {
        Clear(Color::Black);
        WriteText(5, 5, "Hello!", Color::Yellow, Color::Black);
    }
};

int main() {
    MyGame game;
    game.Run();
}
```

2. **Run your game** — it will open a console window and start the game loop.

## API Reference

### Initialization

```cpp
ConsoleGame(const std::string& title);
void SetTargetFPS(int fps);
void SetBufferSize(int width, int height);  // Before Run()
void Run();
void Stop();
```

### Rendering

```cpp
void Clear(Color bg = Color::Black);
void SetPixel(int x, int y, char ch, Color fg, Color bg);
void WriteText(int x, int y, const std::string& text, Color fg, Color bg);
void DrawBox(int x, int y, int width, int height, Color fg, Color bg);
void DrawLine(int x1, int y1, int x2, int y2, char ch, Color fg, Color bg);
void Present();  // Swap buffers and display
```

### Colors

```cpp
enum Color {
    Black, DarkBlue, DarkGreen, DarkCyan,
    DarkRed, DarkMagenta, DarkYellow, LightGray,
    DarkGray, Blue, Green, Cyan,
    Red, Magenta, Yellow, White
};
```

### Input

```cpp
// Keyboard
bool IsKeyDown(int vk);           // True while held
bool IsKeyPressed(int vk);        // True only first frame
const std::vector<InputEvent>& GetInputEvents() const;

// Mouse
Point GetMousePos() const;
```

Virtual key codes for common keys:
- `'A'` to `'Z'`, `'0'` to `'9'` — letter/number keys
- `VK_SPACE`, `VK_ENTER`, `VK_ESCAPE`
- `VK_UP`, `VK_DOWN`, `VK_LEFT`, `VK_RIGHT`
- `VK_LBUTTON` — left mouse button
- Full list: https://docs.microsoft.com/windows/win32/inputdev/virtual-key-codes

### Console Info

```cpp
Rect GetConsoleSize() const;
int GetWidth() const;
int GetHeight() const;
```

### Sound

```cpp
void PlaySound(const std::string& filename, bool loop = false);  // .wav file
void StopSound();
void PlayEffect(int frequency, int duration_ms);  // Beep sound
```

### Overrideable Methods

```cpp
virtual void OnInit();              // Called once at startup
virtual void OnUpdate(float dt);    // Called every frame (dt in seconds)
virtual void OnDraw();              // Called every frame, after update
virtual void OnResize();            // Called when console is resized
virtual void OnInput(const InputEvent& e);  // Optional input callback
virtual void OnExit();              // Called when game stops
```

## Example: Kev Needs a New Bike

See `KevNeedsANewBike.cpp` for a Mario/Mega Man-style side scroller demonstrating:
- A pixel-drawn intro (wipe reveal + a bike jump over a ravine that ends in a crash) before gameplay starts
- A tile-based map built from small helper functions (`AddGround`, `AddPipe`, `AddBlockRow`, ...) — scroll to `BuildLevel()` to add new sections
- Arrow-key movement (LEFT/RIGHT to run, UP to jump) with gravity and tile collision, faster once you're back on a bike
- A camera that scrolls horizontally to follow the player
- Patrolling enemies (stomp from above to defeat, touch from the side and you lose a life)
- Coin collection, a bike pickup, spike hazards, a goal flagpole, and a scoring/UI overlay

The premise: Kev wrecks his bike trying to jump a ravine in the intro, so gameplay starts with him on foot. He has to fight past a gauntlet of enemies to find a replacement bike further into the level.

Several systems are deliberately left as stubs with `TODO(kev)` comments — a real "GAME OVER" screen, checkpoints, sprite animation, level loading, etc. — as starting points for extending the game.

Build with the "Build KevNeedsANewBike (MSVC)" VS Code task (default), or:

```cmd
cl /std:c++17 ConsoleGame.cpp KevNeedsANewBike.cpp /link Winmm.lib
```

## Tips

- **Performance**: The framework is designed for ~60 FPS. Simpler scenes will run faster.
- **Console Size**: Larger consoles (>150x40) will be slower. Test on your target display size.
- **Sound Files**: `PlaySound()` expects WAV files. Use `PlayEffect()` for simple beeps.
- **Non-blocking**: Input is polled each frame, so the game loop never blocks.
- **Colors**: Mix background and foreground colors for visual variety. Be careful with bright-on-bright combinations.
- **Characters**: Use `(char)219` for solid blocks, `(char)176-178` for shades, `(char)196` for lines, etc.

## Limitations

- Windows-only (uses Windows Console API)
- No built-in sprite system (draw primitives directly)
- Sound via Beep or WAV files only (no MP3, OGG, etc.)
- Single console window per game instance
- No gamepad input (keyboard and mouse only)
