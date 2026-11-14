class EFlareLight extends ELight;

var EFlare flare;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	flare = EFlare(Owner);
}

function Tick(float DeltaTime)
{
	Super.Tick(DeltaTime);
	Region.Zone.SetDynamicPermeating();
}


function Timer()
{
	GotoState('s_Dying');
}

state s_Dying
{
	function Tick(float deltaTime)
	{
		local byte prev;
		prev = LightBrightness;
		LightBrightness -= default.LightBrightness * deltaTime;
		if (LightBrightness > prev)
			Destroy();
		else
			Region.Zone.SetDynamicPermeating();
	}

begin:
	flare.StopEffect();
	//Only NPCs can have flare
	if (flare.Owner != None)
		EAIController(flare.owner).NotifyFlareLightOut();
}

defaultproperties
{
    FlickerMinIntensity=0
    LightType=LT_Flicker
    bEnableSpecular=False
    LightEffect=LE_EPP_Omni
    bForceLightInclusion=True
    LightHue=35
    LightSaturation=120
    bDynamicLight=True
    bNoDelete=False
}
