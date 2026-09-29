class EZoneInfo extends ZoneInfo
	native
	placeable;

#exec Texture Import File=..\Engine\Textures\ZoneInfo_start.pcx Name=S_ZoneInfoStart Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ZoneInfo_stop.pcx Name=S_ZoneInfoStop Mips=Off MASKED=1 NOCONSOLE

// weather properties
struct native ZoneInfoWeatherProp
{
    var() name                          zoneInfoWeatherName;
    var() Sound                         sounds[4];
    var() int                           ambianceStartupTime;
    var() stPatternEvent				PatternEvent;
};
var(Weather) array<ZoneInfoWeatherProp>     weatherPropArray;
var(Weather) transient int                  currentPropIdx;
var          transient int                  ambianceSwitchTime;

var(Sound)(Music) SoundData bool StartExploMusicWhenEntering;
var(Sound)(Music) SoundData bool StopExploMusicWhenEntering;
var(Sound)(Music) SoundData bool PlayStress;
var(Sound)(Music) SoundData bool PlayStressHigh;
var(Sound)(Music) SoundData bool PlayFight;
var(Sound)(Music) SoundData bool PlayFisherFight;
var(Sound)(Music) SoundData bool SwitchExplorationMusics;
var(Sound)(Music) SoundData float MusicDelay;
var(Sound)(Music) SoundData float FadeInExplo;
var(Sound)(Music) SoundData ESoundFadeType FadeInType;

cpptext
{
	int     GetIndexWithOcclusion();
    void    ApplyWeather( FWeatherState *_ws );
    void    TickWeather( FLOAT _dt, FWeatherState *_ws );
    FZoneInfoWeatherProp *  CurrentProp()     { return Prop( currentPropIdx ); }
    FZoneInfoWeatherProp *  Prop(int i)       { if ( i >= 0 && i < weatherPropArray.Num() ) return &weatherPropArray(i); return NULL; }
	void    PostEditChange();
}

event ActorEntered( actor Other )
{
	local EZoneInfo ZI;
	local EchelonLevelInfo linfo;
	Super.ActorEntered( Other );

	if( Other.bIsPlayerPawn )
	{
		linfo = EchelonLevelInfo(Level);
		linfo.NotifyVisitedZone(self);

		if( linfo.MusicObj != None )
		{
			if ( StartExploMusicWhenEntering || StopExploMusicWhenEntering )
			{
				if ( StartExploMusicWhenEntering )
				{
					linfo.MusicObj.SetExplorationMode( true, FadeInExplo, FadeInType, MusicDelay );
				}
				else if ( StopExploMusicWhenEntering )
				{
					linfo.MusicObj.SetExplorationMode( false, 0.0f, FADE_LINEAR, MusicDelay );
				}
			}

			linfo.MusicObj.SetFlags( PlayStress, PlayStressHigh, PlayFight, PlayFisherFight, SwitchExplorationMusics );
		}
	}
}



event Tick(float DeltaSeconds)
{
	Super.Tick(DeltaSeconds);	
}

defaultproperties
{
    PlayStress=True
    PlayStressHigh=True
    PlayFight=True
    FadeInExplo=1.000000
    FadeInType=FADE_LOG
}
