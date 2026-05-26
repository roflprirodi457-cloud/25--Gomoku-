#include <SFML/Graphics.hpp>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <string>
#include <cmath>
#include <map>
#include <algorithm>

using namespace sf;
using namespace std;

// Infinite field - expands dynamically
class InfiniteBoard {
private:
    map<pair<int,int>, int> cells;
    int minRow, maxRow, minCol, maxCol;
    
public:
    InfiniteBoard() : minRow(0), maxRow(0), minCol(0), maxCol(0) {}
    
    int get(int row, int col) {
        auto it = cells.find({row, col});
        if (it != cells.end()) return it->second;
        return 0;
    }
    
    void set(int row, int col, int value) {
        if (value == 0) {
            cells.erase({row, col});
        } else {
            cells[{row, col}] = value;
            minRow = min(minRow, row);
            maxRow = max(maxRow, row);
            minCol = min(minCol, col);
            maxCol = max(maxCol, col);
        }
    }
    
    bool isEmpty(int row, int col) {
        return cells.find({row, col}) == cells.end();
    }
    
    // Get all empty cells near existing pieces AND near camera view
    vector<pair<int,int>> getAllEmptyNearby(float viewX, float viewY, int lastMoveRow, int lastMoveCol) {
        vector<pair<int,int>> result;
        
        // Prioritize area around last player move
        int centerRow = lastMoveRow;
        int centerCol = lastMoveCol;
        
        // Check area around last move (radius 7)
        for (int i = centerRow - 7; i <= centerRow + 7; i++) {
            for (int j = centerCol - 7; j <= centerCol + 7; j++) {
                if (isEmpty(i, j)) {
                    result.push_back({i, j});
                }
            }
        }
        
        // Also add area around existing pieces
        for (int i = minRow - 3; i <= maxRow + 3; i++) {
            for (int j = minCol - 3; j <= maxCol + 3; j++) {
                if (isEmpty(i, j)) {
                    // Check if near any piece
                    bool near = false;
                    for (int di = -1; di <= 1 && !near; di++) {
                        for (int dj = -1; dj <= 1 && !near; dj++) {
                            if (!isEmpty(i + di, j + dj)) near = true;
                        }
                    }
                    if (near) {
                        result.push_back({i, j});
                    }
                }
            }
        }
        
        // Remove duplicates
        sort(result.begin(), result.end());
        result.erase(unique(result.begin(), result.end()), result.end());
        
        if (result.empty()) {
            // Fallback - area around camera center
            for (int i = (int)viewY - 8; i <= (int)viewY + 8; i++) {
                for (int j = (int)viewX - 8; j <= (int)viewX + 8; j++) {
                    if (isEmpty(i, j)) {
                        result.push_back({i, j});
                    }
                }
            }
        }
        
        return result;
    }
    
    vector<pair<int,int>> getAllMoves() {
        vector<pair<int,int>> result;
        for (int i = minRow - 5; i <= maxRow + 5; i++) {
            for (int j = minCol - 5; j <= maxCol + 5; j++) {
                if (isEmpty(i, j)) {
                    result.push_back({i, j});
                }
            }
        }
        return result;
    }
};

const int CELL_SIZE = 40;
const int VISIBLE_CELLS = 19;
const int VIEW_SIZE = VISIBLE_CELLS * CELL_SIZE;
const int WINDOW_WIDTH = VIEW_SIZE + 250;
const int WINDOW_HEIGHT = VIEW_SIZE + 50;

const int EMPTY = 0;
const int PLAYER = 1;
const int BOT = 2;

int difficulty = 1;
bool gameOver = false;
bool playerTurn = true;
int playerScore = 0;
int botScore = 0;
int lastPlayerRow = 0, lastPlayerCol = 0;

float viewOffsetX = 0, viewOffsetY = 0;

Font font;

struct AnimatedPiece {
    int row, col;
    int player;
    float scale;
    Clock clock;
    
    AnimatedPiece(int r, int c, int p) : row(r), col(c), player(p), scale(0.1f) {
        clock.restart();
    }
    
