#include "main_menu.h"
#include "display.h"
#include "utils.h"
#include <globals.h>

#if defined(AETHER_STEALTH_UI)
// Lightweight focus sweep for the 320x172 Aether landscape display.
// Uses immediate TFT primitives only: no sprites, heap allocation, or framebuffer.
static void drawAetherFocusSweep() {
    const int left = tftWidth / 2 - 57;
    const int right = tftWidth / 2 + 57;
    const int top = STATUS_BAR_HEIGHT + 5;
    const int bottom = tftHeight - 32;
    const uint16_t accent = bruceConfig.priColor;
    const uint16_t dim = bruceConfig.secColor;
    const int corner = 9;

    tft.drawFastHLine(left, top, corner, accent);
    tft.drawFastVLine(left, top, corner, accent);
    tft.drawFastHLine(right - corner, top, corner, accent);
    tft.drawFastVLine(right, top, corner, accent);
    tft.drawFastHLine(left, bottom, corner, accent);
    tft.drawFastVLine(left, bottom - corner, corner, accent);
    tft.drawFastHLine(right - corner, bottom, corner, accent);
    tft.drawFastVLine(right, bottom - corner, corner, accent);

    // Static corner brackets are drawn on selection changes.
    (void)dim;
}
#endif

MainMenu::MainMenu() {
    _menuItems = {
        &wifiMenu,
#if defined(BW16_ENABLED)
        &bw16Menu,
#endif
        &bleMenu,
 #if !defined(AETHER_DISABLE_UNUSED_FEATURES)
        &rfMenu,
        &nrf24Menu,
#endif
#if !defined(LITE_VERSION)
        &loraMenu,
#endif
#if !defined(LITE_VERSION) && !defined(AETHER_DISABLE_UNUSED_FEATURES)
        &fmMenu,
#endif
        &irMenu,
#if !defined(LITE_VERSION) && !defined(AETHER_DISABLE_UNUSED_FEATURES)
        &ethernetMenu,
#endif
        &gpsMenu,
 #if !defined(AETHER_DISABLE_UNUSED_FEATURES)
        &rfidMenu,
#endif
        &fileMenu,
#if !defined(LITE_VERSION) && !defined(DISABLE_INTERPRETER)
        &scriptsMenu,
#endif
        &clockMenu,
        &othersMenu,
 #if !defined(LITE_VERSION) && !defined(AETHER_DISABLE_UNUSED_FEATURES)
        &wireToolsMenu,
#endif
        &configMenu,
    };

    _totalItems = _menuItems.size();

#if defined(HAS_TOUCH)
    gridPageTapHandler = [](int x, int y, int currentIndex, int &newIndex) -> bool {
        return mainMenu.handleGridPageTap(x, y, currentIndex, newIndex);
    };
#endif
    gridIconAnimationHandler = [](int index, uint8_t scalePercent) {
        mainMenu.animateGridSelection(index, scalePercent);
    };
}

MainMenu::~MainMenu() {}

