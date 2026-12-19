#include "Gui.h"

#include "MazeGenerator.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace {

// Blends two colors smoothly using t in [0.0, 1.0].
Color lerpColor(Color a, Color b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

// Returns the same RGB color with a custom opacity multiplier (0.0 to 1.0).
Color withAlpha(Color c, float alphaScale) {
    if (alphaScale < 0.0f) alphaScale = 0.0f;
    if (alphaScale > 1.0f) alphaScale = 1.0f;
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(c.a * alphaScale)};
}

// Smooth ease-out curve so cells pop in briskly and settle gently.
float easeOutCubic(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

// Picks a readable foreground color (dark or light) against an accent background.
Color contrastingText(Color bg, const Theme& theme) {
    float luminance = (0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b) / 255.0f;
    return (luminance > 0.62f) ? theme.textDark : theme.textMain;
}

// Formats microseconds into a clean short string (e.g., "42.5 us").
std::string formatMicros(double us) {
    std::ostringstream oss;
    if (us >= 1000.0) {
        oss << std::fixed << std::setprecision(0) << us;
    } else {
        oss << std::fixed << std::setprecision(1) << us;
    }
    return oss.str();
}

} // namespace

GuiApp::GuiApp()
    : theme_(makeDefaultTheme()),
      maze_(Maze::DEFAULT_ROWS, Maze::DEFAULT_COLS) {
    sampleFiles_ = {
        "maze_small.txt",
        "maze_large.txt",
        "maze_weighted.txt",
        "maze_no_solution.txt",
        "saved_maze.txt"
    };
    resetAnimationArrays();
}

GuiApp::~GuiApp() {
    if (customFontLoaded_) {
        UnloadFont(font_);
        customFontLoaded_ = false;
    }
}

std::string GuiApp::resolveAssetPath(const std::string& relativePath) const {
    // 1. Check relative to the current working directory (e.g. build/ or project root).
    if (FileExists(relativePath.c_str())) {
        return relativePath;
    }
    // 2. Check next to the compiled executable.
    if (!execDir_.empty()) {
        std::string nextToExe = execDir_ + relativePath;
        if (FileExists(nextToExe.c_str())) {
            return nextToExe;
        }
        // 3. Check one folder above the executable (useful when running from build/Debug).
        std::string parentDir = execDir_ + "../" + relativePath;
        if (FileExists(parentDir.c_str())) {
            return parentDir;
        }
    }
    return relativePath;
}

void GuiApp::initFonts() {
    // Store the directory containing the executable so asset lookup is reliable.
    const char* appDir = GetApplicationDirectory();
    if (appDir != nullptr) {
        execDir_ = appDir;
    }

    // Try loading Poppins (SIL OFL) with high-res atlas and bilinear filtering for crisp text.
    std::string fontPath = resolveAssetPath("fonts/Poppins-Regular.ttf");
    if (FileExists(fontPath.c_str())) {
        Font loaded = LoadFontEx(fontPath.c_str(), 48, nullptr, 0);
        if (loaded.texture.id != 0) {
            font_ = loaded;
            SetTextureFilter(font_.texture, TEXTURE_FILTER_BILINEAR);
            customFontLoaded_ = true;
            usingFallbackFont_ = false;
            return;
        }
    }

    // Graceful fallback to raylib's built-in font if the .ttf file is missing or unreadable.
    font_ = GetFontDefault();
    customFontLoaded_ = false;
    usingFallbackFont_ = true;
    pushToast("Font file missing (fonts/Poppins-Regular.ttf). Using default font.",
              theme_.warning, 4.5f);
}

void GuiApp::resetAnimationArrays() {
    std::size_t totalCells = static_cast<std::size_t>(maze_.rows() * maze_.cols());
    visitedAnimProgress_.assign(totalCells, 0.0f);
    visitedActive_.assign(totalCells, false);
    pathAnimProgress_.assign(totalCells, 0.0f);
    pathActive_.assign(totalCells, false);
    editPopProgress_.assign(totalCells, 1.0f);
}

void GuiApp::clearVisualization() {
    hasRunAlgorithm_ = false;
    currentResult_ = Result{};
    animatingVisited_ = false;
    animatingPath_ = false;
    animationComplete_ = false;
    visitedShownCount_ = 0;
    pathShownCount_ = 0;
    visitedAccumulator_ = 0.0f;
    pathAccumulator_ = 0.0f;

    std::size_t totalCells = static_cast<std::size_t>(maze_.rows() * maze_.cols());
    if (visitedAnimProgress_.size() != totalCells) {
        resetAnimationArrays();
    } else {
        std::fill(visitedAnimProgress_.begin(), visitedAnimProgress_.end(), 0.0f);
        std::fill(visitedActive_.begin(), visitedActive_.end(), false);
        std::fill(pathAnimProgress_.begin(), pathAnimProgress_.end(), 0.0f);
        std::fill(pathActive_.begin(), pathActive_.end(), false);
    }
}

void GuiApp::startAlgorithm(AlgorithmType type) {
    // Friendly validation before running search
    if (!maze_.hasStart() || !maze_.hasEnd()) {
        pushToast("Place both Start (S) and End (E) markers first.", theme_.warning);
        return;
    }
    if (!maze_.isWalkable(maze_.getStart()) || !maze_.isWalkable(maze_.getEnd())) {
        pushToast("Start or End is blocked by a wall! Move it or erase the wall.", theme_.danger);
        return;
    }

    clearVisualization();
    lastAlgorithm_ = type;
    hasRunAlgorithm_ = true;
    currentResult_ = runAlgorithm(maze_, type);

    if (maze_.getStart() == maze_.getEnd()) {
        pushToast("Start equals End — distance is 0!", theme_.success);
    }

    if (currentResult_.visitedOrder.empty()) {
        animationComplete_ = true;
        if (!currentResult_.found) {
            pushToast("No path found.", theme_.danger);
        }
        return;
    }

    animatingVisited_ = true;
    animatingPath_ = false;
    animationComplete_ = false;
}

void GuiApp::runCompareAll() {
    if (!maze_.hasStart() || !maze_.hasEnd()) {
        pushToast("Place both Start (S) and End (E) markers to compare.", theme_.warning);
        return;
    }
    if (!maze_.isWalkable(maze_.getStart()) || !maze_.isWalkable(maze_.getEnd())) {
        pushToast("Start or End is blocked by a wall!", theme_.danger);
        return;
    }

    compareRows_.clear();
    const AlgorithmType allTypes[4] = {
        AlgorithmType::BFS,
        AlgorithmType::DFS,
        AlgorithmType::Dijkstra,
        AlgorithmType::AStar
    };
    for (AlgorithmType t : allTypes) {
        compareRows_.push_back({t, algorithmName(t), runAlgorithm(maze_, t)});
    }
    showCompareModal_ = true;
}

void GuiApp::skipAnimation() {
    if (!hasRunAlgorithm_ || animationComplete_) {
        return;
    }

    int cols = maze_.cols();
    for (const Point& p : currentResult_.visitedOrder) {
        std::size_t idx = static_cast<std::size_t>(p.row * cols + p.col);
        if (idx < visitedActive_.size()) {
            visitedActive_[idx] = true;
            visitedAnimProgress_[idx] = 1.0f;
        }
    }
    for (const Point& p : currentResult_.path) {
        std::size_t idx = static_cast<std::size_t>(p.row * cols + p.col);
        if (idx < pathActive_.size()) {
            pathActive_[idx] = true;
            pathAnimProgress_[idx] = 1.0f;
        }
    }

    visitedShownCount_ = currentResult_.visitedOrder.size();
    pathShownCount_ = currentResult_.path.size();
    animatingVisited_ = false;
    animatingPath_ = false;
    animationComplete_ = true;

    if (currentResult_.found) {
        pushToast(algorithmName(lastAlgorithm_) + ": Path found!", theme_.success, 2.4f);
    } else {
        pushToast(algorithmName(lastAlgorithm_) + ": No path found.", theme_.danger, 3.0f);
    }
}

void GuiApp::changeGridSize(int deltaRows, int deltaCols) {
    int newRows = std::clamp(maze_.rows() + deltaRows, Maze::MIN_ROWS, Maze::MAX_ROWS);
    int newCols = std::clamp(maze_.cols() + deltaCols, Maze::MIN_COLS, Maze::MAX_COLS);
    if (newRows == maze_.rows() && newCols == maze_.cols()) {
        pushToast("Grid size limit reached (10x10 to 40x60).", theme_.warning, 2.2f);
        return;
    }
    maze_.resize(newRows, newCols);
    resetAnimationArrays();
    clearVisualization();

    std::ostringstream oss;
    oss << "Grid resized to " << maze_.rows() << " x " << maze_.cols() << " (maze cleared)";
    pushToast(oss.str(), theme_.accentSecondary, 2.0f);
}

void GuiApp::loadSelectedMaze() {
    std::string relPath = "mazes/" + sampleFiles_[selectedFileIndex_];
    std::string fullPath = resolveAssetPath(relPath);
    std::string msg;
    if (!FileExists(fullPath.c_str())) {
        pushToast("No saved maze yet. Press Save first to create saved_maze.txt.",
                  theme_.warning, 3.5f);
        return;
    }
    if (maze_.loadFromFile(fullPath, msg)) {
        resetAnimationArrays();
        clearVisualization();
        Color accent = (!maze_.hasStart() || !maze_.hasEnd()) ? theme_.warning : theme_.success;
        pushToast(msg, accent, 3.2f);
    } else {
        pushToast(msg, theme_.danger, 4.0f);
    }
}