    bool update() {
        if (scale < 1.0f) {
            scale += 0.15f;
            return true;
        }
        return false;
    }
};

vector<AnimatedPiece> animations;
InfiniteBoard board;

class GomokuInfinite {
private:
    RenderWindow window;
    CircleShape previewPiece;
    int hoverRow, hoverCol;
    Clock botDelay;
    View gameView;
    bool dragging;
    int lastMouseX, lastMouseY;
    
    Vector2f getPixelFromCell(int row, int col) {
        float screenRow = (row - viewOffsetY) * CELL_SIZE;
        float screenCol = (col - viewOffsetX) * CELL_SIZE;
        return Vector2f(screenCol + CELL_SIZE/2, screenRow + CELL_SIZE/2);
    }
    
    pair<int,int> getCellFromPixel(float x, float y) {
        int row = round((y - CELL_SIZE/2) / CELL_SIZE + viewOffsetY);
        int col = round((x - CELL_SIZE/2) / CELL_SIZE + viewOffsetX);
        return {row, col};
    }
    
    void addAnimation(int row, int col, int player) {
        animations.push_back(AnimatedPiece(row, col, player));
    }
    
    void updateView() {
        gameView.setCenter(VIEW_SIZE/2, VIEW_SIZE/2);
        window.setView(gameView);
    }
    
public:
    GomokuInfinite() : hoverRow(0), hoverCol(0), dragging(false) {
        srand(time(nullptr));
        window.create(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "GOMOKU - INFINITE");
        
        gameView.reset(FloatRect(0, 0, VIEW_SIZE, VIEW_SIZE));
        gameView.setViewport(FloatRect(0, 0, (float)VIEW_SIZE / WINDOW_WIDTH, 1.0f));
        updateView();
        
        if (!font.loadFromFile("C:/Windows/Fonts/arial.ttf")) {}
        
        previewPiece.setRadius(CELL_SIZE/2 - 6);
        previewPiece.setFillColor(Color(255, 255, 255, 100));
        previewPiece.setOutlineColor(Color::Black);
        previewPiece.setOutlineThickness(1);
        
        viewOffsetX = 0;
        viewOffsetY = 0;
        lastPlayerRow = 0;
        lastPlayerCol = 0;
        updateView();
    }
    
    void drawBoard() {
        RectangleShape bg(Vector2f(VIEW_SIZE, VIEW_SIZE));
        bg.setFillColor(Color(220, 180, 100));
        bg.setPosition(0, 0);
        window.draw(bg);
        
        int startX = floor(viewOffsetX) - 1;
        int endX = ceil(viewOffsetX + VISIBLE_CELLS) + 1;
        int startY = floor(viewOffsetY) - 1;
        int endY = ceil(viewOffsetY + VISIBLE_CELLS) + 1;
        
        for (int i = startX; i <= endX; i++) {
            float screenX = (i - viewOffsetX) * CELL_SIZE;
            if (screenX >= -CELL_SIZE && screenX <= VIEW_SIZE + CELL_SIZE) {
                RectangleShape line(Vector2f(2, VIEW_SIZE + CELL_SIZE*2));
                line.setFillColor(Color::Black);
                line.setPosition(screenX, -CELL_SIZE);
                window.draw(line);
            }
        }
        
        for (int i = startY; i <= endY; i++) {
            float screenY = (i - viewOffsetY) * CELL_SIZE;
            if (screenY >= -CELL_SIZE && screenY <= VIEW_SIZE + CELL_SIZE) {
                RectangleShape line(Vector2f(VIEW_SIZE + CELL_SIZE*2, 2));
                line.setFillColor(Color::Black);
                line.setPosition(-CELL_SIZE, screenY);
                window.draw(line);
            }
        }
        
        for (int i = startY; i <= endY; i++) {
            for (int j = startX; j <= endX; j++) {
                int val = board.get(i, j);
                if (val != EMPTY) {
                    Vector2f pos = getPixelFromCell(i, j);
                    CircleShape piece(CELL_SIZE/2 - 5);
                    if (val == PLAYER) {
                        piece.setFillColor(Color::White);
                        piece.setOutlineColor(Color::Black);
                    } else {
                        piece.setFillColor(Color::Black);
                        piece.setOutlineColor(Color::White);
                    }
                    piece.setOutlineThickness(2);
                    piece.setPosition(pos.x - piece.getRadius(), pos.y - piece.getRadius());
                    window.draw(piece);
                }
            }
        }
        
        if (!gameOver && playerTurn && board.isEmpty(hoverRow, hoverCol)) {
            Vector2f pos = getPixelFromCell(hoverRow, hoverCol);
            previewPiece.setPosition(pos.x - previewPiece.getRadius(), pos.y - previewPiece.getRadius());
            window.draw(previewPiece);
        }
        
        for (auto& anim : animations) {
            Vector2f pos = getPixelFromCell(anim.row, anim.col);
            CircleShape piece(CELL_SIZE/2 - 5);
            if (anim.player == PLAYER) {
                piece.setFillColor(Color::White);
                piece.setOutlineColor(Color::Black);
            } else {
                piece.setFillColor(Color::Black);
                piece.setOutlineColor(Color::White);
            }
            piece.setOutlineThickness(2);
            piece.setScale(anim.scale, anim.scale);
            float radius = piece.getRadius();
            piece.setPosition(pos.x - radius * anim.scale, pos.y - radius * anim.scale);
            window.draw(piece);
        }
    }
    
