//=============================================================================
// EPlayerInfo : profile info
//=============================================================================
class EPlayerInfo extends Actor 
	native;

//LPSEGUIN: For PC, this structure will only be used for data that needs to be know by the
//			other networked computer.
//			Local machine settings go in EPCGameOptions while local profile settings
//			go in UProfileInfoPC

var string PlayerName;
var byte PlayerID;
//var bool bControllerVibration;
//var bool bInvertMouseUp;
//var bool bInvertMouseSide;
//var float MouseSensitivity;
//var int    MusicVol;
//var int    VoiceVol;
//var int    SfxVol;
//var int    AmbVol;
//var bool bShowCommunications;
//var bool   VoiceOriginal; //DG - to be commented
//var int ViewportResX;
//var int ViewportResY;

defaultproperties
{
    bHidden=true
}