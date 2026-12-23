#include "cbase.h"
#include "neo_loadoutmenu.h"

#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Button.h"
#include "neo/game_controls/neo_button.h"
#include "neo/game_controls/neo_image_button.h"

#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <tier3/tier3.h>

#include "ienginevgui.h"

#include "c_neo_player.h"
#include "weapon_neobasecombatweapon.h"
#include "neo_weapon_loadout.h"
#include "neo_gamerules.h"
#include "ui/neo_root.h"
#include "IGameUIFuncs.h" // for key bindings
#include "weapon_parse.h"
#include "neo_weapon_parse.h"
#include <vgui_controls/TextImage.h>
#include <vgui_controls/Tooltip.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

// These are defined in the .res file
#define CONTROL_BUTTON1 "Button1"
#define CONTROL_BUTTON2 "Button2"
#define CONTROL_BUTTON3 "Button3"
#define CONTROL_BUTTON4 "Button4"
#define CONTROL_BUTTON5 "Button5"
#define CONTROL_BUTTON6 "Button6"
#define CONTROL_BUTTON7 "Button7"
#define CONTROL_BUTTON8 "Button8"
#define CONTROL_BUTTON9 "Button9"
#define CONTROL_BUTTON10 "Button10"
#define CONTROL_BUTTON11 "Button11"
#define CONTROL_BUTTON12 "Button12"

#define concat(first, second) first second

static const char *szButtons[] = {
    CONTROL_BUTTON1,
    CONTROL_BUTTON2,
    CONTROL_BUTTON3,
    CONTROL_BUTTON4,
    CONTROL_BUTTON5,
    CONTROL_BUTTON6,
    CONTROL_BUTTON7,
    CONTROL_BUTTON8,
    CONTROL_BUTTON9,
    CONTROL_BUTTON10,
    CONTROL_BUTTON11,
    CONTROL_BUTTON12,
};

static constexpr const char *TOOLTIP_LABEL_TYPE = "Type";
static constexpr const char *TOOLTIP_LABEL_CLIP = "Clip";
static constexpr const char *TOOLTIP_LABEL_RESERVE = "Reserve";
static constexpr const char *TOOLTIP_LABEL_AMMO = "Ammo";
static constexpr const char *TOOLTIP_LABEL_DAMAGE = "Damage";
static constexpr const char *TOOLTIP_LABEL_FIRE_RATE = "Fire rate";
static constexpr const char *TOOLTIP_UNIT_FIRE_RATE = "rounds/min";
static constexpr const char *TOOLTIP_LABEL_PENETRATION = "Penetration";
static constexpr const char *TOOLTIP_LABEL_REQUIRES = "Requires";
static constexpr const char *TOOLTIP_FONT = "LoadoutTooltip";
static constexpr const char *TOOLTIP_LINE_BREAK = "\n";
static constexpr const char *TOOLTIP_ROW_FORMAT = "%s: %s";
static constexpr const char *TOOLTIP_NUMBER_FORMAT = "%d";
static constexpr const char *TOOLTIP_RATE_FORMAT = "%d %s";
static constexpr int TOOLTIP_TEXT_SIZE = 512;
static constexpr int TOOLTIP_LINE_SIZE = 128;
static constexpr int TOOLTIP_VALUE_SIZE = 64;
static constexpr int TOOLTIP_MAX_ARROWS = 5;
static constexpr int TOOLTIP_ARROW_GAP = 4;
static constexpr wchar_t TOOLTIP_ARROW_UP = L'\u25B2';
static constexpr wchar_t TOOLTIP_ARROW_DOWN = L'\u25BC';
static const Color TOOLTIP_UP_COLOR(0, 200, 0, 255);
static const Color TOOLTIP_DOWN_COLOR(220, 40, 40, 255);

static constexpr const char *WEAPON_TYPE_NAMES[] = {
	"",				// WEP_TYPE_NIL
	"Throwable",
	"Pistol",
	"SMG",
	"Shotgun",
	"Rifle",
	"Machine gun",
	"Sniper rifle",
};
static_assert(ARRAYSIZE(WEAPON_TYPE_NAMES) == WEP_TYPE__TOTAL);

static constexpr float SECONDS_PER_MINUTE = 60.f;
static constexpr int PRIMARY_WEAPON_SLOT = 0;