    void drawText(string str, int x, int y, int size, Color color, bool bold = false) {
        Text text;
        text.setFont(font);
        text.setString(str);
        text.setCharacterSize(size);
        text.setFillColor(color);
        if (bold) text.setStyle(Text::Bold);
        text.setPosition(x, y);
        window.draw(text);
    }
    
    void drawButton(int x, int y, int w, int h, string text, Color color) {
        RectangleShape btn(Vector2f(w, h));
        btn.setFillColor(color);
        btn.setOutlineColor(Color::Black);
        btn.setOutlineThickness(1);
        btn.setPosition(x, y);
        window.draw(btn);
        
        Text btnText;
        btnText.setFont(font);
        btnText.setString(text);
        btnText.setCharacterSize(16);
        btnText.setFillColor(Color::Black);
        FloatRect bounds = btnText.getLocalBounds();
        btnText.setPosition(x + w/2 - bounds.width/2, y + h/2 - bounds.height/2 - 3);
        window.draw(btnText);
    }
    
    void drawUI() {
        window.setView(window.getDefaultView());
        
        RectangleShape panel(Vector2f(250, WINDOW_HEIGHT));
        panel.setFillColor(Color(240, 240, 240));
        panel.setOutlineColor(Color::Black);
        panel.setOutlineThickness(1);
        panel.setPosition(VIEW_SIZE, 0);
        window.draw(panel);
        
        drawText("INFINITE", VIEW_SIZE + 60, 20, 26, Color(139, 69, 19), true);
        drawText("GOMOKU", VIEW_SIZE + 65, 50, 24, Color(139, 69, 19), true);
        
        drawText("SCORE", VIEW_SIZE + 85, 100, 18, Color(100, 100, 100), true);
        drawText("YOU: " + to_string(playerScore), VIEW_SIZE + 50, 130, 20, Color::Blue, true);
        drawText("BOT: " + to_string(botScore), VIEW_SIZE + 50, 155, 20, Color::Red, true);
        
        if (!gameOver) {
            if (playerTurn) {
                drawText("YOUR TURN", VIEW_SIZE + 65, 200, 20, Color::Blue, true);
            } else {
                drawText("BOT TURN", VIEW_SIZE + 65, 200, 20, Color::Red, true);
            }
        } else {
            drawText("GAME OVER", VIEW_SIZE + 60, 200, 20, Color(0, 150, 0), true);
        }
        
        string diff[] = {"EASY", "MEDIUM", "HARD"};
        drawText("Difficulty: " + diff[difficulty], VIEW_SIZE + 55, 240, 16, Color::Black);
        
        drawText("Drag RIGHT mouse", VIEW_SIZE + 40, 290, 14, Color(100, 100, 100));
        drawText("to move camera", VIEW_SIZE + 50, 310, 14, Color(100, 100, 100));
        
        drawButton(VIEW_SIZE + 25, 370, 200, 40, "RESTART", Color(150, 150, 200));
        drawButton(VIEW_SIZE + 25, 430, 200, 40, "EASY", Color(150, 200, 150));
        drawButton(VIEW_SIZE + 25, 485, 200, 40, "MEDIUM", Color(200, 200, 100));
        drawButton(VIEW_SIZE + 25, 540, 200, 40, "HARD", Color(200, 150, 150));
        
        window.setView(gameView);
    }
    
