class ESoftBodyActor extends Actor native;

enum SBType //For Sound
{
	SB_UnDefined,
	SB_Tent,
	SB_Plastic
};

struct SBAttachment
{
	var()	actor	AttachedActor;
	var()	int		Hook;
	var()	int		TargetX;
	var()	int		TargetZ;
};

struct native SBTwinEdit
{
	var()	int		v1;
	var()	int		v2;
};

var notextexport ESoftBody SoftBody;

var(AI)(TriggerDynamicEvent)	Name	DynamicEventName; //Dynamic Event to trigger if SoftBody slashed

var(SoftBody) array<Actor> NotifyWhenCut;
var(SoftBody) array<SBAttachment> Attach;
var(SoftBody) array<plane> collPlanes;
var(SoftBody) array<RangeVector> collBoxes;
var(SoftBody) array<plane> collSpheres;
var(SoftBody) array<vector> anchorPoints;
var(SoftBody) array<SBTwinEdit> extraTwins;
var(SoftBody) vector Gravity;
var(SoftBody) float friction;
var(SoftBody) float collRepulse;
var(SoftBody) float dragForce;
var(SoftBody) float hitDamping;
var(SoftBody) int	nbIter;
var(SoftBody) int	nbNormalizeIter;
var(SoftBody) int	collSubDiv;
var(SoftBody) bool  collActor;
var(SoftBody) bool  fragile;
var(SoftBody) bool  gravInWorld;
var(SoftBody) bool  attachPreferX;
var(SoftBody) bool  attachFlipZ;
var(SoftBody) bool  CrushDontSlash;
var(Gameplay) bool	bElectric;
var bool  pillsTest;
var bool  slashed;
var bool  bIsCustom;
var(SoftBody) float fragileRadius;
var(SoftBody) SoundData SBType SB_Type;

// wfq : the name list should be removed after all the maps are updated.
var(Display) Light	PerPixelLightsList[4];
var(Display) bool	bDisablePerPixelLights;
var(Display) byte EnvironmentBrightness;
var(Display) byte HDRBrightness;

//Sound
var Sound	PlasticCollisionSnd;
var Sound	ClothCollisionSnd;
var Actor	Holder;

native(1137) final function SBBulletHit(vector Momentum);
native(1138) final function SBExplosionHit(vector Center, vector Momentum);
native(1181) final function SBSlash(optional vector HitLocation);
native(1164) final function RemoveAttach(actor attach);

function PostBeginPlay()
{
	if(bDynamicAvoidance)
		Level.NavObstacles[Level.NavObstacles.Length]=self;	

	Super.PostBeginPlay();
}

function HolderSlash()
{
	if( !slashed )
		SBSlash();
}

function UnRoll()
{
}

function bool IsRolled()
{
	return false;
}

function Trigger( actor Other, pawn EventInstigator, optional name EventID )
{
	switch( EventID )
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
	}
}

event TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	if(DamageType == DM_Crush)
	{
		SBExplosionHit(HitLocation, Momentum);
		if(!slashed && !CrushDontSlash)
			SBSlash();
	}
	else
	{
		SBBulletHit(Momentum);
		if(fragile && !slashed)
			SBSlash(HitLocation);
	}
}

event CollidedBy(Actor Instigator, optional vector HitLocation)
{
	if(fragile && !slashed)
		SBSlash(HitLocation);

	if ( Holder == None && Instigator.bIsPlayerPawn == true && VSize2D(Instigator.Velocity) > 100.0f )
	{
		if ( SB_Type == SB_Plastic && !Instigator.IsPlaying(PlasticCollisionSnd) )	
			Instigator.PlaySound( PlasticCollisionSnd, SLOT_SFXNoOcc );
		else if ( SB_Type == SB_Tent && !Instigator.IsPlaying(ClothCollisionSnd) )
			Instigator.PlaySound( ClothCollisionSnd, SLOT_SFXNoOcc );
	}
}
event Detach(Actor Other)
{
	RemoveAttach(Other);
}

function Stiffen(bool top);
function UnStiffen();

native(1185) final function AttachPawn(Pawn p, bool bAttach, optional bool bCanGoDown);
native(1186) final function bool StepClimb(bool bGoUp);

defaultproperties
{
    Gravity=(Z=-980.000000)
    dragForce=60.000000
    hitDamping=1.000000
    nbIter=1
    nbNormalizeIter=1
    fragileRadius=10000.000000
    EnvironmentBrightness=255
    HDRBrightness=64
    bIsSoftBody=True
    bEdShouldSnap=True
    bUseCollision=True
    DrawType=DT_None
    CollisionRadius=1.000000
    CollisionHeight=1.000000
    ColFlagProj=ECF_Block
}
