class EDualLock extends EGameplayObject
	native;

enum eTelemetricLockType
{
	eTELELOCK_Undefined,
	eTELELOCK_Receiver,
	eTELELOCK_Emitter,
};

var()	EDualLock			LinkedLock;
var()	stPickLockInfo		PickLockSetting;
var		eTelemetricLockType	eType;

function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
{
	switch (EventID)
	{
		case 'Toggle':
			Interaction.SetCollision(!Interaction.bUseCollision);
			break;
		case 'Activate':
			Interaction.SetCollision(true);
			break;
		case 'Deactivate':
			Interaction.SetCollision(false);
			break;
		default:
			Super.Trigger(Other, EventInstigator, EventID);
	}
}

event SetDefaults()
{
	Super.SetDefaults();
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("03_Bank_OBJ.Details.Vault_KeyHole_BNK", class'StaticMesh')));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void CheckForErrors();
}

defaultproperties
{
    PickLockSetting=(Combinaison[0]=PL_UpLeft,Combinaison[1]=PL_UpLeft,Combinaison[2]=PL_UpLeft,Combinaison[3]=PL_UpLeft,Combinaison[4]=PL_UpLeft,Combinaison[5]=PL_UpLeft,TimePerQuadrant=1.000000,TiltPerQuadrant=2,MoveThreshold=0.300000)
    bDamageable=False
    CollisionRadius=10.000000
    CollisionHeight=20.000000
    InteractionClass=Class'EchelonIngredient.ETelemetricLockInteraction'
}
