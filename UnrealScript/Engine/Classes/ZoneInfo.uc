//=============================================================================
// ZoneInfo, the built-in Unreal class for defining properties
// of zones.  If you place one ZoneInfo actor in a
// zone you have partioned, the ZoneInfo defines the 
// properties of the zone.
// This is a built-in Unreal class and it shouldn't be modified.
//=============================================================================
class ZoneInfo extends Info
	native;

#exec Texture Import File=Textures\ZoneInfo.pcx Name=S_ZoneInfo Mips=Off MASKED=1 NOCONSOLE

//-----------------------------------------------------------------------------
// Zone properties.

var skyzoneinfo SkyZone; // Optional sky zone containing this zone's sky.
var() name ZoneTag;

//-----------------------------------------------------------------------------
// Zone flags.

var() const bool   bFogZone;     // Zone is fog-filled.
var()		bool   bTerrainZone;	// There is terrain in this zone.
var()		bool   bDistanceFog;	// There is distance fog in this zone.
var()		bool   bAmbientHeat;	// There is ambient heat in this zone.

var(Advanced) bool bUsePortalFix;
// ***********************************************************************************************
// * BEGIN UBI MODIF 
// * dchabot (12 nov. 2001)
// ***********************************************************************************************
var()		bool	bFlashlightZone;	// NPCs should use flashlights when in this zone
var(Camera)	EVolumeSize VolumeSize;
var() array<Actor>				CustomEchelonLightExclusion;
// ***********************************************************************************************
// * END UBI MODIF 
// * dchabot (12 nov. 2001)
// ***********************************************************************************************
var const array<TerrainInfo> Terrains;
var const array<EOceanInfo>  Oceans;

//-----------------------------------------------------------------------------
// Zone light.
var float OldFogStart;
var float OldFogEnd;
var float OldFogDensity;

var float DiffFogStart;
var float DiffFogEnd;		
var float DiffFogDensity;

var float fTargetDelay;
var float fEndTime;	

var(ZoneLight) float AmbientHeatLevel;
var(ZoneLight) byte AmbientBrightness, AmbientHue, AmbientSaturation;
var(ZoneLight) bool bCharAmbient;
var(ZoneLight) byte CharAmbientBrightness, CharAmbientHue, CharAmbientSaturation;

var(ZoneLight) color DistanceFogColor;
var(ZoneLight) float DistanceFogStart;
var(ZoneLight) float DistanceFogEnd;
var(ZoneLight) byte DistanceFogDensity;
var(ZoneLight) byte FogNoiseIntensity;

var(ZoneLight) const texture EnvironmentMap;
var(ZoneLight) float TexUPanSpeed, TexVPanSpeed;
var(ZoneLight) byte NoLightEnvBrightness;
var(ZoneLight) Material SpotVolumeMaterial;  // material used for spotlight volumes
var            int	DynamicLightCount;
var            int	ActiveLightCount;
var			float	EnteredTime;

var array<ZoneInfo> InvisibleZones;
var array<ZoneInfo> ExclusionZones;

var(Sound) SoundData array<Sound> m_EnterSounds;
var(Sound) SoundData array<Sound> m_ExitSounds;
var(Sound) SoundData ESoundSlot Sound_type;
var(Sound) SoundData bool InteriorZone;
var(Sound) SoundData bool RoofZone;
var(Sound) SoundData Sound AmbianceSounds[4];
var(Sound) SoundData float AmbianceVolumeLevel;
var(Ocean)	bool hideOcean;
var(DL)	bool alwaysLoaded;
var(Sound) SoundData EReverbType ReverbEffect;

var(AI)	   array<ZoneInfo> ForcedHearingZones;
var()	   Sound		   LocalizedSound;
var(DL)    int             EstimateTextureKb;
var(Weather) bool           bAffectedByWeather;

/*var()  EDeepWaterInfo VisibleDeepWater;*/

//=============================================================================
// Iterator functions.

