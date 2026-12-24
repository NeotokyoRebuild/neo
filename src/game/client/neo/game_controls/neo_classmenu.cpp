#include "cbase.h"
#include "neo_classmenu.h"

#include <cdll_client_int.h>
#include <globalvars_base.h>
#include <cdll_util.h>
#include <KeyValues.h>

#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IPanel.h>
#include <vgui/IInput.h>
#include <vgui_controls/ImageList.h>
#include <vgui_controls/MenuItem.h>
#include <vgui_controls/TextImage.h>
#include <vgui_controls/Divider.h>

#include <vgui_int.h>

#include <stdio.h> // _snprintf define

#include <game/client/iviewport.h>
#include "commandmenu.h"
#include "hltvcamera.h"
#if defined( REPLAY_ENABLED )
#include "replay/replaycamera.h"
#endif

#include "c_neo_player.h"
#include "c_team.h"

#include <vgui_controls/TextEntry.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/Menu.h>
#include "IGameUIFuncs.h" // for key bindings
#include <imapoverview.h>
#include <shareddefs.h>
#include "neo_gamerules.h"
#include "ui/neo_root.h"
#include <igameresources.h>

#include <vgui/MouseCode.h>

// NEO TODO (Rain): This file is based off Valve's SpectatorGUI.cpp,
// there's a good chance some of these includes aren't needed.
// Should clean up any unused ones.

#include "neo_teammenu.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifndef _XBOX
extern IGameUIFuncs *gameuifuncs; // for key binding details
#endif

CNeoClassMenu *g_pNeoClassMenu = NULL;

using namespace vgui;

const char* playerModels[]{
	"vgui/cm/jinrai_scout01",
	"vgui/cm/jinrai_scout02",
	"vgui/cm/jinrai_scout03",
	"vgui/cm/jinrai_assault01",
	"vgui/cm/jinrai_assault02",
	"vgui/cm/jinrai_assault03",
	"vgui/cm/jinrai_heavy01",
	"vgui/cm/jinrai_heavy02",
	"vgui/cm/jinrai_heavy03",
	"vgui/cm/nsf_scout01",
	"vgui/cm/nsf_scout02",
	"vgui/cm/nsf_scout03",
	"vgui/cm/nsf_assault01",
	"vgui/cm/nsf_assault02",
	"vgui/cm/nsf_assault03",
	"vgui/cm/nsf_heavy01",
	"vgui/cm/nsf_heavy02",
	"vgui/cm/nsf_heavy03",
};

CNeoClassMenu::CNeoClassMenu(IViewPort *pViewPort)
	: vgui::Frame(NULL, PANEL_CLASS)
{
	Assert(pViewPort);
	// Quiet "parent not sized yet" spew
	SetSize(10, 10);

	g_pNeoClassMenu = this;

	m_bClassMenu = false;

	LoadControlSettings(GetResFile());

	SetPaintBorderEnabled(false);
	SetPaintBackgroundEnabled(false);
	SetBorder(NULL);

	SetVisible(false);
	SetProportional(false);
	SetMouseInputEnabled(true);
	//SetKeyBoardInputEnabled(true); // Leaving here to highlight menu navigation with keyboard is possible atm
	SetTitleBarVisible(false);

	FindControls();
	ListenForGameEvent("player_team");
}

CNeoClassMenu::~CNeoClassMenu()
{
	m_pSkin1_Button->SetAutoDelete(true);
	m_pSkin2_Button->SetAutoDelete(true);
	m_pSkin3_Button->SetAutoDelete(true);
	m_pRecon_Label->SetAutoDelete(true);
	m_pAssault_Label->SetAutoDelete(true);
	m_pSupport_Label->SetAutoDelete(true);
	m_pRecon_Button->SetAutoDelete(true);
	m_pAssault_Button->SetAutoDelete(true);
	m_pSupport_Button->SetAutoDelete(true);
	m_pBack_Button->SetAutoDelete(true);
}

void CNeoClassMenu::FireGameEvent(IGameEvent* event)
{
	//const char* type = event->GetName();

	//if (!Q_strcmp(type, "player_team"))
	{ // player joined a new team
		const int playerIndex = engine->GetPlayerForUserID(event->GetInt("userid"));
		if (playerIndex != GetLocalPlayerIndex())
		{
			return;
		}

		const int team = event->GetInt("team");
		// Local player joined a new team, update images
		UpdateSkinImages(-1, team);
	}
}

