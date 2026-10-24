#include "raylib.h"
#include "raymath.h"
#include "raygui.h"

#include <cassert>
#include <array>
#include <vector>
#include <algorithm>

constexpr float SCREEN_SIZE = 800;

constexpr int TILE_COUNT = 20;
constexpr float TILE_SIZE = SCREEN_SIZE / TILE_COUNT;
constexpr int MAX_TURRETS = 5;

enum TileType : int
{
    GRASS,      // Marks unoccupied space, can be overwritten 
    DIRT,       // Marks the path, cannot be overwritten
    WAYPOINT,   // Marks where the path turns, cannot be overwritten
    COUNT
};

struct Cell
{
    int row;
    int col;
};

constexpr std::array<Cell, 4> DIRECTIONS{ Cell{ -1, 0 }, Cell{ 1, 0 }, Cell{ 0, -1 }, Cell{ 0, 1 } };

inline bool InBounds(Cell cell, int rows = TILE_COUNT, int cols = TILE_COUNT)
{
    return cell.col >= 0 && cell.col < cols && cell.row >= 0 && cell.row < rows;
}

void DrawTile(int row, int col, Color color)
{
    DrawRectangle(col * TILE_SIZE, row * TILE_SIZE, TILE_SIZE, TILE_SIZE, color);
}

void DrawTile(int row, int col, int type)
{
    Color colors[3] =
    {
        GREEN,
        BEIGE,
        SKYBLUE
    };
    //assert(type >= 0 && type < COUNT);
    DrawTile(row, col, colors[type]);
}

Vector2 TileCenter(int row, int col)
{
    float x = col * TILE_SIZE + TILE_SIZE * 0.5f;
    float y = row * TILE_SIZE + TILE_SIZE * 0.5f;
    return { x, y };
}

// Returns a collection of adjacent cells that match the search value.
std::vector<Cell> FloodFill(Cell start, int tiles[TILE_COUNT][TILE_COUNT], TileType searchValue)
{
    // "open" = "places we want to search", "closed" = "places we've already searched".
    std::vector<Cell> result;
    std::vector<Cell> open;
    bool closed[TILE_COUNT][TILE_COUNT]{};
    for (int row = 0; row < TILE_COUNT; row++)
    {
        for (int col = 0; col < TILE_COUNT; col++)
        {
            // We don't want to search zero-tiles, so add them to closed!
            closed[row][col] = tiles[row][col] == 0;
        }
    }

    // Add the starting cell to the exploration queue & search till there's nothing left!
    open.push_back(start);
    while (!open.empty())
    {
        // Remove from queue and prevent revisiting
        Cell cell = open.back();
        open.pop_back();
        closed[cell.row][cell.col] = true;

        // Add to result if explored cell has the desired value
        if (tiles[cell.row][cell.col] == searchValue)
            result.push_back(cell);

        // Search neighbours
        for (Cell dir : DIRECTIONS)
        {
            Cell adj = { cell.row + dir.row, cell.col + dir.col };
            if (InBounds(adj) && !closed[adj.row][adj.col] && tiles[adj.row][adj.col] != 0)
                open.push_back(adj);
        }
    }

    return result;
}

struct Bullet
{
    Vector2 position{};
    Vector2 direction{};
    float speed = 400.0f;
    float time = 0.0f;
    float radius = 5.0f;
    float damage = 20.0f;
    Color color = WHITE;
    bool destroy = false;
};

enum EnemyType
{
    BANDIT,
    ROGUE,
    BRUTE,
    BRIGAND,
    CHIEF
};
const std::vector<std::vector<EnemyType>> waveDefinitions =
{
    // Wave 1: 10 enemies
    {
        BANDIT, BANDIT, ROGUE, BANDIT, BANDIT, BRUTE, BANDIT, BANDIT, BANDIT, BRIGAND
    },

    // Wave 2: 20 enemies
    {
        BANDIT, ROGUE, BRUTE, BANDIT, BRIGAND, BANDIT, ROGUE, BANDIT, BRUTE, BRIGAND, BANDIT, ROGUE, BANDIT, BRUTE, BRIGAND, BANDIT, BRUTE, BRIGAND, BRUTE, CHIEF
    },

    // Wave 3: 30 enemies
    {
        BRUTE, ROGUE, BRIGAND, BRUTE, ROGUE, BRIGAND, BRUTE, ROGUE, BRIGAND, BRUTE, ROGUE, BRIGAND, BRUTE, ROGUE, BRIGAND, BRUTE, ROGUE, BRIGAND, BANDIT, CHIEF, 
        BANDIT, BANDIT, BRIGAND, BRUTE, ROGUE, ROGUE, BRUTE, BRIGAND, BRIGAND, CHIEF
    }
};
struct Enemy
{
    Vector2 position{};
    float health = 100.0f;
    float maxHealth = 100.0f;
    float speed = 100.0f;
    int waypointIndex = 0;
    int reward = 10;
    EnemyType type = BANDIT;
    bool destroy = false;
};

