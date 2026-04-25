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
    return R"(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>贪吃蛇游戏 - 设置</title>
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }
        body {
            font-family: 'Microsoft YaHei', Arial, sans-serif;
            background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);
            min-height: 100vh;
            display: flex;
            justify-content: center;
            align-items: center;
            padding: 20px;
        }
        .container {
            background: rgba(255, 255, 255, 0.95);
            border-radius: 20px;
            box-shadow: 0 20px 60px rgba(0, 0, 0, 0.3);
            padding: 40px;
            max-width: 500px;
            width: 100%;
        }
        h1 {
            text-align: center;
            color: #0f3460;
            margin-bottom: 30px;
            font-size: 2.5em;
            text-shadow: 2px 2px 4px rgba(0, 0, 0, 0.1);
        }
        .form-group {
            margin-bottom: 25px;
        }
        .form-group label {
            display: block;
            margin-bottom: 8px;
            color: #333;
            font-weight: bold;
            font-size: 1.1em;
        }
        .form-group input[type="number"] {
            width: 100%;
            padding: 15px;
            border: 2px solid #e0e0e0;
            border-radius: 10px;
            font-size: 1.1em;
            transition: all 0.3s ease;
        }
        .form-group input[type="number"]:focus {
            outline: none;
            border-color: #0f3460;
            box-shadow: 0 0 10px rgba(15, 52, 96, 0.2);
        }
        .form-group input[type="range"] {
            width: 100%;
            margin-top: 10px;
        }
        .speed-value {
            text-align: center;
            font-size: 1.2em;
            color: #0f3460;
            font-weight: bold;
            margin-top: 5px;
        }
        .btn {
            width: 100%;
            padding: 18px;
            background: linear-gradient(135deg, #0f3460 0%, #16213e 100%);
            color: white;
            border: none;
            border-radius: 10px;
            font-size: 1.3em;
            font-weight: bold;
            cursor: pointer;
            transition: all 0.3s ease;
            box-shadow: 0 5px 15px rgba(15, 52, 96, 0.3);
        }
        .btn:hover {
            transform: translateY(-2px);
            box-shadow: 0 8px 25px rgba(15, 52, 96, 0.4);
        }
        .btn:active {
            transform: translateY(0);
        }
        .hint {
            text-align: center;
            color: #666;
            margin-top: 20px;
            font-size: 0.95em;
        }
        .icon {
            text-align: center;
            font-size: 4em;
            margin-bottom: 20px;
        }
    </style>
</head>
<body>
    <div class="container">
        <div class="icon">🐍</div>
        <h1>贪吃蛇游戏</h1>
        <form id="gameForm">
            <div class="form-group">
                <label for="width">横向格子数量：</label>
                <input type="number" id="width" name="width" min="5" max="50" value="20" required>
            </div>
            <div class="form-group">
                <label for="height">纵向格子数量：</label>
                <input type="number" id="height" name="height" min="5" max="40" value="15" required>
            </div>
            <div class="form-group">
                <label for="speed">移动速度：</label>
                <input type="range" id="speed" name="speed" min="1" max="10" value="5">
                <div class="speed-value" id="speedValue">速度：5</div>
            </div>
            <button type="submit" class="btn">开始游戏</button>
        </form>
        <p class="hint">使用方向键或WASD控制蛇的移动</p>
    </div>
    <script>
        const speedInput = document.getElementById('speed');
        const speedValue = document.getElementById('speedValue');
        
        speedInput.addEventListener('input', function() {
            speedValue.textContent = '速度：' + this.value;
        });
        
        document.getElementById('gameForm').addEventListener('submit', function(e) {
            e.preventDefault();
            const width = document.getElementById('width').value;
            const height = document.getElementById('height').value;
            const speed = document.getElementById('speed').value;
            window.location.href = '/game?width=' + width + '&height=' + height + '&speed=' + speed;
        });
    </script>
</body>
</html>
)";
}

