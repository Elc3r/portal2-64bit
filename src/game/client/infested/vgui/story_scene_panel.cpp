#include "cbase.h"

#include "story_scene_panel.h"

#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_model_panel.h"
#include "KeyValues.h"
#include "FileSystem.h"
#include "soundenvelope.h"
#include "iclientmode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


class C_StoryScenes : public CAutoGameSystem
{
public:
	C_StoryScenes() : CAutoGameSystem( "C_StoryScenes" )
	{
		m_pScenes = NULL;
	}

	bool LoadStoryScenesFromFile( void )
	{
		if ( g_pStoryScenePanel )
		{
			g_pStoryScenePanel->PlayScene( "" );
		}

		m_pScenes = new KeyValues( "story_scenes" );

		if ( m_pScenes->LoadFromFile( g_pFullFileSystem, "scripts/story_scenes.txt", "GAME" ) )
		{
			return true;
		}

		return false;
	}

	// Methods of IGameSystem
	virtual bool Init( void )
	{
		return LoadStoryScenesFromFile();
	}

	virtual void Shutdown( void )
	{
		m_pScenes->deleteThis();
		m_pScenes = NULL;
	}

	void ReloadScenes( void )
	{
		m_pScenes->deleteThis();

		LoadStoryScenesFromFile();
	}

	KeyValues *FindSceneStart( const char *pchName )
	{
		KeyValues *pKV = m_pScenes->GetFirstSubKey();

		while ( pKV )
		{
			if ( Q_stricmp( pchName, pKV->GetName() ) == 0 )
			{
				return pKV->GetFirstSubKey();
			}

			pKV = pKV->GetNextKey();
		}

		return NULL;
	}

private:

	KeyValues	*m_pScenes;

};


C_StoryScenes g_StoryScenes;
StoryScenePanel *g_pStoryScenePanel = NULL;


StoryScenePanel::StoryScenePanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{


	g_pStoryScenePanel = this;

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pBackgroundImage = new vgui::ImagePanel( this, "BackgroundImage" );

#ifdef STORY_BORDERS
	m_pBottomBorderImage = new vgui::ImagePanel( this, "BottomBorderImage" );
	m_pLeftBorderImage = new vgui::ImagePanel( this, "LeftBorderImage" );
	m_pRightBorderImage = new vgui::ImagePanel( this, "RightBorderImage" );
#endif

	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );

	for ( int nActor = 0; nActor < STORY_SCENE_NUM_ACTORS; ++nActor )
	{
		m_pActorModelPanel[ nActor ] = new CASW_Model_Panel( this, VarArgs( "ActorModelPanel%i", nActor + 1 ) );
		m_pActorModelPanel[ nActor ]->SetMDL( MDLHANDLE_INVALID );
		m_pActorModelPanel[ nActor ]->m_bShouldPaint = false;

		m_vCameraPosition[ nActor ] = Vector( -50.0f, 5.0f, 70.0f );
		m_angCameraAngles[ nActor ] = QAngle( 15.0f, 0.0f, 0.0f );
	}

	m_bMarquee = false;
	m_bSelfDelete = false;

	m_pFirstSceneElement = NULL;
	m_pCurrentSceneElement = NULL;
	m_fNextSceneElementTime = 0.0f;

	m_pSoundEffect = NULL;

}

StoryScenePanel::~StoryScenePanel()
{
	g_pStoryScenePanel = NULL;

}

void StoryScenePanel::PerformLayout()
{
	BaseClass::PerformLayout();

	KeyValues *pKV = new KeyValues( "ItemModelPanel" );
	//pKV->SetInt( "fov", m_fov );
	pKV->SetInt( "start_framed", 0 );
	pKV->SetInt( "disable_manipulation", 1 );

	for ( int nActor = 0; nActor < STORY_SCENE_NUM_ACTORS; ++nActor )
	{
		m_pActorModelPanel[ nActor ]->ApplySettings( pKV );
		//m_pActorModelPanel[ nActor ]->SetGroundGrid( true );
	}
}

void StoryScenePanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	LoadControlSettings( "resource/UI/StoryScenePanel.res" );

	BaseClass::ApplySchemeSettings(scheme);

	PlayScene( NULL );
}

void StoryScenePanel::OnThink()
{
	BaseClass::OnThink();

	for ( int nActor = 0; nActor < 2; ++nActor )
	{
		if ( m_pActorModelPanel[ nActor ] )
		{
			// get the camera position from the model's camera_portrait attachment
			QAngle angRot = vec3_angle;
			Vector vecPos = vec3_origin;
			matrix3x4_t cameraMatrix;

			m_pActorModelPanel[ nActor ]->GetAttachment( "camera_portrait", cameraMatrix );

			MatrixAngles( cameraMatrix, angRot, vecPos );		
			angRot[ROLL] -= 90;
			m_pActorModelPanel[ nActor ]->SetCameraPositionAndAngles( vecPos, angRot );
			m_pActorModelPanel[ nActor ]->SetModelAnglesAndPosition( vec3_angle, vec3_origin );
			m_pActorModelPanel[ nActor ]->SetupCustomLights( m_cAmbient,  m_cKey, m_fKeyBoost, m_cRim, m_fRimBoost );
			//m_pActorModelPanel[ nActor ]->SetModelAnglesAndPosition( QAngle( 0.0f, gpGlobals->curtime * 45.0f * ( nActor + 1 ), 0.0f ), vec3_origin );
		}
	}

	if ( m_bMarquee )
	{
		int nPosX, nPosY;
		m_pTitleLabel->GetPos( nPosX, nPosY );
		m_pTitleLabel->SetPos( nPosX - 1, nPosY );
	}

	UpdateScene();
}