static constexpr float PENETRATION_MEDIUM_MIN = 16.f;
static constexpr float PENETRATION_HIGH_MIN = 30.f;
static constexpr int DAMAGE_MIN_BULLETS = 1;
static constexpr int DAMAGE_MEDIUM_MIN = 17;
static constexpr int DAMAGE_HIGH_MIN = 25;
static constexpr int DAMAGE_VERY_HIGH_MIN = 50;

enum ETooltipRating
{
	RATING_LOW,
	RATING_MEDIUM,
	RATING_HIGH,
	RATING_VERY_HIGH,
};

static constexpr const char *TOOLTIP_RATING_NAMES[] = { "Low", "Medium", "High", "Very High" };

static ETooltipRating PenetrationRating(const float flPenetration)
{
	if (flPenetration >= PENETRATION_HIGH_MIN)
	{
		return RATING_HIGH;
	}
	if (flPenetration >= PENETRATION_MEDIUM_MIN)
	{
		return RATING_MEDIUM;
	}
	return RATING_LOW;
}

static ETooltipRating DamageRating(const int iDamage)
{
	if (iDamage >= DAMAGE_VERY_HIGH_MIN)
	{
		return RATING_VERY_HIGH;
	}
	if (iDamage >= DAMAGE_HIGH_MIN)
	{
		return RATING_HIGH;
	}
	if (iDamage >= DAMAGE_MEDIUM_MIN)
	{
		return RATING_MEDIUM;
	}
	return RATING_LOW;
}

static ENeoWeaponType LoadoutWeaponType(const NEO_WEP_BITS_UNDERLYING_TYPE iWepBit)
{
	for (int i = NEO_WIDX_INVALID + 1; i < NEO_WIDX__TOTAL; ++i)
	{
		if (iWepBit == (static_cast<NEO_WEP_BITS_UNDERLYING_TYPE>(1) << (i - 1)))
		{
			return NEO_WEAPON_TYPE[i];
		}
	}
	return WEP_TYPE_NIL;
}

// The weapon may not be precached yet
static const CNEOWeaponInfo *LoadoutWeaponScript(const char *szWeaponEntityName)
{
	WEAPON_FILE_INFO_HANDLE hWeaponInfo;
	const unsigned char *pICEKey = g_pGameRules ? g_pGameRules->GetEncryptionKey() : nullptr;
	if (!ReadWeaponDataFromFileForSlot(filesystem, szWeaponEntityName, &hWeaponInfo, pICEKey))
	{
		return nullptr;
	}

	return static_cast<const CNEOWeaponInfo *>(GetFileWeaponInfoFromHandle(hWeaponInfo));
}

static const CNEOWeaponInfo *HeldPrimaryScript(C_NEO_Player *pPlayer)
{
	if (!pPlayer->IsAlive() || pPlayer->IsObserver() || pPlayer->GetTeamNumber() < FIRST_GAME_TEAM)
	{
		return nullptr;
	}

	for (int i = 0; i < pPlayer->WeaponCount(); ++i)
	{
		auto *pWeapon = assert_cast<CNEOBaseCombatWeapon *>(pPlayer->GetWeapon(i));
		if (pWeapon && pWeapon->GetSlot() == PRIMARY_WEAPON_SLOT && !pWeapon->IsGhost())
		{
			return LoadoutWeaponScript(pWeapon->GetClassname());
		}
	}
	return nullptr;
}

static constexpr int TOOLTIP_STAT_MISSING = -1;

struct CTooltipStats
{
	int m_iClip = TOOLTIP_STAT_MISSING;
	int m_iReserve = TOOLTIP_STAT_MISSING;
	int m_iDamage = TOOLTIP_STAT_MISSING;
	int m_iFireRate = TOOLTIP_STAT_MISSING;
	int m_iPenetration = TOOLTIP_STAT_MISSING;
};