void MainMenu::begin(void) {
    returnToMenu = false;
    options = {};

#if defined(AETHER_STEALTH_UI)
    // Aether's landscape UI uses a horizontal carousel with neighbouring modules visible.
    // Keep the grid available on other boards, but use the requested carousel on Aether.
    bool gridStyle = false;
#else
    bool gridStyle = bruceConfig.mainMenuStyle == MAIN_MENU_GRID;
#endif

    // Option::hover is a plain function pointer, so both renderers stay capture-less
    // and the grid one resolves its own position from the item pointer it receives.
    bool (*renderItem)(void *menuItem, bool shouldRender) = [](void *menuItem, bool shouldRender) {
        if (!shouldRender) return false;
        MenuItemInterface *obj = static_cast<MenuItemInterface *>(menuItem);
#if defined(AETHER_STEALTH_UI)
        { // AETHER_STEALTH_UI always uses the horizontal carousel on this board.
            drawMainBorder(false);
            mainMenu.drawCarouselSelection(mainMenu.gridIndexOf(obj));
#if defined(HAS_TOUCH)
            TouchFooter();
#endif
            return true;
        }
#endif
        drawMainBorder(false);
        float scale = float((float)tftWidth / (float)240);
        if (bruceConfigPins.rotation & 0b01) scale = float((float)tftHeight / (float)135);
        obj->draw(scale);
#if defined(AETHER_STEALTH_UI)
        drawAetherFocusSweep();
#endif
#if defined(HAS_TOUCH)
        TouchFooter();
#endif
        return true;
    };

    if (gridStyle) {
        renderItem = [](void *menuItem, bool shouldRender) {
            if (!shouldRender) return false;
            mainMenu.drawGrid(mainMenu.gridIndexOf(static_cast<MenuItemInterface *>(menuItem)));
            return true;
        };
    }

    std::vector<String> l = bruceConfig.disabledMenus;
    for (int i = 0; i < _totalItems; i++) {
        String itemName = _menuItems[i]->getName();
        if (find(l.begin(), l.end(), itemName) == l.end()) { // If menu item is not disabled
            options.push_back(
                {// selected lambda
                 itemName,
                 [this, i]() { _menuItems[i]->optionsMenu(); },
                 false, // selected = false
                 renderItem,
                 _menuItems[i]
                }
            );
        }
    }

    // The grid needs a fresh full repaint every time we come back to the main menu,
    // since loopOptions clears the screen before the first render.
    if (gridStyle) {
        buildGridLayout(options.size());
        _gridScroll = 0;
        _gridLastIndex = -1;
        _gridRedrawAll = true;
        mainMenuGridColumns = _grid.cols;
    } else {
        mainMenuGridColumns = 0;
    }

    _currentIndex = loopOptions(options, MENU_TYPE_MAIN, "Main Menu", _currentIndex);
};

