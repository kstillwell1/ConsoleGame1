#include "ConsoleGame.h"
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

// ============================================================================
// Kev Needs a New Bike - a Mario/Mega Man-style side scroller.
//
// The premise: Kev tries to jump his bike across a ravine in the intro and
// crashes - the bike falls in, Kev doesn't. Gameplay starts with Kev on foot,
// and he has to fight through a stretch of enemies to find a replacement
// bike sitting further into the level (see 'K' in BuildLevel()).
//
// Controls:
//   LEFT / RIGHT   - move
//   UP             - jump (only while standing on solid ground)
//   ENTER / SPACE  - skip the intro
//   ESC            - quit
//
// The level is built out of simple tile-stamping helpers (AddGround,
// AddPipe, AddBlockRow, ...) instead of one giant hand-drawn ASCII block,
// so it's easy to scroll to BuildLevel() below and add a new section.
//
// This file intentionally leaves several systems as stubs. Search for
// "TODO(kev)" for the specific spots meant to be picked up and built out.
// ============================================================================

// Tile legend (values stored in the `level` grid, see BuildLevel()):
//   ' '  empty space / sky (non-solid)
//   '#'  ground / dirt block (solid)
//   'B'  brick block (solid)               - TODO(kev): make it breakable when bumped from below
//   '?'  item block (solid)                - TODO(kev): spawn a coin/powerup when bumped from below
//   'P'  pipe (solid)
//   '='  floating platform (solid)         - TODO(kev): try making these one-way (solid only from above)
//   'C'  coin (non-solid, collectible)     - implemented, see CheckHazardsAndPickups()
//   '^'  spike hazard (solid, hurts)       - implemented, see CheckHazardsAndPickups()
//   'F'  flagpole (non-solid, goal trigger)
//   'K'  bike pickup (non-solid)           - implemented, see CheckHazardsAndPickups()
//
// Enemies aren't part of the tile grid - they're simple patrolling entities,
// see the Enemy struct and SpawnEnemies() below.

class KevNeedsANewBikeGame : public ConsoleGame {
private:
    static constexpr int LEVEL_WIDTH = 200;
    static constexpr int LEVEL_HEIGHT = 28;
    static constexpr int GROUND_ROW = 24; // row index where the solid ground surface begins

    std::vector<std::string> level;

    // --- Player state ---
    float playerX = 0.0f, playerY = 0.0f; // world-space tile coords (top-left of a 1x1 player cell)
    float velX = 0.0f, velY = 0.0f;
    bool onGround = false;
    bool facingRight = true;
    bool hasBike = false; // Kev starts on foot - see the intro crash and the 'K' pickup
    float spawnX = 0.0f, spawnY = 0.0f;
    // TODO(kev): replace the single spawn point with a checkpoint system
    // (e.g. a list of x positions reached so far, respawn at the last one passed).

    int score = 0;
    int lives = 3;
    bool levelComplete = false;

    float cameraX = 0.0f;

    // Movement tuning - adjust these to change how the game feels.
    static constexpr float MOVE_SPEED = 14.0f;     // tiles/sec, on foot
    static constexpr float BIKE_SPEED = 22.0f;     // tiles/sec, once Kev finds a bike
    static constexpr float JUMP_VELOCITY = -20.0f; // tiles/sec, negative = up
    static constexpr float GRAVITY = 42.0f;        // tiles/sec^2
    static constexpr float MAX_FALL_SPEED = 34.0f; // tiles/sec

    // --- Enemies ---
    // Simple ground-patrol enemies: walk back and forth between minX/maxX.
    // Stomp from above to defeat one, touch one from the side and Kev loses a life.
    struct Enemy {
        float x;
        float y;
        float minX;
        float maxX;
        float dir;
        bool alive;
    };
    std::vector<Enemy> enemies;
    static constexpr float ENEMY_SPEED = 5.0f; // tiles/sec

