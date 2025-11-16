// Ultimate Snake - SFML (single-file)
// Requires SFML (2.5+) installed on your system.
// Build (Linux/macOS):
// g++ snake_sfml_main.cpp -o snake -lsfml-graphics -lsfml-window -lsfml-system -std=c++17
// Build (Windows, MSYS/MinGW):
// g++ snake_sfml_main.cpp -o snake.exe -lsfml-graphics -lsfml-window -lsfml-system -std=c++17

#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <vector>
#include <deque>
#include <random>
#include <fstream>
#include <string>
#include <chrono>

using namespace std::chrono;

// GRID CONFIG
const int CELL_SIZE = 20;           // pixels per grid cell
const int GRID_COLS = 40;          // width in cells (bigger platform)
const int GRID_ROWS = 28;          // height in cells
const int WINDOW_W = GRID_COLS * CELL_SIZE;
const int WINDOW_H = GRID_ROWS * CELL_SIZE + 80; // extra for UI

// GAME SPEED
float baseMoveDelay = 0.12f; // seconds between moves (will decrease as score grows)

// COLORS
const sf::Color BG_COLOR(18, 18, 30);
const sf::Color GRID_COLOR(28, 28, 45);
const sf::Color SNAKE_HEAD_COLOR(120, 220, 120);
const sf::Color SNAKE_BODY_COLOR(80, 180, 80);
const sf::Color FRUIT_COLOR(245, 200, 70);
const sf::Color GOLD_COLOR(255, 200, 80);
const sf::Color POISON_COLOR(200, 80, 80);
const sf::Color OBST_COLOR(80, 120, 180);

// Food types
enum class FoodType { Normal, Gold, Poison };

struct Food {
    sf::Vector2i pos;
    FoodType type;
};

enum class Dir { None, Up, Down, Left, Right };

// Utility: RNG
std::mt19937 rng((unsigned)steady_clock::now().time_since_epoch().count());

int randInt(int a, int b) {
    std::uniform_int_distribution<int> d(a, b);
    return d(rng);
}

// Save/load high score
int loadHighscore(const std::string& fn = "snake_highscore.txt") {
    std::ifstream ifs(fn);
    if (!ifs) return 0;
    int v; ifs >> v; return v;
}
void saveHighscore(int v, const std::string& fn = "snake_highscore.txt") {
    std::ofstream ofs(fn); if (ofs) ofs << v;
}

// Main game class
class SnakeGame {
public:
    SnakeGame();
    void run();

private:
    void reset();
    void spawnFood();
    void spawnGold();
    void spawnPoison();
    void spawnObstacles(int count);
    bool cellOccupied(const sf::Vector2i& p) const;

    void processEvents();
    void update(float dt);
    void render();
    void moveSnake();
    void grow(int amount = 1);
    void shrink(int amount = 1);
    void handleFoodCollision();

    // members
    sf::RenderWindow window;
    sf::Font font;
    bool hasFont = false;

    std::deque<sf::Vector2i> snake; // head at front
    Dir dir = Dir::None;
    Food food;
    Food gold;
    Food poison;
    bool goldActive = false;
    bool poisonActive = false;

    std::vector<sf::Vector2i> obstacles;

    float moveTimer = 0.f;
    float moveDelay = baseMoveDelay;

    int score = 0;
    int highscore = 0;
    bool paused = false;
    bool gameOver = false;

    // UI
    sf::RectangleShape cellShape;
    sf::Text uiText;

};

SnakeGame::SnakeGame()
    : window(sf::VideoMode(WINDOW_W, WINDOW_H), "Ultimate Snake - SFML", sf::Style::Close)
{
    window.setFramerateLimit(60);
    // load font if available (place a .ttf in same folder or system path)
    if (font.loadFromFile("./arial.ttf") || font.loadFromFile("./Roboto-Regular.ttf")) {
        hasFont = true;
        uiText.setFont(font);
    }
    uiText.setCharacterSize(18);
    uiText.setFillColor(sf::Color::White);

    cellShape.setSize(sf::Vector2f(CELL_SIZE - 1, CELL_SIZE - 1));
    cellShape.setOutlineThickness(0);

    highscore = loadHighscore();
    reset();
}

void SnakeGame::reset() {
    snake.clear();
    int startX = GRID_ROWS / 2;
    int startY = GRID_COLS / 2;
    snake.push_back({ startX, startY });
    snake.push_back({ startX, startY - 1 });
    snake.push_back({ startX, startY - 2 });
    dir = Dir::Right;

    score = 0;
    moveDelay = baseMoveDelay;
    moveTimer = 0.f;
    paused = false;
    gameOver = false;

    spawnFood();
    goldActive = false; poisonActive = false;
    spawnObstacles(18); // more obstacles for bigger board
}

bool SnakeGame::cellOccupied(const sf::Vector2i& p) const {
    for (auto& s : snake) if (s == p) return true;
    for (auto& o : obstacles) if (o == p) return true;
    return false;
}

