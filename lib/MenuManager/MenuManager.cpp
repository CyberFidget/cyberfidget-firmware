// SPDX-License-Identifier: GPL-3.0-or-later WITH Cyberfidget-HAL-exception
// Copyright (c) 2023-2026 Dismo Industries LLC

#include "MenuManager.h"
#include "HAL.h"         // So we can reach buttonManager, display, etc.
#include "AppManager.h"   // So we can set appActive, appPreviously, etc.
#include "globals.h"      // If you have global for 'millis_NOW', etc.
#include "AppDefs.h"      // For AppIndex enum
#include "WasmFsApp.h"    // stage a website-sent wasm app before launch
#include "DataScreensaver.h"  // stage a data screensaver before launch
#include "StatusView.h"   // status bar across the top, Status item badge
#include "CategoryPath.h" // splitCategoryPath (no <sstream>)
#include "LoadoutStore.h"  // manifest lock for the in-place rebuild
#include "MenuIdentity.h"  // same item across a rebuild

#include <algorithm>  // for std::min/max if needed
#include <string>

// Aliases to hardware
static auto &display       = HAL::displayProxy();
static auto &buttonManager = HAL::buttonManager();

// Screen dimension (SSD1306 128×64 example)
static const int SCREEN_WIDTH  = 128; 
static const int SCREEN_HEIGHT = 64;

// The status bar (StatusView) owns the top rows of every menu screen; the
// list lives in the area below it. Before the bar: 16 px rows from y=0,
// text at row+2, 4 visible. Now: 13 px rows (ArialMT_Plain_10's own line
// height; capitals on rows 3..9, descenders on 10..11, highlight border on
// 0 and 12) from y=12, text at row+0, still 4 visible (12 + 4*13 = 64).
static const int MENU_TOP         = StatusView::kBarHeight;
static const int MENU_AREA_HEIGHT = SCREEN_HEIGHT - MENU_TOP;

// Row spacing for text in the menu:
static const int MENU_ITEM_HEIGHT = 13;
static const int MENU_ITEM_Y_OFFSET = 0;

// We’ll offset the highlight bar a bit from the left edge:
static const int HIGHLIGHT_X_OFFSET = 4;
static const int HIGHLIGHT_Y_OFFSET = 4;
static const int HIGHLIGHT_WIDTH    = SCREEN_WIDTH - (HIGHLIGHT_X_OFFSET * 2); // just wide enough to look nice

// SCROLLING FIELDS
static int scrollOffset = 0;   // how many pixels the entire list is shifted up
static const int VISIBLE_COUNT = 4; // how many items can fit on screen at once

// The transition duration in ms (tweak as you wish)
static int crossSlideDuration = 400;


// Helper to parse path like "Tools/WiFi" => ["Tools","WiFi"]
std::vector<std::string> MenuManager::parseCategoryPath(const std::string &path)
{
    return splitCategoryPath(path);
}

/**
 * @brief Locates or creates a subcategory with name catName 
 * in currentLevel, returning a reference to that subcategory's children vector.
 */
std::vector<MenuItem>& MenuManager::findOrCreateCategory(std::vector<MenuItem> &currentLevel,
                                                         const std::string &catName)
{
    // see if catName already exists
    for (auto &mi : currentLevel) {
        if (mi.isCategory && mi.label == catName) {
            return mi.children; 
        }
    }
    // not found => create new category
    // must pass 3 args to constructor
    MenuItem newCat(catName, true, APP_COUNT); 
    // or APP_MENU or a "dummy" index for categories
    currentLevel.push_back(newCat);

    return currentLevel.back().children;
}

// This method is called from buildNestedMenu() to add a single app’s entry
static void addAppToMenu(const char* label, const char* path, int appIndex)
{
    MenuManager::instance().registerApp(path, label, (AppIndex)appIndex);
}


// Forward-declare a private helper (or just put it static inside .cpp):
static void drawHighlightShape(int x, int y, 
                               int w, int h,
                               HighlightShape shape)
{
    switch(shape)
    {
        case HIGHLIGHT_RECTANGLE:
        default:
        {
            // Standard rectangle
            display.drawRect(x, y, w, h);
            break;
        }

        case HIGHLIGHT_PARALLELOGRAM:
        {
            // Example: shift the top edge and bottom edge horizontally to create a parallelogram
            // Let's define a small horizontal offset:
            int offset = 8; // tweak as needed

            // We'll draw it using four drawLine calls:
            // top edge line (slanted):
            display.drawLine(x + offset,     y, x + w,          y);
            // right edge line (vertical):
            display.drawLine(x + w,          y, x + w - offset, y + h);
            // bottom edge line (slanted):
            display.drawLine(x + w - offset, y + h, x, y + h);
            // left edge line (vertical):
            display.drawLine(x, y + h, x + offset, y);
            break;
        }

        case HIGHLIGHT_SLANTED_CORNERS:
        {
            int corner = 4; // How many pixels to clip into the corner
        
            // We'll define rightX = x + w - 1, bottomY = y + h - 1
            // drawLine differs from drawRect by 1 pixel, must compensate to prevent overscan
            int rightX  = x + w - 1; 
            int bottomY = y + h - 1;
        
            // top-left diagonal
            display.drawLine(x,          y + corner, 
                             x + corner, y);
        
            // top edge
            display.drawLine(x + corner, y, 
                             rightX,     y);
        
            // right edge
            display.drawLine(rightX,     y, 
                             rightX,     bottomY - corner);
        
            // bottom-right diagonal
            display.drawLine(rightX,          bottomY - corner,
                             rightX - corner, bottomY);
        
            // bottom edge
            display.drawLine(rightX - corner, bottomY,
                             x,               bottomY);
        
            // left edge
            display.drawLine(x, bottomY, 
                             x, y + corner);
        
            break;
        }
    }
}

