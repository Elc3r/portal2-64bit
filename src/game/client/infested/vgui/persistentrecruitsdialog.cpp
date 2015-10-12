#include "cbase.h"
#include "PersistentRecruitsDialog.h"
#include "MarineProfileCard.h"
#include "ImageButton.h"
#include <vgui/IVGui.h>
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include "ienginevgui.h"
#include <vgui/IInput.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/PanelListPanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;
extern ConVar asw_current_persistent_marine;

// this panel holds the marine card and a darkening panel for tinting

class MarineCardContainer : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MarineCardContainer, vgui::Panel );
public:
	MarineCardContainer( PersistentRecruitsDialog *parent, const char *name, int iListNum ) : vgui::Panel( parent, name )
	{
		m_iListNum = iListNum;
		m_pDialog = parent;
		m_bMouseReleased = false;

		m_pMarineProfileCard = new MarineProfileCard( this, "MarineProfileCard", true );
		m_pMarineProfileCard->SetMouseInputEnabled( false );
		m_pDarkeningPanel = new vgui::Panel( this, "DarkeningPanel" );
		m_pDarkeningPanel->SetMouseInputEnabled( false );

		SetEnabled(true);
		SetMouseInputEnabled( true );
	}

	virtual void OnThink()
	{
		if ( !vgui::input()->IsMouseDown( MOUSE_LEFT ) )
		{
			m_bMouseReleased = true;
		}

		m_pDarkeningPanel->SetVisible( m_pDialog->m_iSelectedRecruit != m_iListNum );
	}

	virtual void OnMouseReleased( vgui::MouseCode code )
	{
		if ( !m_bMouseReleased )	// so we don't detect a mouse unlclick as this panel opens
			return;

		m_pDialog->OnRecruitCardClicked( m_iListNum );
	}

	void ApplySchemeSettings(vgui::IScheme *pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		m_pDarkeningPanel->SetPaintBackgroundEnabled( true );
		m_pDarkeningPanel->SetPaintBackgroundType( 2 );	
		m_pDarkeningPanel->SetBgColor( Color( 0, 0, 0, 164 ) );
		m_pDarkeningPanel->MoveToFront();
	}

	virtual void PerformLayout()
	{
		BaseClass::PerformLayout();

		int w = YRES( 200 );		// TODO: Move to panel animation vars in the recruitsdialog and put into its res file
		int t = YRES( 90 );
		
		SetSize( w, t );
		m_pMarineProfileCard->SetSize( w, t );
		m_pDarkeningPanel->SetSize( w, t );
	}

	MarineProfileCard *m_pMarineProfileCard;

private:
	vgui::Panel *m_pDarkeningPanel;
	PersistentRecruitsDialog *m_pDialog;
	int m_iListNum;
	bool m_bMouseReleased;
};


PersistentRecruitsDialog::PersistentRecruitsDialog( vgui::Panel *parent, const char *name ) : Frame(parent, name)
{
	m_iSelectedRecruit = 0;

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmFrameScheme.res", "SwarmScheme");
	SetScheme(scheme);

	SetSizeable( false );
	SetMoveable( false );
	SetProportional(true);
	SetMenuButtonVisible( false );
	SetMinimizeButtonVisible( false );
	SetCloseButtonVisible( false );
	SetTitleBarVisible( false );
	SetDeleteSelfOnClose( true );
	SetMouseInputEnabled( true );

	m_pRecruitListPanel = new vgui::PanelListPanel( this, "RecruitListPanel" );

	m_pOkayButton = new ImageButton( this, "OkayButton", "" );
	m_pOkayButton->SetCommand( new KeyValues( "Command", "command", "Okay" ) );
	m_pOkayButton->AddActionSignalTarget( this );
	m_pOkayButton->SetContentAlignment( vgui::Label::a_center );

	m_pCancelButton = new ImageButton( this, "CancelButton", "" );
	m_pCancelButton->SetCommand( new KeyValues( "Command", "command", "Cancel" ) );
	m_pCancelButton->AddActionSignalTarget( this );
	m_pCancelButton->SetContentAlignment( vgui::Label::a_center );

	PopulateRecruitListPanel();
}

PersistentRecruitsDialog::~PersistentRecruitsDialog()
{

}

void PersistentRecruitsDialog::PopulateRecruitListPanel()
{
	m_pRecruitListPanel->RemoveAll();

	int iNumRecruits = ASWPersistentMarines()->GetNumRecruits();
	for ( int i=0;i<iNumRecruits;i++ )
	{
		MarineCardContainer *pContainer = new MarineCardContainer( this, "MarineCardContainer", i );
		pContainer->m_pMarineProfileCard->SetMarineProfile( ASWPersistentMarines()->GetRecruit( i ) );
		m_pRecruitListPanel->AddItem( NULL, pContainer );
	}
}

void PersistentRecruitsDialog::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetProportional( true );
	LoadControlSettings( "resource/UI/PersistentRecruitsDialog.res" );

	if ( ASWPersistentMarines() && ASWPersistentMarines()->GetNumPersistentMarines() >= ASWPersistentMarines()->GetMaxPersistentMarines() )
	{
		m_pOkayButton->SetButtonEnabled( false );
	}

	m_pRecruitListPanel->SetFirstColumnWidth( 0 );
}

void PersistentRecruitsDialog::PerformLayout()
{
	BaseClass::PerformLayout();
}

void PersistentRecruitsDialog::OnThink()
{
	BaseClass::OnThink();
}

void PersistentRecruitsDialog::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "Okay" ) && m_pOkayButton->m_bButtonEnabled)
	{
		// recruit the currently selected marine
		MarineCardContainer *pContainer = dynamic_cast<MarineCardContainer*>( m_pRecruitListPanel->GetItemPanel( m_iSelectedRecruit ) );
		if ( ASWPersistentMarines() && pContainer )
		{
			ASWPersistentMarines()->HireRecruit( pContainer->m_pMarineProfileCard->GetMarineProfile() );
		}

		OnClose();
		engine->ClientCmd( "asw_show_persistent_list" );
	}
	else if ( !Q_stricmp( command, "Cancel" ) )
	{
		OnClose();
		engine->ClientCmd( "asw_show_persistent_list" );
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void PersistentRecruitsDialog::OnRecruitCardClicked( int iPanelNum )
{
	m_iSelectedRecruit = iPanelNum;
};

vgui::DHANDLE<PersistentRecruitsDialog> g_hPersistentRecruitList;
void CC_ASW_Show_Recruit_List( const CCommand &args )
{
	if ( g_hPersistentRecruitList )
	{
		PersistentRecruitsDialog *pFrame = g_hPersistentRecruitList;
		pFrame->SetVisible(false);
		pFrame->MarkForDeletion();
		g_hPersistentRecruitList = NULL;
	}

	PersistentRecruitsDialog *pFrame = new PersistentRecruitsDialog( NULL, "PersistentRecruitsDialog" );
	vgui::VPANEL rootpanel = enginevgui->GetPanel( PANEL_GAMEUIDLL );
	pFrame->SetParent( rootpanel );

	pFrame->RequestFocus();
	pFrame->SetVisible(true);
	pFrame->SetEnabled(true);

	pFrame->InvalidateLayout(true, true);

	g_hPersistentRecruitList = pFrame;
}
static ConCommand asw_show_recruit_list("asw_show_recruit_list", CC_ASW_Show_Recruit_List, 0 );