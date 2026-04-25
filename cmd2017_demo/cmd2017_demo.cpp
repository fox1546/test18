#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <thread>
#include <mutex>
#include <chrono>
#include <random>
#include <sstream>
#include <algorithm>
#include <ctime>

#pragma comment(lib, "ws2_32.lib")

#define PORT 8000
#define BUFFER_SIZE 8192

enum Direction {
    UP,
    DOWN,
    LEFT,
    RIGHT
};

struct Point {
    int x;
    int y;
    Point(int x = 0, int y = 0) : x(x), y(y) {}
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
};

class SnakeGame {
private:
    std::deque<Point> snake;
    Point food;
    Direction direction;
    Direction nextDirection;
    bool gameOver;
    bool gameWon;
    int width;
    int height;
    int speed;
    bool autoPlay;
    std::mt19937 rng;
    std::mutex mtx;
    bool initialized;

public:
    SnakeGame() : width(20), height(15), speed(5), gameOver(false), gameWon(false), autoPlay(false), initialized(false) {
        std::random_device rd;
        rng.seed(rd());
    }

    void init(int w, int h, int s) {
        std::lock_guard<std::mutex> lock(mtx);
        width = w;
        height = h;
        speed = s;
        gameOver = false;
        gameWon = false;
        autoPlay = false;
        initialized = true;

        snake.clear();
        int startX = width / 2;
        int startY = height / 2;
        snake.push_back(Point(startX, startY));
        snake.push_back(Point(startX - 1, startY));
        snake.push_back(Point(startX - 2, startY));

        direction = RIGHT;
        nextDirection = RIGHT;
        spawnFood();
    }

    void spawnFood() {
        std::uniform_int_distribution<int> distX(0, width - 1);
        std::uniform_int_distribution<int> distY(0, height - 1);

        bool valid = false;
        while (!valid) {
            food.x = distX(rng);
            food.y = distY(rng);
            valid = true;
            for (const auto& segment : snake) {
                if (segment == food) {
                    valid = false;
                    break;
                }
            }
        }
    }

    void setDirection(Direction dir) {
        std::lock_guard<std::mutex> lock(mtx);
        if ((direction == UP && dir == DOWN) ||
            (direction == DOWN && dir == UP) ||
            (direction == LEFT && dir == RIGHT) ||
            (direction == RIGHT && dir == LEFT)) {
            return;
        }
        nextDirection = dir;
    }

    void move() {
        std::lock_guard<std::mutex> lock(mtx);
        if (gameOver || gameWon || !initialized) return;

        direction = nextDirection;
        Point head = snake.front();
        Point newHead = head;

        switch (direction) {
        case UP: newHead.y--; break;
        case DOWN: newHead.y++; break;
        case LEFT: newHead.x--; break;
        case RIGHT: newHead.x++; break;
        }

        if (newHead.x < 0 || newHead.x >= width || newHead.y < 0 || newHead.y >= height) {
            gameOver = true;
            return;
        }

        for (const auto& segment : snake) {
            if (segment == newHead) {
                gameOver = true;
                return;
            }
        }

        snake.push_front(newHead);

        if (newHead == food) {
            if (snake.size() >= width * height) {
                gameWon = true;
                return;
            }
            spawnFood();
        }
        else {
            snake.pop_back();
        }
    }

    void autoPlayMove() {
        std::lock_guard<std::mutex> lock(mtx);
        if (gameOver || gameWon || !initialized) return;

        Point head = snake.front();
        Point target = food;

        std::vector<Direction> possibleMoves;

        if (head.y > 0 && direction != DOWN) {
            Point next(head.x, head.y - 1);
            if (!isBodyCollision(next)) {
                possibleMoves.push_back(UP);
            }
        }
        if (head.y < height - 1 && direction != UP) {
            Point next(head.x, head.y + 1);
            if (!isBodyCollision(next)) {
                possibleMoves.push_back(DOWN);
            }
        }
        if (head.x > 0 && direction != RIGHT) {
            Point next(head.x - 1, head.y);
            if (!isBodyCollision(next)) {
                possibleMoves.push_back(LEFT);
            }
        }
        if (head.x < width - 1 && direction != LEFT) {
            Point next(head.x + 1, head.y);
            if (!isBodyCollision(next)) {
                possibleMoves.push_back(RIGHT);
            }
        }

        if (possibleMoves.empty()) {
            gameOver = true;
            return;
        }

        Direction bestMove = possibleMoves[0];
        int minDist = INT_MAX;

        for (const auto& move : possibleMoves) {
            Point nextPoint = head;
            switch (move) {
            case UP: nextPoint.y--; break;
            case DOWN: nextPoint.y++; break;
            case LEFT: nextPoint.x--; break;
            case RIGHT: nextPoint.x++; break;
            }

            int dist = abs(nextPoint.x - target.x) + abs(nextPoint.y - target.y);

            int space = countAccessibleSpace(nextPoint);
            if (space >= (int)snake.size()) {
                if (dist < minDist) {
                    minDist = dist;
                    bestMove = move;
                }
            }
        }

        nextDirection = bestMove;
    }

