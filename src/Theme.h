#ifndef THEME_H
#define THEME_H

#include "raylib.h"

// Single source of truth for all colors, spacing, typography sizes, and rounding.
// To customize the look of the entire app, simply edit the values inside makeDefaultTheme().
struct Theme {
    // Background vertical gradient
    Color bgTop;          // Deep navy (#0F172A)
    Color bgBottom;       // Deep indigo-navy (#1E1B4B)

    // Cards / panels
    Color cardBg;         // Slightly lighter navy (#1E293B) with subtle translucency
    Color cardBgSolid;    // Solid card surface for modal/tooltips
    Color cardBorder;     // Thin subtle slate border
    Color cardShadow;     // Soft drop shadow behind cards
    Color divider;        // Subtle horizontal rule inside panels
    Color rowAlt;         // Alternating row shading in Compare modal

    // Accents
    Color accentPrimary;   // Indigo/violet (#6366F1)
    Color accentSecondary; // Cyan (#22D3EE)

    // Algorithm button accent colors
    Color algoBFS;         // Cyan (#22D3EE)
    Color algoDFS;         // Amber (#F59E0B)
    Color algoDijkstra;    // Violet (#A855F7)
    Color algoAStar;       // Emerald (#34D399)

    // Text colors
    Color textMain;        // Soft white (#E2E8F0)
    Color textMuted;       // Muted gray-blue (#94A3B8)
    Color textDark;        // Dark navy text for bright chips/buttons

    // Status colors
    Color success;         // Emerald green (#34D399)
    Color successSoft;     // Translucent emerald highlight for best values
    Color danger;          // Rose red (#F43F5E)
    Color warning;         // Amber (#FBBF24)

    // Maze cell colors (soft, harmonious palette)
    Color cellOpen;        // Dark slate (#273449)
    Color cellWall;        // Light slate (#E2E8F0)
    Color cellStart;       // Amber (#FBBF24)
    Color cellEnd;         // Rose red (#F43F5E)
    Color cellWeighted;    // Purple (#A855F7)
    Color cellVisitedHot;  // Bright cyan flash when cell pops in (#22D3EE)
    Color cellVisited;     // Sky blue settled color (#38BDF8)
    Color cellPath;        // Emerald green final path (#34D399)
    Color cellPathGlow;    // Soft translucent emerald glow around path
    Color cellHover;       // Subtle bright outline on hovered grid cell

    // Interactive widget surfaces
    Color buttonBg;        // Default resting button surface
    Color buttonHover;     // Lightened surface on hover
    Color sliderTrack;     // Unfilled slider track
    Color modalOverlay;    // Dimmed full-screen backdrop for modal

    // Layout metrics based on an 8 px spacing unit
    float unit;            // 8.0f base unit
    float cardRadius;      // Roundedness for cards (0.04..0.12)
    float buttonRadius;    // Roundedness for buttons
    float cellRadius;      // Roundedness for grid cells
    float borderWidth;     // Subtle border thickness

    // Exactly 3 font sizes across the entire app
    int fontSizeTitle;     // Header title & big stat numbers
    int fontSizeLabel;     // Buttons, headings, table values
    int fontSizeSmall;     // Captions, tooltips, legend, badges
};

// Creates and returns the default dark glassy theme.
inline Theme makeDefaultTheme() {
    Theme t{};

    // Background gradient (#0F172A -> #1E1B4B)
    t.bgTop           = Color{15, 23, 42, 255};
    t.bgBottom        = Color{30, 27, 75, 255};

    // Cards & panels (#1E293B glassy surface)
    t.cardBg          = Color{30, 41, 59, 232};
    t.cardBgSolid     = Color{26, 36, 54, 252};
    t.cardBorder      = Color{148, 163, 184, 48};
    t.cardShadow      = Color{2, 6, 23, 130};
    t.divider         = Color{148, 163, 184, 34};
    t.rowAlt          = Color{51, 65, 85, 95};

    // Brand & algorithm accents
    t.accentPrimary   = Color{99, 102, 241, 255};
    t.accentSecondary = Color{34, 211, 238, 255};

    t.algoBFS         = Color{34, 211, 238, 255};
    t.algoDFS         = Color{245, 158, 11, 255};
    t.algoDijkstra    = Color{168, 85, 247, 255};
    t.algoAStar       = Color{52, 211, 153, 255};

    // Text
    t.textMain        = Color{226, 232, 240, 255};
    t.textMuted       = Color{148, 163, 184, 255};
    t.textDark        = Color{15, 23, 42, 255};

    // Status
    t.success         = Color{52, 211, 153, 255};
    t.successSoft     = Color{52, 211, 153, 48};
    t.danger          = Color{244, 63, 94, 255};
    t.warning         = Color{251, 191, 36, 255};

    // Grid cell colors
    t.cellOpen        = Color{39, 52, 73, 255};
    t.cellWall        = Color{226, 232, 240, 255};
    t.cellStart       = Color{251, 191, 36, 255};
    t.cellEnd         = Color{244, 63, 94, 255};
    t.cellWeighted    = Color{168, 85, 247, 255};
    t.cellVisitedHot  = Color{34, 211, 238, 255};
    t.cellVisited     = Color{56, 189, 248, 255};
    t.cellPath        = Color{52, 211, 153, 255};
    t.cellPathGlow    = Color{52, 211, 153, 110};
    t.cellHover       = Color{226, 232, 240, 120};

    // Controls
    t.buttonBg        = Color{51, 65, 85, 190};
    t.buttonHover     = Color{71, 85, 105, 230};
    t.sliderTrack     = Color{51, 65, 85, 235};
    t.modalOverlay    = Color{2, 6, 23, 185};

    // 8 px layout metrics
    t.unit            = 8.0f;
    t.cardRadius      = 0.06f;
    t.buttonRadius    = 0.28f;
    t.cellRadius      = 0.24f;
    t.borderWidth     = 1.0f;

    // 3 font sizes only
    t.fontSizeTitle   = 26;
    t.fontSizeLabel   = 15;
    t.fontSizeSmall   = 12;

    return t;
}

#endif // THEME_H