// A helper that draws a given menu list at a horizontal offset “menuX”
void drawOneMenu(std::vector<MenuItem>* items,
                 int menuX,
                 UIElement &highlight,
                 HighlightShape shape,
                 int currentIndex,
                 int scrollOffset)
{
    if (!items) return;

    const bool badge = StatusService::instance().badge();
    // Dev mode listening: Bluetooth apps carry a small Bluetooth mark (they
    // ask to restart first). No strikethrough: that reads as broken.
    const bool btMark = StatusService::instance().bluetoothNeedsRestart();

    // Draw each item with horizontal offset. yPos is list-relative; the
    // list area starts below the status bar (MENU_TOP). Rows scrolling up
    // past it are painted over when the bar draws.
    for (int i = 0; i < (int)items->size(); i++)
    {
        int yPos = (i * MENU_ITEM_HEIGHT) - scrollOffset;
        if (yPos >= -MENU_ITEM_HEIGHT && yPos < MENU_AREA_HEIGHT)
        {
            int drawX = 10 + menuX;
            int drawY = MENU_TOP + yPos + MENU_ITEM_Y_OFFSET;
            const MenuItem &mi = (*items)[i];

            display.setTextAlignment(TEXT_ALIGN_LEFT);
            display.setFont(ArialMT_Plain_10);
            display.drawString(drawX, drawY, mi.label.c_str());

            // The Status item carries a dot while something needs attention.
            if (badge && !mi.isCategory && mi.appIndex == APP_STATUS) {
                const int w = display.getStringWidth(mi.label.c_str(),
                                                     (uint16_t)mi.label.size());
                display.fillCircle(drawX + w + 5, drawY + 6, 2);
            }
            if (btMark && !mi.isCategory && mi.appIndex == APP_MUSIC_PLAYER) {
                static const char *const kRune[] = {
                    "..#..", "..##.", "#.#.#", ".###.", "#.#.#", "..##.", "..#.."};
                const int w = display.getStringWidth(mi.label.c_str(),
                                                     (uint16_t)mi.label.size());
                for (int r = 0; r < 7; r++)
                    for (int c = 0; c < 5; c++)
                        if (kRune[r][c] == '#') display.setPixel(drawX + w + 4 + c, drawY + 3 + r);
            }
        }
    }

    // Also draw highlight
    int hlX = highlight.getX() + menuX;
    int hlY = highlight.getY() + MENU_TOP;
    drawHighlightShape(hlX, 
                       hlY,
                       highlight.getWidth(),
                       highlight.getHeight(),
                       shape);
}

//-------------------------------------------------------------------
// Singleton
MenuManager &MenuManager::instance()
{
    static MenuManager single;
    return single;
}

//-------------------------------------------------------------------
// Singleton constructor: build root items, set up highlight element, etc.
MenuManager::MenuManager()
{
    ESP_LOGI(TAG_MAIN, "MenuManager constructor start");
    // Our "current" location is the root and index=0
    scrollOffset = 0; // top
    currentItemList = &rootMenuItems;
    currentIndex    = 0;

    // Prepare highlight UIElement for row #0
    highlightElement.setX(HIGHLIGHT_X_OFFSET);
    highlightElement.setY(0); // We'll set correct row in begin()
    highlightElement.setWidth(HIGHLIGHT_WIDTH);
    highlightElement.setHeight(MENU_ITEM_HEIGHT);

    // Set the highlight shape
    highlightShape = HIGHLIGHT_SLANTED_CORNERS;

    // Clear itemYPositions (we fill them in drawMenu())
    itemYPositions.clear();
    ESP_LOGI(TAG_MAIN, "MenuManager constructor end");
}