    int countAccessibleSpace(Point start) {
        std::vector<std::vector<bool>> visited(height, std::vector<bool>(width, false));
        for (const auto& segment : snake) {
            if (segment.y >= 0 && segment.y < height && segment.x >= 0 && segment.x < width) {
                visited[segment.y][segment.x] = true;
            }
        }
        visited[start.y][start.x] = true;

        std::vector<Point> queue;
        queue.push_back(start);
        int count = 0;

        while (!queue.empty()) {
            Point p = queue.back();
            queue.pop_back();
            count++;

            Point neighbors[] = {
                Point(p.x, p.y - 1),
                Point(p.x, p.y + 1),
                Point(p.x - 1, p.y),
                Point(p.x + 1, p.y)
            };

            for (const auto& np : neighbors) {
                if (np.x >= 0 && np.x < width && np.y >= 0 && np.y < height) {
                    if (!visited[np.y][np.x]) {
                        visited[np.y][np.x] = true;
                        queue.push_back(np);
                    }
                }
            }
        }
        return count;
    }

    bool isBodyCollision(Point p) {
        for (size_t i = 0; i < snake.size() - 1; i++) {
            if (snake[i] == p) {
                return true;
            }
        }
        return false;
    }

    std::string getState() {
        std::lock_guard<std::mutex> lock(mtx);
        std::stringstream ss;
        ss << "{";
        ss << "\"width\":" << width << ",";
        ss << "\"height\":" << height << ",";
        ss << "\"speed\":" << speed << ",";
        ss << "\"gameOver\":" << (gameOver ? "true" : "false") << ",";
        ss << "\"gameWon\":" << (gameWon ? "true" : "false") << ",";
        ss << "\"autoPlay\":" << (autoPlay ? "true" : "false") << ",";
        ss << "\"initialized\":" << (initialized ? "true" : "false") << ",";
        ss << "\"score\":" << (snake.size() - 3) << ",";
        ss << "\"food\":{\"x\":" << food.x << ",\"y\":" << food.y << "},";
        ss << "\"snake\":[";
        for (size_t i = 0; i < snake.size(); i++) {
            if (i > 0) ss << ",";
            ss << "{\"x\":" << snake[i].x << ",\"y\":" << snake[i].y << "}";
        }
        ss << "]}";
        return ss.str();
    }

    bool isGameOver() { return gameOver; }
    bool isGameWon() { return gameWon; }
    bool isInitialized() { return initialized; }
    int getSpeed() { return speed; }
    bool isAutoPlay() { return autoPlay; }
    void setAutoPlay(bool value) { autoPlay = value; }
};

SnakeGame game;
std::mutex gameMtx;
bool serverRunning = true;

std::string urlDecode(const std::string& str) {
    std::string decoded;
    for (size_t i = 0; i < str.length(); i++) {
        if (str[i] == '%' && i + 2 < str.length()) {
            int value;
            std::istringstream is(str.substr(i + 1, 2));
            if (is >> std::hex >> value) {
                decoded += static_cast<char>(value);
                i += 2;
            }
        }
        else if (str[i] == '+') {
            decoded += ' ';
        }
        else {
            decoded += str[i];
        }
    }
    return decoded;
}

std::map<std::string, std::string> parseQuery(const std::string& query) {
    std::map<std::string, std::string> params;
    size_t pos = 0;
    while (pos < query.length()) {
        size_t ampPos = query.find('&', pos);
        if (ampPos == std::string::npos) ampPos = query.length();
        std::string pair = query.substr(pos, ampPos - pos);
        size_t eqPos = pair.find('=');
        if (eqPos != std::string::npos) {
            std::string key = urlDecode(pair.substr(0, eqPos));
            std::string value = urlDecode(pair.substr(eqPos + 1));
            params[key] = value;
        }
        pos = ampPos + 1;
    }
    return params;
}