void StoryScenePanel::UpdateScene( void )
{
	while ( m_pCurrentSceneElement && gpGlobals->curtime >= m_fNextSceneElementTime )
	{
		const char *pchName = m_pCurrentSceneElement->GetName();

		if ( Q_stricmp( pchName, "wait" ) == 0 )
		{
			m_fNextSceneElementTime = gpGlobals->curtime + m_pCurrentSceneElement->GetFloat();
		}
		else if ( Q_stricmp( pchName, "title" ) == 0 )
		{
			SetSceneTitle( m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "background" ) == 0 )
		{
			SetSceneBackground( m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "border" ) == 0 )
		{
			SetSceneBorder( m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "actor1_model" ) == 0 )
		{
			SetActorModel( 0, m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "actor2_model" ) == 0 )
		{
			SetActorModel( 1, m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "actor1_animation" ) == 0 )
		{
			SetActorAnimation( 0, m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "actor2_animation" ) == 0 )
		{
			SetActorAnimation( 1, m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "camera1_position" ) == 0 )
		{
			Vector vPosition;
			sscanf( m_pCurrentSceneElement->GetString(), "%f %f %f", &vPosition.x, &vPosition.y, &vPosition.z );
			SetCameraPosition( 0, vPosition );
		}
		else if ( Q_stricmp( pchName, "camera2_position" ) == 0 )
		{
			Vector vPosition;
			sscanf( m_pCurrentSceneElement->GetString(), "%f %f %f", &vPosition.x, &vPosition.y, &vPosition.z );
			SetCameraPosition( 1, vPosition );
		}
		else if ( Q_stricmp( pchName, "camera1_angles" ) == 0 )
		{
			QAngle angAngles;
			sscanf( m_pCurrentSceneElement->GetString(), "%f %f %f", &angAngles.x, &angAngles.y, &angAngles.z );
			SetCameraAngles( 0, angAngles );
		}
		else if ( Q_stricmp( pchName, "camera2_angles" ) == 0 )
		{
			QAngle angAngles;
			sscanf( m_pCurrentSceneElement->GetString(), "%f %f %f", &angAngles.x, &angAngles.y, &angAngles.z );
			SetCameraAngles( 1, angAngles );
		}
		else if ( Q_stricmp( pchName, "sound_effect" ) == 0 )
		{
			PlaySoundEffect( m_pCurrentSceneElement->GetString() );
		}
		else if ( Q_stricmp( pchName, "marquee" ) == 0 )
		{
			m_bMarquee = m_pCurrentSceneElement->GetBool();
		}
		else if ( Q_stricmp ( pchName, "ambient_color") == 0 )
		{
			SetAmbientColor ( m_pCurrentSceneElement->GetColor() );
		}
		else if ( Q_stricmp ( pchName, "rim_color") == 0 )
		{
			SetRimColor ( m_pCurrentSceneElement->GetColor() );
		}
		else if ( Q_stricmp ( pchName, "rim_boost") == 0 )
		{
			SetRimBoost (  m_pCurrentSceneElement->GetFloat() );
		}
		else if ( Q_stricmp ( pchName, "key_color") == 0 )
		{
			SetKeyColor ( m_pCurrentSceneElement->GetColor());
		}
		else if ( Q_stricmp ( pchName, "key_boost") == 0 )
		{
			SetKeyBoost (  m_pCurrentSceneElement->GetFloat() ); 
		}
		else if ( Q_stricmp ( pchName, "fov") == 0 )
		{
			SetFov (  m_pCurrentSceneElement->GetFloat() ); 
		}

		m_pCurrentSceneElement = m_pCurrentSceneElement->GetNextKey();
	}

	if ( !m_pCurrentSceneElement )
	{
		if ( m_bSelfDelete )
		{
			MarkForDeletion();
		}
		else
		{
			m_pCurrentSceneElement = m_pFirstSceneElement;
		}
	}
}

void StoryScenePanel::SetSceneBackground( const char *pchBackgroundPrefix )
{
	m_pBackgroundImage->SetImage( VarArgs( "storyscene/%s_background", pchBackgroundPrefix ) );
}