void GuiApp::saveCurrentMaze() {
    // Always save to saved_maze.txt so the bundled sample mazes are never overwritten.
    const std::string fileName = "saved_maze.txt";
    std::string dir = resolveAssetPath("mazes");
    if (!DirectoryExists(dir.c_str())) {
        dir = execDir_ + "mazes";
        MakeDirectory(dir.c_str());
    }
    std::string targetPath = dir + "/" + fileName;
    std::string msg;
    if (maze_.saveToFile(targetPath, msg)) {
        pushToast("Saved to mazes/" + fileName + " (pick it in the list, then Load)",
                  theme_.success, 3.5f);
    } else {
        pushToast(msg, theme_.danger, 4.0f);
    }
}

void GuiApp::pushToast(const std::string& message, Color accent, float duration) {
    // Limit simultaneous toasts so they never clutter the screen.
    if (toasts_.size() >= 4) {
        toasts_.erase(toasts_.begin());
    }
    toasts_.push_back({message, accent, 0.0f, duration});
}

void GuiApp::run() {
    // Enable 4x MSAA for smooth rounded corners and resize support.
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1180, 740, "Maze Solver & Path Finder");
    SetWindowMinSize(900, 620);
    SetTargetFPS(60);

    // Esc is used to close the Compare modal, so it must not quit the whole app.
    SetExitKey(KEY_NULL);

    initFonts();

    // Load the weighted sample maze initially? Start with a clean empty 20x30 grid
    // so the user immediately sees the default size requested.
    pushToast("Welcome! Draw walls, pick an algorithm, or load a sample maze.",
              theme_.accentPrimary, 4.0f);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) {
            dt = 0.05f; // Guard against huge jumps when dragging the OS window
        }

        update(dt);

        BeginDrawing();
        drawFrame();
        EndDrawing();
    }

    CloseWindow();
}

void GuiApp::update(float dt) {
    pulseTime_ += dt;
    pendingTooltip_.clear();

    // Dismiss compare modal with Escape key
    if (showCompareModal_ && IsKeyPressed(KEY_ESCAPE)) {
        showCompareModal_ = false;
    }

    // Update toast lifetimes and remove expired ones
    for (ToastMessage& toast : toasts_) {
        toast.age += dt;
    }
    toasts_.erase(
        std::remove_if(toasts_.begin(), toasts_.end(),
                       [](const ToastMessage& t) { return t.age >= t.duration; }),
        toasts_.end());

    // Advance per-cell pop-in timers (fast and silky smooth)
    for (float& p : editPopProgress_) {
        if (p < 1.0f) {
            p = std::min(1.0f, p + dt * 7.5f);
        }
    }
    for (std::size_t i = 0; i < visitedAnimProgress_.size(); ++i) {
        if (visitedActive_[i] && visitedAnimProgress_[i] < 1.0f) {
            visitedAnimProgress_[i] = std::min(1.0f, visitedAnimProgress_[i] + dt * 4.8f);
        }
    }
    for (std::size_t i = 0; i < pathAnimProgress_.size(); ++i) {
        if (pathActive_[i] && pathAnimProgress_[i] < 1.0f) {
            pathAnimProgress_[i] = std::min(1.0f, pathAnimProgress_[i] + dt * 6.0f);
        }
    }

    // Advance step-by-step algorithm playback
    updateAnimations(dt);
}

void GuiApp::updateAnimations(float dt) {
    if (!hasRunAlgorithm_) {
        return;
    }

    int cols = maze_.cols();

    if (animatingVisited_) {
        // Exponential mapping gives a pleasing slow-to-blazing-fast speed slider.
        float nodesPerSec = 18.0f + std::pow(speedValue_, 2.4f) * 900.0f;
        visitedAccumulator_ += dt * nodesPerSec;
        int steps = static_cast<int>(visitedAccumulator_);
        visitedAccumulator_ -= static_cast<float>(steps);

        for (int s = 0; s < steps && visitedShownCount_ < currentResult_.visitedOrder.size(); ++s) {
            Point p = currentResult_.visitedOrder[visitedShownCount_++];
            std::size_t idx = static_cast<std::size_t>(p.row * cols + p.col);
            if (idx < visitedActive_.size()) {
                visitedActive_[idx] = true;
                visitedAnimProgress_[idx] = 0.0f;
            }
        }

        if (visitedShownCount_ >= currentResult_.visitedOrder.size()) {
            animatingVisited_ = false;
            if (currentResult_.found && !currentResult_.path.empty()) {
                animatingPath_ = true;
                pathAccumulator_ = 0.0f;
            } else {
                animationComplete_ = true;
                pushToast(algorithmName(lastAlgorithm_) + ": No path found.", theme_.danger, 3.2f);
            }
        }
    } else if (animatingPath_) {
        float pathNodesPerSec = 20.0f + speedValue_ * 120.0f;
        pathAccumulator_ += dt * pathNodesPerSec;
        int steps = static_cast<int>(pathAccumulator_);
        pathAccumulator_ -= static_cast<float>(steps);

        for (int s = 0; s < steps && pathShownCount_ < currentResult_.path.size(); ++s) {
            Point p = currentResult_.path[pathShownCount_++];
            std::size_t idx = static_cast<std::size_t>(p.row * cols + p.col);
            if (idx < pathActive_.size()) {
                pathActive_[idx] = true;
                pathAnimProgress_[idx] = 0.0f;
            }
        }

        if (pathShownCount_ >= currentResult_.path.size()) {
            animatingPath_ = false;
            animationComplete_ = true;
            pushToast(algorithmName(lastAlgorithm_) + ": Path found!", theme_.success, 2.5f);
        }
    }
}

void GuiApp::handleGridInput(const Rectangle& gridRect, float cellSize, float gap) {
    if (showCompareModal_ || !activeSliderId_.empty()) {
        return;
    }

    bool leftDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    bool rightDown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (!leftDown && !rightDown) {
        toastShownDuringDrag_ = false;
        return;
    }

    Vector2 mouse = GetMousePosition();
    if (!CheckCollisionPointRec(mouse, gridRect)) {
        return;
    }

    float stride = cellSize + gap;
    int col = static_cast<int>((mouse.x - gridRect.x) / stride);
    int row = static_cast<int>((mouse.y - gridRect.y) / stride);
    if (!maze_.inBounds(row, col)) {
        return;
    }

    std::size_t idx = static_cast<std::size_t>(row * maze_.cols() + col);

    if (rightDown) {
        // Right-click erases walls and weighted terrain back to Open.
        if (maze_.getCell(row, col) != CellType::Open) {
            maze_.setCell(row, col, CellType::Open);
            editPopProgress_[idx] = 0.3f;
            if (hasRunAlgorithm_) clearVisualization();
        }
        return;
    }

    // Left-click applies the selected EditTool.
    if (activeTool_ == EditTool::Wall) {
        if ((maze_.hasStart() && maze_.getStart() == Point{row, col}) ||
            (maze_.hasEnd() && maze_.getEnd() == Point{row, col})) {
            if (!toastShownDuringDrag_) {
                pushToast("Cannot draw a wall directly on Start or End.", theme_.warning, 2.0f);
                toastShownDuringDrag_ = true;
            }
            return;
        }
        if (maze_.getCell(row, col) != CellType::Wall) {
            maze_.setCell(row, col, CellType::Wall);
            editPopProgress_[idx] = 0.0f;
            if (hasRunAlgorithm_) clearVisualization();
        }
    } else if (activeTool_ == EditTool::Weighted) {
        if (maze_.getCell(row, col) != CellType::Weighted) {
            maze_.setCell(row, col, CellType::Weighted);
            editPopProgress_[idx] = 0.0f;
            if (hasRunAlgorithm_) clearVisualization();
        }
    } else if (activeTool_ == EditTool::Start) {
        if (!maze_.hasStart() || maze_.getStart() != Point{row, col}) {
            bool clearedWall = maze_.setStart(row, col);
            editPopProgress_[idx] = 0.0f;
            if (hasRunAlgorithm_) clearVisualization();
            if (clearedWall && !toastShownDuringDrag_) {
                pushToast("Cleared wall under new Start position.", theme_.warning, 2.0f);
                toastShownDuringDrag_ = true;
            }
        }
    } else if (activeTool_ == EditTool::End) {
        if (!maze_.hasEnd() || maze_.getEnd() != Point{row, col}) {
            bool clearedWall = maze_.setEnd(row, col);
            editPopProgress_[idx] = 0.0f;
            if (hasRunAlgorithm_) clearVisualization();
            if (clearedWall && !toastShownDuringDrag_) {
                pushToast("Cleared wall under new End position.", theme_.warning, 2.0f);
                toastShownDuringDrag_ = true;
            }
        }
    }
}