void MenuManager::begin()
{
    // If we've already built the menu, do NOT rebuild - UNLESS the manifest
    // changed under us (a loadout sync / lapply). A website-sent wasm app
    // must appear on the menu the next time the user opens it, not only after
    // a reboot. The dirty flag is set by applyLoadoutOps; consuming it here
    // (menu-entry, never mid-app) keeps the rebuild off the hot path and away
    // from live navigation state.
    if (!rootMenuItems.empty() && !manifestDirty) {
        ESP_LOGI(TAG_MAIN, "Menu already built; not rebuilding");
        registerMenuCallbacks();
        menuActive = true;
        if (restorePending) applyRestore();
        return;
    }
    manifestDirty = false;

    // // Register the menu callbacks:
    registerMenuCallbacks();

    // The rebuild replaces every list, so nothing may keep pointing into the
    // old ones. When the user is inside a category (an app opened from it is
    // closing), remember the category and the highlighted item and reopen
    // them from the new lists, so Back still leads to the root.
    if (!restorePending && !navigationStack.empty() &&
        crossSlideState == CROSS_SLIDE_NONE && currentItemList &&
        currentIndex >= 0 && currentIndex < (int)currentItemList->size()) {
        const MenuItem& shown = (*currentItemList)[currentIndex];
        restoreCategory = currentCategory();
        restoreBlobId   = shown.blobId;
        restoreApp      = shown.blobPath.empty() ? shown.appIndex : APP_COUNT;
        restorePending  = true;
    }

    // A reorder in progress belongs to the old lists: end it without
    // putting its snapshot back.
    if (moveMode) {
        moveMode = false;
        highlightShape = savedHighlightShape;
    }
    moveSnapshot.clear();

    // A scroll or highlight animation still running would write its old
    // target over the positions set below.
    auto scrollTween = tweensInt.find(&scrollOffset);
    if (scrollTween != tweensInt.end()) {
        delete scrollTween->second;
        tweensInt.erase(scrollTween);
    }
    finalizeHighlightAnimation(&highlightElement);

    // // Clear any existing root items if you want a fresh build
    rootMenuItems.clear();
    navigationStack.clear();
    currentItemList = &rootMenuItems;
    oldItemList = nullptr;
    newItemList = nullptr;
    crossSlideState = CROSS_SLIDE_NONE;
    currentIndex = 0;
    scrollOffset = 0;
    highlightElement.setY(0);

    // parse each line's path, build the categories
    ESP_LOGI(TAG_MAIN, "MenuManager.cpp - Pre buildNestedMenu");
    buildNestedMenu(); 
    ESP_LOGI(TAG_MAIN, "MenuManager.cpp - Post buildNestedMenu");
    if (restorePending) applyRestore();
    // buildNestedMenu calls something like:
    // for i in [0..APP_COUNT-1]:
    //    addAppToMenu(appDefs[i].name, appDefs[i].categoryPath, i);

    menuActive = true;
}

void MenuManager::end()
{
    menuActive = false;
    unregisterMenuCallbacks();
}


// Called by the main loop to let the menu update animations, etc.
void MenuManager::update()
{
    if (!menuActive) return; // If an app is running, do nothing

    // A manifest change while the menu is showing (an app delivered by a
    // check-in) is picked up here once the menu is idle at the root: no
    // submenu, no slide, no reorder. (An open prompt pauses this update.)
    if (manifestDirty && navigationStack.empty() &&
        crossSlideState == CROSS_SLIDE_NONE && !moveMode) {
        rebuildInPlace();
    }

    // Update (animate) highlight, etc.
    tweenAll();        // from your UITween.cpp
    updateTmp();         // if needed from your code
    handleCrossSlide();  // Process the cross slide transition if needed
    drawMenu();          // Redraw the menu each frame (or only if something changed).
}

// Rebuilds the root list from the manifest while it is on screen, keeping
// the highlight on the same item (MenuIdentity.h: app index or manifest id,
// label only for categories) when it still exists. Only called at the root,
// so no saved navigation state points into the old lists.
void MenuManager::rebuildInPlace()
{
    const bool keep = currentIndex >= 0 && currentIndex < (int)rootMenuItems.size();
    const MenuItem kept = keep ? rootMenuItems[currentIndex] : MenuItem("", true, APP_COUNT);
    {
        // The network worker writes the manifest under the same lock.
        LoadoutStore::Guard manifestGuard;
        manifestDirty = false;
        rootMenuItems.clear();
        buildNestedMenu();
    }
    currentItemList = &rootMenuItems;
    const int found = keep ? findSameMenuItem(rootMenuItems, kept) : -1;
    currentIndex = found >= 0 ? found : 0;

    // Snap the scroll and highlight to the (possibly moved) item.
    auto scrollTween = tweensInt.find(&scrollOffset);
    if (scrollTween != tweensInt.end()) {
        delete scrollTween->second;
        tweensInt.erase(scrollTween);
    }
    finalizeHighlightAnimation(&highlightElement);
    const int itemTop = currentIndex * MENU_ITEM_HEIGHT;
    const int bottomY = MENU_AREA_HEIGHT - MENU_ITEM_HEIGHT;
    if (itemTop < scrollOffset) scrollOffset = itemTop;
    else if (itemTop - scrollOffset > bottomY) scrollOffset = itemTop - bottomY;
    highlightElement.setY(itemTop - scrollOffset);
    ESP_LOGI(TAG_MAIN, "Menu rebuilt in place (%d root items)", (int)rootMenuItems.size());
}

