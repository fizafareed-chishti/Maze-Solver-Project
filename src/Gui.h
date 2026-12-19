#ifndef GUI_H
#define GUI_H

#include "Algorithms.h"
#include "Maze.h"
#include "Theme.h"
#include "raylib.h"

#include <string>
#include <unordered_map>
#include <vector>

// Mouse drawing tool selected by the user.
enum class EditTool {
    Wall,
    Weighted,
    Start,
    End
};

// Simple vector icon drawn with raylib shapes inside buttons and stat cards.
enum class IconType {
    None,
    Play,
    Reset,
    Skip,
    Plus,
    Minus,
    Wall,
    Wave,
    StartMarker,
    EndFlag,
    Shuffle,
    Maze,
    Trash,
    Folder,
    Save,
    Table,
    Check,
    Cross,
    ChevronLeft,
    ChevronRight
};

// Non-blocking toast notification that slides in and fades out.
struct ToastMessage {
    std::string text;
    Color accent;
    float age = 0.0f;
    float duration = 3.2f;
};

// Stores one row of data inside the Compare All modal table.
struct CompareRow {
    AlgorithmType type;
    std::string name;
    Result result;
};

// Owns all UI state, fonts, animation timers, and rendering logic.
// Keeps every raylib call out of the DSA and algorithm files.
class GuiApp {
public:
    GuiApp();
    ~GuiApp();

    // Opens the window, loads the font, and runs the 60 FPS main loop.
    void run();

private:
    // Core data
    Theme theme_;
    Maze maze_;
    Font font_{};
    bool customFontLoaded_ = false;
    bool usingFallbackFont_ = false;
    std::string execDir_;

    // Window & input state
    EditTool activeTool_ = EditTool::Wall;
    AlgorithmType lastAlgorithm_ = AlgorithmType::AStar;
    bool hasRunAlgorithm_ = false;
    Result currentResult_{};

    // Sliders
    float speedValue_ = 0.55f;       // 0.0 (slow) to 1.0 (instant-fast)
    float densityValue_ = 0.28f;     // 0.10 to 0.55 wall density

    // Animation state (per-frame, never blocks the window)
    bool animatingVisited_ = false;
    bool animatingPath_ = false;
    bool animationComplete_ = false;
    std::size_t visitedShownCount_ = 0;
    std::size_t pathShownCount_ = 0;
    float visitedAccumulator_ = 0.0f;
    float pathAccumulator_ = 0.0f;
    float pulseTime_ = 0.0f;

    // Per-cell animation timers (flat vectors indexed by row * cols + col)
    std::vector<float> visitedAnimProgress_;  // 0..1 pop-in & color fade
    std::vector<bool> visitedActive_;
    std::vector<float> pathAnimProgress_;     // 0..1 path glow reveal
    std::vector<bool> pathActive_;
    std::vector<float> editPopProgress_;      // 0..1 wall/weighted pop-in

    // Smooth button hover lerp state keyed by button ID
    std::unordered_map<std::string, float> hoverAmounts_;
    std::unordered_map<std::string, float> sliderHoverAmounts_;
    std::string activeSliderId_;

    // Tooltip & toasts
    std::string pendingTooltip_;
    Rectangle pendingTooltipRect_{0, 0, 0, 0};
    std::vector<ToastMessage> toasts_;

    // Compare All modal state
    bool showCompareModal_ = false;
    std::vector<CompareRow> compareRows_;

    // File selection list for easy loading/saving inside the GUI
    std::vector<std::string> sampleFiles_;
    int selectedFileIndex_ = 0;

    // Mouse painting guard (so dragging doesn't spam toasts)
    bool toastShownDuringDrag_ = false;

    // Lifecycle helpers
    void initFonts();
    void resetAnimationArrays();
    void clearVisualization();
    void startAlgorithm(AlgorithmType type);
    void runCompareAll();
    void skipAnimation();
    void changeGridSize(int deltaRows, int deltaCols);
    void loadSelectedMaze();
    void saveCurrentMaze();
    std::string resolveAssetPath(const std::string& relativePath) const;

    // Per-frame update
    void update(float dt);
    void handleGridInput(const Rectangle& gridRect, float cellSize, float gap);
    void updateAnimations(float dt);

    // Drawing helpers (documented in simple words inside Gui.cpp)
    void drawFrame();
    void drawHeader(float width);
    void drawGridCard(const Rectangle& cardRect);
    void drawControlPanel(const Rectangle& panelRect);
    void drawStatsBar(float y, float width);
    void drawLegend(float x, float y, float width);
    void drawCompareModal();
    void drawToasts();
    void drawTooltip();

    // Reusable UI primitives
    void drawCard(Rectangle rect, Color bg, Color border, float roundness, bool withShadow = true) const;
    void drawTextSmooth(const std::string& text, Vector2 pos, int fontSize, Color color) const;
    float measureTextWidth(const std::string& text, int fontSize) const;
    void drawIcon(IconType icon, Vector2 center, float size, Color color) const;
    void drawCrownIcon(Vector2 center, float size, Color color) const;
    bool drawButton(const std::string& id,
                    Rectangle rect,
                    const std::string& label,
                    IconType icon,
                    Color accentColor,
                    bool isSelected,
                    const std::string& tooltip,
                    bool emphasizeAccent = false);
    bool drawSlider(const std::string& id,
                    Rectangle rect,
                    const std::string& label,
                    float* value,
                    float minVal,
                    float maxVal,
                    const std::string& valueText,
                    Color accentColor,
                    const std::string& tooltip);

    // Toast helper
    void pushToast(const std::string& message, Color accent, float duration = 3.2f);
};

#endif // GUI_H
