//
// NOTE: Source has a bunch of windows SDK headers checked in to the dx9sdk directory.
// This file is here to isolate dependencies on the newer version of the windows SDK
// NOTE: This code only applies to VISTA and greater

#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>

HRESULT SetupWindowsMixerPreferences( float flMasterVolume = 1.0f, bool bDuckingOptOut = true )
{
	HRESULT hr = S_OK;

	IMMDeviceEnumerator* pDeviceEnumerator = NULL;
	IMMDevice* pEndpoint = NULL;
	IAudioSessionManager2* pSessionManager2 = NULL;
	IAudioSessionControl* pSessionControl = NULL;
	IAudioSessionControl2* pSessionControl2 = NULL;


	//  Start with the default endpoint.

	hr = CoCreateInstance( __uuidof(MMDeviceEnumerator), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDeviceEnumerator) );

	if ( SUCCEEDED( hr ) )
	{
		hr = pDeviceEnumerator->GetDefaultAudioEndpoint( eRender, eConsole, &pEndpoint);
		pDeviceEnumerator->Release();
		pDeviceEnumerator = NULL;
	}

	// Activate session manager.
	if (SUCCEEDED(hr))
	{
		hr = pEndpoint->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, NULL, reinterpret_cast<void **>(&pSessionManager2) );
		if ( !SUCCEEDED( hr ) )
		{
			// probably on vista, get the regular session manager
			IAudioSessionManager *pSessionManager = NULL;
			HRESULT hrVista = pEndpoint->Activate(__uuidof(IAudioSessionManager), CLSCTX_INPROC_SERVER, NULL, reinterpret_cast<void **>(&pSessionManager) );
			if ( SUCCEEDED( hrVista ) )
			{
				ISimpleAudioVolume *pSimpleVolume = NULL;
				HRESULT hrVolume = pSessionManager->GetSimpleAudioVolume( NULL, 0, &pSimpleVolume );
				if ( SUCCEEDED( hrVolume ) )
				{
					pSimpleVolume->SetMasterVolume( flMasterVolume, NULL );
					pSimpleVolume->Release();
				}
				pSessionManager->Release();
				pSessionManager = NULL;
			}
		}
		pEndpoint->Release();
		pEndpoint = NULL;
	}

	if ( SUCCEEDED( hr ) )
	{
		hr = pSessionManager2->GetAudioSessionControl(NULL, 0, &pSessionControl);
		if ( SUCCEEDED( hr ) )
		{
			ISimpleAudioVolume *pSimpleVolume = NULL;
			HRESULT hrVolume = pSessionManager2->GetSimpleAudioVolume( NULL, FALSE, &pSimpleVolume );
			if ( SUCCEEDED( hrVolume ) )
			{
				pSimpleVolume->SetMasterVolume( flMasterVolume, NULL );
				pSimpleVolume->Release();
			}
		}

		pSessionManager2->Release();
		pSessionManager2 = NULL;
	}

	if ( SUCCEEDED( hr ) )
	{
		hr = pSessionControl->QueryInterface( __uuidof(IAudioSessionControl2), (void**)&pSessionControl2 );

		pSessionControl->Release();
		pSessionControl = NULL;
	}

	//  Sync the ducking state with the specified preference.

	if ( SUCCEEDED( hr ) )
	{
		if (bDuckingOptOut)
		{
			hr = pSessionControl2->SetDuckingPreference(TRUE);
		}
		else
		{
			hr = pSessionControl2->SetDuckingPreference(FALSE);
		}
		pSessionControl2->Release();
		pSessionControl2 = NULL;
	}
	return hr;
}