static CTooltipStats TooltipStats(const CNEOWeaponInfo *pScript)
{
	if (!pScript)
	{
		return {};
	}

	const int iBullets = Max(pScript->m_iBullets, DAMAGE_MIN_BULLETS);
	return {
		pScript->iMaxClip1 > 0 ? pScript->iMaxClip1 : TOOLTIP_STAT_MISSING,
		pScript->iDefaultClip1,
		pScript->m_iPlayerDamage > 0 ? DamageRating(pScript->m_iPlayerDamage * iBullets) : TOOLTIP_STAT_MISSING,
		pScript->m_flCycleTime > 0.f ? RoundFloatToInt(SECONDS_PER_MINUTE / pScript->m_flCycleTime) : TOOLTIP_STAT_MISSING,
		pScript->m_flPenetration > 0.f ? PenetrationRating(pScript->m_flPenetration) : TOOLTIP_STAT_MISSING,
	};
}

enum ETooltipDelta
{
	TOOLTIP_DELTA_NONE,
	TOOLTIP_DELTA_UP,
	TOOLTIP_DELTA_DOWN,
};

static ETooltipDelta TooltipDelta(const int iValue, const int iHeld)
{
	if (iHeld < 0 || iValue == iHeld)
	{
		return TOOLTIP_DELTA_NONE;
	}
	return iValue > iHeld ? TOOLTIP_DELTA_UP : TOOLTIP_DELTA_DOWN;
}

struct CTooltipArrow
{
	int m_iRow;
	ETooltipDelta m_eDelta;
	wchar_t m_wszLine[TOOLTIP_LINE_SIZE];
};

using CTooltipArrows = CUtlVectorFixed<CTooltipArrow, TOOLTIP_MAX_ARROWS>;

struct CTooltipText
{
	char m_szText[TOOLTIP_TEXT_SIZE];
	CTooltipArrows &m_Arrows;
	int m_iRow = 0;

	void Append(const char *szLabel, const char *szValue, const ETooltipDelta eDelta = TOOLTIP_DELTA_NONE)
	{
		char szLine[TOOLTIP_LINE_SIZE];
		V_sprintf_safe(szLine, TOOLTIP_ROW_FORMAT, szLabel, szValue);
		V_strncat(m_szText, TOOLTIP_LINE_BREAK, sizeof(m_szText));
		V_strncat(m_szText, szLine, sizeof(m_szText));
		++m_iRow;

		if (eDelta == TOOLTIP_DELTA_NONE)
		{
			return;
		}

		auto &arrow = m_Arrows[m_Arrows.AddToTail()];
		arrow.m_iRow = m_iRow;
		arrow.m_eDelta = eDelta;
		g_pVGuiLocalize->ConvertANSIToUnicode(szLine, arrow.m_wszLine, sizeof(arrow.m_wszLine));
	}
};

static void LoadoutWeaponTooltip(const CLoadoutWeapon &weapon, CTooltipText &tooltip, const int iCurrentXP,
	const CNEOWeaponInfo *pHeldScript)
{
	V_strcpy_safe(tooltip.m_szText, weapon.info.m_szWeaponName);
	char szValue[TOOLTIP_VALUE_SIZE];

	const ENeoWeaponType eType = LoadoutWeaponType(weapon.info.m_iWepBit);
	if (eType != WEP_TYPE_NIL)
	{
		tooltip.Append(TOOLTIP_LABEL_TYPE, WEAPON_TYPE_NAMES[eType]);
	}

	const CNEOWeaponInfo *pScript = LoadoutWeaponScript(weapon.info.m_szWeaponEntityName);
	const auto stats = TooltipStats(pScript);
	const auto held = TooltipStats(pScript == pHeldScript ? nullptr : pHeldScript);
	if (stats.m_iClip >= 0)
	{
		V_sprintf_safe(szValue, TOOLTIP_NUMBER_FORMAT, stats.m_iClip);
		tooltip.Append(TOOLTIP_LABEL_CLIP, szValue, TooltipDelta(stats.m_iClip, held.m_iClip));
	}
	if (stats.m_iReserve >= 0)
	{
		V_sprintf_safe(szValue, TOOLTIP_NUMBER_FORMAT, stats.m_iReserve);
		tooltip.Append(stats.m_iClip >= 0 ? TOOLTIP_LABEL_RESERVE : TOOLTIP_LABEL_AMMO, szValue,
			TooltipDelta(stats.m_iReserve, held.m_iReserve));
	}
	if (stats.m_iDamage >= 0)
	{
		tooltip.Append(TOOLTIP_LABEL_DAMAGE, TOOLTIP_RATING_NAMES[stats.m_iDamage],
			TooltipDelta(stats.m_iDamage, held.m_iDamage));
	}
	if (stats.m_iFireRate >= 0)
	{
		V_sprintf_safe(szValue, TOOLTIP_RATE_FORMAT, stats.m_iFireRate, TOOLTIP_UNIT_FIRE_RATE);
		tooltip.Append(TOOLTIP_LABEL_FIRE_RATE, szValue, TooltipDelta(stats.m_iFireRate, held.m_iFireRate));
	}
	if (stats.m_iPenetration >= 0)
	{
		tooltip.Append(TOOLTIP_LABEL_PENETRATION, TOOLTIP_RATING_NAMES[stats.m_iPenetration],
			TooltipDelta(stats.m_iPenetration, held.m_iPenetration));
	}

	if (weapon.m_iWeaponPrice > iCurrentXP)
	{
		tooltip.Append(TOOLTIP_LABEL_REQUIRES, GetRankName(weapon.m_iWeaponPrice));
	}
}

