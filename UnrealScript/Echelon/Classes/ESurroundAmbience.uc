class ESurroundAmbience extends Actor
		native;

var ESpeaker Speakers[8];
var BOOL bInit, bBasicSet03, RenderDebugOk;
var ZoneInfo CurrZone, LastZone;
var float CurrFadeIn, CurrFadeOut;
var ESoundFadeType CurveFadeIn, CurveFadeOut;
var float Min_dB, MinDoor_dB, DoorPad_dB, CurrentZoneVolume, CurrentOcclusionValue;
var EBaseDoor DM;
var EAmbianceSplitter AS;
var array<EBaseDoor> RegisteredDoors;
var array<EAmbianceSplitter> RegisteredAS;
var ESoundOccluderType AmbiancePreset;

native(1628) final function PlayOn4Speakers( Sound S1, Sound S2, Sound S3, Sound S4 );

function PlayOneShot( Sound OneShot, Actor Act )
{
	if ( !Act.bRemote )
		Act.PlaySound( OneShot, SLOT_40Amb );
}

function PlayOnFourSpeakers( Sound S1, Sound S2, Sound S3, Sound S4 )
{
	PlayOn4Speakers( S1, S2, S3, S4 );
}

cpptext
{
	virtual UBOOL Tick( FLOAT DeltaTime, ELevelTick TickType );
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif

	PROTECTABLE_FUNCTION virtual void PostBeginPlay();
	UBOOL IsInZone(TArray<AZoneInfo*> Zones);
	void SetClosestSpeakers(AEAmbianceSplitter* AS, AEBaseDoor* DM);
	AActor* GetNearestAmbianceSplitter();
	void ComputeOcclusionValue(float fWanted, bool bInside);
}

defaultproperties
{
    bHidden=true
}