std::string getIndexPage() {
    std::string html = ""
"<!DOCTYPE html>\n"
"<html lang=\"zh-CN\">\n"
"<head>\n"
"    <meta charset=\"UTF-8\">\n"
"    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
"    <title>Snake Game - Settings</title>\n"
"    <style>\n"
"        * { margin: 0; padding: 0; box-sizing: border-box; }\n"
"        body {\n"
"            font-family: 'Microsoft YaHei', Arial, sans-serif;\n"
"            background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);\n"
"            min-height: 100vh;\n"
"            display: flex;\n"
"            justify-content: center;\n"
"            align-items: center;\n"
"            padding: 20px;\n"
"        }\n"
"        .container {\n"
"            background: rgba(255, 255, 255, 0.95);\n"
"            border-radius: 20px;\n"
"            box-shadow: 0 20px 60px rgba(0, 0, 0, 0.3);\n"
"            padding: 40px;\n"
"            max-width: 500px;\n"
"            width: 100%;\n"
"        }\n"
"        h1 {\n"
"            text-align: center;\n"
"            color: #0f3460;\n"
"            margin-bottom: 30px;\n"
"            font-size: 2.5em;\n"
"        }\n"
"        .form-group { margin-bottom: 25px; }\n"
"        .form-group label {\n"
"            display: block;\n"
"            margin-bottom: 8px;\n"
"            color: #333;\n"
"            font-weight: bold;\n"
"            font-size: 1.1em;\n"
"        }\n"
"        .form-group input[type=\"number\"] {\n"
"            width: 100%;\n"
"            padding: 15px;\n"
"            border: 2px solid #e0e0e0;\n"
"            border-radius: 10px;\n"
"            font-size: 1.1em;\n"
"        }\n"
"        .form-group input[type=\"range\"] {\n"
"            width: 100%;\n"
"            margin-top: 10px;\n"
"        }\n"
"        .speed-value {\n"
"            text-align: center;\n"
"            font-size: 1.2em;\n"
"            color: #0f3460;\n"
"            font-weight: bold;\n"
"            margin-top: 5px;\n"
"        }\n"
"        .btn {\n"
"            width: 100%;\n"
"            padding: 18px;\n"
"            background: linear-gradient(135deg, #0f3460 0%, #16213e 100%);\n"
"            color: white;\n"
"            border: none;\n"
"            border-radius: 10px;\n"
"            font-size: 1.3em;\n"
"            font-weight: bold;\n"
"            cursor: pointer;\n"
"        }\n"
"        .btn:hover { transform: translateY(-2px); }\n"
"        .hint {\n"
"            text-align: center;\n"
"            color: #666;\n"
"            margin-top: 20px;\n"
"            font-size: 0.95em;\n"
"        }\n"
"        .icon {\n"
"            text-align: center;\n"
"            font-size: 4em;\n"
"            margin-bottom: 20px;\n"
"        }\n"
"    </style>\n"
"</head>\n"
"<body>\n"
"    <div class=\"container\">\n"
"        <div class=\"icon\">S</div>\n"
"        <h1>Snake Game</h1>\n"
"        <form id=\"gameForm\">\n"
"            <div class=\"form-group\">\n"
"                <label for=\"width\">Width:</label>\n"
"                <input type=\"number\" id=\"width\" name=\"width\" min=\"5\" max=\"50\" value=\"20\" required>\n"
"            </div>\n"
"            <div class=\"form-group\">\n"
"                <label for=\"height\">Height:</label>\n"
"                <input type=\"number\" id=\"height\" name=\"height\" min=\"5\" max=\"40\" value=\"15\" required>\n"
"            </div>\n"
"            <div class=\"form-group\">\n"
"                <label for=\"speed\">Speed:</label>\n"
"                <input type=\"range\" id=\"speed\" name=\"speed\" min=\"1\" max=\"10\" value=\"5\">\n"
"                <div class=\"speed-value\" id=\"speedValue\">Speed: 5</div>\n"
"            </div>\n"
"            <button type=\"submit\" class=\"btn\">Start Game</button>\n"
"        </form>\n"
"        <p class=\"hint\">Use Arrow Keys or WASD to control</p>\n"
"    </div>\n"
"    <script>\n"
"        const speedInput = document.getElementById('speed');\n"
"        const speedValue = document.getElementById('speedValue');\n"
"        speedInput.addEventListener('input', function() {\n"
"            speedValue.textContent = 'Speed: ' + this.value;\n"
"        });\n"
"        document.getElementById('gameForm').addEventListener('submit', function(e) {\n"
"            e.preventDefault();\n"
"            const width = document.getElementById('width').value;\n"
"            const height = document.getElementById('height').value;\n"
"            const speed = document.getElementById('speed').value;\n"
"            window.location.href = '/game?width=' + width + '&height=' + height + '&speed=' + speed;\n"
"        });\n"
"    </script>\n"
"</body>\n"
"</html>\n";
    return html;
}