// TextTooltip takes its colors from the engine scheme, not ClientScheme
class CNeoTooltipLabel : public vgui::Label
{
	DECLARE_CLASS_SIMPLE(CNeoTooltipLabel, vgui::Label);

public:
	CNeoTooltipLabel(vgui::Panel *pParent)
		: BaseClass(pParent, "WeaponTooltip", "")
	{
	}

	void SetArrows(const CTooltipArrows &arrows)
	{
		m_pArrows = &arrows;
	}

	int GetArrowWidth() const
	{
		if (m_hArrowFont == INVALID_FONT || !m_pArrows || m_pArrows->Count() == 0)
		{
			return 0;
		}

		return TOOLTIP_ARROW_GAP + Max(surface()->GetCharacterWidth(m_hArrowFont, TOOLTIP_ARROW_UP),
			surface()->GetCharacterWidth(m_hArrowFont, TOOLTIP_ARROW_DOWN));
	}

protected:
	void ApplySchemeSettings(vgui::IScheme *pScheme) override
	{
		BaseClass::ApplySchemeSettings(pScheme);
		m_hArrowFont = pScheme->GetFont(TOOLTIP_FONT, IsProportional());
		SetFont(m_hArrowFont);
		SetFgColor(GetSchemeColor("Tooltip.TextColor", pScheme));
		SetBgColor(GetSchemeColor("Tooltip.BgColor", pScheme));
		SetBorder(pScheme->GetBorder("ToolTipBorder"));
		SetPaintBackgroundEnabled(true);
	}

	void Paint() override
	{
		BaseClass::Paint();
		if (m_hArrowFont == INVALID_FONT || !m_pArrows || m_pArrows->Count() == 0)
		{
			return;
		}

		int iInsetX, iInsetY;
		GetTextInset(&iInsetX, &iInsetY);
		const auto hTextFont = GetFont();
		const int iLineTall = surface()->GetFontTall(hTextFont);
		surface()->DrawSetTextFont(m_hArrowFont);
		for (const auto &arrow : *m_pArrows)
		{
			int iWide, iTall;
			const bool bUp = arrow.m_eDelta == TOOLTIP_DELTA_UP;
			surface()->GetTextSize(hTextFont, arrow.m_wszLine, iWide, iTall);
			surface()->DrawSetTextPos(iInsetX + iWide + TOOLTIP_ARROW_GAP, iInsetY + arrow.m_iRow * iLineTall);
			surface()->DrawSetTextColor(bUp ? TOOLTIP_UP_COLOR : TOOLTIP_DOWN_COLOR);
			surface()->DrawUnicodeChar(bUp ? TOOLTIP_ARROW_UP : TOOLTIP_ARROW_DOWN);
		}
	}

private:
	HFont m_hArrowFont = INVALID_FONT;
	const CTooltipArrows *m_pArrows = nullptr;
};

class CNeoWeaponTooltip : public vgui::BaseTooltip
{
public:
	CNeoWeaponTooltip(vgui::Panel *pParent)
		: BaseTooltip(pParent)
		, m_pLabel(new CNeoTooltipLabel(pParent))
	{
		// A popup is not clipped by the menu and leaves it focused
		m_pLabel->MakePopup(false, true);
		m_pLabel->SetMouseInputEnabled(false);
		m_pLabel->SetKeyBoardInputEnabled(false);
		m_pLabel->SetTextInset(TEXT_INSET, TEXT_INSET);
		m_pLabel->SetContentAlignment(vgui::Label::a_northwest);
		m_pLabel->SetVisible(false);
	}

