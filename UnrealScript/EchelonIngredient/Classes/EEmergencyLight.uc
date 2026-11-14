class EEmergencyLight extends EGameplayObjectLight
	native;

struct native stDefaultLightSetting
{
	var byte DefaultSpecularBrightness;
	var byte DefaultLightSpecularHue;
	var byte DefaultLightBrightness;
	var() byte DefaultLightHue;
	var() byte DefaultLightSaturation;
	var byte __Pad0, __Pad1, __Pad2; // fixes #19815
};

var() stDefaultLightSetting			EmergencyLightSetting;
var() bool							bEmergencyMode;
var() float							fBrightnessMult,
									fSpecularMult;
var array<stDefaultLightSetting>	InitialSettings;

native(1335) final function EmergencyLighting(bool bOn);

function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
{
	switch (EventID)
	{
		case 'Toggle':
			EmergencyLighting(!bEmergencyMode);
			break;
		case 'Activate':
			EmergencyLighting(true);
			break;
		case 'Deactivate':
			EmergencyLighting(false);
			break;
		default:
			Super.Trigger(Other, EventInstigator, EventID);
	}
}

cpptext
{
	virtual void PostLoad();
	virtual void PreBeginPlay();
	virtual void PostBeginPlay();
	virtual void PostPropEditChange(FName ChangedProp);
	void EmergencyLighting( const UBOOL &bOn );
}

