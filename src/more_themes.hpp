// more_themes.hpp - part of themes_app.cpp: "More themes", the theme packages of nbte.online on the car's own screen.
//
// App Installer does the work: its window "aa open themes" (nbte_deck_window.hpp) holds only the Theme_* packages, and
// deck-qnx downloads, checks and installs them as every other app. Here are the two lists its rows go into and the
// words for a unit whose App Installer is missing or too old to know this window.
//
// ids shared with res/Themes.xml: button 103 (raAction 32), list 171 of state 140 (raListModel 63, press 33,
// select 34), list 176 of state 145 (raListModel 64, press 35, select 36), focusEvents 65 -> 140, 66 -> 145.
#ifndef MORE_THEMES_HPP
#define MORE_THEMES_HPP

#include "nbte_deck_list.hpp"

namespace {
namespace more {

const unsigned kList = 140, kCard = 145, kListModel = 63, kCardModel = 64;
const unsigned kActOpen = 32, kActPress = 33, kActSelect = 34, kActCardPress = 35, kActCardSelect = 36;
const unsigned kEventList = 65, kEventCard = 66;
const unsigned kPollMs = 200;
const long kFirstDeck[3] = {1, 6, 51};               // the first App Installer that knows "aa open themes"

void goMain(bmw::PluginApp* app);                    // themes_app.cpp, as the next one
bool closed();                                       // the window is gone: read the themes again; false = not yet

void logLine(const char* text) { nbte::log("more: %s", text); }

nbte::DeckWindow g_window = {"aa open themes native", {kList, kCard, 0}, {kEventList, kEventCard, 0}, 2, 0,
                             &goMain, 0, &logLine, true};
nbte::DeckList g_rows = {{kListModel, kCardModel, 0}};
nbte::Timer g_tick;
bool g_visited;                                      // the window was up since the themes were read

// VERSION ("1.6.51", "1.6.51-alpha.1") is at least the first one that has the window.
bool newEnough(const char* version) {
    for (int part = 0; part < 3; part++) {
        char* end;
        long number = strtol(version, &end, 10);
        if (end == version) return false;
        if (number != kFirstDeck[part]) return number > kFirstDeck[part];
        version = *end == '.' ? end + 1 : end;
    }
    return true;
}

bool deckReady() {
    char path[240], version[24] = "";
    if (!nbte::deckFind()) return false;
    snprintf(path, sizeof path, "%s/Deck/version.txt", nbte::deckServer().plugins);
    return nbte::deckRead(path, version, sizeof version) > 0 && newEnough(version);
}

void tick() {
    bmw::PluginApp* app = nbte::app();
    if (!app) return;
    nbte::deckListRefresh(g_rows, g_window, app);
    nbte::deckPoll(g_window, app);
    bool up = g_window.open || nbte::deckAnyShown(g_window);
    if (up) g_visited = true;
    else if (g_visited && closed()) g_visited = false;
    if (up || g_visited) g_tick.start(app, kPollMs, &tick);
}

void shown(unsigned level, bool on) {
    nbte::log("more: state %u shown %d", level, (int)on);
    nbte::deckListShown(g_rows, g_window, nbte::app(), level, on);
    if (on) g_tick.start(nbte::app(), kPollMs, &tick);
}

void onList(bool on) { shown(0, on); }
void onCard(bool on) { shown(1, on); }
bool onSelect(const bmw::Parcel& p) { nbte::deckSelect(g_window, p); return true; }
bool onPress(const bmw::Parcel& p) { nbte::deckListPress(g_rows, g_window, 0, p); return true; }
bool onCardPress(const bmw::Parcel& p) { nbte::deckListPress(g_rows, g_window, 1, p); return true; }

void start(bmw::PluginApp* app) {
    nbte::onAction(app, kActPress, &onPress);
    nbte::onAction(app, kActSelect, &onSelect);
    nbte::onAction(app, kActCardPress, &onCardPress);
    nbte::onAction(app, kActCardSelect, &onSelect);
    nbte::onScreen(app, kList, bmw::kHandlerFocus, &onList);
    nbte::onScreen(app, kCard, bmw::kHandlerFocus, &onCard);
}

void stop() {
    g_tick.stop();
    nbte::deckClose(g_window);
}

}   // namespace more
}   // namespace

#endif