	void SetText(const char *szText) override
	{
		BaseTooltip::SetText(szText);
		m_pLabel->SetText(szText);
	}

	void SetWeaponTooltip(CNeoImageButton *pButton, const int iButton, const CLoadoutWeapon &weapon,
		const int iCurrentXP, const CNEOWeaponInfo *pHeldScript)
	{
		auto &buttonTooltip = m_ButtonTooltips[iButton];
		buttonTooltip.m_Arrows.RemoveAll();
		if (weapon.m_iWeaponPrice >= XP_EMPTY)
		{
			buttonTooltip.m_pButton = nullptr;
			pButton->SetTooltip(nullptr, nullptr);
			return;
		}

		buttonTooltip.m_pButton = pButton;
		CTooltipText tooltip{{}, buttonTooltip.m_Arrows};
		LoadoutWeaponTooltip(weapon, tooltip, iCurrentXP, pHeldScript);
		pButton->SetTooltip(this, tooltip.m_szText);
	}

	void ShowTooltip(Panel *pPanel) override
	{
		for (const auto &buttonTooltip : m_ButtonTooltips)
		{
			if (buttonTooltip.m_pButton == pPanel)
			{
				m_pLabel->SetArrows(buttonTooltip.m_Arrows);
				BaseTooltip::ShowTooltip(pPanel);
				return;
			}
		}
	}

	void HideTooltip() override
	{
		m_pLabel->SetVisible(false);
		BaseTooltip::HideTooltip();
	}

	void PerformLayout() override
	{
		if (!ShouldLayout())
		{
			return;
		}

		_isDirty = false;

		SizeToText();
		PositionWindow(m_pLabel);
		m_pLabel->SetVisible(true);
		m_pLabel->MoveToFront();
	}

private:
	void SizeToText()
	{
		int iWide, iTall;
		surface()->GetTextSize(m_pLabel->GetFont(), m_pLabel->GetTextImage()->GetUText(), iWide, iTall);
		m_pLabel->SetSize(iWide + 2 * TEXT_INSET + m_pLabel->GetArrowWidth(), iTall + 2 * TEXT_INSET);
	}

	static constexpr int TEXT_INSET = 4;

	struct CButtonTooltip
	{
		CNeoImageButton *m_pButton = nullptr;
		CTooltipArrows m_Arrows;
	};

	CNeoTooltipLabel *m_pLabel;
	CButtonTooltip m_ButtonTooltips[MAX_WEAPON_LOADOUTS];
};

Panel *NeoLoadout_Factory()
{
	return new CNeoLoadoutMenu(gViewPortInterface);
}

DECLARE_BUILD_FACTORY_CUSTOM(CNeoLoadoutMenu, NeoLoadout_Factory);

CNeoLoadoutMenu::CNeoLoadoutMenu(IViewPort *pViewPort)
	: BaseClass(NULL, PANEL_NEO_LOADOUT)
{
	Assert(pViewPort);
	// Quiet "parent not sized yet" spew
	SetSize(10, 10);

	m_pViewPort = pViewPort;

	m_bLoadoutMenu = false;
	m_pWeaponTooltip = new CNeoWeaponTooltip(this);

	LoadControlSettings(GetResFile());

	SetVisible(false);
	SetProportional(false);
	SetMouseInputEnabled(true);
	//SetKeyBoardInputEnabled(true); // Leaving here to highlight menu navigation with keyboard is possible atm
	SetTitleBarVisible(false);

	m_iLoadoutNone = surface()->DrawGetTextureId("vgui/loadout/loadout_none");
	if (m_iLoadoutNone == -1)
	{
		m_iLoadoutNone = surface()->CreateNewTextureID();
		surface()->DrawSetTextureFile(m_iLoadoutNone, "vgui/loadout/loadout_none", true, false);
	}
	FindButtons();
}

CNeoLoadoutMenu::~CNeoLoadoutMenu()
{
	delete m_pWeaponTooltip;
}