    bool checkWin(int row, int col, int player) {
        int dirs[4][2] = {{1,0}, {0,1}, {1,1}, {1,-1}};
        
        for (int d = 0; d < 4; d++) {
            int count = 1;
            
            for (int step = 1; step <= 5; step++) {
                if (board.get(row + dirs[d][0] * step, col + dirs[d][1] * step) != player) break;
                count++;
            }
            
            for (int step = 1; step <= 5; step++) {
                if (board.get(row - dirs[d][0] * step, col - dirs[d][1] * step) != player) break;
                count++;
            }
            
            if (count >= 5) return true;
        }
        return false;
    }
    
    bool makeMove(int row, int col, int player) {
        if (!board.isEmpty(row, col)) return false;
        
        board.set(row, col, player);
        addAnimation(row, col, player);
        
        if (player == PLAYER) {
            lastPlayerRow = row;
            lastPlayerCol = col;
        }
        
        if (checkWin(row, col, player)) {
            gameOver = true;
            if (player == PLAYER) {
                playerScore++;
            } else {
                botScore++;
            }
            return true;
        }
        
        return true;
    }
    
    int evaluateDirection(int row, int col, int dRow, int dCol, int player) {
        int count = 1;
        
        for (int step = 1; step <= 5; step++) {
            if (board.get(row + dRow * step, col + dCol * step) != player) break;
            count++;
        }
        
        for (int step = 1; step <= 5; step++) {
            if (board.get(row - dRow * step, col - dCol * step) != player) break;
            count++;
        }
        
        return count;
    }
    
    int evaluatePosition(int row, int col, int player) {
        int dirs[4][2] = {{1,0}, {0,1}, {1,1}, {1,-1}};
        int total = 0;
        
        for (int d = 0; d < 4; d++) {
            int count = evaluateDirection(row, col, dirs[d][0], dirs[d][1], player);
            if (count >= 5) total += 100000;
            else if (count == 4) total += 10000;
            else if (count == 3) total += 500;   // Increased from 100
            else if (count == 2) total += 30;    // Increased from 10
        }
        return total;
    }
    
    pair<int,int> getBotMove() {
        // Get moves only near player's last move and existing pieces
        vector<pair<int,int>> moves = board.getAllEmptyNearby(viewOffsetX, viewOffsetY, lastPlayerRow, lastPlayerCol);
        
        if (moves.empty()) {
            // Fallback: area around camera center
            for (int i = (int)viewOffsetY - 8; i <= (int)viewOffsetY + 8; i++) {
                for (int j = (int)viewOffsetX - 8; j <= (int)viewOffsetX + 8; j++) {
                    if (board.isEmpty(i, j)) {
                        moves.push_back({i, j});
                    }
                }
            }
        }
        
        if (moves.empty()) return {0, 0};
        
        // Easy mode: improved - picks best nearby move
        if (difficulty == 0) {
            // Try to find a move with score > 0
            for (auto& move : moves) {
                int score = evaluatePosition(move.first, move.second, BOT);
                if (score > 10) return move;
            }
            return moves[rand() % moves.size()];
        }
        
        int bestScore = -1;
        pair<int,int> bestMove = moves[0];
        
        for (auto& move : moves) {
            int botScoreVal = evaluatePosition(move.first, move.second, BOT);
            int playerScoreVal = 0;
            
            // Medium mode: also consider blocking
            if (difficulty >= 1) {
                playerScoreVal = evaluatePosition(move.first, move.second, PLAYER);
            }
            
            int score = botScoreVal + playerScoreVal;
            
            // Medium: add some randomness to make less perfect
            if (difficulty == 1) {
                score += rand() % 50;
            }
            
            if (score > bestScore) {
                bestScore = score;
                bestMove = move;
            }
        }
        
        return bestMove;
    }
    