void SnakeGame::spawnFood() {
    sf::Vector2i p;
    do { p.x = randInt(0, GRID_ROWS - 1); p.y = randInt(0, GRID_COLS - 1); } while (cellOccupied(p));
    food.pos = p; food.type = FoodType::Normal;
}
void SnakeGame::spawnGold() {
    sf::Vector2i p;
    do { p.x = randInt(0, GRID_ROWS - 1); p.y = randInt(0, GRID_COLS - 1); } while (cellOccupied(p) || (p == food.pos));
    gold.pos = p; gold.type = FoodType::Gold; goldActive = true;
}
void SnakeGame::spawnPoison() {
    sf::Vector2i p;
    do { p.x = randInt(0, GRID_ROWS - 1); p.y = randInt(0, GRID_COLS - 1); } while (cellOccupied(p) || (p == food.pos));
    poison.pos = p; poison.type = FoodType::Poison; poisonActive = true;
}

void SnakeGame::spawnObstacles(int count) {
    obstacles.clear();
    obstacles.reserve(count);
    for (int i = 0; i < count; i++) {
        sf::Vector2i p;
        do { p.x = randInt(1, GRID_ROWS - 2); p.y = randInt(1, GRID_COLS - 2); } while (cellOccupied(p) || (p == food.pos));
        obstacles.push_back(p);
    }
}

void SnakeGame::run() {
    sf::Clock clock;
    float goldTimer = 0, goldDuration = 6.0f;
    float poisonTimer = 0, poisonDuration = 10.0f;
    float goldSpawnCooldown = 0;

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        processEvents();
        if (!paused && !gameOver) {
            // spawn gold occasionally
            goldSpawnCooldown -= dt;
            if (!goldActive && goldSpawnCooldown <= 0 && randInt(0, 100) < 12) { // ~12% chance after cooldown
                spawnGold(); goldActive = true; goldTimer = 0; goldSpawnCooldown = 8.0f + randInt(0, 6);
            }
            if (goldActive) { goldTimer += dt; if (goldTimer > goldDuration) { goldActive = false; } }

            // spawn poison rarely
            poisonTimer += dt;
            if (!poisonActive && poisonTimer > 12.0f && randInt(0, 100) < 20) { spawnPoison(); poisonTimer = 0; }
            if (poisonActive) { poisonTimer += dt; if (poisonTimer > poisonDuration) poisonActive = false; }

            update(dt);
        }
        render();
    }
}

void SnakeGame::processEvents() {
    sf::Event ev;
    while (window.pollEvent(ev)) {
        if (ev.type == sf::Event::Closed) window.close();
        else if (ev.type == sf::Event::KeyPressed) {
            if (ev.key.code == sf::Keyboard::Up && dir != Dir::Down) dir = Dir::Up;
            else if (ev.key.code == sf::Keyboard::Down && dir != Dir::Up) dir = Dir::Down;
            else if (ev.key.code == sf::Keyboard::Left && dir != Dir::Right) dir = Dir::Left;
            else if (ev.key.code == sf::Keyboard::Right && dir != Dir::Left) dir = Dir::Right;
            else if (ev.key.code == sf::Keyboard::Space) paused = !paused;
            else if (ev.key.code == sf::Keyboard::R && gameOver) reset();
            else if (ev.key.code == sf::Keyboard::W) wallsEnabled = !wallsEnabled;
        }
    }
}

void SnakeGame::update(float dt) {
    moveTimer += dt;
    if (moveTimer >= moveDelay) {
        moveTimer = 0.f;
        moveSnake();
        handleFoodCollision();
        // dynamic speed: decrease delay as score increases (but with lower bound)
        float newDelay = baseMoveDelay - (score * 0.003f);
        moveDelay = std::max(0.045f, newDelay);
    }
}

void SnakeGame::moveSnake() {
    if (dir == Dir::None) return;
    sf::Vector2i head = snake.front();
    sf::Vector2i nhead = head;
    if (dir == Dir::Up) nhead.x -= 1;
    else if (dir == Dir::Down) nhead.x += 1;
    else if (dir == Dir::Left) nhead.y -= 1;
    else if (dir == Dir::Right) nhead.y += 1;

    // walls behavior
    if (!wallsEnabled) {
        if (nhead.x < 0) nhead.x = GRID_ROWS - 1;
        if (nhead.x >= GRID_ROWS) nhead.x = 0;
        if (nhead.y < 0) nhead.y = GRID_COLS - 1;
        if (nhead.y >= GRID_COLS) nhead.y = 0;
    }
    else {
        if (nhead.x < 0 || nhead.x >= GRID_ROWS || nhead.y < 0 || nhead.y >= GRID_COLS) {
            gameOver = true; return;
        }
    }

    // collision with tail
    for (size_t i = 0; i < snake.size(); ++i) if (snake[i] == nhead) { gameOver = true; return; }
    // collision with obstacles
    for (auto& o : obstacles) if (o == nhead) { gameOver = true; return; }

    snake.push_front(nhead);
    // normally pop back - unless we ate
    // we'll manage size in handleFoodCollision
    if ((int)snake.size() > 1 && snake.size() > (size_t)(3 + score / 10 + 0)) {
        // ensure some baseline length control; actual growth controlled elsewhere
    }
    // remove last by default
    snake.pop_back();
}