std::string MenuManager::currentCategory() const
{
    if (restorePending) return restoreCategory;
    if (navigationStack.empty()) return std::string();
    const MenuNavState &top = navigationStack.front();
    if (!top.itemList || top.index < 0 || top.index >= (int)top.itemList->size())
        return std::string();
    return (*top.itemList)[top.index].label;
}

void MenuManager::restoreAfterRestart(const std::string &category, const std::string &blobId)
{
    restoreCategory = category;
    restoreBlobId = blobId;
    restoreApp = APP_COUNT;
    restorePending = true;
}

void MenuManager::restoreAfterSleep(const char* category, AppIndex app)
{
    restoreCategory = category;
    restoreBlobId.clear();
    restoreApp = app;
    restorePending = true;
}

// Opens the saved category (one level: manifest categories are flat) and
// selects the saved app; anything no longer there falls back to the top.
void MenuManager::applyRestore()
{
    restorePending = false;
    navigationStack.clear();
    currentItemList = &rootMenuItems;
    currentIndex = 0;
    scrollOffset = 0;
    const int bottomY = MENU_AREA_HEIGHT - MENU_ITEM_HEIGHT;
    auto scrollFor = [bottomY](int index) {
        const int top = index * MENU_ITEM_HEIGHT;
        return top > bottomY ? top - bottomY : 0;
    };
    if (!restoreCategory.empty()) {
        for (int i = 0; i < (int)rootMenuItems.size(); i++) {
            if (rootMenuItems[i].isCategory && rootMenuItems[i].label == restoreCategory) {
                MenuNavState s;
                s.itemList = &rootMenuItems;
                s.index = i;
                s.savedScrollOffset = scrollFor(i);
                navigationStack.push_back(s);
                currentItemList = &rootMenuItems[i].children;
                break;
            }
        }
    }
    for (int i = 0; i < (int)currentItemList->size(); i++) {
        const MenuItem& item = (*currentItemList)[i];
        const bool match = restoreApp != APP_COUNT
            ? item.blobPath.empty() && item.appIndex == restoreApp
            : !restoreBlobId.empty() && item.blobId == restoreBlobId;
        if (!item.isCategory && match) {
            currentIndex = i;
            break;
        }
    }
    scrollOffset = scrollFor(currentIndex);
    highlightElement.setY(currentIndex * MENU_ITEM_HEIGHT - scrollOffset);
    ESP_LOGI(TAG_MAIN, "Menu restored to %s / %d", restoreCategory.c_str(), currentIndex);
}

// Called by an app to hand control back to the menu
void MenuManager::returnToMenu()
{
    AppManager::instance().switchToApp(APP_MENU);
}

// This is the function that actually registers an app in the data structure
// by parsing the path. e.g. "Tools/WiFi" => sub-cat "Tools", sub-cat "WiFi", then leaf.
void MenuManager::registerApp(const std::string &path,
                                const std::string &label,
                                AppIndex index)
{
    // If this is the menu app, skip adding a leaf item
    if (index == APP_MENU) return;

    // parse path, create subcategories
    auto categories = parseCategoryPath(path);
    // start at root
    std::vector<MenuItem> *level = &rootMenuItems;

    for (auto &catName : categories) {
        level = &findOrCreateCategory(*level, catName);
    }

    // now add a leaf item
    // we must pass 3 arguments: (label, isCategory=false, index)
    MenuItem leaf(label, false, index);
    level->push_back(leaf);
}

void MenuManager::registerBlobApp(const std::string &path,
                                    const std::string &label,
                                    const std::string &blobPath,
                                    int blobAbi,
                                    const std::string &blobId,
                                    AppIndex host)
{
    auto categories = parseCategoryPath(path);
    std::vector<MenuItem> *level = &rootMenuItems;
    for (auto &catName : categories) {
        level = &findOrCreateCategory(*level, catName);
    }
    // Leaf points at the shared host slot (WASM_HOST, or the data-screensaver
    // player); blobPath/blobLabel carry what the launch needs to stage
    // before switching to it.
    MenuItem leaf(label, false, host);
    leaf.blobPath  = blobPath;
    leaf.blobLabel = label;
    leaf.blobAbi   = blobAbi;
    leaf.blobId    = blobId;
    level->push_back(leaf);
}