std::string getGamePage() {
    return R"(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>贪吃蛇游戏</title>
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }
        body {
            font-family: 'Microsoft YaHei', Arial, sans-serif;
            background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            align-items: center;
            padding: 20px;
        }
        .header {
            text-align: center;
            color: white;
            margin-bottom: 20px;
        }
        .header h1 {
            font-size: 2.5em;
            margin-bottom: 10px;
            text-shadow: 2px 2px 4px rgba(0, 0, 0, 0.3);
        }
        .info-panel {
            display: flex;
            gap: 30px;
            justify-content: center;
            margin-bottom: 20px;
        }
        .info-box {
            background: rgba(255, 255, 255, 0.1);
            padding: 15px 30px;
            border-radius: 10px;
            color: white;
            text-align: center;
        }
        .info-box label {
            display: block;
            font-size: 0.9em;
            opacity: 0.8;
            margin-bottom: 5px;
        }
        .info-box value {
            display: block;
            font-size: 1.5em;
            font-weight: bold;
            color: #4ade80;
        }
        .game-container {
            background: rgba(0, 0, 0, 0.3);
            border-radius: 15px;
            padding: 15px;
            box-shadow: 0 10px 40px rgba(0, 0, 0, 0.3);
        }
        canvas {
            border: 3px solid #4ade80;
            border-radius: 10px;
            background: #0a0a0a;
        }
        .controls {
            margin-top: 20px;
            display: flex;
            gap: 15px;
            flex-wrap: wrap;
            justify-content: center;
        }
        .btn {
            padding: 15px 30px;
            border: none;
            border-radius: 10px;
            font-size: 1.1em;
            font-weight: bold;
            cursor: pointer;
            transition: all 0.3s ease;
            min-width: 140px;
        }
        .btn-auto {
            background: linear-gradient(135deg, #f59e0b 0%, #d97706 100%);
            color: white;
            box-shadow: 0 5px 15px rgba(245, 158, 11, 0.4);
        }
        .btn-auto:hover {
            transform: translateY(-2px);
            box-shadow: 0 8px 25px rgba(245, 158, 11, 0.5);
        }
        .btn-auto.active {
            background: linear-gradient(135deg, #10b981 0%, #059669 100%);
        }
        .btn-restart {
            background: linear-gradient(135deg, #3b82f6 0%, #1d4ed8 100%);
            color: white;
            box-shadow: 0 5px 15px rgba(59, 130, 246, 0.4);
        }
        .btn-restart:hover {
            transform: translateY(-2px);
            box-shadow: 0 8px 25px rgba(59, 130, 246, 0.5);
        }
        .btn-home {
            background: linear-gradient(135deg, #6366f1 0%, #4f46e5 100%);
            color: white;
            box-shadow: 0 5px 15px rgba(99, 102, 241, 0.4);
        }
        .btn-home:hover {
            transform: translateY(-2px);
            box-shadow: 0 8px 25px rgba(99, 102, 241, 0.5);
        }
        .hint {
            margin-top: 15px;
            color: rgba(255, 255, 255, 0.7);
            font-size: 0.95em;
            text-align: center;
        }
        .modal {
            display: none;
            position: fixed;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            background: rgba(0, 0, 0, 0.7);
            justify-content: center;
            align-items: center;
            z-index: 1000;
        }
        .modal.show {
            display: flex;
        }
        .modal-content {
            background: white;
            padding: 40px;
            border-radius: 20px;
            text-align: center;
            max-width: 400px;
            width: 90%;
            animation: modalPop 0.3s ease;
        }
        @keyframes modalPop {
            from {
                transform: scale(0.8);
                opacity: 0;
            }
            to {
                transform: scale(1);
                opacity: 1;
            }
        }
        .modal-icon {
            font-size: 5em;
            margin-bottom: 20px;
        }
        .modal-title {
            font-size: 2em;
            margin-bottom: 15px;
            color: #333;
        }
        .modal-score {
            font-size: 1.3em;
            color: #666;
            margin-bottom: 25px;
        }
        .modal-buttons {
            display: flex;
            gap: 15px;
            justify-content: center;
        }
        .overlay {
            position: fixed;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            background: rgba(0, 0, 0, 0.8);
            display: flex;
            justify-content: center;
            align-items: center;
            z-index: 2000;
        }
        .overlay.hidden {
            display: none;
        }
        .loading-text {
            color: white;
            font-size: 1.5em;
        }
    </style>
</head>
<body>
    <div id="overlay" class="overlay">
        <div class="loading-text">游戏加载中...</div>
    </div>
    
    <div class="header">
        <h1>🐍 贪吃蛇游戏</h1>
    </div>
    
    <div class="info-panel">
        <div class="info-box">
            <label>得分</label>
            <value id="score">0</value>
        </div>
        <div class="info-box">
            <label>速度</label>
            <value id="speedVal">5</value>
        </div>
        <div class="info-box">
            <label>状态</label>
            <value id="status">进行中</value>
        </div>
    </div>
    
    <div class="game-container">
        <canvas id="gameCanvas"></canvas>
    </div>
    
    <div class="controls">
        <button id="autoBtn" class="btn btn-auto" onclick="toggleAutoPlay()">自动游戏</button>
        <button class="btn btn-restart" onclick="restartGame()">重新开始</button>
        <button class="btn btn-home" onclick="goHome()">返回主页</button>
    </div>
    
    <p class="hint">使用 方向键 或 W/A/S/D 控制蛇的移动</p>
    
    <div id="gameModal" class="modal">
        <div class="modal-content">
            <div id="modalIcon" class="modal-icon">😢</div>
            <h2 id="modalTitle" class="modal-title">游戏结束</h2>
            <p id="modalScore" class="modal-score">得分：0</p>
            <div class="modal-buttons">
                <button class="btn btn-restart" onclick="restartGame(); closeModal();">再来一局</button>
                <button class="btn btn-home" onclick="goHome();">返回主页</button>
            </div>
        </div>
    </div>
    
    <script>
        const canvas = document.getElementById('gameCanvas');
        const ctx = canvas.getContext('2d');
        const overlay = document.getElementById('overlay');
        
        const params = new URLSearchParams(window.location.search);
        const width = parseInt(params.get('width')) || 20;
        const height = parseInt(params.get('height')) || 15;
        const speed = parseInt(params.get('speed')) || 5;
        
        const cellSize = Math.min(30, Math.floor(700 / Math.max(width, height)));
        canvas.width = width * cellSize;
        canvas.height = height * cellSize;
        
        let gameState = null;
        let isAutoPlay = false;
        let gameLoop = null;
        
        document.getElementById('speedVal').textContent = speed;
        
        async function initGame() {
            try {
                const response = await fetch('/api/start?width=' + width + '&height=' + height + '&speed=' + speed);
                const result = await response.json();
                if (result.success) {
                    overlay.classList.add('hidden');
                    startGameLoop();
                }
            } catch (e) {
                console.error('初始化游戏失败:', e);
            }
        }
        
        function startGameLoop() {
            const interval = Math.max(50, 500 - speed * 45);
            gameLoop = setInterval(async () => {
                await updateGame();
            }, interval);
        }
        
        async function updateGame() {
            try {
                const response = await fetch('/api/state');
                gameState = await response.json();
                
                document.getElementById('score').textContent = gameState.score;
                
                if (gameState.gameOver) {
                    clearInterval(gameLoop);
                    showModal(false, gameState.score);
                    document.getElementById('status').textContent = '游戏结束';
                    document.getElementById('status').style.color = '#ef4444';
                } else if (gameState.gameWon) {
                    clearInterval(gameLoop);
                    showModal(true, gameState.score);
                    document.getElementById('status').textContent = '游戏胜利';
                    document.getElementById('status').style.color = '#4ade80';
                }
                
                drawGame();
            } catch (e) {
                console.error('更新游戏失败:', e);
            }
        }
        
        function drawGame() {
            if (!gameState) return;
            
            ctx.fillStyle = '#0a0a0a';
            ctx.fillRect(0, 0, canvas.width, canvas.height);
            
            ctx.strokeStyle = 'rgba(255, 255, 255, 0.05)';
            ctx.lineWidth = 1;
            for (let i = 0; i <= width; i++) {
                ctx.beginPath();
                ctx.moveTo(i * cellSize, 0);
                ctx.lineTo(i * cellSize, canvas.height);
                ctx.stroke();
            }
            for (let i = 0; i <= height; i++) {
                ctx.beginPath();
                ctx.moveTo(0, i * cellSize);
                ctx.lineTo(canvas.width, i * cellSize);
                ctx.stroke();
            }
            
            if (gameState.food) {
                const gradient = ctx.createRadialGradient(
                    gameState.food.x * cellSize + cellSize / 2,
                    gameState.food.y * cellSize + cellSize / 2,
                    0,
                    gameState.food.x * cellSize + cellSize / 2,
                    gameState.food.y * cellSize + cellSize / 2,
                    cellSize / 2
                );
                gradient.addColorStop(0, '#ff6b6b');
                gradient.addColorStop(1, '#c92a2a');
                
                ctx.fillStyle = gradient;
                ctx.beginPath();
                ctx.arc(
                    gameState.food.x * cellSize + cellSize / 2,
                    gameState.food.y * cellSize + cellSize / 2,
                    cellSize / 2 - 2,
                    0,
                    Math.PI * 2
                );
                ctx.fill();
            }
            
            if (gameState.snake && gameState.snake.length > 0) {
                for (let i = 0; i < gameState.snake.length; i++) {
                    const segment = gameState.snake[i];
                    const alpha = 1 - (i / gameState.snake.length) * 0.5;
                    
                    if (i === 0) {
                        const gradient = ctx.createLinearGradient(
                            segment.x * cellSize,
                            segment.y * cellSize,
                            segment.x * cellSize + cellSize,
                            segment.y * cellSize + cellSize
                        );
                        gradient.addColorStop(0, '#4ade80');
                        gradient.addColorStop(1, '#22c55e');
                        ctx.fillStyle = gradient;
                    } else {
                        ctx.fillStyle = `rgba(74, 222, 128, ${alpha})`;
                    }
                    
                    const padding = 2;
                    const radius = 5;
                    
                    ctx.beginPath();
                    ctx.roundRect(
                        segment.x * cellSize + padding,
                        segment.y * cellSize + padding,
                        cellSize - padding * 2,
                        cellSize - padding * 2,
                        radius
                    );
                    ctx.fill();
                    
                    if (i === 0) {
                        ctx.fillStyle = 'white';
                        const eyeSize = cellSize / 8;
                        const eyeOffset = cellSize / 4;
                        
                        ctx.beginPath();
                        ctx.arc(
                            segment.x * cellSize + eyeOffset,
                            segment.y * cellSize + eyeOffset,
                            eyeSize,
                            0,
                            Math.PI * 2
                        );
                        ctx.fill();
                        
                        ctx.beginPath();
                        ctx.arc(
                            segment.x * cellSize + cellSize - eyeOffset,
                            segment.y * cellSize + eyeOffset,
                            eyeSize,
                            0,
                            Math.PI * 2
                        );
                        ctx.fill();
                    }
                }
            }
        }
        
        async function sendDirection(dir) {
            if (isAutoPlay) return;
            try {
                await fetch('/api/move?dir=' + dir);
            } catch (e) {
                console.error('发送方向失败:', e);
            }
        }
        
        async function toggleAutoPlay() {
            isAutoPlay = !isAutoPlay;
            const btn = document.getElementById('autoBtn');
            
            if (isAutoPlay) {
                btn.textContent = '停止自动';
                btn.classList.add('active');
                await fetch('/api/auto?enable=1');
            } else {
                btn.textContent = '自动游戏';
                btn.classList.remove('active');
                await fetch('/api/auto?enable=0');
            }
        }
        
        function showModal(isWin, score) {
            const modal = document.getElementById('gameModal');
            const icon = document.getElementById('modalIcon');
            const title = document.getElementById('modalTitle');
            const scoreEl = document.getElementById('modalScore');
            
            if (isWin) {
                icon.textContent = '🎉';
                title.textContent = '恭喜胜利！';
            } else {
                icon.textContent = '😢';
                title.textContent = '游戏结束';
            }
            scoreEl.textContent = '得分：' + score;
            modal.classList.add('show');
        }
        
        function closeModal() {
            const modal = document.getElementById('gameModal');
            modal.classList.remove('show');
        }
        
        function restartGame() {
            isAutoPlay = false;
            const btn = document.getElementById('autoBtn');
            btn.textContent = '自动游戏';
            btn.classList.remove('active');
            
            if (gameLoop) {
                clearInterval(gameLoop);
            }
            
            document.getElementById('status').textContent = '进行中';
            document.getElementById('status').style.color = '#4ade80';
            
            initGame();
        }
        
        function goHome() {
            if (gameLoop) {
                clearInterval(gameLoop);
            }
            window.location.href = '/';
        }
        
        document.addEventListener('keydown', function(e) {
            switch (e.key) {
                case 'ArrowUp':
                case 'w':
                case 'W':
                    e.preventDefault();
                    sendDirection('up');
                    break;
                case 'ArrowDown':
                case 's':
                case 'S':
                    e.preventDefault();
                    sendDirection('down');
                    break;
                case 'ArrowLeft':
                case 'a':
                case 'A':
                    e.preventDefault();
                    sendDirection('left');
                    break;
                case 'ArrowRight':
                case 'd':
                case 'D':
                    e.preventDefault();
                    sendDirection('right');
                    break;
            }
        });
        
        initGame();
    </script>
</body>
</html>
)";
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
        send(clientSocket, response.c_str(), response.length(), 0);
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
        std::string content = "<html><body><h1>404 - Not Found</h1><p><a href=\"/\">返回主页</a></p></body></html>";
        response = buildResponse(content, "text/html", 404);
    }

    send(clientSocket, response.c_str(), response.length(), 0);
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
    std::cout << "      贪吃蛇游戏服务器已启动" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "请在浏览器中访问以下地址：" << std::endl;
    std::cout << "http://localhost:" << PORT << std::endl;
    std::cout << "或 http://127.0.0.1:" << PORT << std::endl;
    std::cout << std::endl;
    std::cout << "按 Ctrl+C 停止服务器" << std::endl;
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
        std::cout << "[" << clientIP << "] 已连接" << std::endl;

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