std::string getGamePage() {
    std::string html = ""
"<!DOCTYPE html>\n"
"<html lang=\"zh-CN\">\n"
"<head>\n"
"    <meta charset=\"UTF-8\">\n"
"    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
"    <title>Snake Game</title>\n"
"    <style>\n"
"        * { margin: 0; padding: 0; box-sizing: border-box; }\n"
"        body {\n"
"            font-family: 'Microsoft YaHei', Arial, sans-serif;\n"
"            background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);\n"
"            min-height: 100vh;\n"
"            display: flex;\n"
"            flex-direction: column;\n"
"            align-items: center;\n"
"            padding: 20px;\n"
"        }\n"
"        .header {\n"
"            text-align: center;\n"
"            color: white;\n"
"            margin-bottom: 20px;\n"
"        }\n"
"        .header h1 {\n"
"            font-size: 2.5em;\n"
"            margin-bottom: 10px;\n"
"        }\n"
"        .info-panel {\n"
"            display: flex;\n"
"            gap: 30px;\n"
"            justify-content: center;\n"
"            margin-bottom: 20px;\n"
"        }\n"
"        .info-box {\n"
"            background: rgba(255, 255, 255, 0.1);\n"
"            padding: 15px 30px;\n"
"            border-radius: 10px;\n"
"            color: white;\n"
"            text-align: center;\n"
"        }\n"
"        .info-box label {\n"
"            display: block;\n"
"            font-size: 0.9em;\n"
"            opacity: 0.8;\n"
"            margin-bottom: 5px;\n"
"        }\n"
"        .info-box value {\n"
"            display: block;\n"
"            font-size: 1.5em;\n"
"            font-weight: bold;\n"
"            color: #4ade80;\n"
"        }\n"
"        .game-container {\n"
"            background: rgba(0, 0, 0, 0.3);\n"
"            border-radius: 15px;\n"
"            padding: 15px;\n"
"        }\n"
"        canvas {\n"
"            border: 3px solid #4ade80;\n"
"            border-radius: 10px;\n"
"            background: #0a0a0a;\n"
"        }\n"
"        .controls {\n"
"            margin-top: 20px;\n"
"            display: flex;\n"
"            gap: 15px;\n"
"            flex-wrap: wrap;\n"
"            justify-content: center;\n"
"        }\n"
"        .btn {\n"
"            padding: 15px 30px;\n"
"            border: none;\n"
"            border-radius: 10px;\n"
"            font-size: 1.1em;\n"
"            font-weight: bold;\n"
"            cursor: pointer;\n"
"            min-width: 140px;\n"
"        }\n"
"        .btn-auto {\n"
"            background: linear-gradient(135deg, #f59e0b 0%, #d97706 100%);\n"
"            color: white;\n"
"        }\n"
"        .btn-auto.active {\n"
"            background: linear-gradient(135deg, #10b981 0%, #059669 100%);\n"
"        }\n"
"        .btn-restart {\n"
"            background: linear-gradient(135deg, #3b82f6 0%, #1d4ed8 100%);\n"
"            color: white;\n"
"        }\n"
"        .btn-home {\n"
"            background: linear-gradient(135deg, #6366f1 0%, #4f46e5 100%);\n"
"            color: white;\n"
"        }\n"
"        .hint {\n"
"            margin-top: 15px;\n"
"            color: rgba(255, 255, 255, 0.7);\n"
"            font-size: 0.95em;\n"
"            text-align: center;\n"
"        }\n"
"        .modal {\n"
"            display: none;\n"
"            position: fixed;\n"
"            top: 0;\n"
"            left: 0;\n"
"            width: 100%;\n"
"            height: 100%;\n"
"            background: rgba(0, 0, 0, 0.7);\n"
"            justify-content: center;\n"
"            align-items: center;\n"
"            z-index: 1000;\n"
"        }\n"
"        .modal.show { display: flex; }\n"
"        .modal-content {\n"
"            background: white;\n"
"            padding: 40px;\n"
"            border-radius: 20px;\n"
"            text-align: center;\n"
"            max-width: 400px;\n"
"            width: 90%;\n"
"        }\n"
"        .modal-icon {\n"
"            font-size: 5em;\n"
"            margin-bottom: 20px;\n"
"        }\n"
"        .modal-title {\n"
"            font-size: 2em;\n"
"            margin-bottom: 15px;\n"
"            color: #333;\n"
"        }\n"
"        .modal-score {\n"
"            font-size: 1.3em;\n"
"            color: #666;\n"
"            margin-bottom: 25px;\n"
"        }\n"
"        .modal-buttons {\n"
"            display: flex;\n"
"            gap: 15px;\n"
"            justify-content: center;\n"
"        }\n"
"        .overlay {\n"
"            position: fixed;\n"
"            top: 0;\n"
"            left: 0;\n"
"            width: 100%;\n"
"            height: 100%;\n"
"            background: rgba(0, 0, 0, 0.8);\n"
"            display: flex;\n"
"            justify-content: center;\n"
"            align-items: center;\n"
"            z-index: 2000;\n"
"        }\n"
"        .overlay.hidden { display: none; }\n"
"        .loading-text {\n"
"            color: white;\n"
"            font-size: 1.5em;\n"
"        }\n"
"    </style>\n"
"</head>\n"
"<body>\n"
"    <div id=\"overlay\" class=\"overlay\">\n"
"        <div class=\"loading-text\">Loading...</div>\n"
"    </div>\n"
"    <div class=\"header\">\n"
"        <h1>Snake Game</h1>\n"
"    </div>\n"
"    <div class=\"info-panel\">\n"
"        <div class=\"info-box\">\n"
"            <label>Score</label>\n"
"            <value id=\"score\">0</value>\n"
"        </div>\n"
"        <div class=\"info-box\">\n"
"            <label>Speed</label>\n"
"            <value id=\"speedVal\">5</value>\n"
"        </div>\n"
"        <div class=\"info-box\">\n"
"            <label>Status</label>\n"
"            <value id=\"status\">Playing</value>\n"
"        </div>\n"
"    </div>\n"
"    <div class=\"game-container\">\n"
"        <canvas id=\"gameCanvas\"></canvas>\n"
"    </div>\n"
"    <div class=\"controls\">\n"
"        <button id=\"autoBtn\" class=\"btn btn-auto\" onclick=\"toggleAutoPlay()\">Auto Play</button>\n"
"        <button class=\"btn btn-restart\" onclick=\"restartGame()\">Restart</button>\n"
"        <button class=\"btn btn-home\" onclick=\"goHome()\">Home</button>\n"
"    </div>\n"
"    <p class=\"hint\">Use Arrow Keys or W/A/S/D to control</p>\n"
"    <div id=\"gameModal\" class=\"modal\">\n"
"        <div class=\"modal-content\">\n"
"            <div id=\"modalIcon\" class=\"modal-icon\">X</div>\n"
"            <h2 id=\"modalTitle\" class=\"modal-title\">Game Over</h2>\n"
"            <p id=\"modalScore\" class=\"modal-score\">Score: 0</p>\n"
"            <div class=\"modal-buttons\">\n"
"                <button class=\"btn btn-restart\" onclick=\"restartGame(); closeModal();\">Play Again</button>\n"
"                <button class=\"btn btn-home\" onclick=\"goHome();\">Home</button>\n"
"            </div>\n"
"        </div>\n"
"    </div>\n"
"    <script>\n"
"        const canvas = document.getElementById('gameCanvas');\n"
"        const ctx = canvas.getContext('2d');\n"
"        const overlay = document.getElementById('overlay');\n"
"        const params = new URLSearchParams(window.location.search);\n"
"        const width = parseInt(params.get('width')) || 20;\n"
"        const height = parseInt(params.get('height')) || 15;\n"
"        const speed = parseInt(params.get('speed')) || 5;\n"
"        const cellSize = Math.min(30, Math.floor(700 / Math.max(width, height)));\n"
"        canvas.width = width * cellSize;\n"
"        canvas.height = height * cellSize;\n"
"        let gameState = null;\n"
"        let isAutoPlay = false;\n"
"        let gameLoop = null;\n"
"        document.getElementById('speedVal').textContent = speed;\n"
"        async function initGame() {\n"
"            try {\n"
"                const response = await fetch('/api/start?width=' + width + '&height=' + height + '&speed=' + speed);\n"
"                const result = await response.json();\n"
"                if (result.success) {\n"
"                    overlay.classList.add('hidden');\n"
"                    startGameLoop();\n"
"                }\n"
"            } catch (e) {\n"
"                console.error('init failed:', e);\n"
"            }\n"
"        }\n"
"        function startGameLoop() {\n"
"            const interval = Math.max(50, 500 - speed * 45);\n"
"            gameLoop = setInterval(async () => {\n"
"                await updateGame();\n"
"            }, interval);\n"
"        }\n"
"        async function updateGame() {\n"
"            try {\n"
"                const response = await fetch('/api/state');\n"
"                gameState = await response.json();\n"
"                document.getElementById('score').textContent = gameState.score;\n"
"                if (gameState.gameOver) {\n"
"                    clearInterval(gameLoop);\n"
"                    showModal(false, gameState.score);\n"
"                    document.getElementById('status').textContent = 'Game Over';\n"
"                    document.getElementById('status').style.color = '#ef4444';\n"
"                } else if (gameState.gameWon) {\n"
"                    clearInterval(gameLoop);\n"
"                    showModal(true, gameState.score);\n"
"                    document.getElementById('status').textContent = 'You Win!';\n"
"                    document.getElementById('status').style.color = '#4ade80';\n"
"                }\n"
"                drawGame();\n"
"            } catch (e) {\n"
"                console.error('update failed:', e);\n"
"            }\n"
"        }\n"
"        function drawGame() {\n"
"            if (!gameState) return;\n"
"            ctx.fillStyle = '#0a0a0a';\n"
"            ctx.fillRect(0, 0, canvas.width, canvas.height);\n"
"            ctx.strokeStyle = 'rgba(255, 255, 255, 0.05)';\n"
"            ctx.lineWidth = 1;\n"
"            for (let i = 0; i <= width; i++) {\n"
"                ctx.beginPath();\n"
"                ctx.moveTo(i * cellSize, 0);\n"
"                ctx.lineTo(i * cellSize, canvas.height);\n"
"                ctx.stroke();\n"
"            }\n"
"            for (let i = 0; i <= height; i++) {\n"
"                ctx.beginPath();\n"
"                ctx.moveTo(0, i * cellSize);\n"
"                ctx.lineTo(canvas.width, i * cellSize);\n"
"                ctx.stroke();\n"
"            }\n"
"            if (gameState.food) {\n"
"                const gradient = ctx.createRadialGradient(\n"
"                    gameState.food.x * cellSize + cellSize / 2,\n"
"                    gameState.food.y * cellSize + cellSize / 2,\n"
"                    0,\n"
"                    gameState.food.x * cellSize + cellSize / 2,\n"
"                    gameState.food.y * cellSize + cellSize / 2,\n"
"                    cellSize / 2\n"
"                );\n"
"                gradient.addColorStop(0, '#ff6b6b');\n"
"                gradient.addColorStop(1, '#c92a2a');\n"
"                ctx.fillStyle = gradient;\n"
"                ctx.beginPath();\n"
"                ctx.arc(\n"
"                    gameState.food.x * cellSize + cellSize / 2,\n"
"                    gameState.food.y * cellSize + cellSize / 2,\n"
"                    cellSize / 2 - 2,\n"
"                    0,\n"
"                    Math.PI * 2\n"
"                );\n"
"                ctx.fill();\n"
"            }\n"
"            if (gameState.snake && gameState.snake.length > 0) {\n"
"                for (let i = 0; i < gameState.snake.length; i++) {\n"
"                    const segment = gameState.snake[i];\n"
"                    const alpha = 1 - (i / gameState.snake.length) * 0.5;\n"
"                    if (i === 0) {\n"
"                        const gradient = ctx.createLinearGradient(\n"
"                            segment.x * cellSize,\n"
"                            segment.y * cellSize,\n"
"                            segment.x * cellSize + cellSize,\n"
"                            segment.y * cellSize + cellSize\n"
"                        );\n"
"                        gradient.addColorStop(0, '#4ade80');\n"
"                        gradient.addColorStop(1, '#22c55e');\n"
"                        ctx.fillStyle = gradient;\n"
"                    } else {\n"
"                        ctx.fillStyle = 'rgba(74, 222, 128, ' + alpha + ')';\n"
"                    }\n"
"                    const padding = 2;\n"
"                    const radius = 5;\n"
"                    ctx.beginPath();\n"
"                    ctx.roundRect(\n"
"                        segment.x * cellSize + padding,\n"
"                        segment.y * cellSize + padding,\n"
"                        cellSize - padding * 2,\n"
"                        cellSize - padding * 2,\n"
"                        radius\n"
"                    );\n"
"                    ctx.fill();\n"
"                    if (i === 0) {\n"
"                        ctx.fillStyle = 'white';\n"
"                        const eyeSize = cellSize / 8;\n"
"                        const eyeOffset = cellSize / 4;\n"
"                        ctx.beginPath();\n"
"                        ctx.arc(\n"
"                            segment.x * cellSize + eyeOffset,\n"
"                            segment.y * cellSize + eyeOffset,\n"
"                            eyeSize,\n"
"                            0,\n"
"                            Math.PI * 2\n"
"                        );\n"
"                        ctx.fill();\n"
"                        ctx.beginPath();\n"
"                        ctx.arc(\n"
"                            segment.x * cellSize + cellSize - eyeOffset,\n"
"                            segment.y * cellSize + eyeOffset,\n"
"                            eyeSize,\n"
"                            0,\n"
"                            Math.PI * 2\n"
"                        );\n"
"                        ctx.fill();\n"
"                    }\n"
"                }\n"
"            }\n"
"        }\n"
"        async function sendDirection(dir) {\n"
"            if (isAutoPlay) return;\n"
"            try {\n"
"                await fetch('/api/move?dir=' + dir);\n"
"            } catch (e) {\n"
"                console.error('send dir failed:', e);\n"
"            }\n"
"        }\n"
"        async function toggleAutoPlay() {\n"
"            isAutoPlay = !isAutoPlay;\n"
"            const btn = document.getElementById('autoBtn');\n"
"            if (isAutoPlay) {\n"
"                btn.textContent = 'Stop Auto';\n"
"                btn.classList.add('active');\n"
"                await fetch('/api/auto?enable=1');\n"
"            } else {\n"
"                btn.textContent = 'Auto Play';\n"
"                btn.classList.remove('active');\n"
"                await fetch('/api/auto?enable=0');\n"
"            }\n"
"        }\n"
"        function showModal(isWin, score) {\n"
"            const modal = document.getElementById('gameModal');\n"
"            const icon = document.getElementById('modalIcon');\n"
"            const title = document.getElementById('modalTitle');\n"
"            const scoreEl = document.getElementById('modalScore');\n"
"            if (isWin) {\n"
"                icon.textContent = 'WIN';\n"
"                title.textContent = 'Congratulations!';\n"
"            } else {\n"
"                icon.textContent = 'X';\n"
"                title.textContent = 'Game Over';\n"
"            }\n"
"            scoreEl.textContent = 'Score: ' + score;\n"
"            modal.classList.add('show');\n"
"        }\n"
"        function closeModal() {\n"
"            const modal = document.getElementById('gameModal');\n"
"            modal.classList.remove('show');\n"
"        }\n"
"        function restartGame() {\n"
"            isAutoPlay = false;\n"
"            const btn = document.getElementById('autoBtn');\n"
"            btn.textContent = 'Auto Play';\n"
"            btn.classList.remove('active');\n"
"            if (gameLoop) {\n"
"                clearInterval(gameLoop);\n"
"            }\n"
"            document.getElementById('status').textContent = 'Playing';\n"
"            document.getElementById('status').style.color = '#4ade80';\n"
"            initGame();\n"
"        }\n"
"        function goHome() {\n"
"            if (gameLoop) {\n"
"                clearInterval(gameLoop);\n"
"            }\n"
"            window.location.href = '/';\n"
"        }\n"
"        document.addEventListener('keydown', function(e) {\n"
"            switch (e.key) {\n"
"                case 'ArrowUp':\n"
"                case 'w':\n"
"                case 'W':\n"
"                    e.preventDefault();\n"
"                    sendDirection('up');\n"
"                    break;\n"
"                case 'ArrowDown':\n"
"                case 's':\n"
"                case 'S':\n"
"                    e.preventDefault();\n"
"                    sendDirection('down');\n"
"                    break;\n"
"                case 'ArrowLeft':\n"
"                case 'a':\n"
"                case 'A':\n"
"                    e.preventDefault();\n"
"                    sendDirection('left');\n"
"                    break;\n"
"                case 'ArrowRight':\n"
"                case 'd':\n"
"                case 'D':\n"
"                    e.preventDefault();\n"
"                    sendDirection('right');\n"
"                    break;\n"
"            }\n"
"        });\n"
"        initGame();\n"
"    </script>\n"
"</body>\n"
"</html>\n";
    return html;
}