// Private method: move highlight up
void MenuManager::moveHighlightUp()
{
    if (!currentItemList || currentItemList->empty()) return;

    if (currentIndex > 0)
    {
        currentIndex--;
    }
    else
    {
        currentIndex = (int)currentItemList->size() - 1;
    }
    updateScrollForCurrentIndex();
}

// Private method: move highlight down
void MenuManager::moveHighlightDown()
{
    if (!currentItemList || currentItemList->empty()) return;

    if (currentIndex < (int)currentItemList->size() - 1)
    {
        currentIndex++;
    }
    else
    {
        currentIndex = 0;
    }
    updateScrollForCurrentIndex();
}

/**
 * @brief This function checks whether the highlight has moved beyond
 *        the top or bottom of the visible region, and if so, it animates
 *        the entire list via scrollOffset. Otherwise, it just animates
 *        the highlight if the item is still on screen.
 */
void MenuManager::updateScrollForCurrentIndex()
{
    // Pixel top of the current item within the list
    int itemTop = currentIndex * MENU_ITEM_HEIGHT;

    // List-area-relative top of the bottom row (the area sits below the bar)
    int bottomY = MENU_AREA_HEIGHT - MENU_ITEM_HEIGHT;

    // Adjust the desired scrollOffset based on the current item's top
    int newScroll = scrollOffset;
    if (itemTop < scrollOffset)
    {
        newScroll = itemTop;
    }
    else if (bottomY < itemTop - scrollOffset)
    {
        newScroll = itemTop - bottomY;
    }

    // kill any old scroll animation
    auto it = tweensInt.find(&scrollOffset);
    if (it != tweensInt.end()) {
        it->second->updateToCurrentValue();
        delete it->second;
        tweensInt.erase(it);
    }

    if (newScroll != scrollOffset)
    {
        insertTween(new UITween(&scrollOffset, INDENT, newScroll, 250));
    }

    // Update the highlight position if needed based on the new scrollOffset
    animateHighlight(itemTop - newScroll);
}

void MenuManager::animateHighlight(int targetY)
{
    // Snap any in-flight highlight animation at its current position
    finalizeHighlightAnimation(&highlightElement);

    // Animate to the target Y position
    insertTween(
        new UITween(
            &highlightElement,
            INDENT,
            highlightElement.getX(),
            targetY,
            highlightElement.getWidth(),
            highlightElement.getHeight(),
            250
        )
    );
}


void finalizeHighlightAnimation(UIElement* e)
{
    // Look up the UIElement in the map of active animations:
    auto it = tweensUI.find(e);
    if (it != tweensUI.end())
    {
        UITween* oldAni = it->second;

        // Force it to update once to its "current" position:
        oldAni->updateToCurrentValue();

        // We then remove this animation from the map so it doesn’t keep running:
        delete oldAni;
        tweensUI.erase(it);
    }
}

// ========== MOVE (REORDER) MODE ==========

void MenuManager::enterMoveMode()
{
    if (moveMode) return;
    if (crossSlideState != CROSS_SLIDE_NONE) return; // not mid-transition
    if (!currentItemList || currentItemList->empty()) return;
    if ((*currentItemList)[currentIndex].isCategory) return; // leaves only

    moveMode = true;
    // The Held press still gets a Released when the finger lifts — don't
    // let it fall through to selectCurrentItem()/commitMove().
    swallowNextSelectRelease = true;
    moveSnapshot = *currentItemList; // restore point for cancel
    savedHighlightShape = highlightShape;
    highlightShape = HIGHLIGHT_PARALLELOGRAM; // visual cue: item picked up
    ESP_LOGI(TAG_MAIN, "Move mode: picked up item %d", currentIndex);
}

void MenuManager::moveItemUp()
{
    if (currentIndex <= 0) return;
    std::swap((*currentItemList)[currentIndex], (*currentItemList)[currentIndex - 1]);
    moveHighlightUp(); // highlight follows the moved item
}

void MenuManager::moveItemDown()
{
    if (currentIndex >= (int)currentItemList->size() - 1) return;
    std::swap((*currentItemList)[currentIndex], (*currentItemList)[currentIndex + 1]);
    moveHighlightDown();
}

void MenuManager::commitMove()
{
    moveMode = false;
    highlightShape = savedHighlightShape;
    moveSnapshot.clear();

    // Persist the FULL display order as one declarative arrange op so the
    // new arrangement survives reboot.
    std::vector<LoadoutManifest::ArrangeItem> order;
    collectArrangeOrder(order);
    AppManager::instance().persistMenuArrangement(order);
    ESP_LOGI(TAG_MAIN, "Move mode: committed (%d items)", (int)order.size());
}

void MenuManager::cancelMove()
{
    moveMode = false;
    highlightShape = savedHighlightShape;
    *currentItemList = moveSnapshot; // restore pre-move order
    moveSnapshot.clear();
    ESP_LOGI(TAG_MAIN, "Move mode: cancelled");
}