enum TurretType
{
    RIFLE_TURRET,
    MACHINEGUN_TURRET,
    SNIPER_TURRET
};
struct Turret
{
    Cell cell{};
    Enemy* target = nullptr;

    TurretType type = RIFLE_TURRET;

    float range = 200.0f;
    float fireCooldown = 0.0f;
    float fireRate = 0.75f;
    float bulletSpeed = 400.0f;

    int cost = 20;
};

bool HasTurretAt(Cell cell, const std::vector<Turret>& turrets)
{
    for (const Turret& turret : turrets)
    {
        if (turret.cell.row == cell.row &&
            turret.cell.col == cell.col)
        {
            return true;
        }
    }

    return false;
}
int main()
{
    int tiles[TILE_COUNT][TILE_COUNT]
    {
        //col:0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19    row:
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0 }, // 0
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 1
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 2
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 3
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 4
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 5
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 }, // 6
            { 0, 0, 0, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2, 0, 0, 0, 0, 0, 0, 0 }, // 7
            { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 8
            { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 9
            { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 10
            { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 11
            { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 12
            { 0, 0, 0, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 0, 0, 0 }, // 13
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0 }, // 14
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0 }, // 15
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0 }, // 16
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 1, 1, 1, 1, 1, 2, 0, 0, 0 }, // 17
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, // 18
            { 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }  // 19
    };
    std::vector<Cell> waypoints =
    {
        { 0, 12 },
        { 7, 12 },
        { 7, 3 },
        { 13, 3 },
        { 13, 16 },
        { 17, 16 },
        { 17, 9 },
        { 19, 9 }
    };
    
    float enemy_speed = 250.0f;   // <-- 250 pixels per second
    float min_distance = enemy_speed / 60.0f;
    min_distance *= 1.1f;
    bool at_end = false;

    std::vector<Bullet> bullets;

    std::vector<Turret> turrets; 
    TurretType selectedTurret = RIFLE_TURRET;
    std::vector<Enemy> enemies;
    int currentWave = 1;
    const int totalWaves = static_cast<int>(waveDefinitions.size());
    bool waveActive = false;
    int gold = 100;
    int lives = 10;
    bool gameOver = false;
    const int turretCost = 20;

    int enemiesSpawned = 0;

    float enemySpawnTimer = 0.0f;
    float enemySpawnRate = 0.5f;

    InitWindow(SCREEN_SIZE, SCREEN_SIZE, "Tower Defense");
    SetTargetFPS(60);
    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        // Start the current wave when Space is pressed.
        if (!gameOver &&
            !waveActive &&
            currentWave <= totalWaves &&
            IsKeyPressed(KEY_SPACE))
        {
            waveActive = true;
        }
        // Select turret type
        if (IsKeyPressed(KEY_ONE))
            selectedTurret = RIFLE_TURRET;

        if (IsKeyPressed(KEY_TWO))
            selectedTurret = SNIPER_TURRET;

        if (IsKeyPressed(KEY_THREE))
            selectedTurret = MACHINEGUN_TURRET;
        // Spawn enemies only while a wave is active.
        if (waveActive &&
            currentWave <= totalWaves &&
            enemiesSpawned <
            static_cast<int>(waveDefinitions[currentWave - 1].size()))
        {
            enemySpawnTimer += dt;

            if (enemySpawnTimer >= enemySpawnRate)
            {
                enemySpawnTimer = 0.0f;

                Enemy enemy{};

                enemy.position = TileCenter(
                    waypoints[0].row,
                    waypoints[0].col
                );

                enemy.waypointIndex = 1;

                // Enemy spawning
                enemy.type =
                    waveDefinitions[currentWave - 1][enemiesSpawned];

                switch (enemy.type)
                {
                case BANDIT:
                    enemy.health = 100.0f;
                    enemy.maxHealth = 100.0f;
                    enemy.speed = 100.0f;
                    enemy.reward = 10;
                    break;

                case ROGUE:
                    enemy.health = 50.0f;
                    enemy.maxHealth = 50.0f;
                    enemy.speed = 500.0f;
                    enemy.reward = 20;
                    break;

                case BRUTE:
                    enemy.health = 500.0f;
                    enemy.maxHealth = 500.0f;
                    enemy.speed = 75.0f;
                    enemy.reward = 30;
                    break;
                case BRIGAND:
                    enemy.health = 250.0f;
                    enemy.maxHealth = 250.0f;
                    enemy.speed = 150.0f;
                    enemy.reward = 40;
                    break;

                case CHIEF:
                    enemy.health = 1000.0f;
                    enemy.maxHealth = 1000.0f;
                    enemy.speed = 50.0f;
                    enemy.reward = 50;
                    break;
                }

                enemies.push_back(enemy);
                enemiesSpawned++;
            }
        }

        // Start the current wave when Space is pressed.
        if (!gameOver &&
            !waveActive &&
            currentWave <= totalWaves &&
            IsKeyPressed(KEY_SPACE))
        {
            waveActive = true;
        }

        // Get the mouse position and convert it to a grid cell.
        Vector2 mousePosition = GetMousePosition();

        Cell clickedCell;
        clickedCell.col = (int)(mousePosition.x / TILE_SIZE);
        clickedCell.row = (int)(mousePosition.y / TILE_SIZE);

         // Add turret
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            int selectedCost = 20;

            switch (selectedTurret)
            {
            case RIFLE_TURRET:
                selectedCost = 20;
                break;

            case MACHINEGUN_TURRET:
                selectedCost = 60;
                break;

            case SNIPER_TURRET:
                selectedCost = 40;
                break;
            }

            if (!gameOver &&
                InBounds(clickedCell) &&
                tiles[clickedCell.row][clickedCell.col] == GRASS &&
                !HasTurretAt(clickedCell, turrets) &&
                turrets.size() < MAX_TURRETS &&
                gold >= selectedCost)
            {
                Turret turret{};
                turret.cell = clickedCell;
                turret.type = selectedTurret;
                turret.cost = selectedCost;

                switch (turret.type)
                {
                case RIFLE_TURRET:
                    turret.range = 500.0f;
                    turret.fireRate = 0.5f;
                    turret.bulletSpeed = 1000.0f;
                    break;

                case MACHINEGUN_TURRET:
                    turret.range = 250.0f;
                    turret.fireRate = 0.25f;
                    turret.bulletSpeed = 1000.0f;
                    break;

                case SNIPER_TURRET:
                    turret.range = 750.0f;
                    turret.fireRate = 1.00f;
                    turret.bulletSpeed = 2000.0f;
                    break;
                }

                turrets.push_back(turret);
                gold -= turret.cost;
            }
        }

        // Removing a turret and refunding it
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            if (InBounds(clickedCell))
            {
                auto turretIt = std::find_if(
                    turrets.begin(),
                    turrets.end(),
                    [clickedCell](const Turret& turret)
                    {
                        return turret.cell.row == clickedCell.row &&
                            turret.cell.col == clickedCell.col;
                    }
                );

                // Refunding the turret
                if (turretIt != turrets.end())
                {
                    gold += turretIt->cost / 2;
                    turrets.erase(turretIt);
                }
            }
        }
        // Enemy movement
        for (Enemy& enemy : enemies)
        {
            if (enemy.destroy)
                continue;

            // Check whether the enemy has already reached the end.
            if (enemy.waypointIndex >= (int)waypoints.size())
            {
                enemy.destroy = true;
                lives--;
                continue;
            }

            Cell waypoint = waypoints[enemy.waypointIndex];

            Vector2 targetPosition =
                TileCenter(waypoint.row, waypoint.col);

            Vector2 direction =
                Vector2Normalize(targetPosition - enemy.position);

            float distance =
                Vector2Distance(enemy.position, targetPosition);

            float movement = enemy.speed * dt;

            if (distance <= movement)
            {
                enemy.position = targetPosition;
                enemy.waypointIndex++;

                // If enemy reaches the end, they despawn and you lose health
                if (enemy.waypointIndex >= (int)waypoints.size())
                {
                    enemy.destroy = true;
                    lives--;
                    continue;
                }
            }
            else
            {
                enemy.position += direction * movement;
            }

            // Remove enemies whose health has reached zero.
            if (enemy.health <= 0.0f)
                enemy.destroy = true;
        }
        // Check for Game Over
        if (lives <= 0)
        {
            lives = 0;
            gameOver = true;
        }

        // Turret Targeting and firing
        for (Turret& turret : turrets)
        {
            turret.fireCooldown -= dt;
            turret.target = nullptr;

            Vector2 turretPosition =
                TileCenter(turret.cell.row, turret.cell.col);

            float closestDistance = turret.range;
            Enemy* target = nullptr;

            for (Enemy& enemy : enemies)
            {
                if (enemy.destroy)
                    continue;

                float distance =
                    Vector2Distance(turretPosition, enemy.position);

                if (distance < closestDistance)
                {
                    closestDistance = distance;
                    target = &enemy;
                }
            }

            turret.target = target;

            // Turret Targeting and firing cont
            if (turret.target != nullptr &&
                turret.fireCooldown <= 0.0f)
            {
                Bullet bullet{};

                bullet.position = turretPosition;
                bullet.direction = Vector2Normalize(
                    turret.target->position - turretPosition
                );

                bullet.speed = turret.bulletSpeed;
                bullet.radius = 5.0f;
                bullet.damage = 25.0f;

                bullets.push_back(bullet);

                turret.fireCooldown = turret.fireRate;
            }
        }

        // Bullet info
        for (Bullet& bullet : bullets)
        {
            Vector2 bullet_velocity = bullet.direction * bullet.speed;
            bullet.position += bullet_velocity * dt;
            bullet.time += dt;

            // Bullet lifetime
            bullet.destroy |= bullet.time >= 1.0f;

            Rectangle screen_rec;
            screen_rec.x = 0.0f;
            screen_rec.y = 0.0f;
            screen_rec.width = GetScreenWidth();
            screen_rec.height = GetScreenHeight();

            bullet.destroy |= !CheckCollisionCircleRec(bullet.position, bullet.radius, screen_rec);
        }

        // Bullet damage and collision
        for (Bullet& bullet : bullets)
        {
            if (bullet.destroy)
                continue;

            for (Enemy& enemy : enemies)
            {
                if (enemy.destroy)
                    continue;

                float distance = Vector2Distance(
                    bullet.position,
                    enemy.position
                );

                if (distance <= bullet.radius + 15.0f)
                {
                    enemy.health -= bullet.damage;
                    bullet.destroy = true;

                    // Gold upon killing enemies
                    if (enemy.health <= 0.0f)
                    {
                        enemy.health = 0.0f;
                        enemy.destroy = true;
                        gold += enemy.reward;
                    }

                    break;
                }
            }
        }

        std::erase_if(bullets, [](Bullet& bullet)
        {
            return bullet.destroy;
        });

        std::erase_if(enemies, [](Enemy& enemy)
        {
            return enemy.destroy;
        });
        // Wave system
        if (waveActive &&
            currentWave <= totalWaves &&
            enemiesSpawned >=
            static_cast<int>(waveDefinitions[currentWave - 1].size()) &&
            enemies.empty())
        {
            waveActive = false;

            // Destroy all turrets without refunding gold.
            turrets.clear();

            currentWave++;

            if (currentWave <= totalWaves)
            {
                enemiesSpawned = 0;
                enemySpawnTimer = 0.0f;
            }
        }
        BeginDrawing();
        ClearBackground(BLACK);
        // Entire grid
        for (int row = 0; row < TILE_COUNT; row++)
        {
            for (int col = 0; col < TILE_COUNT; col++)
            {
                DrawTile(row, col, tiles[row][col]);
            }
        }

        for (const Bullet& bullet : bullets)
        {
            DrawCircleV(bullet.position, bullet.radius, bullet.color);
        }
        // Turret placement on grid
        for (const Turret& turret : turrets)
        {
            Vector2 center = TileCenter(
                turret.cell.row,
                turret.cell.col
            );

            Color turretColor = ORANGE;

            switch (turret.type)
            {
            case RIFLE_TURRET:
                turretColor = DARKBLUE;
                break;

            case MACHINEGUN_TURRET:
                turretColor = RED;
                break;

            case SNIPER_TURRET:
                turretColor = DARKGREEN;
                break;
            }

            DrawRectangle(
                (int)(center.x - TILE_SIZE / 2),
                (int)(center.y - TILE_SIZE / 2),
                (int)TILE_SIZE,
                (int)TILE_SIZE,
                turretColor
            );
        }

        // Enemies
        for (const Enemy& enemy : enemies)
        {
            if (enemy.destroy)
                continue;

            Color enemyColor = BROWN;

            switch (enemy.type)
            {
            case BANDIT:
                enemyColor = BROWN;
                break;

            case ROGUE:
                enemyColor = GOLD;
                break;

            case BRUTE:
                enemyColor = PURPLE;
                break;
            case BRIGAND:
                enemyColor = ORANGE;
                break;

            case CHIEF:
                enemyColor = BLACK;
                break;
            }

            DrawCircleV(enemy.position, 15.0f, enemyColor);

            // Depleted enemy health bar
            DrawRectangle(
                (int)(enemy.position.x - 15),
                (int)(enemy.position.y - 25),
                30,
                5,
                RED
            );

            // Current enemy health 
            float healthWidth = std::clamp(
                enemy.health / enemy.maxHealth,
                0.0f,
                1.0f
            ) * 30.0f;

            DrawRectangle(
                (int)(enemy.position.x - 15),
                (int)(enemy.position.y - 25),
                (int)healthWidth,
                5,
                GREEN
            );
        } 

        // Wave tracker
        DrawRectangle(5, 5, 320, 35, DARKGRAY);

        if (currentWave > totalWaves)
        {
            DrawText(
                "All waves defeated!",
                10, 12, 20, WHITE
            );
        }
        else if (!waveActive)
        {
            DrawText(
                TextFormat("Press SPACE to Start Wave %d", currentWave),
                10, 12, 20, WHITE
            );
        }
        else
        {
            DrawText(
                TextFormat("Wave: %d / %d", currentWave, totalWaves),
                10, 12, 20, WHITE
            );
        }
        // Gold counter
        DrawRectangle(5, 45, 150, 35, DARKGRAY);

        DrawText(
            TextFormat("Gold: %d", gold),
            10, 52, 20, GOLD
        );
        // Life counter
        DrawRectangle(5, 195, 150, 35, DARKGRAY);

        DrawText(
            TextFormat("Lives: %d", lives),
            10, 202, 20,
            lives <= 3 ? RED : WHITE
        );
        // Turret counter
        DrawRectangle(5, 235, 180, 35, DARKGRAY);

        DrawText(
            TextFormat("Turrets: %d / %d",
                (int)turrets.size(), MAX_TURRETS),
            10, 242, 20, WHITE
        );
        // Turret selection menu
        DrawRectangle(5, 85, 280, 105, DARKGRAY);

        DrawText("SELECT TURRET (1 / 2 / 3)", 10, 90, 16, WHITE);

        Color rifleColor =
            selectedTurret == RIFLE_TURRET ? DARKBLUE : GRAY;

        Color sniperColor =
            selectedTurret == SNIPER_TURRET ? DARKGREEN : GRAY;

        Color machinegunColor =
            selectedTurret == MACHINEGUN_TURRET ? RED : GRAY;

        DrawText(
            TextFormat("%s Rifle - 20 Gold",
                selectedTurret == RIFLE_TURRET ? ">" : " "),
            10, 111, 16, rifleColor
        );

        DrawText(
            TextFormat("%s Sniper - 40 Gold",
                selectedTurret == SNIPER_TURRET ? ">" : " "),
            10, 133, 16, sniperColor
        );

        DrawText(
            TextFormat("%s Machinegun - 60 Gold",
                selectedTurret == MACHINEGUN_TURRET ? ">" : " "),
            10, 155, 16, machinegunColor
        );
        //Game Over
        if (lives <= 0)
        {
            DrawRectangle(
                0, 0,
                (int)SCREEN_SIZE,
                (int)SCREEN_SIZE,
                Fade(BLACK, 0.7f)
            );

            DrawText(
                "GAME OVER",
                270, 350, 40, RED
            );
        }
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