    // --- Intro sequence state ---
    // A simple two-state machine gates gameplay behind a pixel-drawn intro:
    // a wipe reveal into Kev's bike jump attempt going wrong. TODO(kev): if
    // you add more screens (title menu, "GAME OVER", next-level card), promote
    // this to a proper enum with a case for each and a shared timer pattern.
    enum class GameState { Intro, Playing };
    GameState state = GameState::Intro;
    float introTimer = 0.0f;
    bool revSoundPlayed = false;
    bool crashSoundPlayed = false;

    static constexpr int INTRO_GROUND_ROW = 20;   // row where the intro's cliff surfaces sit
    static constexpr int RAVINE_LEFT = 40;        // first column of the gap
    static constexpr int RAVINE_RIGHT = 60;       // first column of the far cliff

    static constexpr float WIPE_DURATION = 0.8f;                    // 0.0 - 0.8s: curtain wipe reveals the scene
    static constexpr float APPROACH_END = WIPE_DURATION + 1.0f;     // 0.8 - 1.8s: bike rides up to the edge
    static constexpr float CRASH_POINT = APPROACH_END + 0.7f;       // 1.8 - 2.5s: airborne together, then it all goes wrong
    static constexpr float LAND_END = CRASH_POINT + 0.9f;           // 2.5 - 3.4s: bike drops into the ravine, Kev tumbles to safety
    static constexpr float RIDEOUT_END = LAND_END + 0.8f;           // 3.4 - 4.2s: Kev, on foot now, walks on - then gameplay starts

public:
    KevNeedsANewBikeGame() : ConsoleGame("Kev Needs a New Bike") {
        SetTargetFPS(60);
        SetBufferSize(100, 30);
    }

protected:
    void OnInit() override {
        BuildLevel();
        SpawnEnemies();
        spawnX = 2.0f;
        spawnY = (float)(GROUND_ROW - 1);
        RespawnPlayer();
    }

    void OnUpdate(float dt) override {
        if (IsKeyPressed(VK_ESCAPE)) { Stop(); return; }

        if (state == GameState::Intro) {
            UpdateIntro(dt);
            return;
        }

        if (!levelComplete) {
            HandleInput(dt);
            ApplyPhysics(dt);
            UpdateEnemies(dt);
            CheckEnemyCollisions();
            CheckHazardsAndPickups();
            CheckLevelComplete();
        }

        UpdateCamera();
    }

    void OnDraw() override {
        Clear(Color::Black);

        if (state == GameState::Intro) {
            DrawIntro();
            return;
        }

        DrawBackground();

        int viewW = GetWidth();
        int viewH = GetHeight() - 2; // bottom 2 rows are reserved for the UI
        int camCol = (int)cameraX;

        for (int sy = 0; sy < viewH && sy < LEVEL_HEIGHT; sy++) {
            for (int sx = 0; sx < viewW; sx++) {
                int worldX = camCol + sx;
                if (worldX < 0 || worldX >= LEVEL_WIDTH) continue;
                char tile = level[sy][worldX];
                if (tile == ' ') continue;
                DrawTile(sx, sy, tile);
            }
        }

        DrawEnemies(camCol, viewW);

        int screenPX = (int)std::round(playerX) - camCol;
        int screenPY = (int)std::round(playerY);
        if (screenPX >= 0 && screenPX < viewW) {
            // TODO(kev): this is a single static glyph. Swap it for a small
            // animation (cycle a couple of frames while moving) for a walk cycle.
            char sprite = facingRight ? (char)16 : (char)17; // right/left-pointing triangle = Kev
            Color spriteColor = hasBike ? Color::Cyan : Color::Yellow;
            SetPixel(screenPX, screenPY, sprite, spriteColor, Color::Black);

            if (hasBike) {
                // Cosmetic only - a trailing wheel glyph to show Kev's riding again.
                // TODO(kev): replace with a real multi-cell rider+bike sprite
                // (see DrawBike() in the intro) once you add a sprite system.
                int trailX = screenPX - (facingRight ? 1 : -1);
                SetPixel(trailX, screenPY, 'o', Color::DarkGray, Color::Black);
            }
        }

        DrawUI(viewH);
    }

private:
    // ------------------------------------------------------------------
    // Level construction
    // ------------------------------------------------------------------