// Recursive helper: each leaf carries its full category path, the labels
// from the root joined with "/" ("Tools/LEDs"); root leaves carry "".
static void collectLeaves(const std::vector<MenuItem>& items,
                          const std::string& categoryPath,
                          std::vector<LoadoutManifest::ArrangeItem>& out)
{
    for (const auto& mi : items) {
        if (mi.isCategory) {
            collectLeaves(mi.children,
                          categoryPath.empty() ? mi.label
                                               : categoryPath + "/" + mi.label,
                          out);
        } else {
            LoadoutManifest::ArrangeItem item;
            item.id = LoadoutManifest::menuLeafId(!mi.blobPath.empty(),
                mi.blobPath.empty() ? appDefs[mi.appIndex].name : nullptr,
                mi.blobId);
            // Omit leaves without a usable saved-menu id instead of sending
            // an id that cannot match an entry (e.g. a blob with no blobId).
            if (item.id.empty()) continue;
            item.category    = categoryPath;
            item.hasCategory = true;
            out.push_back(item);
        }
    }
}

void MenuManager::collectArrangeOrder(std::vector<LoadoutManifest::ArrangeItem>& out) const
{
    out.clear();
    collectLeaves(rootMenuItems, std::string(), out);
}

// Called on "Select" button
// selectCurrentItem => if category => crossSlideForward
void MenuManager::selectCurrentItem()
{
    if (!currentItemList || currentItemList->empty()) return;

    // Mid-slide, currentIndex already refers to the destination menu while
    // currentItemList still points at the one sliding away, so indexing it here
    // reads an unrelated item -- or out of bounds, when the destination index
    // exceeds the outgoing list's size. The category branch below has always
    // been guarded; the leaf branch launches immediately and was not.
    if (crossSlideState != CROSS_SLIDE_NONE) return;

    const MenuItem &mi = (*currentItemList)[currentIndex];

    // If it’s a sub-category, do NOT immediately switch.
    // Instead, start the slide-out animation. handleMenuTransition() will do the actual switch.
    if (mi.isCategory)
    {
        if (crossSlideState == CROSS_SLIDE_NONE)
        {
            ESP_LOGI(TAG_MAIN, "MenuManager::selectCurrentItem - crossSlideForward");
            crossSlideForward(mi);
            ESP_LOGI(TAG_MAIN, "[selectCurrentItem] crossSlideState = %d", crossSlideState);
        }
    }
    else
    {
        // Leaf => launch
        menuActive = false;
        unregisterMenuCallbacks();
        // A ferried leaf stages its file, then launches its shared slot
        // (WASM_HOST, or the data-screensaver player); built-ins launch by
        // their own AppIndex.
        if (!mi.blobPath.empty() && mi.appIndex == APP_DATA_SCREENSAVER) {
            DataScreensaver::setPending(mi.blobPath.c_str(), mi.blobLabel.c_str());
        } else if (!mi.blobPath.empty()) {
            WasmFsApp::setPending(mi.blobPath.c_str(), mi.blobLabel.c_str(), mi.blobAbi,
                                  mi.blobId.c_str());
        }
        AppManager::instance().switchToApp(mi.appIndex);
    }
}

// Called on "Back" button
void MenuManager::goBack()
{
    // If there's no parent, do nothing
    if (navigationStack.empty()) return;
    // If we’re mid-transition, do nothing
    if (crossSlideState != CROSS_SLIDE_NONE) return;

    // Start the backward 2-step slide
    crossSlideBackward();
}

// The CROSS-SLIDE methods
void MenuManager::crossSlideForward(const MenuItem &child)
{
    // 1) Store old pointer, new pointer
    oldItemList = currentItemList;
    newItemList = const_cast<std::vector<MenuItem>*>(&child.children);

    // 2) push old nav state so we can come back
    MenuNavState s;
    s.itemList          = currentItemList;
    s.index             = currentIndex;
    s.savedScrollOffset = scrollOffset;  // if you have vertical scrolling
    navigationStack.push_back(s);

    // 3) Cancel any current tweens
    auto scrollTween = tweensInt.find(&scrollOffset);
    if (scrollTween != tweensInt.end()) {
        delete scrollTween->second;
        tweensInt.erase(scrollTween);
    }
    finalizeHighlightAnimation(&highlightElement);

    // 4) Reset scroll and currentIndex to ensure child is rendered at the top
    currentIndex = 0;
    scrollOffset = 0;
    highlightElement.setY(0);

    // 5) We start with old at x=0, new at x=+SCREEN_WIDTH (off right)
    oldMenuX = 0;
    newMenuX = SCREEN_WIDTH;

    // 6) Animate old to -SCREEN_WIDTH, new to 0
    insertTween(new UITween((int*)&oldMenuX,
                                  INDENT,
                                  -SCREEN_WIDTH,  // end
                                  crossSlideDuration)); // Set type to true
    insertTween(new UITween((int*)&newMenuX,
                                  INDENT,
                                  0,              // end
                                  crossSlideDuration)); // Set type to true

    // 7) set crossSlideState
    crossSlideState = CROSS_SLIDE_FORWARD;
    ESP_LOGI(TAG_MAIN, "[crossSlideForward] crossSlideState = %d", crossSlideState);
}

