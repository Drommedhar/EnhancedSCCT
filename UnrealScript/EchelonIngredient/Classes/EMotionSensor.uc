class EMotionSensor extends ESwitchObject
	native;

enum eMotionType
{
	MST_Standard,
	MST_Door,
};

enum eMotionDetectionType
{
	MSDT_All,
	MSDT_Npc,
	MSDT_Player,
};

enum eMotionLightState
{
	EMOTIONSTATE_Off,
	EMOTIONSTATE_On,
	EMOTIONSTATE_OnDetected,
};

var()(Detection)	INT			DetectionAngle;
var					float		DetectionAngleRadian;	// Internal radian value
var()(Detection)	float		DetectionDistance;
var()(Detection)	float		DetectionThreshold;
var()(Detection)	float		DetectionTimer;
var()(Detection)	eMotionType	MotionType;
var()(Detection)	eMotionDetectionType eDetectionType;
var()(Deactivation)	float		DeactivationTime;

// SwitchObject holds the TriggerObjects array + all behavior for Alarm, turn on/off on triggers, eStatus var
// We don't want the turn on/off behavior to trigger all actors, so use this to do it at proper time only
var bool				bRealTrigger;
var Material			GreenGlass;
var eMotionLightState	eLightState;

function TurnLight(eMotionLightState state)
{
	eLightState = state;
	switch (eLightState)
	{
		case EMOTIONSTATE_Off:
			Skins[1] = None;
			break;
		case EMOTIONSTATE_On:
			Skins[1] = EchelonLevelInfo(Level).Led_Red_ON;
			break;
		case EMOTIONSTATE_OnDetected:
			Skins[1] = GreenGlass;
			break;
	}
}

event Detection()
{
	GotoState(, 'Detection');
}

auto state() s_On
{
	function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
	{
		Super.Trigger(Other, EventInstigator, EventID);
		if (EventID == 'EVENT_OpenDoors')
		{
			// Fake a trigger from patterns
			bRealTrigger = true;
			TriggerAll();
			bRealTrigger = false;
			// Light me up!
			Detection();
		}
	}

Detection:
	TurnLight(EMOTIONSTATE_OnDetected);
	Sleep(DetectionTimer);
Begin:
	TurnLight(EMOTIONSTATE_On);
}

state() s_Off
{
	function BeginState()
	{
		Super.BeginState();
		TurnLight(EMOTIONSTATE_Off);
	}
	function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
	{
		Super.Trigger(Other, EventInstigator, EventID);
		if (EventID == 'Activate')
			Detection();
	}

Begin:
	if (DeactivationTime <= 0)
		Stop;
	Sleep(DeactivationTime);
	GotoState('s_On');
}

event SetDefaults()
{
	Super.SetDefaults();
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.MotionDetector.SCX_MotionDetector", class'StaticMesh')));
	if (GreenGlass == None)
		GreenGlass = Material(DynamicLoadObject("Ingredients_Tex.MotionDetector.SCX_MotionDetector_Glass_Green", class'Material'));
}

cpptext
{
	virtual void Spawned();
	virtual void PostPropEditChange(FName ChangedProp);
	virtual void PostBeginPlay();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual void CheckForErrors();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	virtual void TriggerAll();
	void RefreshDetectionRadius();
    virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
}

defaultproperties
{
    DetectionAngle=360
    DetectionDistance=200.000000
    DetectionThreshold=100.000000
    DetectionTimer=3.000000
    bCheckSum=False
    bEEVActive=False
    bUseSimpleCol=True
    bDynSkinOverwrite=True
    ColFlagPlayer=ECF_Detect
    ColFlagNPC=ECF_Detect
    ColFlagProj=ECF_Detect
    InteractionClass=None
}