    void BuildLevel() {
        level.assign(LEVEL_HEIGHT, std::string(LEVEL_WIDTH, ' '));

        AddGround(0, 29);                             // starting area
        // gap: 30-34 -- fall hazard, jump across!

        AddGround(35, 59);
        AddBlockRow(40, GROUND_ROW - 4, 3, '?');       // item blocks
        AddBlockRow(45, GROUND_ROW - 4, 4, 'B');       // brick row
        AddCoins(20, GROUND_ROW - 3, 4);               // coin arc over the starting stretch
        // gap: 60-64

        AddGround(65, 99);
        AddPipe(70, 2);
        AddPipe(80, 3);
        AddPipe(90, 4);

        AddGround(100, 119);
        AddStairsUp(100, 6);                           // climbs to a peak at column 105
        AddStairsDown(106, 6);                         // mirrors back down to ground level
        // gap: 120-124 -- crossed via the floating platform below

        AddGround(125, 199);
        AddPlatform(121, GROUND_ROW - 3, 3);
        AddCoins(122, GROUND_ROW - 4, 1);
        // 127-141: enemy gauntlet (see SpawnEnemies()) - Kev has to fight or dodge
        // past these to reach the bike waiting just beyond them.
        AddBikePickup(143);
        AddSpikes(148, 3);
        AddCoins(157, GROUND_ROW - 3, 5);
        AddPipe(167, 2);
        AddFlagpole(190);

        // TODO(kev): this is where you'd add more sections, more enemies, or
        // even load level data from a text file/JSON so designers can edit maps
        // without recompiling the game.
    }

    void SpawnEnemies() {
        enemies.clear();
        float groundY = (float)(GROUND_ROW - 1);
        enemies.push_back({ 128.0f, groundY, 127.0f, 131.0f, 1.0f, true });
        enemies.push_back({ 134.0f, groundY, 133.0f, 137.0f, -1.0f, true });
        enemies.push_back({ 140.0f, groundY, 138.0f, 141.0f, 1.0f, true });
        // TODO(kev): give enemies variety (flying, faster, shoot projectiles) instead
        // of copy-pasting the same ground patroller.
    }

    void SetTile(int x, int y, char c) {
        if (x < 0 || x >= LEVEL_WIDTH || y < 0 || y >= LEVEL_HEIGHT) return;
        level[y][x] = c;
    }

    void AddGround(int xStart, int xEnd) {
        for (int x = xStart; x <= xEnd; x++)
            for (int y = GROUND_ROW; y < LEVEL_HEIGHT; y++)
                SetTile(x, y, '#');
    }

    void AddPlatform(int x, int y, int width) {
        for (int i = 0; i < width; i++) SetTile(x + i, y, '=');
    }

    void AddBlockRow(int x, int y, int count, char tile) {
        for (int i = 0; i < count; i++) SetTile(x + i, y, tile);
    }

    void AddCoins(int x, int y, int count) {
        for (int i = 0; i < count; i++) SetTile(x + i, y, 'C');
    }

    void AddPipe(int x, int height) {
        for (int y = GROUND_ROW - height; y < GROUND_ROW; y++) {
            SetTile(x, y, 'P');
            SetTile(x + 1, y, 'P');
        }
    }

    void AddStairsUp(int xStart, int steps) {
        for (int i = 0; i < steps; i++) {
            int height = i + 1;
            for (int y = GROUND_ROW - height; y < GROUND_ROW; y++)
                SetTile(xStart + i, y, '#');
        }
    }

    void AddStairsDown(int xStart, int steps) {
        for (int i = 0; i < steps; i++) {
            int height = steps - 1 - i;
            for (int y = GROUND_ROW - height; y < GROUND_ROW; y++)
                SetTile(xStart + i, y, '#');
        }
    }