void CNeoLoadoutMenu::FindButtons()
{
	m_pButton1 = FindControl<CNeoImageButton>(CONTROL_BUTTON1);
	m_pButton2 = FindControl<CNeoImageButton>(CONTROL_BUTTON2);
	m_pButton3 = FindControl<CNeoImageButton>(CONTROL_BUTTON3);
	m_pButton4 = FindControl<CNeoImageButton>(CONTROL_BUTTON4);
	m_pButton5 = FindControl<CNeoImageButton>(CONTROL_BUTTON5);
	m_pButton6 = FindControl<CNeoImageButton>(CONTROL_BUTTON6);
	m_pButton7 = FindControl<CNeoImageButton>(CONTROL_BUTTON7);
	m_pButton8 = FindControl<CNeoImageButton>(CONTROL_BUTTON8);
	m_pButton9 = FindControl<CNeoImageButton>(CONTROL_BUTTON9);
	m_pButton10 = FindControl<CNeoImageButton>(CONTROL_BUTTON10);
	m_pButton11 = FindControl<CNeoImageButton>(CONTROL_BUTTON11);
	m_pButton12 = FindControl<CNeoImageButton>(CONTROL_BUTTON12);

	for (int i = 0; i < MAX_WEAPON_LOADOUTS; i++)
	{
		auto button = FindControl<CNeoImageButton>(szButtons[i]); // Duplicate FindControl NEO FIXME

		if (!button)
		{
			Assert(false);
			Warning("Button was null on CNeoLoadoutMenu\n");
			continue;
		}

		button->SetMouseInputEnabled(true);
		button->SetButtonTextureID(m_iLoadoutNone);
	}

	returnButton = FindControl<CNeoButton>("ReturnButton");
	returnButton->SetMouseInputEnabled(true);
	if (!returnButton)
	{
		Assert(false);
	}
}

void CNeoLoadoutMenu::CommandCompletion()
{
    for (int i = 0; i < MAX_WEAPON_LOADOUTS; i++)
	{
        auto button = FindControl<Button>(szButtons[i]);

		if (!button)
		{
			Assert(false);
			Warning("Button was null on CNeoLoadoutMenu\n");
			continue;
		}

		button->SetEnabled(false);
	}
	
	returnButton->SetEnabled(false);

	SetVisible(false);
	SetEnabled(false);

	SetMouseInputEnabled(false);
}

void CNeoLoadoutMenu::ShowPanel(bool bShow)
{
	//gViewPortInterface->ShowPanel(PANEL_NEO_LOADOUT, bShow);

	if (bShow && !IsVisible())
	{
		m_bLoadoutMenu = false;
	}

	SetVisible(bShow);

	if (!bShow && m_bLoadoutMenu)
	{
		gViewPortInterface->ShowPanel(PANEL_NEO_LOADOUT, false);
	}
}

void CNeoLoadoutMenu::OnMessage(const KeyValues* params, vgui::VPANEL fromPanel)
{
	BaseClass::OnMessage(params, fromPanel);
}

void CNeoLoadoutMenu::OnThink()
{
	BaseClass::OnThink();
}

void CNeoLoadoutMenu::OnMousePressed(vgui::MouseCode code)
{
	BaseClass::OnMousePressed(code);
}

extern ConCommand loadoutmenu;

extern ConVar sv_neo_dev_loadout;

void CNeoLoadoutMenu::OnClose()
{
	CommandCompletion();
	BaseClass::OnClose();
}

void CNeoLoadoutMenu::OnCommand(const char* command)
{
	BaseClass::OnCommand(command);

	if (command == nullptr || *command == '\0')
	{
		return;
	}

	if (Q_stristr(command, "classmenu"))
	{ // return to class selection
		ChangeMenu("classmenu");
		return;
	}

	if (Q_stristr(command, "loadout "))
	{ // set player loadout
		CUtlStringList loadoutArgs;
		V_SplitString(command, " ", loadoutArgs);

		if (loadoutArgs.Size() != 2) {return;}

		Q_StripPrecedingAndTrailingWhitespace(loadoutArgs[1]);
		const int choiceNum = atoi(loadoutArgs[1]);

		auto localPlayer = C_NEO_Player::GetLocalNEOPlayer();
		if (!localPlayer) { return; }

		int currentXP = CNEOWeaponLoadout::GetEffectiveXP(localPlayer->m_iXP.Get());
		int currentClass = localPlayer->m_iNextSpawnClassChoice.Get() != NEO_CLASS_RANDOM ? localPlayer->m_iNextSpawnClassChoice.Get() : localPlayer->m_iNeoClass.Get();
		int numWeapons = CNEOWeaponLoadout::GetNumberOfLoadoutWeapons(currentXP,
				sv_neo_dev_loadout.GetBool() ? NEO_LOADOUT_DEV : currentClass);
			
		if (choiceNum+1 > numWeapons)
		{
#define INSUFFICIENT_LOADOUT_XP_MSG "Insufficient XP for equipping this loadout!\n"
			Msg(INSUFFICIENT_LOADOUT_XP_MSG);
			engine->Con_NPrintf(0, INSUFFICIENT_LOADOUT_XP_MSG);
			engine->ClientCmd(loadoutmenu.GetName());
		}else
		{
			engine->ClientCmd(command);
		}

	}
	CommandCompletion();
}