void MenuManager::crossSlideBackward()
{
    // If no parent
    if (navigationStack.empty()) return;

    // old is the current sub-menu, new is the parent
    oldItemList = currentItemList;

    MenuNavState s = navigationStack.back();
    navigationStack.pop_back();

    // Cancel any current tweens, as crossSlideForward does. Both tween kinds
    // write their target absolutely on every frame, so one still running from a
    // just-pressed Up/Down would overwrite the restore below and leave the
    // highlight on a different row than currentIndex -- Select would then launch
    // an item other than the one that looks selected.
    auto scrollTween = tweensInt.find(&scrollOffset);
    if (scrollTween != tweensInt.end()) {
        delete scrollTween->second;
        tweensInt.erase(scrollTween);
    }
    finalizeHighlightAnimation(&highlightElement);

    newItemList = s.itemList;
    currentIndex = s.index;
    scrollOffset = s.savedScrollOffset;
    highlightElement.setY((currentIndex * MENU_ITEM_HEIGHT) - scrollOffset);

    // Start old at x=0, new at x=-SCREEN_WIDTH
    oldMenuX = 0;
    newMenuX = -SCREEN_WIDTH;

    // Animate old to +SCREEN_WIDTH, new to 0
    insertTween(new UITween((int*)&oldMenuX,
                                  INDENT,
                                  SCREEN_WIDTH,
                                  crossSlideDuration));
    insertTween(new UITween((int*)&newMenuX,
                                  INDENT,
                                  0,
                                  crossSlideDuration));

    crossSlideState = CROSS_SLIDE_BACK;
}

//---------------------------------
// Each frame, we check if the cross-slide is done
void MenuManager::handleCrossSlide()
{
    if (crossSlideState == CROSS_SLIDE_NONE) return;

    bool oldDone = isFinished(&oldMenuX);
    bool newDone = isFinished(&newMenuX);

    if (oldDone && newDone)
    {
        // The cross-slide is complete
        if (crossSlideState == CROSS_SLIDE_FORWARD)
        {
            // We are now inside the child
            currentItemList = newItemList;
            currentIndex = 0;
            scrollOffset = 0;
            highlightElement.setY(0);
        }
        else if (crossSlideState == CROSS_SLIDE_BACK)
        {
            // We are now in the parent (already set in crossSlideBackward)
            currentItemList = newItemList;
        }

        // Stop referencing old/new so we only show current
        oldItemList = nullptr;
        newItemList = nullptr;

        crossSlideState = CROSS_SLIDE_NONE;
    }
}

/**
 * @brief Redraw all items, factoring in scrollOffset for each.
 *        Also draw highlight if we want a separate highlight rect.
 */
void MenuManager::drawMenu()
{
    display.clear();
    display.setFont(ArialMT_Plain_10);
    display.setTextAlignment(TEXT_ALIGN_LEFT);

    if (crossSlideState == CROSS_SLIDE_NONE)
    {
        // Normal drawing: just draw the current menu
        drawOneMenu(currentItemList,
                    0,
                    highlightElement,
                    highlightShape,
                    currentIndex,
                    scrollOffset);
    }
    else
    {
        // CROSS-SLIDE: we have oldItemList and newItemList
        // Draw old first so new is on top
        if (newItemList)
        {
            drawOneMenu(newItemList,
                        newMenuX,
                        highlightElement,
                        highlightShape,
                        // For forward, the new starts at index=0
                        // For backward, we carried over the parent's old highlight
                        currentIndex,
                        scrollOffset);
        }
        if (oldItemList)
        {
            drawOneMenu(oldItemList,
                        oldMenuX,
                        highlightElement,
                        highlightShape,
                        currentIndex,  // or you may store oldIndex if you prefer
                        scrollOffset);
        }
    }

    // The bar stays put during slides and covers rows scrolled up under it.
    StatusView::drawBar();

    display.display();
}

// Register our button callbacks:
void MenuManager::registerMenuCallbacks()
{
    // For each hardware button, call the static method we set up:
    buttonManager.registerCallback(button_LeftIndex, onButtonLeftPressed);
    buttonManager.registerCallback(button_RightIndex, onButtonRightPressed);
    buttonManager.registerCallback(button_UpIndex, onButtonUpPressed);
    buttonManager.registerCallback(button_DownIndex, onButtonDownPressed);
    buttonManager.registerCallback(button_SelectIndex, onButtonBackPressed);
    buttonManager.registerCallback(button_EnterIndex, onButtonSelectPressed);
}