    void AddSpikes(int x, int count) {
        for (int i = 0; i < count; i++) SetTile(x + i, GROUND_ROW, '^');
    }

    void AddFlagpole(int x) {
        for (int y = 2; y < GROUND_ROW; y++) SetTile(x, y, 'F');
    }

    void AddBikePickup(int x) {
        SetTile(x, GROUND_ROW - 1, 'K');
    }

    // ------------------------------------------------------------------
    // Tile queries
    // ------------------------------------------------------------------

    char GetTile(int x, int y) const {
        if (y < 0) return ' ';
        if (y >= LEVEL_HEIGHT) return ' '; // past the bottom of the level - handled as a death in ApplyPhysics
        if (x < 0 || x >= LEVEL_WIDTH) return '#'; // invisible wall at the edges of the level
        return level[y][x];
    }

    bool IsSolid(char tile) const {
        return tile == '#' || tile == 'B' || tile == '?' || tile == 'P' || tile == '=' || tile == '^';
    }

    // ------------------------------------------------------------------
    // Player simulation
    // ------------------------------------------------------------------

    void HandleInput(float dt) {
        float moveSpeed = hasBike ? BIKE_SPEED : MOVE_SPEED;

        velX = 0.0f;
        if (IsKeyDown(VK_LEFT)) { velX = -moveSpeed; facingRight = false; }
        if (IsKeyDown(VK_RIGHT)) { velX = moveSpeed; facingRight = true; }

        if (IsKeyPressed(VK_UP) && onGround) {
            velY = JUMP_VELOCITY;
            onGround = false;
            // TODO(kev): play a jump sound, e.g. PlayEffect(900, 40);
        }

        // TODO(kev): VK_DOWN is currently unused. Ideas: crouch (shrink the
        // player's hitbox), fast-fall, or drop through one-way platforms.
    }

    void ApplyPhysics(float dt) {
        velY += GRAVITY * dt;
        velY = std::min(velY, MAX_FALL_SPEED);

        // --- Horizontal movement + wall collision ---
        // NOTE: this only checks a single point (not the full player height),
        // which is fine for a 1-tile-tall player but can feel inconsistent
        // near ledges. TODO(kev): expand to a proper AABB sweep.
        float newX = playerX + velX * dt;
        int checkCol = (velX > 0) ? (int)std::floor(newX + 1.0f) : (int)std::floor(newX);
        if (velX != 0.0f && IsSolid(GetTile(checkCol, (int)std::round(playerY)))) {
            newX = (velX > 0) ? std::floor(playerX) : std::ceil(playerX);
        }
        playerX = std::max(0.0f, std::min((float)(LEVEL_WIDTH - 1), newX));

        // --- Vertical movement + floor/ceiling collision ---
        float newY = playerY + velY * dt;
        onGround = false;

        if (velY > 0) { // falling - check the tile at the player's feet
            int feetRow = (int)std::floor(newY + 1.0f);
            if (IsSolid(GetTile((int)std::round(playerX), feetRow))) {
                newY = (float)(feetRow - 1);
                velY = 0.0f;
                onGround = true;
            }
        } else if (velY < 0) { // rising - check the tile above the player's head
            int headRow = (int)std::floor(newY);
            if (IsSolid(GetTile((int)std::round(playerX), headRow))) {
                newY = (float)(headRow + 1);
                velY = 0.0f;
            }
        }
        playerY = newY;

        // NOTE: every ledge (even a single tile, like the staircases) currently
        // requires a jump since there's no step-up assist.
        // TODO(kev): auto step-up when the ledge is only 1 tile tall, for smoother movement.

        if (playerY > LEVEL_HEIGHT) {
            LoseLife(); // fell into a pit / off the bottom of the level
        }
    }