/*********************************************************************
**  Function: drawCarouselSelection
**  Aether horizontal carousel. Adjacent module icons remain visible and
**  slide smoothly into the centre when Prev/Next changes the selection.
**********************************************************************/
void MainMenu::drawCarouselSelection(int index) {
    const int itemCount = static_cast<int>(options.size());
    if (itemCount < 1) return;
    if (index < 0 || index >= itemCount) index = 0;

    static int previousIndex = -1;
    int direction = 0;
    if (previousIndex >= 0 && previousIndex != index) {
        if (index == (previousIndex + 1) % itemCount) direction = 1;
        else if (index == (previousIndex - 1 + itemCount) % itemCount) direction = -1;
    }

    auto drawFrame = [&](int anchorIndex, float shift, int slideDirection) {
        const int contentTop = STATUS_BAR_HEIGHT;
        const int centerX = tftWidth / 2;
        const int centerY = contentTop + 59;
        const int spacing = 104;
        const int cardTop = contentTop + 17;
        const int cardBottom = contentTop + 112;
        const uint16_t accent = bruceConfig.priColor;
        const uint16_t muted = bruceConfig.secColor;

        tft.fillRect(2, contentTop, tftWidth - 4, tftHeight - contentTop - 2, bruceConfig.bgColor);

        // Compact product-style header: clear hierarchy without competing with the status bar.
        tft.setTextSize(FP);
        tft.setTextColor(muted, bruceConfig.bgColor);
        tft.drawString("AETHER  /  CONTROL CENTER", 9, contentTop + 2, 1);
        String counter = String(index + 1) + " / " + String(itemCount);
        tft.drawRightString(counter, tftWidth - 9, contentTop + 2, 1);
        tft.drawFastHLine(8, contentTop + 14, tftWidth - 16, muted);

        // Focus panel gives the active module a deliberate, hardware-console appearance.
        tft.drawRoundRect(centerX - 48, cardTop, 96, cardBottom - cardTop, 8, muted);
        tft.drawRoundRect(centerX - 46, cardTop + 2, 92, cardBottom - cardTop - 4, 6, accent);
        tft.fillRect(centerX - 26, cardBottom - 2, 52, 3, accent);

        for (int offset = -2; offset <= 2; offset++) {
            float slot = static_cast<float>(offset) - slideDirection * shift;
            if (slot < -1.18f || slot > 1.18f) continue;

            int itemIndex = (anchorIndex + offset + itemCount) % itemCount;
            MenuItemInterface *item = static_cast<MenuItemInterface *>(options[itemIndex].hoverPointer);
            if (!item) continue;

            float distance = slot < 0 ? -slot : slot;
            if (distance > 1.0f) distance = 1.0f;
            bool selected = (offset == 0 && shift == 0.0f) ||
                            (slideDirection != 0 && fabsf(slot) < 0.12f);
            int iconBox = 78 - static_cast<int>(34.0f * distance);
            int x = centerX + static_cast<int>(slot * spacing);
            uint16_t iconColor = distance < 0.45f ? accent : muted;

            item->drawIconInBox(x, centerY, iconBox, iconColor, bruceConfig.bgColor);

            String label = options[itemIndex].label;
            const int maxLabelChars = distance < 0.45f ? 16 : 8;
            if (label.length() > maxLabelChars) label = label.substring(0, maxLabelChars);
            tft.setTextSize(FP);
            tft.setTextColor(iconColor, bruceConfig.bgColor);
            tft.drawCentreString(label, x, contentTop + 105, 1);

            if (distance < 0.45f) {
                // Small active-state marker under the selected module.
                tft.fillRoundRect(x - 13, contentTop + 119, 26, 3, 1, accent);
            }
        }

        // Navigation rail and position indicator make the carousel state immediately legible.
        const int railY = tftHeight - 17;
        tft.drawFastHLine(8, railY - 4, tftWidth - 16, muted);
        tft.setTextSize(FP);
        tft.setTextColor(muted, bruceConfig.bgColor);
        tft.drawString("PREV", 10, railY, 1);
        tft.drawRightString("NEXT", tftWidth - 10, railY, 1);

        const int dotsWidth = min(itemCount, 11) * 7;
        const int dotsStart = centerX - dotsWidth / 2;
        for (int dot = 0; dot < min(itemCount, 11); dot++) {
            int representedIndex = itemCount <= 11 ? dot : (index - 5 + dot + itemCount) % itemCount;
            int dotX = dotsStart + dot * 7;
            if (representedIndex == index) tft.fillRoundRect(dotX - 2, railY + 1, 7, 3, 1, accent);
            else tft.drawPixel(dotX + 1, railY + 2, muted);
        }

#if defined(AETHER_STEALTH_UI)
        drawAetherFocusSweep();
#endif
        drawStatusBar();
    };

    if (direction != 0) {
        // Smooth eased slide, with the neighbouring modules moving continuously.
        for (int frame = 1; frame <= 9; frame++) {
            float progress = static_cast<float>(frame) / 9.0f;
            float eased = progress * progress * (3.0f - 2.0f * progress);
            drawFrame(previousIndex, eased, direction);
            delay(14);
        }
    } else {
        drawFrame(index, 0.0f, 0);
    }

    previousIndex = index;
}

/*********************************************************************
**  Function: gridIndexOf
**  Position of a menu item inside the currently built options list.
**  The hover callback is a plain function pointer and cannot capture the
**  index, so it is resolved back from the item pointer it receives.
**********************************************************************/
int MainMenu::gridIndexOf(MenuItemInterface *item) {
    for (size_t i = 0; i < options.size(); i++) {
        if (options[i].hoverPointer == item) return (int)i;
    }
    return 0;
}