    void botMove() {
        if (!gameOver && !playerTurn) {
            pair<int,int> move = getBotMove();
            makeMove(move.first, move.second, BOT);
            playerTurn = true;
        }
    }
    
    void reset() {
        board = InfiniteBoard();
        animations.clear();
        gameOver = false;
        playerTurn = true;
        lastPlayerRow = 0;
        lastPlayerCol = 0;
        updateView();
    }
    
    void run() {
        reset();
        
        while (window.isOpen()) {
            Event event;
            while (window.pollEvent(event)) {
                if (event.type == Event::Closed) {
                    window.close();
                }
                
                if (event.type == Event::MouseMoved) {
                    Vector2i mousePos = Mouse::getPosition(window);
                    Vector2f worldPos = window.mapPixelToCoords(mousePos);
                    
                    if (dragging) {
                        float dx = (mousePos.x - lastMouseX) * 0.8f;
                        float dy = (mousePos.y - lastMouseY) * 0.8f;
                        viewOffsetX -= dx / CELL_SIZE;
                        viewOffsetY -= dy / CELL_SIZE;
                        updateView();
                    } else {
                        if (worldPos.x >= 0 && worldPos.x < VIEW_SIZE) {
                            auto cell = getCellFromPixel(worldPos.x, worldPos.y);
                            hoverRow = cell.first;
                            hoverCol = cell.second;
                        }
                    }
                    lastMouseX = mousePos.x;
                    lastMouseY = mousePos.y;
                }
                
                if (event.type == Event::MouseButtonPressed) {
                    if (event.mouseButton.button == Mouse::Right) {
                        dragging = true;
                    }
                }
                
                if (event.type == Event::MouseButtonReleased) {
                    if (event.mouseButton.button == Mouse::Right) {
                        dragging = false;
                    }
                }
                
                if (event.type == Event::MouseButtonPressed && event.mouseButton.button == Mouse::Left) {
                    Vector2i mousePos = Mouse::getPosition(window);
                    Vector2f worldPos = window.mapPixelToCoords(mousePos);
                    float screenX = mousePos.x;
                    float screenY = mousePos.y;
                    
                    int btnAreaX = VIEW_SIZE;
                    if (screenX >= btnAreaX && screenX <= btnAreaX + 250) {
                        if (screenY >= 370 && screenY <= 410) {
                            reset();
                            continue;
                        }
                        if (screenY >= 430 && screenY <= 470) {
                            difficulty = 0;
                            reset();
                            continue;
                        }
                        if (screenY >= 485 && screenY <= 525) {
                            difficulty = 1;
                            reset();
                            continue;
                        }
                        if (screenY >= 540 && screenY <= 580) {
                            difficulty = 2;
                            reset();
                            continue;
                        }
                    }
                    
                    if (!gameOver && playerTurn && worldPos.x >= 0 && worldPos.x < VIEW_SIZE) {
                        auto cell = getCellFromPixel(worldPos.x, worldPos.y);
                        if (board.isEmpty(cell.first, cell.second)) {
                            makeMove(cell.first, cell.second, PLAYER);
                            if (!gameOver) {
                                playerTurn = false;
                            }
                        }
                    }
                }
            }
            
            for (int i = 0; i < animations.size(); i++) {
                if (!animations[i].update()) {
                    animations.erase(animations.begin() + i);
                    i--;
                }
            }
            
            if (!gameOver && !playerTurn) {
                if (botDelay.getElapsedTime().asMilliseconds() > 250) {
                    botMove();
                    botDelay.restart();
                }
            }
            
            window.clear(Color(100, 150, 100));
            drawBoard();
            drawUI();
            window.display();
        }
    }
};

int main() {
    GomokuInfinite game;
    game.run();
    return 0;
}