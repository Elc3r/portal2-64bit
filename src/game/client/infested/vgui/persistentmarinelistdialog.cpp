#include "cbase.h"
#include "PersistentMarineListDialog.h"
#include "MarineProfileCard.h"
#include "ImageButton.h"
#include <vgui/IVGui.h>
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include "ienginevgui.h"
#include <vgui/IInput.h>
#include <vgui_controls/Button.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;

// this panel is laid on top of the marine cards for darkening and mouse click detection
class MarineCardOverlay : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MarineCardOverlay, vgui::Panel );
public:
	MarineCardOverlay( PersistentMarineListDialog *parent, const char *name, int iOverlayNum ) : vgui::Panel( parent, name )
	{
		m_iOverlayNum = iOverlayNum;
		m_pList = parent;
		m_bMouseReleased = false;

		SetEnabled(true);
		SetMouseInputEnabled( true );
	}

	virtual void OnThink()
	{
		if ( !vgui::input()->IsMouseDown( MOUSE_LEFT ) )
		{
			m_bMouseReleased = true;
		}
	}

	virtual void OnMouseReleased( vgui::MouseCode code )
	{
		if ( !m_bMouseReleased )	// so we don't detect a mouse unlclick as this panel opens
			return;

		m_pList->OnMarineCardClicked( m_iOverlayNum );
	}

private:
	PersistentMarineListDialog *m_pList;
	int m_iOverlayNum;
	bool m_bMouseReleased;
};


PersistentMarineListDialog::PersistentMarineListDialog( vgui::Panel *parent, const char *name ) : Frame(parent, name)
{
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

	for ( int i=0;i<NUM_PERSISTENT_PROFILE_CARDS;i++ )
	{
		m_pProfileCard[i] = new MarineProfileCard( this, VarArgs( "MarineProfileCard%d", i ), true );
		const char *szButtonName = VarArgs( "DarkeningPanel%d", i );
		m_pDarkeningPanel[i] = new MarineCardOverlay( this, szButtonName, i );
	}
	
	m_pCreateMarineButton = new ImageButton( this, "CreateMarineButton", "" );
	m_pCreateMarineButton->SetCommand( new KeyValues( "Command", "command", "CreateMarine" ) );
	m_pCreateMarineButton->AddActionSignalTarget( this );
	m_pCreateMarineButton->SetContentAlignment( vgui::Label::a_center );

	m_pOkayButton = new ImageButton( this, "OkayButton", "" );
	m_pOkayButton->SetCommand( new KeyValues( "Command", "command", "Okay" ) );
	m_pOkayButton->AddActionSignalTarget( this );
	m_pOkayButton->SetContentAlignment( vgui::Label::a_center );

	m_pCancelButton = new ImageButton( this, "CancelButton", "" );
	m_pCancelButton->SetCommand( new KeyValues( "Command", "command", "Cancel" ) );
	m_pCancelButton->AddActionSignalTarget( this );
	m_pCancelButton->SetContentAlignment( vgui::Label::a_center );

	m_iPreviouslySelectedMarine = ASWPersistentMarines()->GetCurrentPersistentMarine() ? ASWPersistentMarines()->GetCurrentPersistentMarine()->GetPersistentMarineID() : -1;
	m_bMadeModal = false;
}

PersistentMarineListDialog::~PersistentMarineListDialog()
{

}

void PersistentMarineListDialog::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetProportional( true );
	LoadControlSettings( "resource/UI/PersistentMarineListDialog.res" );

	for ( int i=0;i<NUM_PERSISTENT_PROFILE_CARDS;i++ )
	{
		m_pDarkeningPanel[i]->SetPaintBackgroundEnabled( true );
		m_pDarkeningPanel[i]->SetPaintBackgroundType( 2 );	
		m_pDarkeningPanel[i]->MoveToFront();
	}

	if ( ASWPersistentMarines() && ASWPersistentMarines()->GetNumPersistentMarines() >= ASWPersistentMarines()->GetMaxPersistentMarines() )
	{
		m_pCreateMarineButton->SetButtonEnabled( false );
	}
}

