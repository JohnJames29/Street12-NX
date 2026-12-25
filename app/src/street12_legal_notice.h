// street12-nx: CRT channel-flip bootup & legal notice screen (from Street12-nx_Legal_Screen.html,
// STREET12 preset) with synced procedural TV sound FX audio and zero skip buttons.
// The game initializes in the background while the 8.00 s sequence plays. street12_legal_notice = false: none.
#pragma once

struct ImFontAtlas;

namespace rex::ui {
class ImGuiDrawer;
}

namespace street12 {

// The CRT bootup screen's fonts (Roboto Bold/Medium/Regular and Cousine Regular at 720p & 1080p sizes).
void AddLegalNoticeFonts(ImFontAtlas* atlas);

// Attaches the bootup dialog to the drawer (the app's dialogs, at start). It draws from the first overlay frame.
void RegisterLegalNotice(rex::ui::ImGuiDrawer* drawer);

// The game's thread, before it returns from Direct3D's CreateDevice hook (after background D3D setup completes):
// returns once the 8.00 s bootup sequence and synced audio finish (immediately when street12_legal_notice is off).
void WaitForLegalNotice();

// Stops and joins the bootup audio thread if the application shuts down early.
void ShutdownLegalNotice();

}  // namespace street12