/*********************************************************************
**  Function: buildGridLayout
**  Picks the column count that makes cells (and therefore icons) as large as possible for the
**  available area, instead of just cramming in as many columns as fit at the minimum size. Only
**  falls back to the minimum size, with paging, once even one column can't make cells that big.
**********************************************************************/
void MainMenu::buildGridLayout(int itemCount) {
    // Floor so a cell never gets too small to tap/read — this is what triggers paging, not a
    // preferred size. Scaled by FP so it still means something on high-res boards.
    const int MIN_CELL_W = 54 * FP;
    const int MIN_CELL_H = 40 * FP;
    // Right-edge column reserved for the scrollbar and the page-up/page-down tap zone (see
    // MainMenu::handleGridPageTap()) — wide enough to actually tap, not just the 3px bar itself.
    const int PAGE_TAP_W = 4 * BORDER_OFFSET_FROM_SCREEN_EDGE;

    if (itemCount < 1) itemCount = 1;

    int areaX = BORDER_OFFSET_FROM_SCREEN_EDGE + 2;
    int areaY = STATUS_BAR_HEIGHT - 2; // first line free under the status bar separator
    int areaW = tftWidth - 2 * areaX - PAGE_TAP_W;
    int areaH = tftHeight - areaY - areaX;

    // Try every column count down to the MIN_CELL_W floor and keep the one whose resulting cells
    // are largest in their smaller dimension (min(cellW, cellH)) — that's what a lopsided grid
    // wastes: a handful of very wide, short rows or very tall, narrow columns both score low here,
    // while a balanced, roughly-square cell that actually fills the screen scores high.
    int maxCols = max(1, min(itemCount, areaW / MIN_CELL_W));
    int bestCols = 1;
    int bestScore = -1;
    for (int cols = 1; cols <= maxCols; cols++) {
        int rows = (itemCount + cols - 1) / cols;
        int score = min(areaW / cols, areaH / rows);
        if (score > bestScore) {
            bestScore = score;
            bestCols = cols;
        }
    }

    _grid.cols = bestCols;
    _grid.cellW = areaW / _grid.cols;
    _grid.rows = (itemCount + _grid.cols - 1) / _grid.cols;

    // Rows still get capped to what fits at MIN_CELL_H — that's the paging trigger when there
    // are simply too many items for one screen even at the smallest usable size.
    _grid.visibleRows = max(1, areaH / MIN_CELL_H);
    if (_grid.visibleRows > _grid.rows) _grid.visibleRows = _grid.rows;
    _grid.cellH = areaH / _grid.visibleRows; // fills whatever height is actually available

    _grid.labelSize = _grid.cellW >= 8 * LW * FM ? FM : FP;
    // Everything the cell has left once the label and a thin margin are taken out
    _grid.iconBox = _grid.cellH - LH * _grid.labelSize - 6;
    if (_grid.iconBox > _grid.cellW - 4) _grid.iconBox = _grid.cellW - 4; // narrow cells cap it
    if (_grid.iconBox < 12) _grid.iconBox = 12;

    // Center whatever is left over so the grid doesn't hug the border
    _grid.x = areaX + (areaW - _grid.cols * _grid.cellW) / 2;
    _grid.y = areaY + (areaH - _grid.visibleRows * _grid.cellH) / 2;

    _gridItemCount = itemCount;
    _gridRotation = bruceConfigPins.rotation;
}

