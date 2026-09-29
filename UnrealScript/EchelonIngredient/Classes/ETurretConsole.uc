class ETurretConsole extends EGameplayObject
	native;

var() ETurret	Turret;
var() int		LapScreenMaterialIndex;
var() Material	LapScreenSaver,
				LapScreenEngage,
				LapScreenOff,
				LapScreenMalfunction;
var() float		PowerSaveAfter;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	if( LapScreenSaver != None && PowerSaveAfter > 0 )
		Timer();
}

function Trigger( Actor Other, Pawn EventInstigator, optional Name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);

	if( Turret != None )
		Turret.Console = self;

	// Reset saver timer
	if( LapScreenSaver != None && PowerSaveAfter > 0 )
		SetTimer(PowerSaveAfter, false);
	// Remove screen saver
	Skins.Remove(0, Skins.Length);
}

function Timer()
{
	Change(LapScreenSaver);
}

function Change( Material newMat )
{
	Skins[LapScreenMaterialIndex] = newMat;
}

auto state s_On
{
Begin:
	Change(None);
}

state s_Off
{
	function BeginState()
	{
		bEEVActive = false;
	}
	function EndState()
	{
		bEEVActive = true;
	}

Begin:
	Change(LapScreenOff);
}

state s_Malfunctioning
{
	function BeginState()
	{
		Super.BeginState();
		if( Turret != None )
			Turret.Malfunction();
		Change(LapScreenMalfunction);
	}
	function EndState()
	{
		Super.EndState();
		if( Turret != None )
			Turret.ReturnFromMalfunctionning();
		// Remove screen saver
		Skins.Remove(0, Skins.Length);
	}
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.Turret.SCX_TurretLaptop", class'StaticMesh')));

	if(LapScreenOff == None)
		LapScreenOff = SCX_basic_material(DynamicLoadObject("Ingredients_Tex.TurretLaptop.SCX_TurretLP_OFF", class'SCX_basic_material'));

	if(LapScreenMalfunction == None)
		LapScreenMalfunction = SCX_glow_material(DynamicLoadObject("Ingredients_Tex.TurretLaptop.SCX_TurretLP_MalFunc", class'SCX_glow_material'));

	if(LapScreenEngage == None)
		LapScreenEngage = SCX_combine_material(DynamicLoadObject("Ingredients_Tex.TurretLaptop.SCX_TurretLP_Engage", class'SCX_combine_material'));
}
cpptext
{
	virtual void Hacked( const eGOMsgEvent &event, AEPlayerController *hacker );
	virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
}

defaultproperties
{
    LapScreenMaterialIndex=1
    PowerSaveAfter=5.000000
    eEEVAction=eEEVActions_DistanceHack
    eHackingLevel=HDIFF_2
    bEEVActive=True
    bElectricObject=True
    bIgnoreOCP=False
    bDamageable=False
    ColType=CT_VisualMesh
    ColFlagPlayer=ECF_Block
    ColFlagNPC=ECF_Block
    ColFlagNPCShot=ECF_Block
    InteractionClass=Class'EchelonIngredient.ETurretInteraction'
}