void CNeoClassMenu::FindControls()
{
	m_pSkin1_Button = FindControl<CNeoImageButton>("Skin1_Button");
	if (m_pSkin1_Button)
	{
		m_pSkin1_Button->SetButtonTexture("vgui/cm/jinrai_assault01");
	}

	m_pSkin2_Button = FindControl<CNeoImageButton>("Skin2_Button");
	if (m_pSkin2_Button)
	{
		m_pSkin2_Button->SetButtonTexture("vgui/cm/jinrai_assault02");
	}

	m_pSkin3_Button = FindControl<CNeoImageButton>("Skin3_Button");
	if (m_pSkin3_Button)
	{
		m_pSkin3_Button->SetButtonTexture("vgui/cm/jinrai_assault03");
	}
	
	m_pRecon_Label = FindControl<Label>("Recon_Label");
	m_pAssault_Label = FindControl<Label>("Assault_Label");
	m_pSupport_Label = FindControl<Label>("Support_Label");

	m_pRecon_Button = FindControl<CNeoButton>("Scout_Button");
	m_pAssault_Button = FindControl<CNeoButton>("Assault_Button");
	m_pSupport_Button = FindControl<CNeoButton>("Heavy_Button");
	m_pBack_Button = FindControl<CNeoButton>("Back_Button");

	UpdateSkinImages(-1);
}

void CNeoClassMenu::CommandCompletion()
{	
	SetControlEnabled("Scout_Button", false);
	SetControlEnabled("Assault_Button", false);
	SetControlEnabled("Heavy_Button", false);
	SetControlEnabled("Skin1_Button", false);
	SetControlEnabled("Skin2_Button", false);
	SetControlEnabled("Skin3_Button", false);
	SetControlEnabled("Back_Button", false);

	ShowPanel(false);
	SetEnabled(false);

	SetMouseInputEnabled(false);
	SetKeyBoardInputEnabled(false);
}

void CNeoClassMenu::OnClose()
{
	CommandCompletion();
	BaseClass::OnClose();
}

void CNeoClassMenu::OnCommand(const char *command)
{
	BaseClass::OnCommand(command);

	if (command == nullptr || *command == '\0')
	{
		// No command
		return;
	}
	
	C_NEO_Player* player = C_NEO_Player::GetLocalNEOPlayer();
	if (!player)
	{
		Assert(false);
		return;
	}

	C_Team* team = player->GetTeam();
	if (!team)
	{
		Assert(false);
		return;
	}

	char commandBuffer[20]; // Needs to be large enough to hold longest command sent from this menu
	V_strcpy_safe(commandBuffer, command);

	if (Q_stristr(commandBuffer, "setclass") != 0)
	{ // Picking class, stay on this screen
		int classNumber = commandBuffer[9] - '1'; // Needed for skin images, 0 indexed, recon class is 1
		if (team->IsClassFull(classNumber))
			return;

		UpdateSkinImages(classNumber);
		engine->ClientCmd(commandBuffer);
		return;
	}

	if (Q_stristr(commandBuffer, "SetVariant") != 0)
	{ // Picking variant, move onto loadout selection screen
		engine->ClientCmd(command);
		ChangeMenu("loadoutmenu");
		return;
	}

	if (Q_stristr(commandBuffer, "playerstate_reverse") != 0)
	{ // Going back
		engine->ClientCmd(command);
		ChangeMenu("teammenu");
		return;
	}
}

void CNeoClassMenu::ChangeMenu(const char* menuName = NULL)
{
	CommandCompletion();
	if (!menuName)
	{
		return;
	}
	if (Q_stricmp(menuName, "teammenu") == 0 && NEORules()->GetForcedTeam() < 0)
	{
		engine->ClientCmd(menuName);
	}
	if (Q_stricmp(menuName, "loadoutmenu") == 0 && NEORules()->GetForcedWeapon() < 0)
	{
		engine->ClientCmd(menuName);
	}
}

void CNeoClassMenu::OnKeyCodeReleased(vgui::KeyCode code)
{
	if (code == gameuifuncs->GetButtonCodeForBind("classmenu"))
	{
		ChangeMenu(NULL);
		return;
	}

	C_NEO_Player* player = C_NEO_Player::GetLocalNEOPlayer();
	if (!player)
	{
		Assert(false);
		return;
	}

	C_Team* team = player->GetTeam();
	if (!team)
	{
		Assert(false);
		return;
	}

	switch (code) {
	case KEY_1:
		if (!team->IsClassFull(NEO_CLASS_RECON))
		{
			UpdateSkinImages(0);
			engine->ClientCmd("setclass 1");
		}
		break;
	case KEY_2:
		if (!team->IsClassFull(NEO_CLASS_ASSAULT))
		{
			UpdateSkinImages(1);
			engine->ClientCmd("setclass 2");
		}
		break;
	case KEY_3:
		if (!team->IsClassFull(NEO_CLASS_SUPPORT))
		{
			UpdateSkinImages(2);
			engine->ClientCmd("setclass 3");
		}
		break;
	case KEY_SPACE: // Continue with currently selected class and skin
		ChangeMenu("loadoutmenu");
		break;
	}
	// Ignore other Key presses
	//BaseClass::OnKeyCodeReleased(code);
}