    void UpdateEnemies(float dt) {
        for (auto& e : enemies) {
            if (!e.alive) continue;
            e.x += e.dir * ENEMY_SPEED * dt;
            if (e.x <= e.minX) { e.x = e.minX; e.dir = 1.0f; }
            if (e.x >= e.maxX) { e.x = e.maxX; e.dir = -1.0f; }
        }
    }

    void CheckEnemyCollisions() {
        // Reuses the same simplified single-point collision as ApplyPhysics -
        // fine for a demo, but can miss fast-moving overlaps. See the AABB
        // TODO(kev) note there if you improve one, improve both.
        int pcol = (int)std::round(playerX);
        int prow = (int)std::round(playerY);

        for (auto& e : enemies) {
            if (!e.alive) continue;
            int ecol = (int)std::round(e.x);
            int erow = (int)std::round(e.y);
            if (pcol != ecol) continue;

            if (prow == erow - 1 && velY > 0.0f) {
                // Stomped from above - classic takedown.
                e.alive = false;
                velY = JUMP_VELOCITY * 0.5f; // small bounce
                score += 50;
                PlayEffect(1400, 60);
            } else if (prow == erow) {
                // TODO(kev): add a brief invincibility window after getting hit.
                // Right now this can only trigger once per touch because
                // LoseLife() immediately moves Kev away, which is a side effect,
                // not a real fix.
                LoseLife();
            }
        }
    }

    void CheckHazardsAndPickups() {
        int col = (int)std::round(playerX);
        int row = (int)std::round(playerY);

        if (GetTile(col, row) == 'C') {
            SetTile(col, row, ' '); // consume the coin
            score += 10;
            PlayEffect(1000, 40);
        }

        if (GetTile(col, row) == 'K' && !hasBike) {
            SetTile(col, row, ' '); // Kev's found a replacement bike!
            hasBike = true;
            score += 25;
            PlayEffect(1500, 80);
            PlayEffect(1900, 90);
            // TODO(kev): show a real "You found a bike!" banner instead of just two beeps.
        }

        if (GetTile(col, row + 1) == '^') {
            LoseLife(); // spikes hurt
        }

        if (GetTile(col, row - 1) == '?') {
            SetTile(col, row - 2, 'C'); // coin blocks
            SetTile(col, row - 1, '#'); // Sets to ground tile so another coin doesn't spawn
        }

        if (GetTile(col, row - 1) == 'B') {
            SetTile(col, row - 1, ' '); // Breakable block breaks here
            velX = velY = 0.0f;
        }
    }

    void CheckLevelComplete() {
        int col = (int)std::round(playerX);
        int row = (int)std::round(playerY);
        if (GetTile(col, row) == 'F') {
            levelComplete = true;
            velX = 0.0f;
            // TODO(kev): load the next level, show a proper victory screen,
            // or return to a menu. Right now the game just freezes with a message.
        }
    }

    void RespawnPlayer() {
        playerX = spawnX;
        playerY = spawnY;
        velX = velY = 0.0f;
        onGround = false;
        // NOTE: hasBike is intentionally NOT reset here - once Kev finds the
        // bike, he keeps it across respawns.
    }

    void LoseLife() {
        lives--;
        if (lives <= 0) {
            lives = 3;
            // TODO(kev): show a real "GAME OVER" screen / return to a title
            // menu instead of just refilling lives and respawning.
        }
        RespawnPlayer();
    }

    void UpdateCamera() {
        float viewportWidth = (float)GetWidth();
        cameraX = playerX - viewportWidth / 2.0f;
        cameraX = std::max(0.0f, std::min((float)LEVEL_WIDTH - viewportWidth, cameraX));
        // TODO(kev): add vertical camera scrolling for levels taller than the console window.
    }

    // ------------------------------------------------------------------
    // Rendering
    // ------------------------------------------------------------------