void SnakeGame::grow(int amount) {
    for (int i = 0; i < amount; i++) {
        // add a new segment at tail's end by duplicating last element
        if (!snake.empty()) snake.push_back(snake.back());
    }
}
void SnakeGame::shrink(int amount) {
    for (int i = 0; i < amount; i++) {
        if (snake.size() > 1) snake.pop_back();
    }
}

void SnakeGame::handleFoodCollision() {
    sf::Vector2i head = snake.front();
    // normal food
    if (head == food.pos) {
        score += 10;
        grow(1);
        spawnFood();
        // small chance to spawn gold immediately
        if (randInt(0, 100) < 18) spawnGold();
        // update highscore
        if (score > highscore) { highscore = score; saveHighscore(highscore); }
        return;
    }
    if (goldActive && head == gold.pos) {
        score += 35;
        grow(2);
        goldActive = false;
        if (score > highscore) { highscore = score; saveHighscore(highscore); }
        return;
    }
    if (poisonActive && head == poison.pos) {
        score = std::max(0, score - 15);
        shrink(1);
        poisonActive = false;
        return;
    }
}

void SnakeGame::render() {
    window.clear(BG_COLOR);

    // draw grid background optionally (subtle)
    sf::RectangleShape r;
    r.setSize(sf::Vector2f(CELL_SIZE - 1, CELL_SIZE - 1));
    r.setFillColor(GRID_COLOR);

    for (int i = 0; i < GRID_ROWS; i++) {
        for (int j = 0; j < GRID_COLS; j++) {
            r.setPosition(j * CELL_SIZE, i * CELL_SIZE);
            window.draw(r);
        }
    }

    // draw obstacles
    r.setFillColor(OBST_COLOR);
    for (auto& o : obstacles) { r.setPosition(o.y * CELL_SIZE, o.x * CELL_SIZE); window.draw(r); }

    // draw food
    r.setFillColor(FRUIT_COLOR);
    r.setPosition(food.pos.y * CELL_SIZE, food.pos.x * CELL_SIZE); window.draw(r);
    if (goldActive) { r.setFillColor(GOLD_COLOR); r.setPosition(gold.pos.y * CELL_SIZE, gold.pos.x * CELL_SIZE); window.draw(r); }
    if (poisonActive) { r.setFillColor(POISON_COLOR); r.setPosition(poison.pos.y * CELL_SIZE, poison.pos.x * CELL_SIZE); window.draw(r); }

    // draw snake body
    r.setFillColor(SNAKE_BODY_COLOR);
    for (size_t i = 1; i < snake.size(); ++i) { r.setPosition(snake[i].y * CELL_SIZE, snake[i].x * CELL_SIZE); window.draw(r); }
    // head
    r.setFillColor(SNAKE_HEAD_COLOR);
    r.setPosition(snake.front().y * CELL_SIZE, snake.front().x * CELL_SIZE); window.draw(r);

    // UI panel
    sf::RectangleShape panel(sf::Vector2f(WINDOW_W, 80));
    panel.setFillColor(sf::Color(12, 12, 24, 220));
    panel.setPosition(0, GRID_ROWS * CELL_SIZE);
    window.draw(panel);

    if (hasFont) {
        uiText.setFont(font);
        uiText.setCharacterSize(18);
        uiText.setFillColor(sf::Color::White);
        uiText.setString("Score: " + std::to_string(score) + "   Highscore: " + std::to_string(highscore) + (paused ? "   [PAUSED]" : ""));
        uiText.setPosition(8, GRID_ROWS * CELL_SIZE + 12);
        window.draw(uiText);

        uiText.setCharacterSize(14);
        uiText.setPosition(8, GRID_ROWS * CELL_SIZE + 38);
        uiText.setString("Arrows to move  •  Space to pause  •  W to toggle walls  •  R to restart");
        window.draw(uiText);
    }

    if (gameOver) {
        sf::Text t;
        if (hasFont) t.setFont(font);
        t.setString("GAME OVER - Press R to Restart");
        t.setCharacterSize(36);
        t.setFillColor(sf::Color::Red);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(b.width / 2.f, b.height / 2.f);
        t.setPosition(WINDOW_W / 2.f, WINDOW_H / 2.f - 20);
        window.draw(t);
    }

    window.display();
}

int main() {
    SnakeGame game;
    game.run();
    return 0;
}