/*********************************************************************
**  Function: drawGrid
**  Draws the module grid highlighting `index`. Only the two cells that
**  changed are repainted unless the whole view has to come back.
**********************************************************************/
void MainMenu::drawGrid(int index) {
    int itemCount = options.size();
    if (itemCount < 1) return;
    if (index < 0 || index >= itemCount) index = 0;

    if (itemCount != _gridItemCount || _gridRotation != bruceConfigPins.rotation) {
        buildGridLayout(itemCount);
        _gridScroll = 0;
        _gridLastIndex = -1;
        _gridRedrawAll = true;
    }

    // Keep the selected cell inside the visible window
    int scroll = _gridScroll;
    int row = index / _grid.cols;
    if (row < scroll) scroll = row;
    else if (row >= scroll + _grid.visibleRows) scroll = row - _grid.visibleRows + 1;

    bool redrawAll = _gridRedrawAll || scroll != _gridScroll;
    _gridScroll = scroll;

    if (redrawAll) {
        // Cells scrolled out of the visible window won't get a drawGridCell() call below to refresh
        // their tap rect, so clear everyone's first (mirrors drawOptions()'s same stale-rect concern).
        for (auto &opt : options) {
            opt.w = 0;
            opt.h = 0;
        }
        drawMainBorder(false);
        tft.fillRect(
            _grid.x, _grid.y, _grid.cols * _grid.cellW, _grid.visibleRows * _grid.cellH, bruceConfig.bgColor
        );
        int first = _gridScroll * _grid.cols;
        int last = min(itemCount, first + _grid.visibleRows * _grid.cols);
        for (int i = first; i < last; i++) drawGridCell(i, i == index);
        drawGridScrollBar();
#if defined(HAS_TOUCH)
        TouchFooter();
#endif
    } else {
        if (_gridLastIndex >= 0 && _gridLastIndex != index && _gridLastIndex < itemCount)
            drawGridCell(_gridLastIndex, false);
        drawGridCell(index, true);
    }

    _gridLastIndex = index;
    _gridRedrawAll = false;
}

/*********************************************************************
**  Function: animateGridSelection
**  Pulses the selected menu icon without repainting its label or cell.
**********************************************************************/
void MainMenu::animateGridSelection(int index, uint8_t scalePercent) {
    const int itemCount = static_cast<int>(options.size());
    if (index < 0 || index >= itemCount || index / _grid.cols < _gridScroll ||
        index / _grid.cols >= _gridScroll + _grid.visibleRows) return;

    MenuItemInterface *item = static_cast<MenuItemInterface *>(options[index].hoverPointer);
    if (!item) return;

    const int row = index / _grid.cols - _gridScroll;
    const int col = index % _grid.cols;
    const int x = _grid.x + col * _grid.cellW;
    const int y = _grid.y + row * _grid.cellH;
    const int centerX = x + _grid.cellW / 2;
    const int centerY = y + 3 + _grid.iconBox / 2;
    const int clearSize = _grid.iconBox + 4;

    // Clear only the icon viewport; preserve the selected tile and its caption.
    tft.fillRect(
        centerX - clearSize / 2, y + 1, clearSize, clearSize,
        bruceConfig.priColor
    );
    const int safeSize = max(8, _grid.iconBox * static_cast<int>(scalePercent) / 100);
    item->drawIconInBox(centerX, centerY, safeSize, bruceConfig.bgColor, bruceConfig.priColor);
}

/*********************************************************************
**  Function: drawGridCell
**  Paints a single module cell, inverted when it is the selected one
**********************************************************************/
void MainMenu::drawGridCell(int index, bool selected) {
    int row = index / _grid.cols - _gridScroll;
    int col = index % _grid.cols;
    if (row < 0 || row >= _grid.visibleRows) return;

    int x = _grid.x + col * _grid.cellW;
    int y = _grid.y + row * _grid.cellH;

    options[index].x = x;
    options[index].y = y;
    options[index].w = _grid.cellW;
    options[index].h = _grid.cellH;

    uint16_t bgColor = selected ? bruceConfig.priColor : bruceConfig.bgColor;
    uint16_t fgColor = selected ? bruceConfig.bgColor : bruceConfig.priColor;

    tft.fillRect(x, y, _grid.cellW, _grid.cellH, bruceConfig.bgColor);
    if (selected) tft.fillRoundRect(x + 1, y + 1, _grid.cellW - 2, _grid.cellH - 2, 3, bgColor);

    MenuItemInterface *item = static_cast<MenuItemInterface *>(options[index].hoverPointer);
    if (item)
        item->drawIconInBox(x + _grid.cellW / 2, y + 3 + _grid.iconBox / 2, _grid.iconBox, fgColor, bgColor);

    int maxChars = (_grid.cellW - 4) / (LW * _grid.labelSize);
    tft.setTextSize(_grid.labelSize);
    tft.setTextColor(fgColor, bgColor);
    tft.drawCentreString(
        options[index].label.substring(0, maxChars),
        x + _grid.cellW / 2,
        y + _grid.cellH - LH * _grid.labelSize - 3,
        1
    );
}

