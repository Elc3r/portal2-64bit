#ifndef _STORY_SCENE_PANEL_H
#define _STORY_SCENE_PANEL_H
#ifdef _WIN32
#pragma once
#endif


#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>


#define STORY_SCENE_NUM_ACTORS 2


class ImageButton;
namespace vgui
{
	class Label;
	class ImagePanel;
};

class CASW_Model_Panel;
class KeyValues;


// Shows a scriptable cut scene
class StoryScenePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( StoryScenePanel, vgui::EditablePanel );
public:
	StoryScenePanel( Panel *parent, const char *name );
	virtual ~StoryScenePanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnThink();

	void UpdateScene( void );
	void SetSceneBackground( const char *pchBackgroundPrefix );
	void SetSceneBorder( const char *pchBorderPrefix );
	void SetSceneTitle( const char *pchTitle );
	void SetActorModel( int nActor, const char *pchModel );
	void SetActorAnimation( int nActor, const char *pchAnimation );
	void SetCameraPosition( int nCamera, const Vector &vPosition );
	void SetCameraAngles( int nCamera, const QAngle &angAngles );
	void PlaySoundEffect( const char *pchSound );
	// functions used for setting the scene color
	void SetAmbientColor ( Color ambientColor );
   	void SetKeyColor ( Color keyColor );
	void SetKeyBoost ( float keyBoost );
	void SetRimColor ( Color rimColor );
	void SetRimBoost ( float rimBoost );
	void SetFov ( int fov );

	void SetSelfDelete( bool bSelfDelete );

	void PlayScene( const char *pchName );

private:
	vgui::ImagePanel *m_pBackgroundImage;
#ifdef STORY_BORDERS
	vgui::ImagePanel *m_pBottomBorderImage;
	vgui::ImagePanel *m_pLeftBorderImage;
	vgui::ImagePanel *m_pRightBorderImage;
#endif

	vgui::Label *m_pTitleLabel;

	CASW_Model_Panel *m_pActorModelPanel[ STORY_SCENE_NUM_ACTORS ];

	Vector m_vCameraPosition[ STORY_SCENE_NUM_ACTORS ];
	QAngle m_angCameraAngles[ STORY_SCENE_NUM_ACTORS ];
	bool m_bMarquee;

	bool m_bSelfDelete;

	// light colors	for the set
	Color m_cAmbient;
	Color m_cRim;
	float m_fRimBoost;
	Color m_cKey;
	float m_fKeyBoost;

	KeyValues *m_pFirstSceneElement;
	KeyValues *m_pCurrentSceneElement;
	float m_fNextSceneElementTime;

	// Hack, we need this so we can stop sounds
	CSoundPatch* m_pSoundEffect;
};

extern StoryScenePanel *g_pStoryScenePanel;


#endif // _STORY_SCENE_PANEL_H