void GuiApp::drawFrame() {
    int winW = GetScreenWidth();
    int winH = GetScreenHeight();
    float w = static_cast<float>(winW);
    float h = static_cast<float>(winH);

    // Deep navy vertical gradient background
    DrawRectangleGradientV(0, 0, winW, winH, theme_.bgTop, theme_.bgBottom);

    // Subtle decorative ambient glow blobs for a modern glassy depth
    DrawCircleGradient(static_cast<int>(w * 0.14f), static_cast<int>(h * 0.15f), 260.0f,
                       withAlpha(theme_.accentPrimary, 0.08f), withAlpha(theme_.accentPrimary, 0.0f));
    DrawCircleGradient(static_cast<int>(w * 0.85f), static_cast<int>(h * 0.82f), 280.0f,
                       withAlpha(theme_.accentSecondary, 0.07f), withAlpha(theme_.accentSecondary, 0.0f));

    // Layout measurements aligned on the 8 px base unit
    const float margin = theme_.unit * 2.0f;     // 16 px
    const float gap = theme_.unit * 1.5f;        // 12 px
    const float headerH = theme_.unit * 7.0f;    // 56 px
    const float statsH = theme_.unit * 9.5f;     // 76 px
    const float panelW = 332.0f;

    drawHeader(w);

    float midY = margin + headerH + gap;
    float midH = h - midY - gap - statsH - margin;
    float gridCardW = w - margin * 2.0f - gap - panelW;

    Rectangle gridCard{margin, midY, gridCardW, midH};
    Rectangle controlCard{margin + gridCardW + gap, midY, panelW, midH};

    drawGridCard(gridCard);
    drawControlPanel(controlCard);
    drawStatsBar(h - margin - statsH, w);

    // Overlays drawn last so they sit cleanly on top of everything
    if (showCompareModal_) {
        drawCompareModal();
    } else {
        drawTooltip();
    }
    drawToasts();
}

// Draws a rounded card with a soft drop shadow and a thin subtle border.
void GuiApp::drawCard(Rectangle rect, Color bg, Color border, float roundness, bool withShadow) const {
    if (withShadow) {
        Rectangle shadowRect{rect.x, rect.y + 4.0f, rect.width, rect.height};
        DrawRectangleRounded(shadowRect, roundness, 10, theme_.cardShadow);
    }
    DrawRectangleRounded(rect, roundness, 10, bg);
    DrawRectangleRoundedLinesEx(rect, roundness, 10, theme_.borderWidth, border);
}

// Draws anti-aliased text using the loaded Poppins font (or default fallback).
void GuiApp::drawTextSmooth(const std::string& text, Vector2 pos, int fontSize, Color color) const {
    float spacing = usingFallbackFont_ ? 1.5f : 0.4f;
    DrawTextEx(font_, text.c_str(), pos, static_cast<float>(fontSize), spacing, color);
}

// Measures rendered pixel width of a string for centered alignment.
float GuiApp::measureTextWidth(const std::string& text, int fontSize) const {
    float spacing = usingFallbackFont_ ? 1.5f : 0.4f;
    return MeasureTextEx(font_, text.c_str(), static_cast<float>(fontSize), spacing).x;
}

// Draws small crisp geometric icons inside buttons, cells, and stat cards.
void GuiApp::drawIcon(IconType icon, Vector2 c, float s, Color color) const {
    float r = s * 0.5f;
    switch (icon) {
        case IconType::Play: {
            Vector2 p1{c.x - r * 0.65f, c.y - r * 0.85f};
            Vector2 p2{c.x - r * 0.65f, c.y + r * 0.85f};
            Vector2 p3{c.x + r * 0.85f, c.y};
            DrawTriangle(p1, p2, p3, color);
            break;
        }
        case IconType::Reset: {
            DrawRing(c, r * 0.58f, r * 0.90f, 35.0f, 320.0f, 20, color);
            Vector2 tip{c.x + r * 0.95f, c.y - r * 0.52f};
            Vector2 a{c.x + r * 0.42f, c.y - r * 0.90f};
            Vector2 b{c.x + r * 0.50f, c.y - r * 0.16f};
            DrawTriangle(a, b, tip, color);
            break;
        }
        case IconType::Skip: {
            Vector2 p1{c.x - r * 0.85f, c.y - r * 0.72f};
            Vector2 p2{c.x - r * 0.85f, c.y + r * 0.72f};
            Vector2 p3{c.x + r * 0.25f, c.y};
            DrawTriangle(p1, p2, p3, color);
            DrawRectangleRounded({c.x + r * 0.35f, c.y - r * 0.72f, r * 0.38f, r * 1.44f},
                                 0.4f, 4, color);
            break;
        }
        case IconType::Plus: {
            float t = std::max(2.0f, s * 0.19f);
            DrawRectangleRounded({c.x - r * 0.8f, c.y - t * 0.5f, r * 1.6f, t}, 0.5f, 4, color);
            DrawRectangleRounded({c.x - t * 0.5f, c.y - r * 0.8f, t, r * 1.6f}, 0.5f, 4, color);
            break;
        }
        case IconType::Minus: {
            float t = std::max(2.0f, s * 0.19f);
            DrawRectangleRounded({c.x - r * 0.8f, c.y - t * 0.5f, r * 1.6f, t}, 0.5f, 4, color);
            break;
        }
        case IconType::Wall: {
            float sq = r * 1.45f;
            DrawRectangleRounded({c.x - sq * 0.5f, c.y - sq * 0.5f, sq, sq}, 0.25f, 4, color);
            break;
        }
        case IconType::Wave: {
            DrawLineEx({c.x - r * 0.8f, c.y + r * 0.15f}, {c.x - r * 0.3f, c.y - r * 0.35f}, 1.8f, color);
            DrawLineEx({c.x - r * 0.3f, c.y - r * 0.35f}, {c.x + r * 0.3f, c.y + r * 0.35f}, 1.8f, color);
            DrawLineEx({c.x + r * 0.3f, c.y + r * 0.35f}, {c.x + r * 0.8f, c.y - r * 0.15f}, 1.8f, color);
            break;
        }
        case IconType::StartMarker: {
            DrawCircleV(c, r * 0.72f, color);
            break;
        }
        case IconType::EndFlag: {
            DrawLineEx({c.x - r * 0.45f, c.y - r * 0.8f}, {c.x - r * 0.45f, c.y + r * 0.85f}, 2.0f, color);
            Vector2 f1{c.x - r * 0.35f, c.y - r * 0.8f};
            Vector2 f2{c.x - r * 0.35f, c.y + r * 0.12f};
            Vector2 f3{c.x + r * 0.75f, c.y - r * 0.34f};
            DrawTriangle(f1, f2, f3, color);
            break;
        }
        case IconType::Shuffle: {
            DrawLineEx({c.x - r * 0.8f, c.y + r * 0.45f}, {c.x + r * 0.75f, c.y - r * 0.45f}, 1.9f, color);
            DrawLineEx({c.x - r * 0.8f, c.y - r * 0.45f}, {c.x + r * 0.75f, c.y + r * 0.45f}, 1.9f, color);
            DrawCircleV({c.x + r * 0.75f, c.y - r * 0.45f}, 1.7f, color);
            DrawCircleV({c.x + r * 0.75f, c.y + r * 0.45f}, 1.7f, color);
            break;
        }
        case IconType::Maze: {
            DrawRectangleLinesEx({c.x - r * 0.8f, c.y - r * 0.8f, r * 1.6f, r * 1.6f}, 1.6f, color);
            DrawLineEx({c.x - r * 0.25f, c.y - r * 0.8f}, {c.x - r * 0.25f, c.y + r * 0.2f}, 1.6f, color);
            DrawLineEx({c.x + r * 0.3f, c.y - r * 0.2f}, {c.x + r * 0.3f, c.y + r * 0.8f}, 1.6f, color);
            break;
        }
        case IconType::Trash: {
            DrawLineEx({c.x - r * 0.7f, c.y - r * 0.45f}, {c.x + r * 0.7f, c.y - r * 0.45f}, 1.8f, color);
            DrawRectangleLinesEx({c.x - r * 0.52f, c.y - r * 0.35f, r * 1.04f, r * 1.15f}, 1.5f, color);
            DrawLineEx({c.x - r * 0.28f, c.y - r * 0.7f}, {c.x + r * 0.28f, c.y - r * 0.7f}, 1.8f, color);
            break;
        }
        case IconType::Folder: {
            DrawRectangleRounded({c.x - r * 0.82f, c.y - r * 0.35f, r * 1.64f, r * 1.12f}, 0.2f, 4, color);
            DrawRectangleRounded({c.x - r * 0.82f, c.y - r * 0.72f, r * 0.78f, r * 0.52f}, 0.2f, 4, color);
            break;
        }
        case IconType::Save: {
            DrawRectangleLinesEx({c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f}, 1.7f, color);
            DrawRectangleRec({c.x - r * 0.42f, c.y - r * 0.78f, r * 0.84f, r * 0.55f}, color);
            DrawRectangleRec({c.x - r * 0.38f, c.y + r * 0.12f, r * 0.76f, r * 0.64f}, color);
            break;
        }
        case IconType::Table: {
            DrawRectangleLinesEx({c.x - r * 0.85f, c.y - r * 0.72f, r * 1.7f, r * 1.44f}, 1.6f, color);
            DrawLineEx({c.x - r * 0.85f, c.y - r * 0.16f}, {c.x + r * 0.85f, c.y - r * 0.16f}, 1.4f, color);
            DrawLineEx({c.x - r * 0.15f, c.y - r * 0.72f}, {c.x - r * 0.15f, c.y + r * 0.72f}, 1.4f, color);
            break;
        }
        case IconType::Check: {
            DrawLineEx({c.x - r * 0.75f, c.y + r * 0.05f}, {c.x - r * 0.18f, c.y + r * 0.62f}, 2.4f, color);
            DrawLineEx({c.x - r * 0.18f, c.y + r * 0.62f}, {c.x + r * 0.82f, c.y - r * 0.58f}, 2.4f, color);
            break;
        }
        case IconType::Cross: {
            DrawLineEx({c.x - r * 0.62f, c.y - r * 0.62f}, {c.x + r * 0.62f, c.y + r * 0.62f}, 2.4f, color);
            DrawLineEx({c.x + r * 0.62f, c.y - r * 0.62f}, {c.x - r * 0.62f, c.y + r * 0.62f}, 2.4f, color);
            break;
        }
        case IconType::ChevronLeft: {
            DrawLineEx({c.x + r * 0.35f, c.y - r * 0.65f}, {c.x - r * 0.35f, c.y}, 2.0f, color);
            DrawLineEx({c.x - r * 0.35f, c.y}, {c.x + r * 0.35f, c.y + r * 0.65f}, 2.0f, color);
            break;
        }
        case IconType::ChevronRight: {
            DrawLineEx({c.x - r * 0.35f, c.y - r * 0.65f}, {c.x + r * 0.35f, c.y}, 2.0f, color);
            DrawLineEx({c.x + r * 0.35f, c.y}, {c.x - r * 0.35f, c.y + r * 0.65f}, 2.0f, color);
            break;
        }
        case IconType::None:
        default:
            break;
    }
}