    void DrawBackground() {
        // Cheap parallax: the background scrolls slower than the foreground for a depth effect.
        // TODO(kev): replace this with real parallax layers if you add a texture/sprite system.
        int viewW = GetWidth();
        int camCol = (int)(cameraX * 0.3f);

        for (int sx = 0; sx < viewW; sx++) {
            int worldX = camCol + sx;
            if (worldX % 24 < 3) {
                SetPixel(sx, 3, (char)176, Color::DarkGray, Color::Black);
                SetPixel(sx, 4, (char)176, Color::DarkGray, Color::Black);
            }
            if (worldX % 40 < 20) {
                SetPixel(sx, GROUND_ROW - 1, (char)176, Color::DarkGreen, Color::Black);
            }
        }
    }

    void DrawTile(int sx, int sy, char tile) {
        switch (tile) {
            case '#': SetPixel(sx, sy, (char)178, Color::DarkYellow, Color::Black); break; // ground
            case 'B': SetPixel(sx, sy, (char)177, Color::DarkRed, Color::Black); break;    // brick
            case '?': SetPixel(sx, sy, '?', Color::Yellow, Color::DarkYellow); break;      // item block
            case 'P': SetPixel(sx, sy, (char)219, Color::Green, Color::Black); break;      // pipe
            case '=': SetPixel(sx, sy, (char)205, Color::DarkGray, Color::Black); break;   // platform
            case 'C': SetPixel(sx, sy, (char)15, Color::Yellow, Color::Black); break;      // coin
            case '^': SetPixel(sx, sy, '^', Color::Red, Color::Black); break;              // spike
            case 'F': SetPixel(sx, sy, (char)186, Color::White, Color::Black); break;      // flagpole
            case 'K': SetPixel(sx, sy, 'K', Color::Black, Color::Cyan); break;             // bike pickup
            default: break;
        }
    }

    void DrawEnemies(int camCol, int viewW) {
        for (auto& e : enemies) {
            if (!e.alive) continue;
            int sx = (int)std::round(e.x) - camCol;
            int sy = (int)std::round(e.y);
            if (sx < 0 || sx >= viewW) continue;
            SetPixel(sx, sy, (char)1, Color::Red, Color::Black); // simple patrolling enemy
        }
    }

    void DrawUI(int uiRow) {
        WriteText(2, uiRow, "Score: " + std::to_string(score), Color::White, Color::Black);
        WriteText(20, uiRow, "Lives: " + std::to_string(lives), Color::White, Color::Black);

        int percent = (int)((playerX / (float)(LEVEL_WIDTH - 1)) * 100.0f);
        WriteText(36, uiRow, "Progress: " + std::to_string(percent) + "%", Color::Cyan, Color::Black);

        std::string rideText = hasBike ? "Riding!" : "On foot";
        WriteText(52, uiRow, rideText, hasBike ? Color::Cyan : Color::DarkGray, Color::Black);

        WriteText(GetWidth() - 28, uiRow, "ARROWS move/jump  ESC exit", Color::DarkGray, Color::Black);

        if (levelComplete) {
            std::string msg = "LEVEL COMPLETE!";
            WriteText(GetWidth() / 2 - (int)msg.size() / 2, GetHeight() / 2, msg, Color::Yellow, Color::Black);
        }
    }

    // ------------------------------------------------------------------
    // Intro sequence: wipe reveal + Kev's bike jump gone wrong
    // ------------------------------------------------------------------

    void UpdateIntro(float dt) {
        introTimer += dt;

        // Fire the "launch" sound once, right as the bike leaves the cliff edge.
        if (introTimer >= APPROACH_END && !revSoundPlayed) {
            revSoundPlayed = true;
            PlayEffect(300, 150); // TODO(kev): swap for a real engine-rev clip via PlaySound()
        }

        // ...and the crash, once it all goes wrong mid-air.
        if (introTimer >= CRASH_POINT && !crashSoundPlayed) {
            crashSoundPlayed = true;
            PlayEffect(140, 220); // TODO(kev): swap for a real crash/impact clip via PlaySound()
        }

        // TODO(kev): hook additional beats here if you want more of an intro
        // (studio card, logo flash, title music via PlaySound(), etc).

        bool skip = IsKeyPressed(VK_RETURN) || IsKeyPressed(VK_SPACE);
        if (skip || introTimer >= RIDEOUT_END) {
            state = GameState::Playing;
        }
    }