std::string buildResponse(const std::string& content, const std::string& contentType, int statusCode = 200) {
    std::string statusText;
    if (statusCode == 200) statusText = "OK";
    else if (statusCode == 404) statusText = "Not Found";
    else if (statusCode == 500) statusText = "Internal Server Error";
    else statusText = "OK";

    std::stringstream response;
    response << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
    response << "Content-Type: " << contentType << "; charset=utf-8\r\n";
    response << "Content-Length: " << content.length() << "\r\n";
    response << "Connection: close\r\n";
    response << "Access-Control-Allow-Origin: *\r\n";
    response << "\r\n";
    response << content;

    return response.str();
}

void gameLoopThread() {
    while (serverRunning) {
        if (game.isInitialized() && !game.isGameOver() && !game.isGameWon()) {
            if (game.isAutoPlay()) {
                game.autoPlayMove();
            }
            game.move();
        }

        int speed = game.getSpeed();
        int delayMs = std::max(50, 500 - speed * 45);
        std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
    }
}

void handleClient(SOCKET clientSocket) {
    char buffer[BUFFER_SIZE];
    int bytesReceived = recv(clientSocket, buffer, BUFFER_SIZE - 1, 0);

    if (bytesReceived <= 0) {
        closesocket(clientSocket);
        return;
    }

    buffer[bytesReceived] = '\0';
    std::string request(buffer);

    size_t methodEnd = request.find(' ');
    size_t pathEnd = request.find(' ', methodEnd + 1);

    if (methodEnd == std::string::npos || pathEnd == std::string::npos) {
        std::string response = buildResponse("Bad Request", "text/plain", 400);
        send(clientSocket, response.c_str(), (int)response.length(), 0);
        closesocket(clientSocket);
        return;
    }

    std::string method = request.substr(0, methodEnd);
    std::string path = request.substr(methodEnd + 1, pathEnd - methodEnd - 1);

    size_t queryPos = path.find('?');
    std::string query;
    if (queryPos != std::string::npos) {
        query = path.substr(queryPos + 1);
        path = path.substr(0, queryPos);
    }

    std::map<std::string, std::string> params = parseQuery(query);
    std::string response;

    if (path == "/" || path == "/index.html") {
        std::string content = getIndexPage();
        response = buildResponse(content, "text/html");
    }
    else if (path == "/game" || path == "/game.html") {
        std::string content = getGamePage();
        response = buildResponse(content, "text/html");
    }
    else if (path == "/api/start") {
        int width = 20, height = 15, speed = 5;
        if (params.find("width") != params.end()) width = std::stoi(params["width"]);
        if (params.find("height") != params.end()) height = std::stoi(params["height"]);
        if (params.find("speed") != params.end()) speed = std::stoi(params["speed"]);

        width = std::max(5, std::min(50, width));
        height = std::max(5, std::min(40, height));
        speed = std::max(1, std::min(10, speed));

        game.init(width, height, speed);

        std::string json = "{\"success\":true,\"width\":" + std::to_string(width) +
            ",\"height\":" + std::to_string(height) +
            ",\"speed\":" + std::to_string(speed) + "}";
        response = buildResponse(json, "application/json");
    }
    else if (path == "/api/state") {
        std::string state = game.getState();
        response = buildResponse(state, "application/json");
    }
    else if (path == "/api/move") {
        if (params.find("dir") != params.end()) {
            std::string dir = params["dir"];
            if (dir == "up") game.setDirection(UP);
            else if (dir == "down") game.setDirection(DOWN);
            else if (dir == "left") game.setDirection(LEFT);
            else if (dir == "right") game.setDirection(RIGHT);
        }
        std::string json = "{\"success\":true}";
        response = buildResponse(json, "application/json");
    }
    else if (path == "/api/auto") {
        if (params.find("enable") != params.end()) {
            bool enable = (params["enable"] == "1" || params["enable"] == "true");
            game.setAutoPlay(enable);
        }
        std::string json = "{\"success\":true,\"autoPlay\":" + std::string(game.isAutoPlay() ? "true" : "false") + "}";
        response = buildResponse(json, "application/json");
    }
    else {
        std::string content = "<html><body><h1>404 - Not Found</h1><p><a href=\"/\">Go Home</a></p></body></html>";
        response = buildResponse(content, "text/html", 404);
    }

    send(clientSocket, response.c_str(), (int)response.length(), 0);
    closesocket(clientSocket);
}