// Draws a small crown marker next to the winning value in the Compare modal.
void GuiApp::drawCrownIcon(Vector2 c, float s, Color color) const {
    float hw = s * 0.55f;
    float hh = s * 0.42f;
    Vector2 bl{c.x - hw, c.y + hh};
    Vector2 br{c.x + hw, c.y + hh};
    Vector2 tl{c.x - hw * 1.05f, c.y - hh * 0.45f};
    Vector2 tm{c.x, c.y - hh * 1.1f};
    Vector2 tr{c.x + hw * 1.05f, c.y - hh * 0.45f};
    Vector2 ml{c.x - hw * 0.42f, c.y + hh * 0.1f};
    Vector2 mr{c.x + hw * 0.42f, c.y + hh * 0.1f};

    DrawTriangle(tl, bl, ml, color);
    DrawTriangle(ml, bl, br, color);
    DrawTriangle(ml, br, mr, color);
    DrawTriangle(tm, ml, mr, color);
    DrawTriangle(tr, mr, br, color);
}

// Draws an interactive rounded button with smooth hover lerp, press feedback,
// optional accent highlight, and a small vector icon. Returns true when clicked.
bool GuiApp::drawButton(const std::string& id,
                        Rectangle rect,
                        const std::string& label,
                        IconType icon,
                        Color accentColor,
                        bool isSelected,
                        const std::string& tooltip,
                        bool emphasizeAccent) {
    Vector2 mouse = GetMousePosition();
    bool interactive = !showCompareModal_ && activeSliderId_.empty();
    bool hovered = interactive && CheckCollisionPointRec(mouse, rect);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    bool clicked = hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

    // Smoothly interpolate hover glow over a few frames instead of snapping.
    float& hoverAmt = hoverAmounts_[id];
    float targetHover = hovered ? 1.0f : 0.0f;
    hoverAmt += (targetHover - hoverAmt) * std::min(1.0f, GetFrameTime() * 14.0f);

    if (hovered && !tooltip.empty()) {
        pendingTooltip_ = tooltip;
        pendingTooltipRect_ = rect;
    }

    // Slight downward press shift for tactile feedback.
    Rectangle drawRect = rect;
    if (pressed) {
        drawRect.y += 1.5f;
    }

    // Pick surface & border colors based on selection/accent/hover state.
    Color baseBg = emphasizeAccent ? withAlpha(accentColor, 0.85f)
                   : isSelected    ? withAlpha(accentColor, 0.28f)
                                   : theme_.buttonBg;
    Color hotBg = emphasizeAccent ? accentColor
                  : isSelected    ? withAlpha(accentColor, 0.42f)
                                  : lerpColor(theme_.buttonHover, withAlpha(accentColor, 0.34f), 0.55f);
    Color bg = lerpColor(baseBg, hotBg, hoverAmt);

    Color border = (isSelected || emphasizeAccent)
                       ? withAlpha(accentColor, 0.90f)
                       : lerpColor(theme_.cardBorder, withAlpha(accentColor, 0.80f), hoverAmt);

    if (hoverAmt > 0.05f || isSelected) {
        Color glow = withAlpha(accentColor, 0.14f * std::max(hoverAmt, isSelected ? 0.65f : 0.0f));
        DrawRectangleRounded({drawRect.x - 1.5f, drawRect.y - 1.5f,
                              drawRect.width + 3.0f, drawRect.height + 3.0f},
                             theme_.buttonRadius, 8, glow);
    }

    DrawRectangleRounded(drawRect, theme_.buttonRadius, 8, bg);
    DrawRectangleRoundedLinesEx(drawRect, theme_.buttonRadius, 8,
                                (isSelected ? 1.5f : 1.0f), border);

    // Subtle left accent dot/bar when active
    if (isSelected && !emphasizeAccent && label.size() > 1) {
        DrawRectangleRounded({drawRect.x + 3.0f, drawRect.y + 6.0f, 3.0f, drawRect.height - 12.0f},
                             0.5f, 4, accentColor);
    }

    Color fg = emphasizeAccent ? contrastingText(bg, theme_) : theme_.textMain;
    Color iconColor = emphasizeAccent ? fg : lerpColor(accentColor, theme_.textMain, hoverAmt * 0.25f);

    float iconSize = std::min(12.0f, drawRect.height * 0.42f);
    bool hasLabel = !label.empty();
    bool hasIcon = (icon != IconType::None);

    if (hasIcon && hasLabel) {
        float textW = measureTextWidth(label, theme_.fontSizeSmall);
        float totalW = iconSize + 6.0f + textW;
        float startX = drawRect.x + (drawRect.width - totalW) * 0.5f;
        drawIcon(icon, {startX + iconSize * 0.5f, drawRect.y + drawRect.height * 0.5f},
                 iconSize, iconColor);
        drawTextSmooth(label,
                       {startX + iconSize + 6.0f,
                        drawRect.y + (drawRect.height - static_cast<float>(theme_.fontSizeSmall)) * 0.5f},
                       theme_.fontSizeSmall, fg);
    } else if (hasIcon) {
        drawIcon(icon, {drawRect.x + drawRect.width * 0.5f, drawRect.y + drawRect.height * 0.5f},
                 iconSize, iconColor);
    } else if (hasLabel) {
        float textW = measureTextWidth(label, theme_.fontSizeSmall);
        drawTextSmooth(label,
                       {drawRect.x + (drawRect.width - textW) * 0.5f,
                        drawRect.y + (drawRect.height - static_cast<float>(theme_.fontSizeSmall)) * 0.5f},
                       theme_.fontSizeSmall, fg);
    }

    return clicked;
}