    // Computes where the bike and Kev are for the current introTimer. They
    // travel together on the way up, then split apart after CRASH_POINT: the
    // bike drops straight into the ravine (bikeVisible goes false once it's
    // fallen off the bottom of the screen) while Kev gets thrown clear and
    // lands safely on the far cliff, on foot.
    void GetIntroPositions(float& bikeX, float& bikeY, bool& bikeVisible, float& kevX, float& kevY) const {
        const float startX = 5.0f;
        const float launchX = (float)(RAVINE_LEFT - 2);
        const float intendedLandX = (float)(RAVINE_RIGHT + 2); // where the jump WOULD have landed
        const float rideOutEndX = 95.0f;
        const float groundY = (float)(INTRO_GROUND_ROW - 2);
        const float jumpPeak = 9.0f;               // how high the doomed jump arcs at its peak
        const float jumpDuration = 1.4f;            // how long the full jump would have taken, had it succeeded

        bikeVisible = true;

        if (introTimer < WIPE_DURATION) {
            bikeX = kevX = startX; bikeY = kevY = groundY; return;
        }
        if (introTimer < APPROACH_END) {
            float t = (introTimer - WIPE_DURATION) / (APPROACH_END - WIPE_DURATION);
            bikeX = kevX = startX + (launchX - startX) * t;
            bikeY = kevY = groundY;
            return;
        }
        if (introTimer < CRASH_POINT) {
            // Still airborne together, riding out the arc the jump was meant to complete.
            float t = (introTimer - APPROACH_END) / jumpDuration; // reaches 0.5 exactly at CRASH_POINT
            bikeX = kevX = launchX + (intendedLandX - launchX) * t;
            bikeY = kevY = groundY - jumpPeak * 4.0f * t * (1.0f - t); // parabola, peak at t=0.5
            return;
        }

        // --- Past here, the bike and Kev go their separate ways. ---
        float crashX = launchX + (intendedLandX - launchX) * 0.5f; // where they were at CRASH_POINT
        float crashY = groundY - jumpPeak;                          // the apex height - right where it fell apart

        if (introTimer < LAND_END) {
            float t = (introTimer - CRASH_POINT) / (LAND_END - CRASH_POINT);

            // Out of momentum, the bike just drops straight down into the ravine.
            bikeX = crashX;
            bikeY = crashY + 20.0f * t * t; // accelerating fall
            bikeVisible = bikeY < (float)GetHeight();

            // Kev gets thrown clear and tumbles safely onto the far cliff.
            kevX = crashX + (intendedLandX - crashX) * t;
            kevY = crashY + (groundY - crashY) * t - 12.0f * t * (1.0f - t); // small recovery hop
            return;
        }

        // The bike's gone. Kev dusts himself off and walks on, alone, on foot.
        bikeVisible = false;
        float t = std::min(1.0f, (introTimer - LAND_END) / (RIDEOUT_END - LAND_END));
        kevX = intendedLandX + (rideOutEndX - intendedLandX) * t;
        kevY = groundY;
    }