void CNeoClassMenu::OnKeyCodePressed(vgui::KeyCode code)
{
	if (IsVisible() && m_menuNav.HandleKey(m_pBack_Button, code))
	{
		return;
	}

	BaseClass::OnKeyCodePressed(code);
}

void CNeoClassMenu::UpdateSkinImages(int classNumber, int overrideTeamNumber)
{
	C_NEO_Player* player = C_NEO_Player::GetLocalNEOPlayer();
	if (!player)
	{
		return;
	}
	int teamNumber = overrideTeamNumber != -1 ? overrideTeamNumber - 2 : player->GetTeamNumber() - 2;
	if (teamNumber < 0 || teamNumber>1)
	{ // player hasn't joined jinrai or nsf yet, do not update images
		return;
	}
	if (classNumber == -1)
	{ // player hasn't picked a class yet, work out what class he is by default
		classNumber = player->m_iNeoClass.Get();
	}

	if (classNumber > NEO_CLASS_SUPPORT || classNumber < NEO_CLASS_RECON)
	{
		m_pSkin1_Button->SetButtonTexture("vgui/cm/none");
		m_pSkin2_Button->SetButtonTexture("vgui/cm/none");
		m_pSkin3_Button->SetButtonTexture("vgui/cm/none");
		return;
	}
	
	if (NEORules()->IsCyberspace())
	{
		teamNumber = player->GetTeamNumber();
		m_pSkin1_Button->SetButtonTexture(classNumber == NEO_CLASS_RECON ? (teamNumber == TEAM_JINRAI ? "vgui/cm/jinrai_dummy" : "vgui/cm/nsf_dummy") : "vgui/cm/none");
		m_pSkin2_Button->SetButtonTexture(classNumber == NEO_CLASS_ASSAULT ? (teamNumber == TEAM_JINRAI ? "vgui/cm/jinrai_dummy" : "vgui/cm/nsf_dummy") : "vgui/cm/none");
		m_pSkin3_Button->SetButtonTexture(classNumber == NEO_CLASS_SUPPORT ? (teamNumber == TEAM_JINRAI ? "vgui/cm/jinrai_dummy" : "vgui/cm/nsf_dummy") : "vgui/cm/none");
		return;
	}

	m_pSkin1_Button->SetButtonTexture(playerModels[teamNumber * 9 + (classNumber * 3) + 0]);
	m_pSkin2_Button->SetButtonTexture(playerModels[teamNumber * 9 + (classNumber * 3) + 1]);
	m_pSkin3_Button->SetButtonTexture(playerModels[teamNumber * 9 + (classNumber * 3) + 2]);
}

void CNeoClassMenu::OnMessage(const KeyValues *params, VPANEL fromPanel)
{
	BaseClass::OnMessage(params, fromPanel);
}

void CNeoClassMenu::OnMousePressed(vgui::MouseCode code)
{
    BaseClass::OnMousePressed(code);
}

void CNeoClassMenu::ApplySchemeSettings(vgui::IScheme *pScheme)
{
    BaseClass::ApplySchemeSettings(pScheme);
    LoadControlSettings(GetResFile());
	SetPaintBorderEnabled(false);
	SetPaintBackgroundEnabled(false);
	SetBorder(NULL);

	FindControls();

    m_pRecon_Button->SetUseCaptureMouse(true);
    m_pRecon_Button->SetMouseInputEnabled(true);
	m_pRecon_Button->AddActionSignalTarget(this);

    m_pAssault_Button->SetUseCaptureMouse(true);
    m_pAssault_Button->SetMouseInputEnabled(true);
	m_pAssault_Button->AddActionSignalTarget(this);

    m_pSupport_Button->SetUseCaptureMouse(true);
    m_pSupport_Button->SetMouseInputEnabled(true);
	m_pSupport_Button->AddActionSignalTarget(this);

	m_pSkin1_Button->SetUseCaptureMouse(true);
	m_pSkin1_Button->SetMouseInputEnabled(true);
	m_pSkin1_Button->AddActionSignalTarget(this);

	m_pSkin2_Button->SetUseCaptureMouse(true);
	m_pSkin2_Button->SetMouseInputEnabled(true);
	m_pSkin2_Button->AddActionSignalTarget(this);

	m_pSkin3_Button->SetUseCaptureMouse(true);
	m_pSkin3_Button->SetMouseInputEnabled(true);
	m_pSkin3_Button->AddActionSignalTarget(this);

    m_pBack_Button->SetUseCaptureMouse(true);
    m_pBack_Button->SetMouseInputEnabled(true);
	m_pBack_Button->AddActionSignalTarget(this);

	UpdateSkinImages();

	// Gamepad nav focus init
	m_menuNav.m_iCount = 0;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pRecon_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pAssault_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pSupport_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pSkin1_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pSkin2_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pSkin3_Button;
	m_menuNav.m_ppButtons[m_menuNav.m_iCount++] = m_pBack_Button;
	m_menuNav.Reset();

	InvalidateLayout();
}