// Unregister them:
void MenuManager::unregisterMenuCallbacks()
{
    buttonManager.unregisterCallback(button_LeftIndex);
    buttonManager.unregisterCallback(button_RightIndex);
    buttonManager.unregisterCallback(button_UpIndex);
    buttonManager.unregisterCallback(button_DownIndex);
    buttonManager.unregisterCallback(button_SelectIndex);
    buttonManager.unregisterCallback(button_EnterIndex);
}

// Static callback handlers:
void MenuManager::onButtonLeftPressed(const ButtonEvent& event)
{
    // Example: do nothing or implement "move to previous root category"? 
    // Since it's a nested menu, left/right might not do anything if you only have
    // vertical list navigation. Feel free to define your own logic.
}
void MenuManager::onButtonRightPressed(const ButtonEvent& event)
{
    // Press
    if (event.eventType == ButtonEvent_Pressed){
        // Same as above
    }    
}
// Navigation is ignored while a cross-slide runs, as goBack() already does.
// Until handleCrossSlide() completes, currentIndex refers to the destination
// menu while currentItemList still points at the one sliding away, so a press
// moves the highlight against the wrong list's bounds -- and the tween it
// starts outlives the transition, overwriting the reset that completion
// performs. The highlight then rests a row or more away from currentIndex, so
// the next press appears to move in the wrong direction and Select can launch
// an item other than the highlighted one.
void MenuManager::onButtonUpPressed(const ButtonEvent& event)
{
    // Press
    if (event.eventType == ButtonEvent_Pressed){
        if (instance().crossSlideState != CROSS_SLIDE_NONE) return;
        if (instance().moveMode) instance().moveItemUp();
        else                     instance().moveHighlightUp();
    }
}
void MenuManager::onButtonDownPressed(const ButtonEvent& event)
{
    // Press
    if (event.eventType == ButtonEvent_Pressed){
        if (instance().crossSlideState != CROSS_SLIDE_NONE) return;
        if (instance().moveMode) instance().moveItemDown();
        else                     instance().moveHighlightDown();
    }
}
void MenuManager::onButtonBackPressed(const ButtonEvent& event)
{    // Press
    if (event.eventType == ButtonEvent_Pressed){
        if (instance().moveMode) instance().cancelMove();
        else                     instance().goBack();
    }
}
void MenuManager::onButtonSelectPressed(const ButtonEvent& event)
{
    // Long-press picks up the current leaf for reordering.
    if (event.eventType == ButtonEvent_Held){
        instance().enterMoveMode();
        return;
    }
    // Press
    if (event.eventType == ButtonEvent_Released){  //Released intentionally to avoid carrying into event
        if (instance().swallowNextSelectRelease){
            // This release belongs to the long-press that entered move
            // mode — not a select.
            instance().swallowNextSelectRelease = false;
            return;
        }
        if (instance().moveMode) instance().commitMove();
        else                     instance().selectCurrentItem();
    }
}


// these are free (standalone) functions, not in the class
extern void menuBegin() __attribute__((used));
extern void menuBegin() {
    ESP_LOGI(TAG_MAIN, "menuBegin start");
    MenuManager::instance().begin();
}

extern void menuEnd() __attribute__((used));
extern void menuEnd() {
    ESP_LOGI(TAG_MAIN, "menuEnd start");
    MenuManager::instance().end();
}

extern void menuRun() __attribute__((used));
extern void menuRun() {
    // logs so we see if it's actually called
    ESP_LOGI(TAG_MAIN, "menuRun start");
    MenuManager::instance().update();
}//
// Read-only serial dump of the built menu tree. One [cmd]
// line per node with rendered label text, so a bench (or a remote human)
// can confirm what is actually on the device menu - including ferried
// wasm apps, which is the exact gap this work closes.
static void dumpMenuLevel(const std::vector<MenuItem>& items, int depth) {
    for (const auto& mi : items) {
        if (mi.isCategory) {
            Serial.printf("[cmd] menutree.cat depth=%d label=%s\n",
                          depth, mi.label.c_str());
            dumpMenuLevel(mi.children, depth + 1);
        } else {
            Serial.printf("[cmd] menutree.app depth=%d label=%s blob=%d path=%s\n",
                          depth, mi.label.c_str(),
                          mi.blobPath.empty() ? 0 : 1,
                          mi.blobPath.empty() ? "-" : mi.blobPath.c_str());
        }
    }
}

void MenuManager::dumpTree() const {
    int cats = 0, apps = 0;
    for (const auto& mi : rootMenuItems) { mi.isCategory ? cats++ : apps++; }
    Serial.printf("[cmd] menutree.begin roots=%d\n", (int)rootMenuItems.size());
    dumpMenuLevel(rootMenuItems, 0);
    Serial.printf("[cmd] menutree.end\n");
}