void CNeoLoadoutMenu::ChangeMenu(const char* menuName = NULL)
{
	CommandCompletion();
	ShowPanel(false);
	m_bLoadoutMenu = false;
	if (menuName == NULL)
	{
		return;
	}
	if (Q_stricmp(menuName, "classmenu") == 0 && NEORules()->GetForcedClass() < 0)
	{
		engine->ClientCmd(menuName);
	}
}

void CNeoLoadoutMenu::OnKeyCodeReleased(vgui::KeyCode code)
{
	if (code == gameuifuncs->GetButtonCodeForBind("loadoutmenu"))
	{
		ChangeMenu(NULL);
		return;
	}

	switch (code) {
	case KEY_SPACE: // Continue with the currently selected weapon
		ChangeMenu(NULL);
		break;
	default:
		// Ignore other key presses
		break;
	}
}

void CNeoLoadoutMenu::OnButtonPressed(KeyValues *data)
{
}

void CNeoLoadoutMenu::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	auto *pTooltip = static_cast<CNeoWeaponTooltip *>(m_pWeaponTooltip);
	pTooltip->HideTooltip();
	LoadControlSettings(GetResFile());
	SetPaintBorderEnabled(false);
	SetPaintBackgroundEnabled(false);

	auto localPlayer = C_NEO_Player::GetLocalNEOPlayer();
	if (!localPlayer) { return; }

	const CNEOWeaponInfo *pHeldScript = HeldPrimaryScript(localPlayer);
	const int currentXP = CNEOWeaponLoadout::GetEffectiveXP(localPlayer->m_iXP.Get());
	const int currentClass = localPlayer->m_iNextSpawnClassChoice.Get() != NEO_CLASS_RANDOM ? localPlayer->m_iNextSpawnClassChoice.Get() : localPlayer->m_iNeoClass.Get();

	int iLoadout = sv_neo_dev_loadout.GetBool() ? NEO_LOADOUT_DEV : currentClass;
	if (IN_BETWEEN_AR(0, iLoadout, NEO_LOADOUT__COUNT) == false)
	{
		iLoadout = NEO_LOADOUT_INVALID;
	}

	const auto &loadout = CNEOWeaponLoadout::s_LoadoutWeapons[iLoadout];
	for (int i = 0; i < MAX_WEAPON_LOADOUTS; ++i)
	{
		const int iWepPrice = loadout[i].m_iWeaponPrice;
		auto button = FindControl<CNeoImageButton>(szButtons[i]);

		pTooltip->SetWeaponTooltip(button, i, loadout[i], currentXP, pHeldScript);

		if (iWepPrice <= currentXP)
		{
			// Available weapons
			button->SetButtonTexture(loadout[i].info.m_szVguiImage);
			button->SetEnabled(true);
			button->SetMouseInputEnabled(true);
			continue;
		}

		if (iWepPrice < XP_EMPTY)
		{
			// Hoverable so locked weapons still show their tooltip
			button->SetEnabled(true);
			button->SetButtonTexture(loadout[i].info.m_szVguiImageNo);
			button->SetMouseInputEnabled(true);
		}
		else
		{
			// Dummy locked weapon slots
			button->SetEnabled(false);
			button->SetButtonTextureID(m_iLoadoutNone);
		}
	}

	returnButton = FindControl<CNeoButton>("ReturnButton");
	returnButton->SetMouseInputEnabled(true);
	InvalidateLayout();
}
