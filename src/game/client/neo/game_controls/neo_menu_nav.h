#pragma once

// Gamepad/d-pad navigation for the neo menus.

#include <vgui_controls/Button.h>

namespace NeoMenuNav
{

static constexpr int MAX_BUTTONS = 16;

enum NavDir
{
	NAV_DIR_LEFT = 0,
	NAV_DIR_RIGHT,
	NAV_DIR_UP,
	NAV_DIR_DOWN,

	NAV_DIR__COUNT,
};

struct State
{
	vgui::Button *m_ppButtons[MAX_BUTTONS] = {};
	int m_neighbors[MAX_BUTTONS][NAV_DIR__COUNT] = {};
	int m_iCount = 0;
	int m_iFocused = -1;

	void Reset();

	// Rebuild the per-button neighbor grid from current button centers
	void BuildGrid();

	void EnsureFocus();

	void Tick(vgui::Panel *pOwner);

	// True when the key was handled as navigation
	bool Move(const int iKeyCode);

	void Activate();

	// Moves, activates, or fires the back button; true when handled
	bool HandleKey(vgui::Button *pBackButton, const int iKeyCode);

	void UpdateArmed();
};

} // end namespace NeoMenuNav
