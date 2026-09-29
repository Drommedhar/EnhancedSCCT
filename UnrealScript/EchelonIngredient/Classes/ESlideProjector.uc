class ESlideProjector extends EGameplayObjectLight;

var() EProjectorScreen	ProjectorScreen;

function Trigger( actor Other, pawn EventInstigator, optional Name EventID  )
{
	// Manage trigger from SwitchObject
	switch( EventID )
	{
	case 'Toggle':
		if( ProjectorScreen != None )
			ProjectorScreen.NextSlide();
		return;
	}

	Super.Trigger(Other, EventInstigator, EventID);
}

function TurnOn(optional AIEventType type, optional pawn EventInstigator)
{
	Super.TurnOn(type, EventInstigator);
	if( ProjectorScreen != None )
		ProjectorScreen.NextSlide();
}

function TurnOff( AIEventType type, optional pawn EventInstigator )
{
	Super.TurnOff(type, EventInstigator);
	if( ProjectorScreen != None )
		ProjectorScreen.StopSlide();
}

state s_Malfunctioning
{
	Ignores Trigger;
}

event SetDefaults()
{
	Super.SetDefaults();
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("03_Bank_OBJ.Electronics.2ndFlrSec_Projector_BNK", class'StaticMesh')));
}

defaultproperties
{
    MalfunctionTime=10.000000
    bShatterable=False
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Electronic_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    StopSoundsWhenKilled=True
    CollisionRadius=30.000000
    CollisionHeight=5.000000
    HeatIntensity=0.100000
    InteractionClass=Class'EchelonIngredient.ETriggerInteraction'
}