/*********************************************************************
**  Function: drawGridScrollBar
**  Thin indicator on the right telling there are more rows off screen
**********************************************************************/
void MainMenu::drawGridScrollBar() {
    int barX = tftWidth - BORDER_OFFSET_FROM_SCREEN_EDGE - 4;
    int trackY = _grid.y;
    int trackH = _grid.visibleRows * _grid.cellH;

    tft.fillRect(barX, trackY, 3, trackH, bruceConfig.bgColor);
    if (_grid.rows <= _grid.visibleRows) return;

    int thumbH = max(6, trackH * _grid.visibleRows / _grid.rows);
    int thumbY = trackY + (trackH - thumbH) * _gridScroll / (_grid.rows - _grid.visibleRows);
    tft.fillRect(barX, thumbY, 3, thumbH, bruceConfig.priColor);
}

/*********************************************************************
**  Function: handleGridPageTap
**  Right-edge strip (see PAGE_TAP_W in buildGridLayout): tapping the top half jumps a full page
**  up, the bottom half a full page down. Needed because a tap can only select a cell that's
**  already on screen, unlike Prev/Next which auto-scroll into view one cell at a time.
**********************************************************************/
bool MainMenu::handleGridPageTap(int x, int y, int currentIndex, int &newIndex) {
    if (_grid.rows <= _grid.visibleRows) return false; // everything already fits on one page

    int zoneX = _grid.x + _grid.cols * _grid.cellW;
    int zoneY = _grid.y;
    int zoneW = tftWidth - BORDER_OFFSET_FROM_SCREEN_EDGE - zoneX;
    int zoneH = _grid.visibleRows * _grid.cellH;
    if (x < zoneX || x >= zoneX + zoneW || y < zoneY || y >= zoneY + zoneH) return false;

    int maxScroll = _grid.rows - _grid.visibleRows;
    int targetScroll = (y < zoneY + zoneH / 2) ? max(0, _gridScroll - _grid.visibleRows)
                                               : min(maxScroll, _gridScroll + _grid.visibleRows);

    // Keep the same column, jump to the first row of the new page.
    int col = currentIndex % _grid.cols;
    int itemCount = static_cast<int>(options.size());
    newIndex = min(targetScroll * _grid.cols + col, itemCount - 1);
    return true;
}

/*********************************************************************
**  Function: hideAppsMenu
**  Menu to Hide or show menus
**********************************************************************/

void MainMenu::hideAppsMenu() {
    auto items = this->getItems();
    int index = 0;
RESTART: // using gotos to avoid stackoverflow after many choices
    options.clear();
    for (auto item : items) {
        String label = item->getName();
        std::vector<String> l = bruceConfig.disabledMenus;
        bool enabled = find(l.begin(), l.end(), label) == l.end();
        options.push_back(
            {label,
             [this, label, enabled]() {
                 if (enabled) bruceConfig.addDisabledMenu(label);
                 else bruceConfig.removeDisabledMenu(label);
             },
             enabled}
        );
    }
    options.push_back({"Show All", [=]() { bruceConfig.disabledMenus.clear(); }, true});
    addOptionToMainMenu();
    index = loopOptions(options, index);
    bruceConfig.saveFile();
    if (!returnToMenu) goto RESTART;
}