void CNeoClassMenu::MoveLabelToFront(const char *textEntryName)
{
    Label *entry = dynamic_cast<Label *>(FindChildByName(textEntryName));
    if (entry)
    {
        entry->MoveToFront();
    }
}

void CNeoClassMenu::SetLabelText(const char *textEntryName, const char *text)
{
    Label *entry = dynamic_cast<Label *>(FindChildByName(textEntryName));
    if (entry)
    {
        entry->SetText(text);
    }
}

void CNeoClassMenu::SetLabelText(const char *textEntryName, wchar_t *text)
{
    Label *entry = dynamic_cast<Label *>(FindChildByName(textEntryName));
    if (entry)
    {
        entry->SetText(text);
    }
}

void CNeoClassMenu::ShowPanel( bool bShow )
{
    if (bShow && !IsVisible())
    {
        m_bClassMenu = false;
    }

    SetVisible(bShow);

    if (!bShow && m_bClassMenu)
    {
        gViewPortInterface->ShowPanel(PANEL_TEAM, false);
    }
}

extern ConVar sv_neo_class_limit_recon;
extern ConVar sv_neo_class_limit_assault;
extern ConVar sv_neo_class_limit_support;
void CNeoClassMenu::OnThink()
{
	BaseClass::OnThink();

	// Keep gamepad focus in sync, limits disable buttons
	if (IsVisible())
	{
		m_menuNav.Tick(this);
	}

	C_NEO_Player* pLocalPlayer = C_NEO_Player::GetLocalNEOPlayer();
	if (!pLocalPlayer)
	{
		return;
	}

	const int iLocalPlayerTeam = pLocalPlayer->GetTeamNumber();
	if (iLocalPlayerTeam != TEAM_JINRAI && iLocalPlayerTeam != TEAM_NSF)
		return;

	C_Team* localPlayerTeam = GetGlobalTeam(iLocalPlayerTeam);
	if (!localPlayerTeam)
	{
		Assert(false);
		return;
	}

	auto updateClassButtonAndLabel = [&pLocalPlayer, &localPlayerTeam](vgui::Label *pClassLabel, vgui::Button *pClassButton, int neoClass, ConVar *classLimit)
		{
			if (!pClassLabel || !pClassButton)
			{
				Assert(false);
				return;
			}

			const int numClassPlayers = localPlayerTeam->GetClassCount(neoClass);
			char textBuff[9 + 1];

			if (classLimit->GetInt() == 0)
			{
				V_sprintf_safe(textBuff, "DISABLED");
				pClassButton->SetEnabled(false);
			}
			else if (classLimit->GetInt() > 0)
			{
				V_sprintf_safe(textBuff, "%d/%d", numClassPlayers, classLimit->GetInt());
				pClassButton->SetEnabled(numClassPlayers < classLimit->GetInt());
			}
			else
			{
				V_sprintf_safe(textBuff, "%d", numClassPlayers);
				pClassButton->SetEnabled(true);
			}

			if (NEORules()->IsTeamplay())
			{
				pClassLabel->SetVisible(true);
				pClassLabel->SetText(textBuff);
			}

			if (pLocalPlayer->GetClass() == neoClass)
			{
				pClassButton->SetBlink(true);
				pClassButton->SetEnabled(true);
				pClassButton->InvalidateLayout(); // NEO JANK (Adam) When this is the only enabled button, the button doesn't blink without invalidating the layout
			}
			else
			{
				pClassButton->SetBlink(false);
			}
		};

	updateClassButtonAndLabel(m_pRecon_Label, m_pRecon_Button, NEO_CLASS_RECON, &sv_neo_class_limit_recon);
	updateClassButtonAndLabel(m_pAssault_Label, m_pAssault_Button, NEO_CLASS_ASSAULT, &sv_neo_class_limit_assault);
	updateClassButtonAndLabel(m_pSupport_Label, m_pSupport_Button, NEO_CLASS_SUPPORT, &sv_neo_class_limit_support);
}
