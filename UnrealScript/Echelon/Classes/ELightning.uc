class ELightning extends Emitter
    native
    DontSortProp
	showcategories(Sound)
    ;


var() array<ELight>     ELights;
var() bool              SyncLightsWithFlash;    // editor

var() float             nextRespawnTimer;
var   float             flashTime;
var   float             flashStartup;
var	  PlayerController  LocalPlayer;
var   Actor				SoundPlayer;
var   bool				bUsePawn;

struct native MaskingInterval
{
	var() float		StartTime;
	var() float		EndTime;
	var() ESoundMaskingIntensity Intensity;
};

struct native MaskingArray
{
	var() array<MaskingInterval> MArray;
};

// weather based properties
struct native LightningWeatherProp
{
    var() name              lightningWeatherName;
    var() Range             interval;
    var() float             startupTime;
    var() Range             flashDuration;
    var() float             flashStartupTime;
    var() export editinline ERandomSoundEvent oneShotSounds;
    var() float             soundDelay;
	var() array<MaskingArray> MaskingIntervals;
	var   int				SoundPlayed;
};

var() int                           currentPropIdx;
var() array<LightningWeatherProp>   weatherPropArray;

struct native LightningEdLight
{
    var ELight  elight;
    var byte    initialType;
};
var array<LightningEdLight> ed_ELights;


cpptext
{
    virtual void PostLoad();
    virtual void PostBeginPlay();
    virtual void PostEditChange();
    virtual void PostScriptDestroyed();
	virtual void PreBuild();
	virtual void PostBuild();
    virtual void ApplyWeather( FWeatherState *_ws );
    virtual void Respawn();
    virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
    virtual int  Flash( FLOAT _dt );
    void         SwitchAttachedLights( UBOOL _On );
    FLightningWeatherProp *  CurrentProp()     { return Prop( currentPropIdx ); }
    FLightningWeatherProp *  Prop(int i)       { if ( i >= 0 && i < weatherPropArray.Num() ) return &weatherPropArray(i); return NULL; }
}

defaultproperties
{
    SyncLightsWithFlash=True
    weatherPropArray(0)=(interval=(Min=2.000000,Max=5.000000),flashDuration=(Min=1.000000,Max=1.000000),soundDelay=2.000000)
    AutoDestroy=False
    GlobalOffsetRange=(X=(Min=-500.000000,Max=500.000000),Y=(Min=-500.000000,Max=500.000000))
}
