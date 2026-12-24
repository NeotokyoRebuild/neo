#include "neo_menu_nav.h"

#include <inputsystem/ButtonCode.h>

#include "neo_misc.h"
#include "neo_player_shared.h"
#include <limits.h>

namespace NeoMenuNav
{

static bool IsNavigable(vgui::Button *pButton)
{
	return pButton && pButton->IsEnabled() && pButton->IsVisible();
}

typedef IntPos NavAxis;

static constexpr NavAxis NAV_AXES[NAV_DIR__COUNT] = {
	{ -1,  0 }, // left
	{  1,  0 }, // right
	{  0, -1 }, // up
	{  0,  1 }, // down
};

void State::BuildGrid()
{
	IntPos centers[MAX_BUTTONS] = {};

	for (int i = 0; i < m_iCount; ++i)
	{
		vgui::Button *pButton = m_ppButtons[i];
		if (!pButton)
		{
			continue;
		}

		int posX, posY, wide, tall;
		pButton->GetPos(posX, posY);
		pButton->GetSize(wide, tall);
		centers[i].x = posX + wide / 2;
		centers[i].y = posY + tall / 2;
	}

	for (int i = 0; i < m_iCount; ++i)
	{
		for (int d = 0; d < NAV_DIR__COUNT; ++d)
		{
			m_neighbors[i][d] = -1;
		}

		if (!IsNavigable(m_ppButtons[i]))
		{
			continue;
		}

		const IntPos origin = centers[i];
		for (int d = 0; d < NAV_DIR__COUNT; ++d)
		{
			int bestIndex = -1;
			int bestDistSq = INT_MAX;
			for (int j = 0; j < m_iCount; ++j)
			{
				if (j == i || !IsNavigable(m_ppButtons[j]))
				{
					continue;
				}

				const int deltaX = centers[j].x - origin.x;
				const int deltaY = centers[j].y - origin.y;
				if ((NAV_AXES[d].x != 0) && (deltaX * NAV_AXES[d].x <= 0))
				{
					continue;
				}
				if ((NAV_AXES[d].y != 0) && (deltaY * NAV_AXES[d].y <= 0))
				{
					continue;
				}

				const int distSq = deltaX * deltaX + deltaY * deltaY;
				if (distSq < bestDistSq)
				{
					bestDistSq = distSq;
					bestIndex = j;
				}
			}

			m_neighbors[i][d] = bestIndex;
		}
	}
}

void State::UpdateArmed()
{
	for (int i = 0; i < m_iCount; ++i)
	{
		vgui::Button *pButton = m_ppButtons[i];
		if (!pButton)
		{
			continue;
		}

		const bool bArmed = (i == m_iFocused) && IsNavigable(pButton);
		if (pButton->IsArmed() != bArmed)
		{
			pButton->SetArmed(bArmed);
			pButton->Repaint(); // SetArmed doesn't repaint
		}
	}
}

void State::Reset()
{
	m_iFocused = -1;

	BuildGrid();

	for (int i = 0; i < m_iCount; ++i)
	{
		if (IsNavigable(m_ppButtons[i]))
		{
			m_iFocused = i;
			break;
		}
	}

	UpdateArmed();
}

void State::EnsureFocus()
{
	if (IN_BETWEEN_AR(0, m_iFocused, m_iCount) && IsNavigable(m_ppButtons[m_iFocused]))
	{
		return;
	}

	for (int i = 0; i < m_iCount; ++i)
	{
		if (IsNavigable(m_ppButtons[i]))
		{
			m_iFocused = i;
			UpdateArmed();
			return;
		}
	}
}

void State::Tick(vgui::Panel *pOwner)
{
	for (int i = 0; i < m_iCount; ++i)
	{
		if (m_ppButtons[i])
		{
			m_ppButtons[i]->SetKeyBoardInputEnabled(false);
		}
	}

	if (!pOwner->HasFocus())
	{
		pOwner->RequestFocus();
	}

	BuildGrid();

	EnsureFocus();
}

bool State::Move(const int iKeyCode)
{
	int iDir = NAV_DIR_LEFT;

	switch (iKeyCode)
	{
	case KEY_LEFT:
	case KEY_XBUTTON_LEFT:
	case STEAMCONTROLLER_DPAD_LEFT:
		iDir = NAV_DIR_LEFT;
		break;
	case KEY_RIGHT:
	case KEY_XBUTTON_RIGHT:
	case STEAMCONTROLLER_DPAD_RIGHT:
		iDir = NAV_DIR_RIGHT;
		break;
	case KEY_UP:
	case KEY_XBUTTON_UP:
	case STEAMCONTROLLER_DPAD_UP:
		iDir = NAV_DIR_UP;
		break;
	case KEY_DOWN:
	case KEY_XBUTTON_DOWN:
	case STEAMCONTROLLER_DPAD_DOWN:
		iDir = NAV_DIR_DOWN;
		break;
	default:
		return false;
	}

	EnsureFocus();

	const bool bHaveFocus = IN_BETWEEN_AR(0, m_iFocused, m_iCount) &&
		IsNavigable(m_ppButtons[m_iFocused]);
	if (!bHaveFocus)
	{
		return true; // handled even without a focus target
	}

	const int iNext = m_neighbors[m_iFocused][iDir];
	if (IN_BETWEEN_AR(0, iNext, m_iCount) && IsNavigable(m_ppButtons[iNext]))
	{
		m_iFocused = iNext;
		UpdateArmed();
	}

	return true;
}

void State::Activate()
{
	if (!IN_BETWEEN_AR(0, m_iFocused, m_iCount))
	{
		return;
	}

	vgui::Button *pButton = m_ppButtons[m_iFocused];
	if (IsNavigable(pButton))
	{
		pButton->DoClick();
	}
}

bool State::HandleKey(vgui::Button *pBackButton, const int iKeyCode)
{
	if (Move(iKeyCode))
	{
		return true;
	}

	const bool bActivate = iKeyCode == KEY_XBUTTON_A || iKeyCode == STEAMCONTROLLER_A ||
		iKeyCode == KEY_ENTER || iKeyCode == KEY_SPACE;
	if (bActivate)
	{
		Activate();
		return true;
	}

	const bool bBack = iKeyCode == KEY_XBUTTON_B || iKeyCode == STEAMCONTROLLER_B;
	if (bBack && pBackButton && pBackButton->IsEnabled())
	{
		pBackButton->FireActionSignal();
		return true;
	}

	return false;
}

} // end namespace NeoMenuNav
