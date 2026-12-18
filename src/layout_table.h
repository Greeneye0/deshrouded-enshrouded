#pragma once
// Deshrouded's game layout: every game value it depends on, found in the running build by layout::Table (layout.h).
// A value that is not found is missing (never a stale number) and only the features that need it switch off.
#include "layout.h"

namespace desh_layout {

struct Layout {
    // ---- the Shroud timer: the two drain instructions in the game's fog_resistance_update system ----
    uint8_t* drainNormal; // the 12 bytes that start the normal-Shroud drain (xorps xmm6, xmm6 / cvtsi2sd / mulsd)
    uint8_t* drainDeadly; // the same in deadly Shroud

    // ---- the travel gate: (out, fog level, player state bits) -> refusal bits (1 Shroud, 2 falling, 4 under water) ----
    uint8_t* travelGate;
    uint8_t* gateCalls[12]; // every "call travelGate" in the exe (the gate is too short to hook itself: its calls are redirected)
    int gateCallCount;

    // ---- building in the Shroud: the cursor's one call of "is there no Shroud in this sample" (client and server) ----
    uint8_t* buildFogCall;

    // ---- whose world this is, and asking a server what it allows (server.h) ----
    uint8_t* serverCursor; // the server_cursor_no_prediction system: runs only where the world runs
    uint8_t* chatAppend;
    uint64_t sendChat, chatTextLength, chatAllowed, clientStore, clientHandle, uiClient;

    // ---- the HUD's Shroud timer: the first of the two calls of Hud_FogTimer (the second is the oxygen timer) ----
    uint8_t* fogTimerCall;

    // ---- the Shroud Root's cloud: an effect (VFX) whose loaded resource's draw distance is shrunk ----
    uint8_t* stage;                                      // the frame's staging call (hands over the renderer)
    uint64_t fxManager, fxSystem;                        // renderer -> effect manager -> effect system
    uint64_t fxCapacity, fxBitmap, fxKeys, fxValues, fxRecords, fxRecordSize, fxRecordResource; // the loaded-effect table

    // ---- the in-game UI pass, its root, the HUD screen, the typing flag ----
    uint8_t* play;
    void** root;                       // G
    uint64_t rootOwner, ownerClient;   // G -> UI owner; *(owner) + ownerClient = the UI client
    uint64_t uiScreen, textInput, rootBundle;
    int screenPlaying;                 // keen::HudScreenType InGame
    int screenMap;                     // keen::HudScreenType Map (F7 and the menu also work there)
    int screenMenu, screenJournal, screenCharacter, screenBackpack; // the tabbed menu's screens (each can show the map tab)
    uint64_t menuTab;                  // UI owner + menuTab = the tabbed menu's tab byte (0: not found)

    // ---- the panel: own drawing (UI calls + bundle fields) ----
    uint8_t *uiBegin, *uiEnd, *uiSetSize, *uiBeginLayer, *uiEndLayer, *uiNamed, *uiOpaque, *uiBeginLabel, *uiEndLabel, *uiDraw, *uiLoca;
    uint64_t styleDefault, wordLegendary, wordOn, wordOff, wordBrightness, wordClose;
    uint64_t styleColour; // keen::UiCharacterStyle.color
    uint64_t styleFogTimer; // the HUD's Shroud timer text style (namedStyles.hud.compassFogTimer): its label shows the infinity sign

    // ---- the panel: the game's Settings widgets ----
    uint8_t *slider, *option, *nineSlice, *uiCtx, *image, *fancyBox, *doButton;
    bool oldButton;
    uint64_t boxBackground, boxFrame, boxFrameColour, boxBackgroundColour, heading, buttonBackground, buttonGlow, buttonOrnament;
    uint64_t buttonOrnamentTint, buttonLabel, highlightColour, gradient, separator, nineSliceBorder, rowBackground, rowColour, outline;
    uint64_t hintList, hintCount;
    uint32_t textFormat;

    // ---- features: true when every value they need was found ----
    bool build, hosting, answer, ask, askAll, hideTimer;
    bool timer, timerDeadly, travel, roots, infinity, hotkeys, typing, maptab, menu, native, words, frame, button;
};

extern Layout R;

// The client: everything. The dedicated server: the timer, travel, building and the answer to clients (it has no UI).
void Resolve(layout::Table& t);
void ResolveServer(layout::Table& t);

} // namespace desh_layout
