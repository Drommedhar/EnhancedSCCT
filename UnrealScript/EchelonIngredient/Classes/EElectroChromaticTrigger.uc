class EElectroChromaticTrigger extends ESwitchObject
	native;

struct native sDelayedActor
{
	var() array<EElectroChromaticGlass> Glass;
};

var()	float					TriggerDelay;
var()	array<sDelayedActor>	GlassSet;

var		int		iCurrentSet;
var		int		iTotalGlasses;
var		int		iRemainingGlasses;

native(1070) final function TriggerSet( bool bTranslucent );

event SwitchStart()
{
	// Reset index
	iCurrentSet = -1;
	// Remaining is MAX
	iRemainingGlasses = iTotalGlasses;
	// Remove interaction
	if( Interaction != None )
		Interaction.SetCollision(false);
}

auto state() s_On
{
Begin:
	SwitchStart();

TriggerSet:
	iCurrentSet++;
	if( iCurrentSet >= GlassSet.Length )
		Stop;
	TriggerSet(true);
	Sleep(TriggerDelay);
	Goto('TriggerSet');
}

state() s_Off
{
Begin:
	SwitchStart();

TriggerSet:
	iCurrentSet++;
	if( iCurrentSet >= GlassSet.Length )
		Stop;
	TriggerSet(false);
	Sleep(TriggerDelay);
	Goto('TriggerSet');
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void CheckForErrors();
	void SwitchGlassEnd();
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.AlarmPanel.SCX_AlarmPanel", class'StaticMesh')));
}

defaultproperties
{
    TriggerDelay=0.5000000
    Begin Object Class=ActionComponent Name=ActionComponent6
        Anim="LigtStNmOn2"
        OffsetLoc=(X=0.000000,Y=-40.000000,Z=0.000000)
        Rot=(X=0.000000,Y=1.000000,Z=0.000000)
        NbTriggerLeft=-1
    End Object
    ActionComponent=ActionComponent'EchelonIngredient.ActionComponent6'
}