void StoryScenePanel::SetSceneBorder( const char *pchBorderPrefix )
{
#ifdef STORY_BORDERS
	m_pBottomBorderImage->SetImage( VarArgs( "storyscene/%s_border_bottom", pchBorderPrefix ) );
	m_pLeftBorderImage->SetImage( VarArgs( "storyscene/%s_border_left", pchBorderPrefix ) );
	m_pRightBorderImage->SetImage( VarArgs( "storyscene/%s_border_right", pchBorderPrefix ) );
#endif
}

void StoryScenePanel::SetSceneTitle( const char *pchTitle )
{
	m_pTitleLabel->SetText( pchTitle );
	m_pTitleLabel->SizeToContents();

	int nPosX, nPosY;
	m_pTitleLabel->GetPos( nPosX, nPosY );

	m_pTitleLabel->SetPos( ( m_bMarquee ? GetWide() : 20 ), nPosY );
}

void StoryScenePanel::SetActorModel( int nActor, const char *pchModel )
{
	if ( pchModel == NULL || pchModel[ 0 ] == '\0' )
	{
		m_pActorModelPanel[ nActor ]->m_bShouldPaint = false;
		return;
	}

	m_pActorModelPanel[ nActor ]->SetMDL( pchModel );
	m_pActorModelPanel[ nActor ]->m_bShouldPaint = true;
}

void StoryScenePanel::SetActorAnimation( int nActor, const char *pchAnimation )
{
	m_pActorModelPanel[ nActor ]->SetModelAnim( pchAnimation );
}

void StoryScenePanel::SetCameraPosition( int nCamera, const Vector &vPosition )
{
	m_vCameraPosition[ nCamera ] = vPosition;
}

void StoryScenePanel::SetCameraAngles( int nCamera, const QAngle &angAngles )
{
	m_angCameraAngles[ nCamera ] = angAngles;
}

void StoryScenePanel::SetAmbientColor( Color ambientColor )
{
	m_cAmbient = ambientColor;
}

void StoryScenePanel::SetKeyColor( Color keyColor )
{
	m_cKey = keyColor;
}

void StoryScenePanel::SetKeyBoost( float keyBoost)
{
	m_fKeyBoost = keyBoost;
}

void StoryScenePanel::SetRimColor( Color rimColor )
{
	m_cRim = rimColor;
}

void StoryScenePanel::SetRimBoost( float rimBoost)
{
	m_fRimBoost = rimBoost;
}

void StoryScenePanel::SetFov( int fov )
{
	m_pActorModelPanel[0]->SetCameraFOV( fov );
}

void StoryScenePanel::PlaySoundEffect( const char *pchSound )
{
	if ( m_pSoundEffect )
	{
		// Stop already playing sounds
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		controller.SoundDestroy( m_pSoundEffect );
		m_pSoundEffect = NULL;
	}

	if ( pchSound && pchSound[ 0 ] != '\0' )
	{
		CLocalPlayerFilter filter;
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		m_pSoundEffect = controller.SoundCreate( filter, 0, pchSound );
		CSoundEnvelopeController::GetController().Play( m_pSoundEffect, 1.0, 100 );
	}
}

void StoryScenePanel::SetSelfDelete( bool bSelfDelete )
{
	m_bSelfDelete = bSelfDelete;
}

void StoryScenePanel::PlayScene( const char *pchName )
{
	// Reset everything
	m_fNextSceneElementTime = 0.0f;

	SetSceneBackground( "default" );
	SetSceneBorder( "default" );
	SetSceneTitle( "" );
	PlaySoundEffect( NULL );

	for ( int nActor = 0; nActor < STORY_SCENE_NUM_ACTORS; ++nActor )
	{
		SetActorModel( nActor, "" );
	}

	if ( !pchName || pchName[ 0 ] == '\0' )
		return;

	// Play the scene
	m_pFirstSceneElement = g_StoryScenes.FindSceneStart( pchName );
	m_pCurrentSceneElement = m_pFirstSceneElement;

	UpdateScene();
}


static void StorySceneReload_f( const CCommand &args )
{
	g_StoryScenes.ReloadScenes();
}
ConCommand story_scene_reload( "story_scene_reload", StorySceneReload_f, "Set's the position of a story scene camera.\n" );

static void StoryScenePlay_f( const CCommand &args )
{
	StoryScenePanel *pStoryScenePanel = g_pStoryScenePanel;

	if ( !pStoryScenePanel )
	{
		// Throw it up on the HUD
		pStoryScenePanel = new StoryScenePanel( GetClientMode()->GetViewport(), "StoryScenePanel" );
		pStoryScenePanel->SetSelfDelete( true );
	}

	if ( !pStoryScenePanel )
		return;

	if ( args.ArgC() < 2 )
	{
		Msg( "Usage: %s scene_name\n", args.Arg( 0 ) );
		return;
	}

	pStoryScenePanel->PlayScene( args.Arg( 1 ) );
}
ConCommand story_scene_play( "story_scene_play", StoryScenePlay_f, "Set's the position of a story scene camera.\n" );