    void DrawIntro() {
        int viewW = GetWidth();
        int viewH = GetHeight();

        // The wipe: reveal the scene left-to-right as introTimer advances.
        float wipeProgress = std::min(1.0f, introTimer / WIPE_DURATION) * viewW;

        for (int sx = 0; sx < viewW && sx <= wipeProgress; sx++) {
            DrawIntroSceneColumn(sx, viewH);
        }

        if (introTimer >= WIPE_DURATION) {
            float bikeX, bikeY, kevX, kevY;
            bool bikeVisible;
            GetIntroPositions(bikeX, bikeY, bikeVisible, kevX, kevY);

            bool separated = introTimer >= CRASH_POINT;

            if (!separated) {
                int col = (int)std::round(bikeX);
                if (col <= wipeProgress) DrawBike(col, (int)std::round(bikeY), true);
            } else {
                if (bikeVisible) {
                    int bcol = (int)std::round(bikeX);
                    if (bcol <= wipeProgress) DrawBike(bcol, (int)std::round(bikeY), false); // riderless, tumbling
                }
                int kcol = (int)std::round(kevX);
                if (kcol <= wipeProgress) DrawKev(kcol, (int)std::round(kevY));
            }

            if (introTimer >= CRASH_POINT && introTimer < CRASH_POINT + 0.6f) {
                WriteText(44, 7, "CRASH!", Color::Red, Color::Black);
            }
        }

        std::string title = "KEV NEEDS A NEW BIKE";
        WriteText(viewW / 2 - (int)title.size() / 2, 1, title, Color::White, Color::Black);
        
        if (introTimer > 1.0f) {
            std::string hint = "Press ENTER to skip";
            WriteText(viewW - (int)hint.size() - 2, viewH - 1, hint, Color::DarkGray, Color::Black);
        }
    }

    // One column of the static intro backdrop: solid cliffs on either side
    // of a ravine whose rock walls taper down into darkness in the middle.
    void DrawIntroSceneColumn(int sx, int viewH) {
        bool onCliff = sx < RAVINE_LEFT || sx >= RAVINE_RIGHT;

        if (onCliff) {
            for (int y = INTRO_GROUND_ROW; y < viewH; y++)
                SetPixel(sx, y, (char)178, Color::DarkYellow, Color::Black);
            SetPixel(sx, INTRO_GROUND_ROW - 1, (char)176, Color::DarkGreen, Color::Black); // grassy lip
        } else {
            int depthFromEdge = std::min(sx - RAVINE_LEFT, RAVINE_RIGHT - 1 - sx);
            int wallRow = INTRO_GROUND_ROW + depthFromEdge / 2;
            for (int y = wallRow; y < viewH; y++)
                SetPixel(sx, y, (char)177, Color::DarkGray, Color::Black);
        }
    }

    // A tiny pixel-art motorcycle. When hasRider is true it's drawn with Kev
    // aboard and mid-ride; once they separate (hasRider = false) it tumbles,
    // riderless, into the ravine. TODO(kev): this is a single static pose
    // per state - add more frames and alternate on a timer for a proper
    // animation instead of just spinning the wheel/frame glyphs.
    void DrawBike(int col, int row, bool hasRider) {
        char wheelChar = (std::fmod(introTimer, 0.2f) < 0.1f) ? 'O' : 'o';

        if (hasRider) {
            SetPixel(col, row - 1, (char)2, Color::White, Color::Black); // Kev, riding
            SetPixel(col, row, '^', Color::Yellow, Color::Black);        // frame/seat
        } else {
            static const char tumbleFrames[] = { '|', '/', '-', '\\' };
            char frame = tumbleFrames[(int)(introTimer * 10.0f) % 4];
            SetPixel(col, row, frame, Color::Yellow, Color::Black);      // tumbling, out of control
        }

        SetPixel(col - 1, row + 1, wheelChar, Color::DarkGray, Color::Black); // rear wheel
        SetPixel(col + 1, row + 1, wheelChar, Color::DarkGray, Color::Black); // front wheel

        if (hasRider && introTimer > APPROACH_END) {
            SetPixel(col - 3, row + 1, '.', Color::DarkGray, Color::Black); // dust trail while airborne
            SetPixel(col - 4, row + 1, '.', Color::DarkGray, Color::Black);
        }
    }

    void DrawKev(int col, int row) {
        SetPixel(col, row, (char)2, Color::White, Color::Black);
        // TODO(kev): give Kev a couple more cells (legs/arms) once you have
        // drawing budget for it - right now he's the same single glyph used in gameplay.
    }
};

int main() {
    KevNeedsANewBikeGame game;
    game.Run();
    return 0;
}