// Iterate through all actors in this zone.
native(308) final iterator function ZoneActors( class<actor> BaseClass, out actor Actor );

function LinkToSkybox()
{
	local skyzoneinfo TempSkyZone;

	// SkyZone.
	foreach AllActors( class 'SkyZoneInfo', TempSkyZone, '' )
		SkyZone = TempSkyZone;
}

//=============================================================================
// Engine notification functions.

function PreBeginPlay()
{
	Super.PreBeginPlay();

	// call overridable function to link this ZoneInfo actor to a skybox
	LinkToSkybox();
}

native(309) final function SetDynamicPermeating( );

// When an actor enters this zone.
event ActorEntered( actor Other )
{
    local INT iSoundNb;

	if ( Other.bIsPawn )
		VerifyOcclusion();

	if (Other.bIsPlayerPawn)
	{
		EnteredTime = Level.TimeSeconds;
		Other.SetReverbEffect(ReverbEffect);
	}

    if ((Other.bIsPlayerPawn) &&
        (m_EnterSounds.Length != 0))
    {
        for(iSoundNb = 0; iSoundNb < m_EnterSounds.Length; iSoundNb++)
        {
            PlaySound(m_EnterSounds[iSoundNb], Sound_type);
        }
    }

}

// When an actor leaves this zone.
event ActorLeaving( actor Other )
{
    local INT iSoundNb;

    if ((Other.bIsPlayerPawn) &&
        (m_ExitSounds.Length != 0))
    {
        for(iSoundNb = 0; iSoundNb < m_ExitSounds.Length; iSoundNb++)
        {
            PlaySound(m_ExitSounds[iSoundNb], Sound_type);
        }
    }

	if (Other.bIsPlayerPawn)
	{
		if ( MaskingIntensity != SM_NoMasking )
			AddMaskingFadeOut();
	}
}




event SetDistanceFog(float _fStartDist, float _fEndDist, float _fDensity, float _fTargetDelay)
{
	if( _fTargetDelay > 0.0f )
	{
		OldFogStart		= DistanceFogStart;
		OldFogEnd		= DistanceFogEnd;
		OldFogDensity	= DistanceFogDensity;

		DiffFogStart	= _fStartDist - DistanceFogStart;
		DiffFogEnd		= _fEndDist - DistanceFogEnd;
		DiffFogDensity	= _fDensity - DistanceFogDensity;

		fTargetDelay	= _fTargetDelay;
		fEndTime		= Level.TimeSeconds + _fTargetDelay;
	}
	else
	{
		DistanceFogStart	= _fStartDist;
		DistanceFogEnd		= _fEndDist;
		DistanceFogDensity	= _fDensity;
	}
}


event Tick(float DeltaSeconds)
{
	local float Status;

	if( fTargetDelay > 0.0f )
	{
		Status = 1.0f - ((fEndTime - Level.TimeSeconds) / fTargetDelay);

		if( Status >= 1.0f )
		{
			Status=1.0f;
			fTargetDelay=0.0f;
		}

		DistanceFogStart	= OldFogStart +	(Status*DiffFogStart);
		DistanceFogEnd		= OldFogEnd + (Status*DiffFogEnd);
		DistanceFogDensity	= OldFogDensity + (Status*DiffFogDensity);
	}
}

defaultproperties
{
    AmbientSaturation=255
    CharAmbientSaturation=255
    DistanceFogColor=(B=128,G=128,R=128)
    DistanceFogStart=3000.000000
    DistanceFogEnd=8000.000000
    DistanceFogDensity=255
    FogNoiseIntensity=255
    TexUPanSpeed=1.000000
    TexVPanSpeed=1.000000
    NoLightEnvBrightness=255
    Sound_type=SLOT_Ambient
    InteriorZone=True
    ReverbEffect=REV_PaddedCell
    bNoDelete=True
    Texture=Texture'Engine.S_ZoneInfo'
}