int main() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "WSAStartup failed: " << result << std::endl;
        return 1;
    }

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    ZeroMemory(&serverAddr, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    serverAddr.sin_port = htons(PORT);

    if (bind(serverSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed: " << WSAGetLastError() << std::endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed: " << WSAGetLastError() << std::endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    std::thread gameThread(gameLoopThread);

    std::cout << "========================================" << std::endl;
    std::cout << "      Snake Game Server Started" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Please open browser and visit:" << std::endl;
    std::cout << "http://localhost:" << PORT << std::endl;
    std::cout << "or http://127.0.0.1:" << PORT << std::endl;
    std::cout << std::endl;
    std::cout << "Press Ctrl+C to stop server" << std::endl;
    std::cout << "========================================" << std::endl;

    while (true) {
        sockaddr_in clientAddr;
        int clientAddrSize = sizeof(clientAddr);

        SOCKET clientSocket = accept(serverSocket, (SOCKADDR*)&clientAddr, &clientAddrSize);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Accept failed: " << WSAGetLastError() << std::endl;
            continue;
        }

        char clientIP[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
        std::cout << "[" << clientIP << "] Connected" << std::endl;

        std::thread clientThread(handleClient, clientSocket);
        clientThread.detach();
    }

    serverRunning = false;
    if (gameThread.joinable()) {
        gameThread.join();
    }

    closesocket(serverSocket);
    WSACleanup();

    return 0;
}
