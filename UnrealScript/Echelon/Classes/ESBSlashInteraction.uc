class ESBSlashInteraction extends EInteractObject
	placeable
	native;

var() ESoftBodyActor ToBeSlashed;

function PostBeginPlay()
{
	SetCollisionSize(40, 87.5);
}

function bool IsAvailable()
{
	local float bottomInt;
	local float bottomPawn;

	bottomInt = Location.Z - CollisionHeight;
	bottomPawn = InteractionPlayerController.Pawn.Location.Z  - InteractionPlayerController.Pawn.CollisionHeight;

	return(	ToBeSlashed != None &&
			!ToBeSlashed.slashed &&
			(bottomInt > (bottomPawn - 20.0)) &&
			(bottomInt < (bottomPawn + 20.0)));
}

function string	GetDescription()
{
	if(ToBeSlashed == None)
		return "No Material To Cut";
	else
		return Localize("Interaction", "CutMaterial", "Localization\\HUD");
}

function SetInteractLocation( Pawn InteractPawn )
{
	InteractPawn.m_locationStart = InteractPawn.Location;
	InteractPawn.m_orientationStart = InteractPawn.Rotation;
	InteractPawn.m_orientationEnd = Rotation;
	if((Vector(Rotation) dot (Location - InteractPawn.Location)) < 0.0)
	{
		InteractPawn.m_locationEnd = ToWorld(tmpVect(InteractPawn.CollisionRadius + 2.0, 0.0, 0.0));
		InteractPawn.m_orientationEnd.Yaw += 32768;
	}
	else
		InteractPawn.m_locationEnd = ToWorld(tmpVect(-InteractPawn.CollisionRadius - 2.0, 0.0, 0.0));
}

function InitInteract( Controller Instigator )
{
	Super.InitInteract(Instigator);

	if(ToBeSlashed != None)
	{
		Instigator.Interaction = self;
		Instigator.GotoState('s_CutSB');
	}
}

function Interact( Controller Instigator )
{	
	Super.Interact(Instigator);

	if(ToBeSlashed != None)
	{
		ToBeSlashed.SBSlash();
		Level.AddChange(self, AI_CHANGED_MATERIAL_CUT);
	}
}

cpptext
{
	virtual EValidToActorReturn ValidToActor(AActor* actor, INT currentStep=0, UBOOL bCheckLuminosity=true, INT* NextStep=NULL );
}

defaultproperties
{
    iPriority=1000
    bDirectional=true
    CollisionRadius=40.0000000
    CollisionHeight=87.5000000
}