void PersistentMarineListDialog::PerformLayout()
{
	BaseClass::PerformLayout();

	// position darkening panels over the marine cards
	int x, y, w, t;
	for ( int i=0;i<NUM_PERSISTENT_PROFILE_CARDS;i++ )
	{
		m_pProfileCard[i]->GetBounds( x, y, w, t );
		m_pDarkeningPanel[i]->SetBounds( x, y, w, t );
	} 
}

void PersistentMarineListDialog::OnThink()
{
	BaseClass::OnThink();

	// update our cards to show our 6 persistent marines
	int iNumProfiles = 0;
	for ( int i=0; i<NUM_PERSISTENT_PROFILE_CARDS; i++ )
	{
		CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetPersistentMarine( i );
		m_pProfileCard[i]->SetMarineProfile( pProfile );
		bool bCurrentMarine = pProfile && pProfile->GetPersistentMarineID() == ( ASWPersistentMarines()->GetCurrentPersistentMarine() ? ASWPersistentMarines()->GetCurrentPersistentMarine()->GetPersistentMarineID() : -1 );

		if ( bCurrentMarine )
		{
			m_pDarkeningPanel[i]->SetBgColor( Color( 0, 0, 0, 1 ) );
			m_pProfileCard[i]->SetVisible( true );
		}
		else if ( pProfile )
		{
			m_pDarkeningPanel[i]->SetBgColor( Color( 0, 0, 0, 192 ) );
			m_pProfileCard[i]->SetVisible( true );
		}
		else
		{
			m_pDarkeningPanel[i]->SetBgColor( Color( 0, 0, 0, 0 ) );
			m_pProfileCard[i]->SetVisible( false );
		}

		if ( pProfile )
		{
			iNumProfiles++;
		}
	}

	// auto select if there's only one profile
	if ( iNumProfiles == 1 )
	{
		OnMarineCardClicked( 0 );
	}

	if ( !m_bMadeModal )
	{
		//vgui::input()->SetAppModalSurface(GetVPanel());
		//m_bMadeModal = true;
	}
}

void PersistentMarineListDialog::OnCommand( const char *command )
{
	if ( !stricmp( command, "CreateMarine" ) && m_pCreateMarineButton->m_bButtonEnabled )
	{
		// Launch panel for recruiting a new persistent marine
		OnClose();
		engine->ClientCmd( "asw_show_recruit_list" );
	}
	else if ( !Q_stricmp( command, "Okay" ) )
	{
		OnClose();
	}
	else if ( !Q_stricmp( command, "Cancel" ) )
	{
		// revert convar number
		if ( ASWPersistentMarines() )
		{
			ASWPersistentMarines()->SetCurrentPersistentMarine( m_iPreviouslySelectedMarine );
		}
		OnClose();
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void PersistentMarineListDialog::OnMarineCardClicked( int iPanelNum )
{
	if ( iPanelNum >=0 && iPanelNum < NUM_PERSISTENT_PROFILE_CARDS && m_pProfileCard[iPanelNum]->GetMarineProfile() )
	{
		if ( ASWPersistentMarines() )
		{
			ASWPersistentMarines()->SetCurrentPersistentMarine( m_pProfileCard[iPanelNum]->GetMarineProfile()->GetPersistentMarineID() );
		}
	}
};

vgui::DHANDLE<PersistentMarineListDialog> g_hPersistentMarineList;
void CC_ASW_Show_Persistent_List( const CCommand &args )
{
	if ( g_hPersistentMarineList )
	{
		PersistentMarineListDialog *pFrame = g_hPersistentMarineList;
		pFrame->SetVisible(false);
		pFrame->MarkForDeletion();
		g_hPersistentMarineList = NULL;
	}

	PersistentMarineListDialog *pFrame = new PersistentMarineListDialog( NULL, "PersistentMarineListDialog" );
	vgui::VPANEL rootpanel = enginevgui->GetPanel( PANEL_GAMEUIDLL );
	pFrame->SetParent( rootpanel );

	pFrame->RequestFocus();
	pFrame->SetVisible(true);
	pFrame->SetEnabled(true);

	pFrame->InvalidateLayout(true, true);

	g_hPersistentMarineList = pFrame;
}
static ConCommand asw_show_persistent_list("asw_show_persistent_list", CC_ASW_Show_Persistent_List, 0 );