// Draws a thin rounded slider with a glowing filled bar, circular handle that grows
// on hover/drag, and the formatted value beside it.
bool GuiApp::drawSlider(const std::string& id,
                        Rectangle rect,
                        const std::string& label,
                        float* value,
                        float minVal,
                        float maxVal,
                        const std::string& valueText,
                        Color accentColor,
                        const std::string& tooltip) {
    float labelW = 54.0f;
    float valueW = 42.0f;
    float trackX = rect.x + labelW;
    float trackW = rect.width - labelW - valueW;
    float centerY = rect.y + rect.height * 0.5f;
    float trackH = 6.0f;

    Rectangle hitArea{trackX - 8.0f, rect.y, trackW + 16.0f, rect.height};
    Vector2 mouse = GetMousePosition();
    bool interactive = !showCompareModal_;
    bool hovered = interactive && CheckCollisionPointRec(mouse, hitArea);

    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && activeSliderId_.empty()) {
        activeSliderId_ = id;
    }
    bool dragging = (activeSliderId_ == id);
    if (dragging && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        activeSliderId_.clear();
        dragging = false;
    }

    bool changed = false;
    if (dragging) {
        float norm = (mouse.x - trackX) / trackW;
        norm = std::clamp(norm, 0.0f, 1.0f);
        float newVal = minVal + norm * (maxVal - minVal);
        if (std::abs(newVal - *value) > 0.0005f) {
            *value = newVal;
            changed = true;
        }
    }

    if ((hovered || dragging) && !tooltip.empty()) {
        pendingTooltip_ = tooltip;
        pendingTooltipRect_ = hitArea;
    }

    float& hAmt = sliderHoverAmounts_[id];
    float target = (hovered || dragging) ? 1.0f : 0.0f;
    hAmt += (target - hAmt) * std::min(1.0f, GetFrameTime() * 14.0f);

    // Label on the left
    drawTextSmooth(label,
                   {rect.x, centerY - static_cast<float>(theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMuted);

    // Track background
    Rectangle trackRect{trackX, centerY - trackH * 0.5f, trackW, trackH};
    DrawRectangleRounded(trackRect, 0.5f, 6, theme_.sliderTrack);

    // Glowing filled bar
    float ratio = std::clamp((*value - minVal) / (maxVal - minVal), 0.0f, 1.0f);
    float fillW = trackW * ratio;
    if (fillW > 2.0f) {
        Rectangle glowRect{trackX - 1.0f, centerY - trackH * 0.5f - 2.0f, fillW + 2.0f, trackH + 4.0f};
        DrawRectangleRounded(glowRect, 0.5f, 6, withAlpha(accentColor, 0.25f));
        Rectangle fillRect{trackX, centerY - trackH * 0.5f, fillW, trackH};
        DrawRectangleRounded(fillRect, 0.5f, 6, accentColor);
    }

    // Circular handle grows slightly on hover/drag
    float handleX = trackX + fillW;
    float handleR = 6.5f + hAmt * 2.2f;
    DrawCircleV({handleX, centerY}, handleR + 3.0f, withAlpha(accentColor, 0.22f + 0.16f * hAmt));
    DrawCircleV({handleX, centerY}, handleR, theme_.textMain);
    DrawCircleV({handleX, centerY}, handleR * 0.45f, accentColor);

    // Current value text on the right
    float valW = measureTextWidth(valueText, theme_.fontSizeSmall);
    drawTextSmooth(valueText,
                   {rect.x + rect.width - valW,
                    centerY - static_cast<float>(theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);

    return changed;
}

void GuiApp::drawHeader(float width) {
    const float margin = theme_.unit * 2.0f;
    const float headerH = theme_.unit * 7.0f;
    Rectangle headerRect{margin, margin, width - margin * 2.0f, headerH};

    // Title & subtitle
    drawTextSmooth("Maze Solver & Path Finder",
                   {headerRect.x + 2.0f, headerRect.y + 4.0f},
                   theme_.fontSizeTitle, theme_.textMain);
    drawTextSmooth("Interactive DSA Visualizer  |  BFS, DFS, Dijkstra & A* with Custom Stack, Queue & MinHeap",
                   {headerRect.x + 2.0f, headerRect.y + 34.0f},
                   theme_.fontSizeSmall, theme_.textMuted);

    // Subtle right-side info badges
    std::ostringstream sizeText;
    sizeText << "Grid " << maze_.rows() << "x" << maze_.cols();
    std::string weightText = "Weight = 5";

    float badgeH = 26.0f;
    float badgeY = headerRect.y + 12.0f;
    float w2 = measureTextWidth(weightText, theme_.fontSizeSmall) + 28.0f;
    Rectangle b2{headerRect.x + headerRect.width - w2, badgeY, w2, badgeH};
    drawCard(b2, withAlpha(theme_.cellWeighted, 0.18f), withAlpha(theme_.cellWeighted, 0.65f), 0.45f, false);
    drawIcon(IconType::Wave, {b2.x + 12.0f, b2.y + b2.height * 0.5f}, 10.0f, theme_.cellWeighted);
    drawTextSmooth(weightText,
                   {b2.x + 22.0f, b2.y + (badgeH - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);

    float w1 = measureTextWidth(sizeText.str(), theme_.fontSizeSmall) + 20.0f;
    Rectangle b1{b2.x - 8.0f - w1, badgeY, w1, badgeH};
    drawCard(b1, theme_.cardBg, theme_.cardBorder, 0.45f, false);
    drawTextSmooth(sizeText.str(),
                   {b1.x + 10.0f, b1.y + (badgeH - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMuted);

    // Colored gradient accent line under header
    DrawRectangleGradientH(static_cast<int>(headerRect.x),
                           static_cast<int>(headerRect.y + headerH - 3.0f),
                           static_cast<int>(headerRect.width),
                           3,
                           theme_.accentPrimary,
                           theme_.accentSecondary);
}

void GuiApp::drawGridCard(const Rectangle& cardRect) {
    drawCard(cardRect, theme_.cardBg, theme_.cardBorder, theme_.cardRadius, true);

    const float pad = theme_.unit * 2.0f;
    float innerW = cardRect.width - pad * 2.0f;
    float innerH = cardRect.height - pad * 2.0f;

    int rows = maze_.rows();
    int cols = maze_.cols();

    // Slightly tighter gap on very dense grids so cells stay crisp and readable.
    float gap = (rows > 30 || cols > 45) ? 1.5f : 2.5f;
    float cellW = (innerW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    float cellH = (innerH - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);
    float cellSize = std::min(cellW, cellH);

    // Friendly edge-case message if window is too small for the grid.
    if (cellSize < 4.5f) {
        std::string msg = "Window too small for this grid. Resize larger or reduce grid size.";
        float tw = measureTextWidth(msg, theme_.fontSizeLabel);
        drawTextSmooth(msg,
                       {cardRect.x + (cardRect.width - tw) * 0.5f,
                        cardRect.y + (cardRect.height - theme_.fontSizeLabel) * 0.5f},
                       theme_.fontSizeLabel, theme_.warning);
        return;
    }

    float gridW = cellSize * cols + gap * (cols - 1);
    float gridH = cellSize * rows + gap * (rows - 1);
    float startX = cardRect.x + (cardRect.width - gridW) * 0.5f;
    float startY = cardRect.y + (cardRect.height - gridH) * 0.5f;
    Rectangle gridRect{startX, startY, gridW, gridH};

    // Process mouse editing before drawing so clicks feel instantaneous.
    handleGridInput(gridRect, cellSize, gap);

    Vector2 mouse = GetMousePosition();
    int hoverRow = -1;
    int hoverCol = -1;
    if (!showCompareModal_ && CheckCollisionPointRec(mouse, gridRect)) {
        float stride = cellSize + gap;
        hoverCol = static_cast<int>((mouse.x - startX) / stride);
        hoverRow = static_cast<int>((mouse.y - startY) / stride);
        if (!maze_.inBounds(hoverRow, hoverCol)) {
            hoverRow = -1;
            hoverCol = -1;
        }
    }

    Point startPt = maze_.getStart();
    Point endPt = maze_.getEnd();
    bool hasStart = maze_.hasStart();
    bool hasEnd = maze_.hasEnd();

    // Gentle pulse multiplier once final path completes.
    float pulse = animationComplete_ ? (0.5f + 0.5f * std::sin(pulseTime_ * 4.2f)) : 0.0f;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            std::size_t idx = static_cast<std::size_t>(r * cols + c);
            float baseX = startX + c * (cellSize + gap);
            float baseY = startY + r * (cellSize + gap);
            Rectangle cellRect{baseX, baseY, cellSize, cellSize};

            bool isStart = hasStart && (r == startPt.row && c == startPt.col);
            bool isEnd = hasEnd && (r == endPt.row && c == endPt.col);
            CellType type = maze_.getCell(r, c);

            // Base cell color (Open / Wall / Weighted)
            Color fill = theme_.cellOpen;
            float scale = 1.0f;

            if (type == CellType::Wall) {
                fill = theme_.cellWall;
                if (editPopProgress_[idx] < 1.0f) {
                    scale = 0.45f + 0.55f * easeOutCubic(editPopProgress_[idx]);
                }
            } else if (type == CellType::Weighted) {
                fill = theme_.cellWeighted;
                if (editPopProgress_[idx] < 1.0f) {
                    scale = 0.45f + 0.55f * easeOutCubic(editPopProgress_[idx]);
                }
            }

            // Always draw base tile underneath popping animations
            if (visitedActive_[idx] || pathActive_[idx] || scale < 0.99f) {
                DrawRectangleRounded(cellRect, theme_.cellRadius, 4, theme_.cellOpen);
            }

            // Visited cell pop-in (scale 0.3 -> 1.0) and cyan -> sky blue fade
            if (visitedActive_[idx] && !pathActive_[idx] && type != CellType::Wall) {
                float p = easeOutCubic(visitedAnimProgress_[idx]);
                scale = 0.30f + 0.70f * p;
                Color vCol = lerpColor(theme_.cellVisitedHot, theme_.cellVisited, p);
                if (type == CellType::Weighted) {
                    vCol = lerpColor(theme_.cellWeighted, vCol, 0.52f);
                }
                fill = vCol;
            }

            // Final path cell with soft glow and gentle pulse
            if (pathActive_[idx] && type != CellType::Wall) {
                float p = easeOutCubic(pathAnimProgress_[idx]);
                scale = 0.40f + 0.60f * p;
                float glowPad = 1.5f + pulse * 1.4f;
                DrawRectangleRounded(
                    {baseX - glowPad, baseY - glowPad,
                     cellSize + glowPad * 2.0f, cellSize + glowPad * 2.0f},
                    theme_.cellRadius, 4, withAlpha(theme_.cellPathGlow, 0.45f + 0.40f * pulse));
                fill = lerpColor(theme_.cellVisitedHot, theme_.cellPath, p);
            }

            // Override with crisp Start/End colors
            if (isStart) {
                fill = theme_.cellStart;
                scale = 1.0f;
            } else if (isEnd) {
                fill = theme_.cellEnd;
                scale = 1.0f;
            }

            float drawSize = cellSize * scale;
            float offset = (cellSize - drawSize) * 0.5f;
            Rectangle drawRect{baseX + offset, baseY + offset, drawSize, drawSize};
            DrawRectangleRounded(drawRect, theme_.cellRadius, 4, fill);

            // Subtle wave marker inside weighted cells
            if (type == CellType::Weighted && !isStart && !isEnd && cellSize >= 12.0f) {
                Color waveColor = withAlpha(theme_.textMain, pathActive_[idx] ? 0.90f : 0.72f);
                drawIcon(IconType::Wave, {baseX + cellSize * 0.5f, baseY + cellSize * 0.5f},
                         cellSize * 0.56f, waveColor);
            }

            // Clear "S" and "E" markers (with fallback geometric dots on tiny grids)
            if (isStart) {
                if (cellSize >= 15.0f) {
                    float tw = measureTextWidth("S", theme_.fontSizeSmall);
                    drawTextSmooth("S",
                                   {baseX + (cellSize - tw) * 0.5f,
                                    baseY + (cellSize - theme_.fontSizeSmall) * 0.5f},
                                   theme_.fontSizeSmall, theme_.textDark);
                } else {
                    DrawCircleV({baseX + cellSize * 0.5f, baseY + cellSize * 0.5f},
                                cellSize * 0.25f, theme_.textDark);
                }
            } else if (isEnd) {
                if (cellSize >= 15.0f) {
                    float tw = measureTextWidth("E", theme_.fontSizeSmall);
                    drawTextSmooth("E",
                                   {baseX + (cellSize - tw) * 0.5f,
                                    baseY + (cellSize - theme_.fontSizeSmall) * 0.5f},
                                   theme_.fontSizeSmall, theme_.textMain);
                } else {
                    drawIcon(IconType::EndFlag,
                             {baseX + cellSize * 0.5f, baseY + cellSize * 0.5f},
                             cellSize * 0.6f, theme_.textMain);
                }
            }

            // Subtle hover outline on the cell directly under the mouse
            if (r == hoverRow && c == hoverCol) {
                DrawRectangleRoundedLinesEx(cellRect, theme_.cellRadius, 4, 1.8f, theme_.cellHover);
            }
        }
    }
}

void GuiApp::drawControlPanel(const Rectangle& panelRect) {
    drawCard(panelRect, theme_.cardBg, theme_.cardBorder, theme_.cardRadius, true);

    const float pad = 12.0f;
    float x = panelRect.x + pad;
    float w = panelRect.width - pad * 2.0f;
    float y = panelRect.y + 10.0f;
    const float g = 6.0f;

    auto drawSectionTitle = [&](const std::string& title) {
        drawTextSmooth(title, {x, y}, theme_.fontSizeSmall, theme_.textMuted);
        y += 17.0f;
    };
    auto drawDivider = [&]() {
        y += 7.0f;
        DrawRectangleRec({x, y, w, 1.0f}, theme_.divider);
        y += 8.0f;
    };

    // 1. Draw Tool selector
    drawSectionTitle("DRAW TOOL  (right-click to erase)");
    float toolW = (w - g * 3.0f) / 4.0f;
    if (drawButton("tool_wall", {x, y, toolW, 29.0f}, "Wall", IconType::Wall,
                   theme_.cellWall, activeTool_ == EditTool::Wall,
                   "Left-click drag to place walls")) {
        activeTool_ = EditTool::Wall;
    }
    if (drawButton("tool_weight", {x + toolW + g, y, toolW, 29.0f}, "Wt", IconType::Wave,
                   theme_.cellWeighted, activeTool_ == EditTool::Weighted,
                   "Place weighted terrain (cost = 5)")) {
        activeTool_ = EditTool::Weighted;
    }
    if (drawButton("tool_start", {x + (toolW + g) * 2.0f, y, toolW, 29.0f}, "Start", IconType::StartMarker,
                   theme_.cellStart, activeTool_ == EditTool::Start,
                   "Click a cell to move Start (S)")) {
        activeTool_ = EditTool::Start;
    }
    if (drawButton("tool_end", {x + (toolW + g) * 3.0f, y, toolW, 29.0f}, "End", IconType::EndFlag,
                   theme_.cellEnd, activeTool_ == EditTool::End,
                   "Click a cell to move End (E)")) {
        activeTool_ = EditTool::End;
    }
    y += 29.0f;

    drawDivider();

    // 2. Algorithms (each with its own accent color)
    drawSectionTitle("ALGORITHMS");
    float halfW = (w - g) * 0.5f;
    if (drawButton("algo_bfs", {x, y, halfW, 31.0f}, "BFS", IconType::Play,
                   theme_.algoBFS, hasRunAlgorithm_ && lastAlgorithm_ == AlgorithmType::BFS,
                   "Breadth-First Search: uses Queue (unweighted shortest)")) {
        startAlgorithm(AlgorithmType::BFS);
    }
    if (drawButton("algo_dfs", {x + halfW + g, y, halfW, 31.0f}, "DFS", IconType::Play,
                   theme_.algoDFS, hasRunAlgorithm_ && lastAlgorithm_ == AlgorithmType::DFS,
                   "Depth-First Search: uses Stack (not guaranteed shortest)")) {
        startAlgorithm(AlgorithmType::DFS);
    }
    y += 31.0f + g;
    if (drawButton("algo_dij", {x, y, halfW, 31.0f}, "Dijkstra", IconType::Play,
                   theme_.algoDijkstra, hasRunAlgorithm_ && lastAlgorithm_ == AlgorithmType::Dijkstra,
                   "Dijkstra: uses MinHeap (lowest weighted cost)")) {
        startAlgorithm(AlgorithmType::Dijkstra);
    }
    if (drawButton("algo_astar", {x + halfW + g, y, halfW, 31.0f}, "A*", IconType::Play,
                   theme_.algoAStar, hasRunAlgorithm_ && lastAlgorithm_ == AlgorithmType::AStar,
                   "A* Search: MinHeap + Manhattan heuristic (fast & optimal)")) {
        startAlgorithm(AlgorithmType::AStar);
    }
    y += 31.0f + g;
    if (drawButton("btn_compare", {x, y, w, 30.0f}, "Compare All Algorithms", IconType::Table,
                   theme_.accentPrimary, false,
                   "Run all 4 algorithms on this maze and compare stats", true)) {
        runCompareAll();
    }
    y += 30.0f;

    drawDivider();

    // 3. Animation Controls
    drawSectionTitle("ANIMATION");
    int speedPct = static_cast<int>(speedValue_ * 100.0f + 0.5f);
    drawSlider("slider_speed", {x, y, w, 24.0f}, "Speed", &speedValue_, 0.05f, 1.0f,
               std::to_string(speedPct) + "%", theme_.accentSecondary,
               "Adjust how quickly visited cells and path animate");
    y += 24.0f + g;
    if (drawButton("btn_skip", {x, y, halfW, 28.0f}, "Skip", IconType::Skip,
                   theme_.accentSecondary, false,
                   "Finish the current animation immediately")) {
        skipAnimation();
    }
    if (drawButton("btn_reset", {x + halfW + g, y, halfW, 28.0f}, "Reset", IconType::Reset,
                   theme_.warning, false,
                   "Clear visited cells and path (keep maze walls)")) {
        clearVisualization();
        pushToast("Visualization cleared.", theme_.textMuted, 1.8f);
    }
    y += 28.0f;

    drawDivider();

    // 4. Maze Generation & Size Controls
    drawSectionTitle("MAZE");
    float thirdW = (w - g * 2.0f) / 3.0f;
    if (drawButton("btn_random", {x, y, thirdW, 28.0f}, "Random", IconType::Shuffle,
                   theme_.accentPrimary, false,
                   "Fill grid with random walls using density slider")) {
        generateRandomMaze(maze_, densityValue_);
        resetAnimationArrays();
        clearVisualization();
        pushToast("Generated random maze.", theme_.accentPrimary, 2.2f);
    }
    if (drawButton("btn_perfect", {x + thirdW + g, y, thirdW, 28.0f}, "Perfect", IconType::Maze,
                   theme_.algoAStar, false,
                   "Recursive backtracker maze using custom Stack")) {
        generatePerfectMaze(maze_);
        resetAnimationArrays();
        clearVisualization();
        pushToast("Generated perfect maze.", theme_.algoAStar, 2.2f);
    }
    if (drawButton("btn_clear", {x + (thirdW + g) * 2.0f, y, thirdW, 28.0f}, "Clear", IconType::Trash,
                   theme_.danger, false,
                   "Erase all walls and weighted cells")) {
        clearMaze(maze_);
        resetAnimationArrays();
        clearVisualization();
        pushToast("Maze cleared.", theme_.textMuted, 1.8f);
    }
    y += 28.0f + g;

    int densityPct = static_cast<int>(densityValue_ * 100.0f + 0.5f);
    drawSlider("slider_density", {x, y, w, 22.0f}, "Density", &densityValue_, 0.10f, 0.55f,
               std::to_string(densityPct) + "%", theme_.accentPrimary,
               "Wall density used by Random maze generator");
    y += 22.0f + g;

    // Grid size adjuster (-  20 x 30  +)
    drawTextSmooth("Size", {x, y + 6.0f}, theme_.fontSizeSmall, theme_.textMuted);
    float btnSz = 26.0f;
    float ctrlX = x + 54.0f;
    float ctrlW = w - 54.0f;
    if (drawButton("btn_size_minus", {ctrlX, y, btnSz, 26.0f}, "", IconType::Minus,
                   theme_.textMuted, false, "Shrink grid size (min 10x10)")) {
        changeGridSize(-2, -3);
    }
    std::ostringstream dimText;
    dimText << maze_.rows() << " x " << maze_.cols();
    float dW = measureTextWidth(dimText.str(), theme_.fontSizeSmall);
    drawTextSmooth(dimText.str(),
                   {ctrlX + (ctrlW - dW) * 0.5f, y + (26.0f - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);
    if (drawButton("btn_size_plus", {ctrlX + ctrlW - btnSz, y, btnSz, 26.0f}, "", IconType::Plus,
                   theme_.textMuted, false, "Enlarge grid size (max 40x60)")) {
        changeGridSize(2, 3);
    }
    y += 26.0f;

    drawDivider();

    // 5. File Load / Save
    drawSectionTitle("FILES");
    float arrowW = 26.0f;
    if (drawButton("btn_file_prev", {x, y, arrowW, 25.0f}, "", IconType::ChevronLeft,
                   theme_.textMuted, false, "Previous maze file")) {
        selectedFileIndex_ = (selectedFileIndex_ - 1 + static_cast<int>(sampleFiles_.size())) %
                             static_cast<int>(sampleFiles_.size());
    }
    Rectangle filePill{x + arrowW + 4.0f, y, w - arrowW * 2.0f - 8.0f, 25.0f};
    DrawRectangleRounded(filePill, 0.30f, 6, theme_.sliderTrack);
    const std::string& fileLabel = sampleFiles_[selectedFileIndex_];
    float fW = measureTextWidth(fileLabel, theme_.fontSizeSmall);
    drawTextSmooth(fileLabel,
                   {filePill.x + (filePill.width - fW) * 0.5f,
                    filePill.y + (filePill.height - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);
    if (drawButton("btn_file_next", {x + w - arrowW, y, arrowW, 25.0f}, "", IconType::ChevronRight,
                   theme_.textMuted, false, "Next maze file")) {
        selectedFileIndex_ = (selectedFileIndex_ + 1) % static_cast<int>(sampleFiles_.size());
    }
    y += 25.0f + g;
    if (drawButton("btn_load", {x, y, halfW, 26.0f}, "Load", IconType::Folder,
                   theme_.accentSecondary, false,
                   "Load the selected text file from mazes/")) {
        loadSelectedMaze();
    }
    if (drawButton("btn_save", {x + halfW + g, y, halfW, 26.0f}, "Save", IconType::Save,
                   theme_.algoAStar, false,
                   "Save the current maze to the selected file")) {
        saveCurrentMaze();
    }
    y += 26.0f;

    drawDivider();

    // 6. Color Legend
    drawLegend(x, y, w);
}

// Draws compact rounded color swatches with labels inside the control panel.
void GuiApp::drawLegend(float x, float y, float width) {
    struct LegendItem {
        const char* label;
        Color color;
    };
    const LegendItem items[7] = {
        {"Open", theme_.cellOpen},
        {"Wall", theme_.cellWall},
        {"Weight", theme_.cellWeighted},
        {"Start", theme_.cellStart},
        {"End", theme_.cellEnd},
        {"Visited", theme_.cellVisited},
        {"Path", theme_.cellPath}
    };

    float colW4 = width / 4.0f;
    for (int i = 0; i < 7; ++i) {
        int row = i / 4;
        int col = i % 4;
        float ix = x + col * colW4;
        float iy = y + row * 20.0f;
        DrawRectangleRounded({ix, iy + 2.0f, 12.0f, 12.0f}, 0.35f, 4, items[i].color);
        if (i == 0) {
            DrawRectangleRoundedLinesEx({ix, iy + 2.0f, 12.0f, 12.0f}, 0.35f, 4, 1.0f, theme_.cardBorder);
        }
        drawTextSmooth(items[i].label, {ix + 16.0f, iy + 1.0f}, theme_.fontSizeSmall, theme_.textMuted);
    }
}

// Draws the 5 rounded stat cards along the bottom edge of the window.
void GuiApp::drawStatsBar(float y, float width) {
    const float margin = theme_.unit * 2.0f;
    const float gap = theme_.unit * 1.5f;
    const float cardH = theme_.unit * 9.5f;
    float cardW = (width - margin * 2.0f - gap * 4.0f) / 5.0f;

    auto drawStatCard = [&](int idx, const std::string& label, const std::string& value, Color valColor) {
        Rectangle r{margin + idx * (cardW + gap), y, cardW, cardH};
        drawCard(r, theme_.cardBg, theme_.cardBorder, 0.14f, true);
        drawTextSmooth(label, {r.x + 14.0f, r.y + 12.0f}, theme_.fontSizeSmall, theme_.textMuted);
        drawTextSmooth(value, {r.x + 14.0f, r.y + 34.0f}, theme_.fontSizeTitle, valColor);
    };

    bool showFinal = hasRunAlgorithm_ && animationComplete_;
    bool showProgress = hasRunAlgorithm_ && !animationComplete_;

    std::string lenStr = "-";
    std::string costStr = "-";
    std::string expStr = "-";
    std::string timeStr = "-";

    if (showFinal) {
        lenStr = currentResult_.found ? std::to_string(currentResult_.pathLength) : "-";
        costStr = currentResult_.found ? std::to_string(currentResult_.totalCost) : "-";
        expStr = std::to_string(currentResult_.nodesExplored);
        timeStr = formatMicros(currentResult_.timeMicroseconds);
    } else if (showProgress) {
        expStr = std::to_string(visitedShownCount_);
        timeStr = formatMicros(currentResult_.timeMicroseconds);
    }

    drawStatCard(0, "PATH LENGTH", lenStr, theme_.algoAStar);
    drawStatCard(1, "TOTAL COST", costStr, theme_.cellWeighted);
    drawStatCard(2, "NODES EXPLORED", expStr, theme_.cellVisited);
    drawStatCard(3, "TIME (us)", timeStr, theme_.accentSecondary);

    // Card 5: Status with green check / red cross
    Rectangle statusRect{margin + 4 * (cardW + gap), y, cardW, cardH};
    Color statusBorder = theme_.cardBorder;
    if (showFinal) {
        statusBorder = currentResult_.found ? withAlpha(theme_.success, 0.7f)
                                            : withAlpha(theme_.danger, 0.7f);
    }
    drawCard(statusRect, theme_.cardBg, statusBorder, 0.14f, true);
    drawTextSmooth("STATUS", {statusRect.x + 14.0f, statusRect.y + 12.0f},
                   theme_.fontSizeSmall, theme_.textMuted);

    float rowY = statusRect.y + 42.0f;
    if (!hasRunAlgorithm_) {
        drawTextSmooth("Ready", {statusRect.x + 14.0f, rowY - 4.0f},
                       theme_.fontSizeLabel, theme_.textMuted);
    } else if (!animationComplete_) {
        drawTextSmooth("Running...", {statusRect.x + 14.0f, rowY - 4.0f},
                       theme_.fontSizeLabel, theme_.accentSecondary);
    } else if (currentResult_.found) {
        drawIcon(IconType::Check, {statusRect.x + 22.0f, rowY + 3.0f}, 14.0f, theme_.success);
        drawTextSmooth("Path found", {statusRect.x + 36.0f, rowY - 5.0f},
                       theme_.fontSizeLabel, theme_.success);
    } else {
        drawIcon(IconType::Cross, {statusRect.x + 22.0f, rowY + 3.0f}, 14.0f, theme_.danger);
        drawTextSmooth("No path found", {statusRect.x + 36.0f, rowY - 5.0f},
                       theme_.fontSizeLabel, theme_.danger);
    }
}

// Draws the centered Compare All modal with dimmed backdrop, rounded rows,
// alternating row shading, and green crown highlights on the best value per column.
void GuiApp::drawCompareModal() {
    float w = static_cast<float>(GetScreenWidth());
    float h = static_cast<float>(GetScreenHeight());

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), theme_.modalOverlay);

    float modalW = std::min(740.0f, w - 64.0f);
    float modalH = 340.0f;
    Rectangle modal{(w - modalW) * 0.5f, (h - modalH) * 0.5f, modalW, modalH};

    // Click outside modal to dismiss
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(GetMousePosition(), modal)) {
        showCompareModal_ = false;
        return;
    }

    drawCard(modal, theme_.cardBgSolid, withAlpha(theme_.accentPrimary, 0.55f), 0.06f, true);

    drawTextSmooth("Algorithm Comparison", {modal.x + 24.0f, modal.y + 20.0f},
                   theme_.fontSizeTitle, theme_.textMain);
    drawTextSmooth("Best value in each column is highlighted in green with a crown",
                   {modal.x + 24.0f, modal.y + 50.0f},
                   theme_.fontSizeSmall, theme_.textMuted);

    // Close button in top-right corner
    Rectangle closeBtn{modal.x + modalW - 92.0f, modal.y + 20.0f, 68.0f, 28.0f};
    Vector2 mouse = GetMousePosition();
    bool closeHover = CheckCollisionPointRec(mouse, closeBtn);
    DrawRectangleRounded(closeBtn, 0.3f, 6, closeHover ? withAlpha(theme_.danger, 0.35f) : theme_.buttonBg);
    DrawRectangleRoundedLinesEx(closeBtn, 0.3f, 6, 1.0f, closeHover ? theme_.danger : theme_.cardBorder);
    float cw = measureTextWidth("Close", theme_.fontSizeSmall);
    drawTextSmooth("Close",
                   {closeBtn.x + (closeBtn.width - cw) * 0.5f,
                    closeBtn.y + (closeBtn.height - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);
    if (closeHover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        showCompareModal_ = false;
        return;
    }

    // Find best (minimum) value per column among valid results
    int bestLen = std::numeric_limits<int>::max();
    int bestCost = std::numeric_limits<int>::max();
    int bestExplored = std::numeric_limits<int>::max();
    double bestTime = std::numeric_limits<double>::max();
    bool anyFound = false;

    for (const CompareRow& row : compareRows_) {
        if (row.result.found) {
            anyFound = true;
            bestLen = std::min(bestLen, row.result.pathLength);
            bestCost = std::min(bestCost, row.result.totalCost);
            bestExplored = std::min(bestExplored, row.result.nodesExplored);
            bestTime = std::min(bestTime, row.result.timeMicroseconds);
        }
    }

    float tableX = modal.x + 24.0f;
    float tableW = modalW - 48.0f;
    float tableY = modal.y + 84.0f;

    // Column offsets
    float colX[6] = {
        tableX + 12.0f,
        tableX + 130.0f,
        tableX + 248.0f,
        tableX + 368.0f,
        tableX + 500.0f,
        tableX + 610.0f
    };
    float colW[5] = {104.0f, 104.0f, 114.0f, 98.0f, 78.0f};

    drawTextSmooth("ALGORITHM", {colX[0], tableY}, theme_.fontSizeSmall, theme_.textMuted);
    drawTextSmooth("LENGTH", {colX[1], tableY}, theme_.fontSizeSmall, theme_.textMuted);
    drawTextSmooth("TOTAL COST", {colX[2], tableY}, theme_.fontSizeSmall, theme_.textMuted);
    drawTextSmooth("EXPLORED", {colX[3], tableY}, theme_.fontSizeSmall, theme_.textMuted);
    drawTextSmooth("TIME (us)", {colX[4], tableY}, theme_.fontSizeSmall, theme_.textMuted);
    drawTextSmooth("STATUS", {colX[5], tableY}, theme_.fontSizeSmall, theme_.textMuted);

    tableY += 26.0f;

    for (std::size_t i = 0; i < compareRows_.size(); ++i) {
        const CompareRow& row = compareRows_[i];
        Rectangle rowRect{tableX, tableY, tableW, 46.0f};
        Color rowBg = (i % 2 == 0) ? theme_.rowAlt : withAlpha(theme_.cardBg, 0.45f);
        DrawRectangleRounded(rowRect, 0.25f, 6, rowBg);

        // Algorithm color dot + name
        Color algoColor = theme_.accentPrimary;
        if (row.type == AlgorithmType::BFS) algoColor = theme_.algoBFS;
        else if (row.type == AlgorithmType::DFS) algoColor = theme_.algoDFS;
        else if (row.type == AlgorithmType::Dijkstra) algoColor = theme_.algoDijkstra;
        else if (row.type == AlgorithmType::AStar) algoColor = theme_.algoAStar;

        DrawCircleV({colX[0] + 6.0f, tableY + 23.0f}, 5.0f, algoColor);
        drawTextSmooth(row.name, {colX[0] + 18.0f, tableY + 15.0f},
                       theme_.fontSizeLabel, theme_.textMain);

        auto drawCellValue = [&](int colIdx, const std::string& text, bool isBest) {
            float cellX = colX[colIdx];
            Rectangle pill{cellX - 8.0f, tableY + 9.0f, colW[colIdx - 1], 28.0f};
            if (isBest) {
                DrawRectangleRounded(pill, 0.35f, 6, theme_.successSoft);
                DrawRectangleRoundedLinesEx(pill, 0.35f, 6, 1.0f, withAlpha(theme_.success, 0.7f));
                drawCrownIcon({pill.x + 12.0f, tableY + 23.0f}, 9.0f, theme_.success);
                drawTextSmooth(text, {pill.x + 24.0f, tableY + 15.0f},
                               theme_.fontSizeLabel, theme_.success);
            } else {
                drawTextSmooth(text, {pill.x + 8.0f, tableY + 15.0f},
                               theme_.fontSizeLabel, theme_.textMain);
            }
        };

        if (row.result.found) {
            drawCellValue(1, std::to_string(row.result.pathLength),
                          anyFound && row.result.pathLength == bestLen);
            drawCellValue(2, std::to_string(row.result.totalCost),
                          anyFound && row.result.totalCost == bestCost);
            drawCellValue(3, std::to_string(row.result.nodesExplored),
                          anyFound && row.result.nodesExplored == bestExplored);
            drawCellValue(4, formatMicros(row.result.timeMicroseconds),
                          anyFound && std::abs(row.result.timeMicroseconds - bestTime) < 0.0001);
            drawIcon(IconType::Check, {colX[5] + 10.0f, tableY + 23.0f}, 12.0f, theme_.success);
            drawTextSmooth("Found", {colX[5] + 22.0f, tableY + 16.0f},
                           theme_.fontSizeSmall, theme_.success);
        } else {
            drawCellValue(1, "-", false);
            drawCellValue(2, "-", false);
            drawCellValue(3, std::to_string(row.result.nodesExplored), false);
            drawCellValue(4, formatMicros(row.result.timeMicroseconds), false);
            drawIcon(IconType::Cross, {colX[5] + 10.0f, tableY + 23.0f}, 12.0f, theme_.danger);
            drawTextSmooth("None", {colX[5] + 22.0f, tableY + 16.0f},
                           theme_.fontSizeSmall, theme_.danger);
        }

        tableY += 54.0f;
    }

    drawTextSmooth("Tip: Click outside this card or press Esc to close.",
                   {modal.x + 24.0f, modal.y + modalH - 28.0f},
                   theme_.fontSizeSmall, theme_.textMuted);
}

// Draws non-blocking toast notifications that slide in from the right and fade out.
void GuiApp::drawToasts() {
    float screenW = static_cast<float>(GetScreenWidth());
    float topY = 74.0f;

    for (std::size_t i = 0; i < toasts_.size(); ++i) {
        const ToastMessage& t = toasts_[i];
        float inT = std::min(1.0f, t.age / 0.22f);
        float outT = (t.age > t.duration - 0.45f)
                         ? std::max(0.0f, (t.duration - t.age) / 0.45f)
                         : 1.0f;
        float alpha = easeOutCubic(inT) * outT;
        float slideOffset = (1.0f - easeOutCubic(inT)) * 42.0f;

        float textW = measureTextWidth(t.text, theme_.fontSizeSmall);
        float toastW = textW + 34.0f;
        float toastH = 34.0f;
        float toastX = screenW - 20.0f - toastW + slideOffset;
        float toastY = topY + static_cast<float>(i) * (toastH + 8.0f);

        Rectangle r{toastX, toastY, toastW, toastH};
        DrawRectangleRounded({r.x, r.y + 3.0f, r.width, r.height}, 0.32f, 8,
                             withAlpha(theme_.cardShadow, alpha));
        DrawRectangleRounded(r, 0.32f, 8, withAlpha(theme_.cardBgSolid, alpha));
        DrawRectangleRoundedLinesEx(r, 0.32f, 8, 1.2f, withAlpha(t.accent, alpha * 0.85f));
        DrawRectangleRounded({r.x + 6.0f, r.y + 8.0f, 4.0f, r.height - 16.0f}, 0.5f, 4,
                             withAlpha(t.accent, alpha));

        drawTextSmooth(t.text,
                       {r.x + 18.0f, r.y + (toastH - theme_.fontSizeSmall) * 0.5f},
                       theme_.fontSizeSmall, withAlpha(theme_.textMain, alpha));
    }
}

// Draws a small rounded tooltip beside the currently hovered button or slider.
void GuiApp::drawTooltip() {
    if (pendingTooltip_.empty()) {
        return;
    }

    float textW = measureTextWidth(pendingTooltip_, theme_.fontSizeSmall);
    float tipW = textW + 20.0f;
    float tipH = 26.0f;

    // Position to the left of the control panel so it never covers buttons
    float tipX = pendingTooltipRect_.x - tipW - 10.0f;
    if (tipX < 12.0f) {
        tipX = pendingTooltipRect_.x + (pendingTooltipRect_.width - tipW) * 0.5f;
    }
    float tipY = pendingTooltipRect_.y + (pendingTooltipRect_.height - tipH) * 0.5f;
    float maxY = static_cast<float>(GetScreenHeight()) - tipH - 12.0f;
    tipY = std::clamp(tipY, 12.0f, maxY);

    Rectangle tipRect{tipX, tipY, tipW, tipH};
    drawCard(tipRect, theme_.cardBgSolid, withAlpha(theme_.accentPrimary, 0.65f), 0.35f, true);
    drawTextSmooth(pendingTooltip_,
                   {tipRect.x + 10.0f, tipRect.y + (tipH - theme_.fontSizeSmall) * 0.5f},
                   theme_.fontSizeSmall, theme_.textMain);
}
