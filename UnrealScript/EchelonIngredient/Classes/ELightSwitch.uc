class ELightSwitch extends ESwitchObject;

var	EGameplayObject	Button;
var	StaticMesh		ButtonMesh;
var vector			ButtonOffset;

function PostBeginPlay()
{
    local int i;

	Button = spawn(class'EGameplayObject', self,, ToWorld(ButtonOffset));
	if( Button == None )
		log("Problem with ELightSwitch"@self@"spawning button");
	Button.SetCollision(false);
	Button.SetStaticMesh(ButtonMesh);
	Button.SetBase(self);

	if( TriggeredObjects.Length == 0 )
    {
		Log(self$" should have at least one light attached to");
    }
    else // Remove for retail!
    {
        // 
        for( i=0; i<TriggeredObjects.Length; i++ )
        {
            if( TriggeredObjects[i] != None && TriggeredObjects[i].bIsEchelonLight )
                log(self@"links directly to"@TriggeredObjects[i]@". Switches should link to the EGamplayObjectLight instead");
        }
    }

	Super.postBeginPlay();
}

function Destroyed()
{
	if( Button != None )
		Button.Destroy();
	Super.Destroyed();
}

auto state s_On
{
	function BeginState()
	{
		Button.SetRelativeRotation(Rot(0,0,0));
		Super.BeginState();
	}
}

state s_Off
{
	function BeginState()
	{
		Button.SetRelativeRotation(Rot(-16383,0,0));
		Super.BeginState();
	}
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.LightSwitch.SCX_LightSwitch", class'StaticMesh')));
	if(ButtonMesh == None || ButtonMesh.Name == 'g_o')
		ButtonMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.LightSwitch.SCX_LightSwitch_Switch", class'StaticMesh'));
}

defaultproperties
{
    bCheckSum=false
    TurnOnEvent=Sound'FisherFoley.Play_LightOnOff'
    TurnOffEvent=Sound'FisherFoley.Play_LightOnOff'
    CollisionRadius=2.0000000
}