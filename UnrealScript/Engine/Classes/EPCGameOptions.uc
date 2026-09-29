//=============================================================================
//	created:	2004/09/29 13:16
//	filename: 	EPCGameOptions.uc
//	author:		LPSeguin
//	
//	purpose:	Unreal class managing all user related settings
//				Everything that is not profile related should go here.
//				(note that this replicates the Pandora way of doing settings)
//=============================================================================
class EPCGameOptions extends Object
            config(USER)
			native;

// Display settings
 var config byte     Brightness;		// Values from 0-100
 var config byte     Contrast;			// Values from 0-100

// Sound settings
var config BYTE		VoiceSensibility;	// Values from 0-100
var config BYTE		MusicVolume;		// Values from 0-100
var config BYTE		AmbientVolume;		// Values from 0-100
var config BYTE		SFXVolume;			// Values from 0-100
var config bool		UseVoiceChat;

var config bool		UseOriginalVoices;

cpptext
{
	void ResetDisplay();
	void ResetDisplayAdvanced();
	void ResetSound();
}
