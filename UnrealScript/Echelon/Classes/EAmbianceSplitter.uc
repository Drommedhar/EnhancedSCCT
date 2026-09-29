class EAmbianceSplitter extends Actor
	native
	placeable
	SoundActor;

#exec Texture Import File=..\Engine\Textures\ic_speaker_volume_X.pcx Name=ic_V_X Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_speaker_volume_Y.pcx Name=ic_V_Y Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_speaker_volume_Z.pcx Name=ic_V_Z Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_speaker_ambiance_X.pcx Name=ic_X Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_speaker_ambiance_Y.pcx Name=ic_Y Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_speaker_ambiance_Z.pcx Name=ic_Z Mips=Off MASKED=1 NOCONSOLE

var(Sound) array<ZoneInfo>	ZonesA;
var(Sound) array<ZoneInfo>	ZonesB;
var(Sound) array<Actor>	LinkedDoors;
var(Sound) float	AmbianceRadiusA;
var(Sound) float	AmbianceRadiusB;
var(Sound) float	FadeInTimeA;
var(Sound) ESoundFadeType FadeInCurveA;
var(Sound) float	FadeOutTimeA;
var(Sound) ESoundFadeType FadeOutCurveA;
var(Sound) float	Minimum_dBValueA;
var(Sound) float	MinimumDoor_dBValueA;
var(Sound) float	FadeInTimeB;
var(Sound) ESoundFadeType FadeInCurveB;
var(Sound) float	FadeOutTimeB;
var(Sound) ESoundFadeType FadeOutCurveB;
var(Sound) float	Minimum_dBValueB;
var(Sound) float	MinimumDoor_dBValueB;
var(Sound) ESplitterType SplitterType;
var(Sound) float	Door_dBPad;
var(Sound) ESoundOccluderType	AmbianceFilterPreset;
var(Sound) bool		VolumeSplitter;

cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
	void PostEditChange();
#endif
}

defaultproperties
{
    AmbianceRadiusA=700.000000
    AmbianceRadiusB=700.000000
    FadeInTimeA=1.500000
    FadeOutTimeA=8.000000
    FadeOutCurveA=FADE_LOG
    Minimum_dBValueA=-10.000000
    MinimumDoor_dBValueA=-5.000000
    FadeInTimeB=1.500000
    FadeOutTimeB=8.000000
    FadeOutCurveB=FADE_LOG
    Minimum_dBValueB=-10.000000
    MinimumDoor_dBValueB=-5.000000
    bHidden=True
    Texture=Texture'Echelon.ic_V_X'
}
